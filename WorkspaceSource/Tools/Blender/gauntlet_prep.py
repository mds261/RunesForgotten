"""Prepare the user-supplied Gauntlet_DarkFantasy_Dungeon.fbx for the Goblin Den runtime.

blender --background --factory-startup --python gauntlet_prep.py -- <in.fbx> <fbx_out_dir> <world_txt>

- Drops collision hulls (UCX_*), visible spawn-marker meshes and the portcullis gate bars (doors stay open).
- Bakes a walk mask: a ray from 1 m straight down must hit an upward floor below 0.4 m (so walls, pillars,
  braziers, tombs and anything taller than knee height block; bones, coins and rubble do not).
- Joins the remaining meshes into ~16 m spatial chunks (vertices stay in world space) and exports one FBX per
  chunk, plus GauntletWorld.txt: mask, markers, lights and material colours. All values are Blender metres.
"""
import bpy, bmesh, sys, os, math
from collections import defaultdict, Counter
from mathutils import Vector
from mathutils.bvhtree import BVHTree

src, fbx_dir, world_txt = sys.argv[sys.argv.index('--') + 1:][:3]
os.makedirs(fbx_dir, exist_ok=True); os.makedirs(os.path.dirname(world_txt), exist_ok=True)
RES, TILE = 0.25, 16.0

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=src)
scene = bpy.context.scene
obs = list(scene.objects)

markers = [(o.name, o.matrix_world.translation.copy()) for o in obs if o.type == 'EMPTY']
lights = [(o.name, o.matrix_world.translation.copy(), tuple(o.data.color), o.data.energy) for o in obs if o.type == 'LIGHT']
DROP = ('UCX_', 'SM_SpawnMarker')
dropped = Counter()
for o in obs:
    gate_bar = 'Portcullis' in o.name and '_Bar' in o.name
    if o.type != 'MESH' or o.name.startswith(DROP) or gate_bar:
        if o.type == 'MESH': dropped[o.name.rstrip('0123456789.').rstrip('_')] += 1
        bpy.data.objects.remove(o, do_unlink=True)
meshes = [o for o in scene.objects if o.type == 'MESH']
print('GAUNTLET kept meshes', len(meshes), 'dropped', dict(dropped))

# world-space BVH over everything that stays visible
deps = bpy.context.evaluated_depsgraph_get()
bm = bmesh.new()
for o in meshes:
    m = o.evaluated_get(deps).to_mesh()
    m.transform(o.matrix_world)
    bm.from_mesh(m)
    o.evaluated_get(deps).to_mesh_clear()
bvh = BVHTree.FromBMesh(bm)
lo = Vector((min(v.co.x for v in bm.verts), min(v.co.y for v in bm.verts), 0))
hi = Vector((max(v.co.x for v in bm.verts), max(v.co.y for v in bm.verts), 0))
bm.free()
W, H = int(math.ceil((hi.x - lo.x) / RES)), int(math.ceil((hi.y - lo.y) / RES))
rows, floor_z = [], []
for j in range(H):
    row = []
    for i in range(W):
        p = Vector((lo.x + (i + .5) * RES, lo.y + (j + .5) * RES, 1.0))
        hit, nrm, _, _ = bvh.ray_cast(p, Vector((0, 0, -1)), 2.0)
        ok = hit is not None and hit.z < .4 and nrm.z > .7
        if ok: floor_z.append(round(hit.z, 2))
        row.append('1' if ok else '0')
    rows.append(''.join(row))
floor = Counter(floor_z).most_common(1)[0][0] if floor_z else 0.0
print('GAUNTLET mask', W, 'x', H, 'walkable', len(floor_z), 'floor z', floor)

# materials (flat colours; the FBX carries no textures)
mats = []
for m in bpy.data.materials:
    col, rough, metal, emi, es = (0.5, 0.5, 0.5), 0.6, 0.0, (0, 0, 0), 0.0
    if m.use_nodes:
        b = next((n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'), None)
        if b:
            col = tuple(b.inputs['Base Color'].default_value[:3]); rough = b.inputs['Roughness'].default_value
            metal = b.inputs['Metallic'].default_value
            emi = tuple(b.inputs['Emission Color'].default_value[:3]); es = b.inputs['Emission Strength'].default_value
    else:
        col = tuple(m.diffuse_color[:3])
    mats.append((m.name, col, rough, metal, emi, es))

# spatial chunks
groups = defaultdict(list)
for o in meshes:
    c = sum((o.matrix_world @ Vector(b) for b in o.bound_box), Vector()) / 8
    groups[(int((c.x - lo.x) // TILE), int((c.y - lo.y) // TILE))].append(o)
chunks = []
for (ti, tj), group in sorted(groups.items()):
    name = 'SM_GD_Chunk_%02d_%02d' % (ti, tj)
    bpy.ops.object.select_all(action='DESELECT')
    for o in group: o.select_set(True)
    bpy.context.view_layer.objects.active = group[0]
    bpy.ops.object.make_single_user(object=True, obdata=True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    if len(group) > 1: bpy.ops.object.join()
    ob = bpy.context.view_layer.objects.active
    ob.name = ob.data.name = name
    for m in ob.data.materials:
        if m is None: raise SystemExit('chunk %s has an empty material slot' % name)
    bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(fbx_dir, name + '.fbx'), use_selection=True, global_scale=1.0,
                             apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS', axis_forward='-Y', axis_up='Z',
                             object_types={'MESH'}, mesh_smooth_type='FACE', use_mesh_modifiers=True, add_leaf_bones=False,
                             bake_anim=False)
    chunks.append((name, len(ob.data.polygons), [m.name for m in ob.data.materials]))

with open(world_txt, 'w', encoding='utf-8') as f:
    f.write('# Gauntlet world for Goblin Den runtime; Blender metres (UE = (x, -y, z) * 100 + offset)\n')
    f.write('grid %g %g %g %d %d\n' % (RES, lo.x, lo.y, W, H))
    f.write('floor %g\n' % floor)
    for n, p in markers: f.write('marker %s %g %g %g\n' % (n, p.x, p.y, p.z))
    for n, p, c, e in lights: f.write('light %s %g %g %g %g %g %g %g\n' % (n, p.x, p.y, p.z, c[0], c[1], c[2], e))
    for n, c, r, mt, e, es in mats: f.write('material %s %g %g %g %g %g %g %g %g %g\n' % (n, c[0], c[1], c[2], r, mt, e[0], e[1], e[2], es))
    for n, t, ms in chunks: f.write('chunk %s %d\n' % (n, t))
    for r in rows: f.write('m %s\n' % r)
print('GAUNTLET chunks', len(chunks), 'tris', sum(t for _, t, _ in chunks))
print('GAUNTLET materials', [(n, tuple(round(v, 2) for v in c), round(es, 1)) for n, c, r, mt, e, es in mats])
