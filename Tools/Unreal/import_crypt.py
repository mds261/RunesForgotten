"""Runes Forgotten: import the Forgotten Crypt kit and build its materials (Unreal Python, UE 5.5).

Sources live outside the project on D: (never in the original MyProject2):
  textures  D:/RunesForgetten/Textures/Optimized/Crypt/T_RF_*_{BC,N,ORM}.png  (Tools/Optimization/pack_textures.py)
  meshes    D:/RunesForgetten/Exports/FBX/Crypt/SM_RF_*.fbx                    (Tools/Blender/crypt_kit.py)
Destination: /Game/RunesForgotten/{Textures,Materials,Kit}

M_RF_Stone: per-stone UVs (offsets baked in Blender), desaturate + tint, world-space macro variation,
vertex colour R grime / G moss (gated by the height map so it sits in crevices) / B damp (darker, glossier).
M_RF_Flat: colour/metal/roughness/emissive constants with vertex grime (iron, wood, flame).
"""
import sys
from pathlib import Path
import unreal as u

ROOTP = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
assert (ROOTP / 'MyProject2.uproject').is_file()
assert 'RunesForgetten' in str(ROOTP), 'Refusing to import into a project outside D:/RunesForgetten: %s' % ROOTP
sys.path.insert(0, str(ROOTP / 'Tools' / 'Unreal'))
from den_materials import Graph, lib, me, task, import_static
from refresh_index import refresh_index

TEX_SRC = Path(r'D:/RunesForgetten/Textures/Optimized/Crypt')
FBX_SRC = Path(r'D:/RunesForgetten/Exports/FBX/Crypt')
BASE = '/Game/RunesForgotten'
TEXD, MATD, KITD = BASE + '/Textures', BASE + '/Materials', BASE + '/Kit'
for d in (TEXD, MATD, KITD): lib.make_directory(d)
C, LG = u.TextureCompressionSettings, u.TextureGroup

def import_tex(name):
    path = TEXD + '/' + name
    t = lib.load_asset(path) if lib.does_asset_exist(path) and '-ReimportTextures' not in u.SystemLibrary.get_command_line() else None
    if not t:
        t = task(TEX_SRC / (name + '.png'), TEXD)
    if name.endswith('_N'):
        t.set_editor_property('compression_settings', C.TC_NORMALMAP); t.set_editor_property('srgb', False)
        t.set_editor_property('flip_green_channel', False)
    elif name.endswith('_ORM'):
        t.set_editor_property('compression_settings', C.TC_MASKS); t.set_editor_property('srgb', False)
    else:
        t.set_editor_property('srgb', True)
    t.set_editor_property('lod_group', LG.TEXTUREGROUP_WORLD)
    lib.save_loaded_asset(t)
    return t

SETS = {}
for tag in ('MossyRock', 'RockTileFloor', 'StoneTiles02', 'LargeSandstoneBlocks01'):
    SETS[tag] = {k: import_tex('T_RF_%s_%s' % (tag, k)) for k in ('BC', 'N', 'ORM')}

def stone_master():
    g = Graph('M_RF_Stone', MATD)
    s0 = SETS['MossyRock']
    Mul, Add, Sub, Lerp = u.MaterialExpressionMultiply, u.MaterialExpressionAdd, u.MaterialExpressionSubtract, None
    uv = g.op(Mul, g.node(u.MaterialExpressionTextureCoordinate), g.scalar('Tiling', 1.0))
    bc = g.tex('BaseColor', s0['BC'], uv)
    orm = g.tex('ORM', s0['ORM'], uv)
    nrm = g.tex('Normal', s0['N'], uv)
    # desaturate toward the style guide's cold stone, then tint
    desat = g.node(u.MaterialExpressionDesaturation); g.link(bc, desat, ''); g.link(g.scalar('Desaturate', .7), desat, 'Fraction')
    col = g.op(Mul, desat, g.vec('Tint', (.42, .47, .46)))
    # world-space macro variation: the same albedo sampled ~15 m wide, fully desaturated, around 1.0
    wp = g.node(u.MaterialExpressionComponentMask, r=True, g=True, b=False, a=False); g.link(g.node(u.MaterialExpressionWorldPosition), wp, '')
    muv = g.op(Mul, wp, g.scalar('MacroScale', 1.0 / 1500.0))
    mac = g.tex('MacroTex', s0['BC'], muv)
    mdes = g.node(u.MaterialExpressionDesaturation, ); g.link(mac, mdes, ''); g.link(g.scalar('MacroOne', 1.0), mdes, 'Fraction')
    mvar = g.lerp(None, g.op(Mul, mdes, g.scalar('MacroGain', 2.2)), g.scalar('MacroStrength', .55), const_a=1.0)
    col = g.op(Mul, col, mvar)
    vc = g.node(u.MaterialExpressionVertexColor)
    # R grime
    col = g.lerp(col, g.op(Mul, col, g.vec('GrimeColor', (.32, .3, .27))), vc, al='R')
    # G moss, gated by height (crevices first)
    height = g.node(u.MaterialExpressionComponentMask, r=False, g=False, b=True, a=False); g.link(orm, height, '')
    one_minus_h = g.node(u.MaterialExpressionOneMinus); g.link(height, one_minus_h, '')
    mraw = g.op(Sub, g.op(Mul, vc, g.scalar('MossSpread', 2.2), ao='G'), one_minus_h)
    msat = g.node(u.MaterialExpressionSaturate); g.link(mraw, msat, '')
    moss_col = g.op(Mul, g.vec('MossColor', (.045, .07, .035)), g.op(Add, desat, g.scalar('MossLift', .35)))
    col = g.lerp(col, moss_col, msat)
    # B damp: darker and glossier
    col = g.lerp(col, g.op(Mul, col, g.scalar('DampDarken', .62)), vc, al='B')
    rough0 = g.node(u.MaterialExpressionComponentMask, r=False, g=True, b=False, a=False); g.link(orm, rough0, '')
    rough = g.op(Mul, rough0, g.scalar('RoughMul', 1.0))
    rough = g.lerp(rough, g.scalar('DampRough', .22), vc, al='B')
    rough = g.lerp(rough, g.scalar('MossRough', .95), msat)
    ao = g.node(u.MaterialExpressionComponentMask, r=True, g=False, b=False, a=False); g.link(orm, ao, '')
    aos = g.lerp(None, ao, g.scalar('AOStrength', .85), const_a=1.0)
    g.out(col, 'BASE_COLOR'); g.out(rough, 'ROUGHNESS'); g.out(nrm, 'NORMAL'); g.out(aos, 'AMBIENT_OCCLUSION')
    g.out(g.scalar('Specular', .4), 'SPECULAR')
    g.m.set_editor_property('used_with_instanced_static_meshes', True)
    return g.done()

def flat_master():
    g = Graph('M_RF_Flat', MATD)
    vc = g.node(u.MaterialExpressionVertexColor)
    base = g.vec('Color', (.03, .03, .03))
    col = g.lerp(base, g.op(u.MaterialExpressionMultiply, base, g.scalar('GrimeDark', .45)), vc, al='R')
    g.out(col, 'BASE_COLOR'); g.out(g.scalar('Metallic', 0.0), 'METALLIC'); g.out(g.scalar('Roughness', .6), 'ROUGHNESS')
    g.out(g.op(u.MaterialExpressionMultiply, g.vec('Emissive', (0, 0, 0)), g.scalar('Glow', 0.0)), 'EMISSIVE_COLOR')
    g.m.set_editor_property('used_with_instanced_static_meshes', True)
    return g.done()

stone, flat = stone_master(), flat_master()
tools = u.AssetToolsHelpers.get_asset_tools()

def mi(name, parent, scalars=None, vectors=None, textures=None):
    path = MATD + '/' + name
    m = lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name, MATD, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    me.set_material_instance_parent(m, parent)
    for k, v in (scalars or {}).items(): me.set_material_instance_scalar_parameter_value(m, k, v)
    for k, v in (vectors or {}).items(): me.set_material_instance_vector_parameter_value(m, k, u.LinearColor(*v, 1))
    for k, v in (textures or {}).items(): me.set_material_instance_texture_parameter_value(m, k, v)
    me.update_material_instance(m); lib.save_loaded_asset(m); return m

def tex_set(tag): s = SETS[tag]; return {'BaseColor': s['BC'], 'ORM': s['ORM'], 'Normal': s['N'], 'MacroTex': s['BC']}

slots = {
    'RFStone': mi('MI_RF_FloorSlab', stone, {'Tiling': 1.0, 'Desaturate': .9, 'MossSpread': 1.05, 'MossLift': .6, 'DampDarken': .8, 'DampRough': .5, 'RoughMul': 1.1},
                  {'Tint': (.5, .5, .47), 'MossColor': (.07, .1, .055), 'GrimeColor': (.5, .47, .42)}, tex_set('MossyRock')),
    'RFWall': mi('MI_RF_Masonry', stone, {'Tiling': .9, 'Desaturate': .85, 'MossSpread': 1.2, 'MossLift': .6, 'DampDarken': .75},
                 {'Tint': (.48, .47, .43), 'MossColor': (.07, .1, .055), 'GrimeColor': (.5, .47, .42)}, tex_set('MossyRock')),
    'RFGrout': mi('MI_RF_Grout', stone, {'Tiling': 2.0, 'Desaturate': .5, 'MossSpread': 1.6, 'DampRough': .3},
                  {'Tint': (.12, .12, .1), 'GrimeColor': (.2, .18, .15)}, tex_set('StoneTiles02')),
    'RFIron': mi('MI_RF_BlackIron', flat, {'Metallic': 1.0, 'Roughness': .45}, {'Color': (.028, .028, .03)}),
    'RFWood': mi('MI_RF_RottenTimber', flat, {'Metallic': 0.0, 'Roughness': .85}, {'Color': (.05, .032, .02)}),
    'RFFlame': mi('MI_RF_Flame', flat, {'Roughness': .5, 'Glow': 0.22}, {'Color': (.2, .08, .02), 'Emissive': (1.0, .55, .18)}),
}

cmdline = u.SystemLibrary.get_command_line()
if '-MaterialsOnly' in cmdline:   # retune the instances above, leave the meshes alone
    u.log('RFKIT materials updated')
else:
    names = sorted(p.stem for p in FBX_SRC.glob('SM_RF_*.fbx'))
    assert names, 'No kit FBX found in %s' % FBX_SRC
    if '-VerifyOnly' not in cmdline:
        import_static(names, FBX_SRC, slots, KITD)
    for name in names:
        mesh = lib.load_asset(KITD + '/' + name)
        assert mesh and all(s.material_interface for s in mesh.static_materials), name
        u.log('RFKIT OK %s %s' % (name, mesh.get_bounds().box_extent * 2.0))
    refresh_index()
    u.log('RFKIT DONE %d meshes' % len(names))
