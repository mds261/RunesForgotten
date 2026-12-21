"""Runes Forgotten: import the Gauntlet dungeon (user-supplied FBX, prepared by Tools/Blender/gauntlet_prep.py).

Meshes  D:/RunesForgetten/Exports/FBX/Gauntlet/SM_GD_Chunk_*.fbx  ->  /Game/RunesForgotten/Gauntlet
World   Content/RunesForgotten/Gauntlet/GauntletWorld.txt (walk mask, markers, lights, material colours)
The FBX carries flat colours only: each material becomes an instance of M_RF_Flat (built by import_crypt.py).
"""
import sys
from pathlib import Path
import unreal as u

ROOTP = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
assert 'RunesForgetten' in str(ROOTP), 'Refusing to import into a project outside D:/RunesForgetten: %s' % ROOTP
sys.path.insert(0, str(ROOTP / 'Tools' / 'Unreal'))
from den_materials import lib, me, import_static
from refresh_index import refresh_index

FBX_SRC = Path(r'D:/RunesForgetten/Exports/FBX/Gauntlet')
WORLD = ROOTP / 'Content' / 'RunesForgotten' / 'Gauntlet' / 'GauntletWorld.txt'
DEST, MATD = '/Game/RunesForgotten/Gauntlet', '/Game/RunesForgotten/Gauntlet/Materials'
for d in (DEST, MATD): lib.make_directory(d)
flat = lib.load_asset('/Game/RunesForgotten/Materials/M_RF_Flat')
assert flat, 'run import_crypt.py first (M_RF_Flat)'
tools = u.AssetToolsHelpers.get_asset_tools()

slots = {}
for line in WORLD.read_text(encoding='utf-8').splitlines():
    p = line.split()
    if not p or p[0] != 'material': continue
    name, (r, g, b, rough, metal, er, eg, eb, es) = p[1], map(float, p[2:11])
    path = MATD + '/MI_GD_' + name[2:]
    mi = lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(
        'MI_GD_' + name[2:], MATD, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    me.set_material_instance_parent(mi, flat)
    me.set_material_instance_vector_parameter_value(mi, 'Color', u.LinearColor(r, g, b, 1))
    me.set_material_instance_vector_parameter_value(mi, 'Emissive', u.LinearColor(er, eg, eb, 1))
    # Blender emission strengths (2.5-6) are far too hot under the game's fixed exposure: about 0.05 per unit.
    me.set_material_instance_scalar_parameter_value(mi, 'Glow', es * .05)
    me.set_material_instance_scalar_parameter_value(mi, 'Roughness', max(rough, .35))
    me.set_material_instance_scalar_parameter_value(mi, 'Metallic', metal)
    me.set_material_instance_scalar_parameter_value(mi, 'GrimeDark', 1.0)   # no painted grime in this FBX
    me.update_material_instance(mi); lib.save_loaded_asset(mi)
    slots[name] = mi

names = sorted(f.stem for f in FBX_SRC.glob('SM_GD_Chunk_*.fbx'))
assert names, 'no chunks in %s' % FBX_SRC
import_static(names, FBX_SRC, slots, DEST)
for n in names:
    m = lib.load_asset(DEST + '/' + n)
    b = m.get_bounding_box()
    u.log_warning('GAUNTLET %s min %s max %s' % (n, b.min, b.max))
refresh_index()
u.log_warning('GAUNTLET DONE %d chunks, %d materials' % (len(names), len(slots)))
