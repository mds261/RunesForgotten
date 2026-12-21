"""Runes Forgotten - The Forgotten Crypt modular kit (original work, Blender 4.5).

Run:  blender.exe --background --python-exit-code 1 --python crypt_kit.py -- <fbx_out> <blend_out> <tex_root>

Piece convention (matches the Goblin Den FBX pipeline): centimetres, piece +X faces the room,
Y lateral, Z up, origin on the floor. Wall pieces span Y in [-165,165] (one 330 cm game cell) and
their room face sits at X=0, masonry behind it (X<0).

Every stone is its own bevelled block with a random UV offset/rotation so the scan texture never
repeats in step with the module grid. Vertex colour carries masks for the Unreal material:
  R = grime / cavity (edges, bases)   G = moss   B = damp
Material slots: RFStone (floor slabs), RFWall (masonry), RFGrout (dirt bed / mortar),
RFIron (blackened iron), RFWood (rotten timber), RFFlame (emissive, braziers only).
"""
import sys, random, json
from math import sin, cos, pi, tau, radians, atan2, sqrt
from pathlib import Path
import bpy, bmesh
from mathutils import Vector, Matrix

argv = sys.argv[sys.argv.index('--') + 1:]
FBX_OUT, BLEND_OUT, TEX = Path(argv[0]), Path(argv[1]), Path(argv[2])
FBX_OUT.mkdir(parents=True, exist_ok=True); BLEND_OUT.mkdir(parents=True, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.scale_length = .01
CELL, HALF = 330.0, 165.0
SLOTS = ['RFStone', 'RFWall', 'RFGrout', 'RFIron', 'RFWood', 'RFFlame']
REPORT = []

# piece space -> Blender world used by the shared FBX settings (pv() in kit_lib.py)
def P(x, y, z): return Vector((y, -x, z))


# ----------------------------------------------------------------------------- preview materials
def tex_node(nt, path, non_color=False):
    n = nt.nodes.new('ShaderNodeTexImage')
    if path.exists():
        n.image = bpy.data.images.load(str(path), check_existing=True)
        if non_color: n.image.colorspace_settings.name = 'Non-Color'
    return n

def make_material(name):
    m = bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree; b = nt.nodes['Principled BSDF']
    flat = {'RFIron': ((.022, .022, .023), .9, .45), 'RFWood': ((.05, .032, .02), 0, .85),
            'RFFlame': ((1, .55, .2), 0, .5), 'RFGrout': ((.03, .028, .024), 0, .95)}
    if name in flat:
        c, met, r = flat[name]
        b.inputs['Base Color'].default_value = (*c, 1); b.inputs['Metallic'].default_value = met
        b.inputs['Roughness'].default_value = r
        if name == 'RFFlame':
            b.inputs['Emission Color'].default_value = (1, .55, .18, 1); b.inputs['Emission Strength'].default_value = 25
        return m
    set_id = {'RFStone': 'rock_tile_floor', 'RFWall': 'large_sandstone_blocks_01'}[name]
    if name == 'RFStone': set_id = 'mossy_rock'
    root = TEX / set_id
    diff = tex_node(nt, root / f'{set_id}_diff_2k.jpg')
    rough = tex_node(nt, root / f'{set_id}_rough_2k.jpg', True)
    nor = tex_node(nt, root / f'{set_id}_nor_dx_2k.jpg', True)
    # darken / desaturate toward the style guide stone range and multiply vertex grime
    hsv = nt.nodes.new('ShaderNodeHueSaturation'); hsv.inputs['Saturation'].default_value = .22; hsv.inputs['Hue'].default_value = .53
    hsv.inputs['Value'].default_value = .5 if name == 'RFStone' else .45
    nt.links.new(diff.outputs['Color'], hsv.inputs['Color'])
    vc = nt.nodes.new('ShaderNodeVertexColor'); vc.layer_name = 'Col'
    sep = nt.nodes.new('ShaderNodeSeparateColor'); nt.links.new(vc.outputs['Color'], sep.inputs['Color'])
    grime = nt.nodes.new('ShaderNodeMix'); grime.data_type = 'RGBA'; grime.blend_type = 'MULTIPLY'
    grime.inputs['B'].default_value = (.25, .24, .22, 1)
    nt.links.new(sep.outputs['Red'], grime.inputs['Factor']); nt.links.new(hsv.outputs['Color'], grime.inputs['A'])
    moss = nt.nodes.new('ShaderNodeMix'); moss.data_type = 'RGBA'
    moss.inputs['B'].default_value = (.035, .055, .03, 1)
    nt.links.new(sep.outputs['Green'], moss.inputs['Factor']); nt.links.new(grime.outputs['Result'], moss.inputs['A'])
    nt.links.new(moss.outputs['Result'], b.inputs['Base Color'])
    damp = nt.nodes.new('ShaderNodeMath'); damp.operation = 'MULTIPLY_ADD'
    nt.links.new(sep.outputs['Blue'], damp.inputs[0]); damp.inputs[1].default_value = -.45
    nt.links.new(rough.outputs['Color'], damp.inputs[2]); nt.links.new(damp.outputs[0], b.inputs['Roughness'])
    nm = nt.nodes.new('ShaderNodeNormalMap'); nt.links.new(nor.outputs['Color'], nm.inputs['Color'])
    nm.inputs['Strength'].default_value = .8
    nt.links.new(nm.outputs['Normal'], b.inputs['Normal'])
    return m

MATS = {k: make_material(k) for k in SLOTS}


# ----------------------------------------------------------------------------- mesh builder
class Piece:
    def __init__(s, name):
        s.name = name; s.bm = bmesh.new()
        s.uv = s.bm.loops.layers.uv.new('UVMap')
        s.col = s.bm.loops.layers.float_color.new('Col')
        s.used = []

    def slot(s, mat):
        if mat not in s.used: s.used.append(mat)
        return s.used.index(mat)

    def _finish_faces(s, faces, mat, uvs=200.0, mask=(0, 0, 0), seed=None, edge_grime=True, zbase=0.0):
        """Box-project UVs in piece space with a per-stone random offset/rotation, write vertex masks."""
        rnd = random.Random(seed if seed is not None else random.random())
        ou, ov, rot = rnd.random() * 7, rnd.random() * 7, rnd.choice((0, pi / 2, pi, 1.5 * pi))
        cr, sr = cos(rot), sin(rot)
        idx = s.slot(mat)
        cen = Vector((0, 0, 0)); n = 0
        for f in faces:
            for v in f.verts: cen += v.co; n += 1
        cen /= max(n, 1)
        for f in faces:
            f.material_index = idx; f.smooth = False
            nrm = f.normal; ax = max(range(3), key=lambda k: abs(nrm[k]))
            for l in f.loops:
                c = l.vert.co
                a, b = c[(ax + 1) % 3] / uvs, c[(ax + 2) % 3] / uvs
                l[s.uv].uv = (a * cr - b * sr + ou, a * sr + b * cr + ov)
                g = mask[0]
                if edge_grime:
                    # darker toward the base of the stone and on the bevel
                    g = max(g, min(1, .55 * max(0, 1 - (c.z - zbase) / 60)))
                    if abs(nrm.z) < .7 and ax == 2: g = max(g, .5)
                l[s.col] = (min(1, g), mask[1], mask[2], 1)

    def block(s, x, y, z, w, d, h, mat, bevel=1.5, yaw=0.0, tilt=(0, 0), mask=(0, 0, 0), uvs=200.0, top_jit=0.0, seed=None, chip=0.0):
        """Bevelled box. (x,y,z) = centre of the base in piece space, w along X, d along Y."""
        r = bmesh.ops.create_cube(s.bm, size=1.0)
        verts = r['verts']
        M = Matrix.Translation((0, 0, .5))
        bmesh.ops.transform(s.bm, matrix=M, verts=verts)
        bmesh.ops.scale(s.bm, vec=(w, d, h), verts=verts)
        if top_jit:
            for v in verts:
                if v.co.z > h * .5: v.co.z += random.uniform(-top_jit, top_jit)
        if chip and random.random() < chip:
            tops = [v for v in verts if v.co.z > h * .5]
            for v in random.sample(tops, random.choice((1, 1, 2))):
                v.co.z -= random.uniform(1.5, min(4.5, h * .7))
                v.co.x *= random.uniform(.9, .97); v.co.y *= random.uniform(.9, .97)
        R = Matrix.Rotation(yaw, 4, 'Z') @ Matrix.Rotation(tilt[0], 4, 'X') @ Matrix.Rotation(tilt[1], 4, 'Y')
        bmesh.ops.transform(s.bm, matrix=R, verts=verts)
        bmesh.ops.translate(s.bm, vec=(x, y, z), verts=verts)
        if bevel > 0:
            edges = list({e for v in verts for e in v.link_edges})
            res = bmesh.ops.bevel(s.bm, geom=verts + edges, offset=bevel, segments=1, affect='EDGES', profile=.5)
        faces = list({f for v in verts if v.is_valid for f in v.link_faces})
        if bevel > 0: faces = list({f for f in faces} | set(res.get('faces', [])))
        s._finish_faces(faces, mat, uvs, mask, seed, zbase=z)
        return faces

    def loft(s, rings, mat, cap=True, mask=(0, 0, 0), uvs=200.0, seed=None):
        """Rings of equal length piece-space points -> closed tube."""
        vs = [[s.bm.verts.new(p) for p in ring] for ring in rings]
        faces = []; n = len(rings[0])
        for a, b in zip(vs, vs[1:]):
            for k in range(n):
                try: faces.append(s.bm.faces.new((a[k], a[(k + 1) % n], b[(k + 1) % n], b[k])))
                except ValueError: pass
        if cap:
            for ring, rev in ((vs[0], True), (vs[-1], False)):
                try: faces.append(s.bm.faces.new(list(reversed(ring)) if rev else ring))
                except ValueError: pass
        bmesh.ops.recalc_face_normals(s.bm, faces=faces)
        s._finish_faces(faces, mat, uvs, mask, seed)
        return faces

    def build(s, export=True):
        bmesh.ops.remove_doubles(s.bm, verts=s.bm.verts, dist=.01)
        # convert piece space -> blender world
        for v in s.bm.verts: v.co = P(*v.co)
        bmesh.ops.recalc_face_normals(s.bm, faces=s.bm.faces)
        me = bpy.data.meshes.new(s.name); s.bm.to_mesh(me); s.bm.free()
        for m in s.used: me.materials.append(MATS[m])
        ob = bpy.data.objects.new(s.name, me); bpy.context.scene.collection.objects.link(ob)
        tris = sum(len(p.vertices) - 2 for p in me.polygons)
        REPORT.append({'name': s.name, 'tris': tris, 'slots': s.used, 'dims_cm': [round(d, 1) for d in ob.dimensions]})
        print('RF', s.name, 'tris', tris, 'slots', s.used, 'dims', [round(d, 1) for d in ob.dimensions])
        if export:
            bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True)
            bpy.context.view_layer.objects.active = ob
            bpy.ops.export_scene.fbx(filepath=str(FBX_OUT / (s.name + '.fbx')), use_selection=True,
                apply_unit_scale=True, axis_forward='-Y', axis_up='Z', use_triangles=True, bake_anim=False,
                mesh_smooth_type='FACE', add_leaf_bones=False, colors_type='LINEAR')
        return ob


# ----------------------------------------------------------------------------- floor
def floor_cell(name, seed, broken=0.0, moss=0.25, sunk=0.0):
    """One 330x330 cell of irregular flagstones on a dirt bed. Origin = cell centre at walk height 0."""
    random.seed(seed); p = Piece(name)
    p.block(0, 0, -14, CELL, CELL, 8, 'RFGrout', bevel=0, mask=(.8, moss * .8, .4), uvs=150)
    # rows of varying depth, slabs of varying length: running-bond with drift
    x = -HALF
    while x < HALF - 1:
        rowd = min(random.choice((55, 62, 70, 78, 86, 95)), HALF - x)
        if HALF - x - rowd < 30: rowd = HALF - x
        y = -HALF + random.uniform(-25, 0) if x > -HALF else -HALF
        y = max(-HALF, y)
        while y < HALF - 1:
            ln = min(random.choice((60, 75, 90, 105, 120, 140)), HALF - y)
            if HALF - y - ln < 30: ln = HALF - y
            gap = random.uniform(1.6, 3.2)
            cx, cy = x + rowd / 2, y + ln / 2
            w, d = rowd - gap, ln - gap
            if random.random() < broken:
                # cracked slab: two pieces, one sunk and tilted
                cut = random.uniform(.35, .65)
                p.block(cx - w / 2 + w * cut / 2, cy, -6 - random.uniform(0, 2), w * cut - 1.5, d, 6, 'RFStone',
                        bevel=1.8, yaw=random.uniform(-.03, .03), tilt=(random.uniform(-.04, .04), random.uniform(-.05, .05)),
                        mask=(.35, moss * random.random(), random.random() * .5), top_jit=.8)
                p.block(cx + w / 2 - w * (1 - cut) / 2, cy, -8 - sunk - random.uniform(0, 3), w * (1 - cut) - 1.5, d, 6,
                        'RFStone', bevel=1.8, yaw=random.uniform(-.06, .06), tilt=(random.uniform(-.08, .08), random.uniform(-.08, .08)),
                        mask=(.5, min(1, moss * 1.6 * random.random()), random.random() * .7), top_jit=1.2)
            elif random.random() < .05 + broken * .2:
                # missing slab: a few loose pebbles in the dirt bed
                for _ in range(random.randint(2, 5)):
                    q = random.uniform(5, 14)
                    p.block(cx + random.uniform(-w / 3, w / 3), cy + random.uniform(-d / 3, d / 3), -11, q, q * 1.2, q * .5,
                            'RFStone', bevel=1.5, yaw=random.uniform(0, pi), mask=(.6, .3, .5))
            else:
                p.block(cx, cy, -6 - random.uniform(0, 3.0), w, d, 6, 'RFStone', bevel=random.uniform(1.6, 3.2),
                        yaw=random.uniform(-.035, .035), tilt=(random.uniform(-.02, .02), random.uniform(-.02, .02)),
                        mask=(.15 + random.random() * .3, moss * random.random() ** 1.5, random.random() ** 2 * .7), top_jit=1.0, chip=.55)
            y += ln
        x += rowd
    return p.build()


# ----------------------------------------------------------------------------- walls
WALL_T, WALL_H = 90.0, 560.0

def ashlar(p, y0, y1, z0, z1, face_x=0.0, depth=WALL_T, seed=0, moss=.15, damp=.2, relief=2.5):
    """Courses of rectangular stones between y0..y1 and z0..z1, face at face_x facing +X."""
    rnd = random.Random(seed)
    p.block(face_x - depth / 2 - 1.5, (y0 + y1) / 2, z0, depth - 3, y1 - y0, z1 - z0, 'RFGrout', bevel=0, mask=(.7, 0, 0), uvs=120)
    z = z0; row = 0
    while z < z1 - 1:
        ch = min(rnd.choice((38, 44, 48, 52, 58)), z1 - z)
        if z1 - z - ch < 22: ch = z1 - z
        y = y0 - (rnd.uniform(10, 40) if row % 2 else 0)
        while y < y1 - 1:
            ln = rnd.choice((55, 70, 85, 100, 120))
            a, b = max(y, y0), min(y + ln, y1)
            if b - a > 8:
                out = rnd.uniform(-relief, relief * .6)
                h = ch - 1.8; zz = z + .9
                low = max(0, 1 - (zz - z0) / 140)
                p.block(face_x - 14 + out / 2, (a + b) / 2, zz, 28 + out, b - a - 1.8, h, 'RFWall',
                        bevel=rnd.uniform(1.8, 3.2), yaw=rnd.uniform(-.008, .008),
                        mask=(.2 + .5 * low, min(1, moss * (rnd.random() + low)), min(1, damp * (rnd.random() + low * 1.5))),
                        uvs=220, seed=rnd.random())
            y += ln
        z += ch; row += 1

def plinth(p, y0, y1, face_x=0.0, h=34, proj=10):
    p.block(face_x - 20 + proj / 2, (y0 + y1) / 2, 0, 40 + proj, y1 - y0, h, 'RFWall', bevel=3, mask=(.7, .3, .4), uvs=220)
    p.block(face_x - 20 + proj / 2 - 2, (y0 + y1) / 2, h, 40 + proj - 6, y1 - y0, 6, 'RFWall', bevel=2, mask=(.5, .2, .2), uvs=220)

def pier(p, y, face_x=0.0, w=72, proj=46, h=WALL_H, seed=0, broken_at=None):
    """Engaged pier with base, shaft drums and a capital/springer at 400 cm."""
    rnd = random.Random(seed)
    top = broken_at if broken_at else h
    p.block(face_x + proj / 2 - 6, y, 0, proj + 22, w + 22, 26, 'RFWall', bevel=3, mask=(.8, .35, .4), uvs=220)
    p.block(face_x + proj / 2 - 4, y, 26, proj + 14, w + 14, 14, 'RFWall', bevel=3, mask=(.6, .25, .3), uvs=220)
    z = 40
    while z < min(top, 400) - 1:
        dh = min(rnd.choice((46, 52, 58)), min(top, 400) - z)
        p.block(face_x + proj / 2 - 2, y, z + .8, proj + 4, w, dh - 1.6, 'RFWall', bevel=2.5,
                mask=(.25 + .4 * max(0, 1 - z / 160), .25 * rnd.random(), .3 * rnd.random()), uvs=220, seed=rnd.random(),
                yaw=rnd.uniform(-.01, .01))
        z += dh
    if top >= 400:
        p.block(face_x + proj / 2, y, 400, proj + 16, w + 16, 16, 'RFWall', bevel=3, mask=(.3, .1, .1), uvs=220)
        p.block(face_x + proj / 2 + 3, y, 416, proj + 22, w + 22, 14, 'RFWall', bevel=3, mask=(.3, .1, .1), uvs=220)
        # rib springer leaning into the room
        for k in range(4):
            t = k / 3
            p.block(face_x + proj / 2 + 10 + 40 * t * t, y, 430 + 32 * k, 40, w * .7, 34, 'RFWall', bevel=3,
                    tilt=(0, -.25 - .3 * t), mask=(.25, .05, .05), uvs=220)

def wall_straight(name, seed, broken=False, niche=False):
    random.seed(seed); p = Piece(name)
    top = WALL_H
    ashlar(p, -HALF + 36, HALF - 36, 40, top, seed=seed)
    plinth(p, -HALF, HALF)
    pier(p, -HALF, seed=seed + 1)  # the +Y pier belongs to the next module
    if niche:
        # recessed burial niche (rounded arch) - drawn as a dark inset with a voussoir ring
        r = 62; cz = 150
        p.block(-30, 0, 60, 6, 2 * r + 4, cz - 60, 'RFGrout', bevel=0, mask=(1, 0, 0), uvs=100)
        for k in range(11):
            t0, t1 = k * pi / 11, (k + 1) * pi / 11
            ring_in, ring_out = r, r + 26
            pts = []
            for rad, t in ((ring_in, t0), (ring_out, t0), (ring_out, t1), (ring_in, t1)):
                pts.append((rad * cos(t), cz + rad * sin(t)))
            p.loft([[Vector((x, yy, zz)) for yy, zz in pts] for x in (-8, 6)], 'RFWall', mask=(.3, .2, .2), seed=k * 7 + seed, uvs=220)
        p.block(0, 0, 56, 30, 2 * r + 40, 10, 'RFWall', bevel=2, mask=(.5, .2, .2), uvs=220)  # sill
        for s in (-1, 1): p.block(-2, s * (r + 13), 60, 14, 26, cz - 60, 'RFWall', bevel=2, mask=(.4, .2, .2), uvs=220)
    if broken:
        # bite a stepped hole out of the upper courses: rebuild by skipping and adding rubble
        pass
    return p.build()

def wall_low(name, seed):
    """Camera-side parapet: plinth, ragged courses to ~1.2 m and a broken pier stub. Tagged RF_Fade in game."""
    rnd = random.Random(seed); random.seed(seed); p = Piece(name)
    plinth(p, -HALF, HALF)
    pier(p, -HALF, seed=seed + 1, broken_at=150)
    y = -HALF + 36
    while y < HALF - 1:
        ln = rnd.choice((55, 70, 85)); b = min(y + ln, HALF)
        ashlar(p, y, b, 40, rnd.uniform(85, 135), seed=int(y * 7) + seed, moss=.35, damp=.3)
        y = b
    return p.build()


def wall_broken(name, seed):
    """Collapsed wall: stepped ragged top, fallen blocks at the foot (rubble transition)."""
    rnd = random.Random(seed); random.seed(seed); p = Piece(name)
    plinth(p, -HALF, HALF)
    pier(p, -HALF, seed=seed + 1, broken_at=170)
    y = -HALF + 36
    while y < HALF - 36:
        ln = rnd.choice((55, 70, 85))
        b = min(y + ln, HALF - 36)
        t = (y + 165) / 330
        top = 560 - 420 * (t ** .8) + rnd.uniform(-40, 40)
        ashlar(p, y, b, 40, max(60, top), seed=int(y * 13) + seed, moss=.3, damp=.35)
        y = b
    for k in range(22):
        yy = rnd.uniform(-60, 200); xx = rnd.uniform(15, 150)
        s = rnd.uniform(18, 48)
        p.block(xx, yy, -3, s * rnd.uniform(.8, 1.4), s, s * rnd.uniform(.5, .9), 'RFWall', bevel=3,
                yaw=rnd.uniform(0, pi), tilt=(rnd.uniform(-.4, .4), rnd.uniform(-.4, .4)), mask=(.55, .4 * rnd.random(), .3), uvs=220)
    return p.build()

def wall_arch(name, seed, pointed=True, span=250, depth=WALL_T):
    """Passage through a wall: pointed (gothic) or round arch, voussoirs, jambs, piers each side."""
    random.seed(seed); p = Piece(name)
    hw = span / 2; spring = 230 if pointed else 250
    plinth(p, -HALF, -hw - 22); plinth(p, hw + 22, HALF)
    pier(p, -HALF, seed=seed + 1)
    # jambs
    for s in (-1, 1):
        z = 0
        while z < spring - 1:
            h = min(random.choice((44, 50, 56)), spring - z)
            p.block(-depth / 2, s * (hw + 18), z + .8, depth + 6, 36, h - 1.6, 'RFWall', bevel=2.8,
                    mask=(.3 + .4 * max(0, 1 - z / 120), .2 * random.random(), .3 * random.random()), uvs=220)
            z += h
    # voussoirs. Pointed = two-centred arch, centres at +-c, radius R = hw + c.
    n = 14 if pointed else 13; th = 34
    c = hw * .42; R = hw + c
    from math import acos
    aL, aR = acos(-c / R), acos(c / R)   # intrados meets y=0 at these angles (left/right centre)
    def pt(t, rr):
        if pointed:
            if t <= .5:   # left arc, centre +c: angle pi -> aL
                a = pi + (aL - pi) * (t / .5)
                return c + (R + rr) * cos(a), spring + (R + rr) * sin(a)
            a = aR * (1 - (t - .5) / .5)  # right arc, centre -c: angle aR -> 0
            return -c + (R + rr) * cos(a), spring + (R + rr) * sin(a)
        a = pi * (1 - t); return (hw + rr) * cos(a), spring + (hw + rr) * sin(a)
    for k in range(n):
        t0, t1 = k / n, (k + 1) / n
        ring = [pt(t0, 0), pt(t0, th), pt(t1, th), pt(t1, 0)]
        p.loft([[Vector((x, yy, zz)) for yy, zz in ring] for x in (-depth - 3, 4 + (5 if k in (n // 2 - 1, n // 2) else 0))], 'RFWall',
               mask=(.25, .25 * random.random(), .2), seed=seed * 31 + k, uvs=220)
    apex = pt(.5, th)[1]
    # masonry beside and above the arch; spandrels filled course by course outside the extrados
    ashlar(p, -HALF + 36, -hw - 36, 40, WALL_H, seed=seed + 5)
    ashlar(p, hw + 36, HALF - 36, 40, WALL_H, seed=seed + 6)
    ashlar(p, -hw - 36, hw + 36, apex + 4, WALL_H, seed=seed + 7)
    z = spring; rnd = random.Random(seed + 9)
    while z < apex - 2:
        h = min(rnd.choice((40, 46, 52)), apex + 4 - z); zm = z + h * .5
        # half-width of the extrados at this height (sample the arch curve)
        ext = max(abs(pt(t / 60, th)[0]) for t in range(61) if pt(t / 60, th)[1] >= zm) if zm < apex else 0
        inner = ext + 2
        for s in (-1, 1):
            w = hw + 36 - inner
            if w > 6:
                p.block(-14, s * (inner + w / 2), z + .8, 28, w - 1.5, h - 1.6, 'RFWall', bevel=2.5,
                        mask=(.25, .2 * rnd.random(), .2 * rnd.random()), uvs=220, seed=rnd.random())
                p.block(-depth / 2 - 6, s * (inner + w / 2), z, depth - 14, w, h, 'RFGrout', bevel=0, mask=(.7, 0, 0))
        z += h
    return p.build()

def corner(name, seed):
    """Outside corner pier cluster for wall junctions."""
    random.seed(seed); p = Piece(name)
    for (dx, dy) in ((0, 0),):
        pier(p, dy, face_x=dx, w=110, proj=110, seed=seed)
    return p.build()


# ----------------------------------------------------------------------------- columns
def column(name, seed, height=470, broken=False):
    rnd = random.Random(seed); random.seed(seed); p = Piece(name)
    # square base + torus + drums
    p.block(0, 0, 0, 92, 92, 24, 'RFWall', bevel=3, mask=(.8, .4, .4))
    p.block(0, 0, 24, 80, 80, 12, 'RFWall', bevel=3, mask=(.6, .3, .3))
    top = rnd.uniform(140, 230) if broken else height - 40
    z = 36; r = 30; n = 16
    while z < top - 1:
        dh = min(rnd.choice((52, 60, 68)), top - z)
        rings = []
        for k, t in enumerate((0, .5, 1)):
            rr = r + (2 if t == .5 else 0) - (1.2 if t != .5 else 0)
            zz = z + dh * t if t else z + .8
            if t == 1: zz = z + dh - .8
            jag = broken and z + dh >= top - 1 and t == 1
            rings.append([Vector((rr * cos(tau * i / n), rr * sin(tau * i / n),
                                 zz + (rnd.uniform(-14, 6) if jag else 0))) for i in range(n)])
        p.loft(rings, 'RFWall', mask=(.25 + .4 * max(0, 1 - z / 150), .3 * rnd.random(), .3 * rnd.random()), seed=rnd.random(), uvs=220)
        z += dh
    if not broken:
        p.block(0, 0, height - 40, 74, 74, 16, 'RFWall', bevel=3, mask=(.3, .1, .1))
        p.block(0, 0, height - 24, 100, 100, 24, 'RFWall', bevel=3, mask=(.3, .1, .1))
    else:
        for k in range(9):
            s = rnd.uniform(20, 40); a = rnd.uniform(0, tau); d = rnd.uniform(60, 150)
            p.block(d * cos(a), d * sin(a), -2, s, s * 1.2, s * .7, 'RFWall', bevel=3, yaw=rnd.uniform(0, pi),
                    tilt=(rnd.uniform(-.3, .3), rnd.uniform(-.3, .3)), mask=(.5, .3, .3))
    return p.build()


# ----------------------------------------------------------------------------- props / features
def sarcophagus(name, seed, lid_open=False):
    rnd = random.Random(seed); random.seed(seed); p = Piece(name)
    L, W = 230, 105
    p.block(0, 0, 0, W + 20, L + 20, 14, 'RFWall', bevel=3, mask=(.8, .3, .3))
    p.block(0, 0, 14, W, L, 62, 'RFWall', bevel=3, mask=(.4, .2, .2))
    for s in (-1, 1):  # carved panels: shallow recessed frames on the long sides
        for k in (-1, 0, 1):
            p.block(s * (W / 2 + .5), k * 68, 26, 3, 52, 38, 'RFWall', bevel=1, mask=(.7, .1, .1))
    if lid_open:
        p.block(-8, 18, 76, W + 12, L + 10, 16, 'RFWall', bevel=3, yaw=.22, tilt=(0, .16), mask=(.3, .2, .2))
        p.block(0, 0, 70, W - 16, L - 16, 7, 'RFGrout', bevel=0, mask=(1, 0, 0))
    else:
        p.block(0, 0, 76, W + 12, L + 10, 14, 'RFWall', bevel=3, mask=(.3, .2, .2))
        p.block(0, 0, 90, W - 10, L - 10, 8, 'RFWall', bevel=3, mask=(.3, .25, .2))
        p.block(0, 0, 98, 30, L * .62, 10, 'RFWall', bevel=3, mask=(.3, .2, .2))  # effigy ridge
    return p.build()

def brazier(name, seed):
    """Iron tripod brazier like a standing fire bowl. Flame slot is emissive geometry the game lights."""
    random.seed(seed); p = Piece(name)
    n = 10
    for k in range(3):
        a = tau * k / 3
        p.loft([[Vector((r * cos(tau * i / 6) + px, r * sin(tau * i / 6) + py, z)) for i in range(6)]
                for r, px, py, z in ((2.4, 26 * cos(a), 26 * sin(a), 0), (2.2, 8 * cos(a), 8 * sin(a), 95))], 'RFIron', mask=(.4, 0, 0))
    p.loft([[Vector((r * cos(tau * i / 8), r * sin(tau * i / 8), z)) for i in range(8)] for r, z in ((4, 60), (4, 102))], 'RFIron')
    bowl = [(6, 100), (26, 106), (34, 118), (35, 124), (31, 124)]
    p.loft([[Vector((r * cos(tau * i / n), r * sin(tau * i / n), z)) for i in range(n)] for r, z in bowl], 'RFIron', mask=(.3, 0, 0))
    # coals + flame tongues (emissive)
    for k in range(7):
        a = random.uniform(0, tau); d = random.uniform(0, 18)
        p.block(d * cos(a), d * sin(a), 118, 12, 12, 8, 'RFFlame', bevel=2, yaw=random.uniform(0, pi))
    for k in range(5):
        a = tau * k / 5 + random.uniform(-.3, .3); d = random.uniform(4, 14); h = random.uniform(30, 52)
        base = Vector((d * cos(a), d * sin(a), 122))
        rings = []
        for t in (0, .5, 1):
            rr = 8 * (1 - t) + .5
            c = base + Vector((random.uniform(-4, 4) * t, random.uniform(-4, 4) * t, h * t))
            rings.append([c + Vector((rr * cos(tau * i / 5), rr * sin(tau * i / 5), 0)) for i in range(5)])
        p.loft(rings, 'RFFlame')
    return p.build()

def stairs(name, seed, steps=8, rise=22, run=40):
    """Descending entrance flight: top at z=0 at +Y end... descends toward -Y. Width one cell minus walls."""
    random.seed(seed); p = Piece(name)
    w = 230
    for k in range(steps):
        z = -rise * (k + 1); y = HALF - run * k - run / 2
        p.block(0, y, z - 20, w, run + 4, rise + 20, 'RFStone', bevel=2.5, mask=(.35, .25 * random.random(), .3 * random.random()),
                yaw=random.uniform(-.01, .01), top_jit=.8)
        # worn centre: a slightly lower second slab
    for s in (-1, 1):
        p.block(s * (w / 2 + 25), 0, -rise * steps - 20, 50, CELL, rise * steps + 80, 'RFWall', bevel=3, mask=(.5, .3, .3))
    return p.build()

def portcullis(name, seed):
    random.seed(seed); p = Piece(name)
    for k in range(-5, 6):
        y = k * 22
        p.block(0, y, 0, 6, 6, 300, 'RFIron', bevel=1, mask=(.4, 0, 0))
        p.block(0, y, -10, 8, 8, 14, 'RFIron', bevel=2)  # spike foot
    for z in (40, 120, 200, 280):
        p.block(0, 0, z, 7, 250, 7, 'RFIron', bevel=1, mask=(.5, 0, 0))
    return p.build()

def door(name, seed):
    random.seed(seed); p = Piece(name)
    for k in range(-3, 4):
        p.block(0, k * 30, 0, 9, 28.5, 260 - abs(k) * 4, 'RFWood', bevel=1.5, mask=(.5, .1, .4), uvs=120)
    for z in (40, 140, 220):
        p.block(5, 0, z, 3, 200, 10, 'RFIron', bevel=1)
    return p.build()

def platform(name, seed, w=330, d=330, h=44):
    random.seed(seed); p = Piece(name)
    p.block(0, 0, 0, w, d, h - 8, 'RFWall', bevel=3, mask=(.7, .3, .3))
    # capping slabs
    for i in range(3):
        for j in range(3):
            p.block(-w / 3 + i * w / 3, -d / 3 + j * d / 3, h - 8, w / 3 - 2, d / 3 - 2, 8, 'RFStone', bevel=2,
                    mask=(.3, .2 * random.random(), .2), top_jit=.5)
    return p.build()

def rubble(name, seed, count=40, radius=150):
    rnd = random.Random(seed); random.seed(seed); p = Piece(name)
    for k in range(count):
        a = rnd.uniform(0, tau); d = radius * sqrt(rnd.random())
        s = rnd.uniform(10, 42) * (1.2 - d / radius * .6)
        p.block(d * cos(a), d * sin(a), -3, s * rnd.uniform(.8, 1.5), s, s * rnd.uniform(.4, .9), 'RFWall', bevel=3,
                yaw=rnd.uniform(0, pi), tilt=(rnd.uniform(-.5, .5), rnd.uniform(-.5, .5)), mask=(.55, .35 * rnd.random(), .3))
    return p.build()

def drain(name, seed):
    """Cell-wide floor drainage channel: two kerbs and a sunken wet trough."""
    random.seed(seed); p = Piece(name)
    p.block(0, 0, -30, 46, CELL, 6, 'RFGrout', bevel=0, mask=(.9, .3, 1))
    for s in (-1, 1):
        y = -HALF
        while y < HALF - 1:
            ln = min(random.choice((60, 80, 95)), HALF - y)
            p.block(s * 34, y + ln / 2, -28, 22, ln - 2, 28, 'RFStone', bevel=2, mask=(.5, .4 * random.random(), .8))
            y += ln
    return p.build()


# ----------------------------------------------------------------------------- run
pieces = []
pieces += [floor_cell('SM_RF_Floor_A', 11, broken=.05, moss=.2),
           floor_cell('SM_RF_Floor_B', 23, broken=.12, moss=.35),
           floor_cell('SM_RF_Floor_C', 37, broken=.3, moss=.55, sunk=2),
           floor_cell('SM_RF_Floor_D', 41, broken=.02, moss=.1)]
pieces += [wall_straight('SM_RF_Wall_A', 101), wall_straight('SM_RF_Wall_B', 113),
           wall_straight('SM_RF_Wall_Niche', 127, niche=True), wall_broken('SM_RF_Wall_Broken', 131),
           wall_arch('SM_RF_Arch_Gothic', 151, pointed=True), wall_low('SM_RF_Wall_Low', 141), wall_arch('SM_RF_Arch_Round', 163, pointed=False),
           corner('SM_RF_Corner', 171)]
pieces += [column('SM_RF_Column', 201), column('SM_RF_Column_Broken', 211, broken=True)]
pieces += [sarcophagus('SM_RF_Sarcophagus', 301), sarcophagus('SM_RF_Sarcophagus_Open', 307, lid_open=True),
           brazier('SM_RF_Brazier', 311), stairs('SM_RF_Stairs', 321), portcullis('SM_RF_Portcullis', 331),
           door('SM_RF_Door', 341), platform('SM_RF_Platform', 351), rubble('SM_RF_Rubble', 361), drain('SM_RF_Drain', 371)]

json.dump(REPORT, open(FBX_OUT / 'crypt_kit_report.json', 'w'), indent=1)

# ----------------------------------------------------------------------------- art test vignette
scene = bpy.context.scene
byname = {o.name: o for o in pieces}
VIG = bpy.data.collections.new('Vignette'); scene.collection.children.link(VIG)
def put(name, px, py, yaw_deg=0.0, pz=0.0):
    o = byname[name].copy(); VIG.objects.link(o)
    o.location = P(px, py, pz); o.rotation_euler = (0, 0, radians(yaw_deg)); return o
rv = random.Random(5)
NX, NY = 4, 5
for i in range(NX):
    for j in range(NY):
        put(rv.choice(['SM_RF_Floor_A', 'SM_RF_Floor_B', 'SM_RF_Floor_C', 'SM_RF_Floor_D']),
            (i + .5) * CELL, (j + .5) * CELL, rv.choice((0, 90, 180, 270)))
# back wall on x=0 (faces +X) and side wall on y=0 (faces +Y)
xwall = ['SM_RF_Wall_A', 'SM_RF_Arch_Gothic', 'SM_RF_Wall_Niche', 'SM_RF_Arch_Round', 'SM_RF_Wall_B']
for j, n in enumerate(xwall): put(n, 0, (j + .5) * CELL, 0)
ywall = ['SM_RF_Wall_B', 'SM_RF_Wall_Niche', 'SM_RF_Wall_Broken', 'SM_RF_Wall_A']
for i, n in enumerate(ywall): put(n, (i + .5) * CELL, 0, 90)
put('SM_RF_Corner', 0, 0, 0)
put('SM_RF_Sarcophagus', 140, 2.5 * CELL, 0); put('SM_RF_Sarcophagus_Open', 3.0 * CELL, 120, 90)
put('SM_RF_Column', 1.0 * CELL, 1.0 * CELL); put('SM_RF_Column_Broken', 1.0 * CELL, 3.0 * CELL)
put('SM_RF_Rubble', 2.6 * CELL, 90, 20)
LIGHTS = [(95, 1.0 * CELL), (95, 4.0 * CELL), (1.9 * CELL, 95), (2.0 * CELL, 2.0 * CELL)]
for k, (bx, by) in enumerate(LIGHTS):
    put('SM_RF_Brazier', bx, by)
    L = bpy.data.objects.new(f'Torch{k}', bpy.data.lights.new(f'Torch{k}', 'POINT'))
    L.data.energy = 6.5e6; L.data.color = (0.84, 0.545, 0.26); L.data.shadow_soft_size = 12
    L.location = P(bx, by, 175); VIG.objects.link(L)
# crimson accent where the nest will grow
N = bpy.data.objects.new('NestGlow', bpy.data.lights.new('NestGlow', 'POINT'))
N.data.energy = 4e6; N.data.color = (.65, .11, .18); N.location = P(3.0 * CELL, 3.6 * CELL, 90); VIG.objects.link(N)
# stand-in champion, 180 cm
bpy.ops.mesh.primitive_cylinder_add(radius=28, depth=180, location=P(1.45 * CELL, 1.7 * CELL, 90))
hero = bpy.context.active_object; hero.name = 'ScaleFigure'
hm = bpy.data.materials.new('Hero'); hm.use_nodes = True
hm.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (.03, .03, .032, 1)
hm.node_tree.nodes['Principled BSDF'].inputs['Metallic'].default_value = .8
hero.data.materials.append(hm)
for o in pieces: o.hide_render = True
scene.render.engine = 'BLENDER_EEVEE_NEXT'
scene.world = bpy.data.worlds.new('W'); scene.world.use_nodes = True
bg = scene.world.node_tree.nodes['Background']; bg.inputs[0].default_value = (.094, .2, .204, 1); bg.inputs[1].default_value = .55
scene.view_settings.view_transform = 'AgX'; scene.view_settings.look = 'AgX - Medium High Contrast'
try:
    scene.eevee.use_shadows = True
except Exception: pass
cam = bpy.data.objects.new('GameCam', bpy.data.cameras.new('GameCam')); scene.collection.objects.link(cam); scene.camera = cam
cam.data.lens_unit = 'FOV'; cam.data.angle = radians(40); cam.data.clip_start = 10; cam.data.clip_end = 20000
PITCH, YAW, DIST = 47.0, 40.0, 1600.0
tgt_piece = Vector((1.35 * CELL, 1.6 * CELL, 60))
tgt = P(*tgt_piece)
# camera sits toward +X/+Y in piece space, YAW measured from +X toward +Y
dirp = Vector((cos(radians(YAW)) * cos(radians(PITCH)), sin(radians(YAW)) * cos(radians(PITCH)), sin(radians(PITCH))))
cam.location = tgt + P(*(dirp * DIST))
cam.rotation_euler = (tgt - cam.location).to_track_quat('-Z', 'Y').to_euler()
scene.render.resolution_x, scene.render.resolution_y = 1280, 720
scene.render.filepath = str(BLEND_OUT / 'crypt_vignette_gamecam.png')
bpy.ops.render.render(write_still=True)
# wider establishing angle
cam.location = tgt + P(*(dirp * 1900)); scene.render.filepath = str(BLEND_OUT / 'crypt_vignette_wide.png')
bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=str(BLEND_OUT / 'ForgottenCrypt_Kit.blend'), compress=True)
print('RF DONE', len(pieces))
