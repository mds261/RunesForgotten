"""Print a summary of an FBX: blender --background --python inspect_fbx.py -- file.fbx"""
import bpy, sys
from collections import Counter
from mathutils import Vector
path = sys.argv[sys.argv.index('--') + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=path)
obs = bpy.context.scene.objects
print('INSPECT objects', len(obs), Counter(o.type for o in obs))
lo = Vector((1e9,) * 3); hi = -lo
tris = 0
for o in obs:
    if o.type != 'MESH': continue
    for c in o.bound_box:
        w = o.matrix_world @ Vector(c); lo = Vector(map(min, lo, w)); hi = Vector(map(max, hi, w))
    tris += sum(len(p.vertices) - 2 for p in o.data.polygons)
print('INSPECT bounds m', tuple(round(v, 2) for v in lo), tuple(round(v, 2) for v in hi), 'tris', tris)
print('INSPECT unit scale', bpy.context.scene.unit_settings.scale_length)
names = Counter(o.name.rstrip('0123456789.').rstrip('_') for o in obs)
print('INSPECT name groups', names.most_common(40))
print('INSPECT materials', [(m.name, m.users) for m in bpy.data.materials][:40])
print('INSPECT images', [(i.name, i.filepath, i.packed_file is not None) for i in bpy.data.images])
for o in list(obs)[:8]: print('INSPECT sample', o.name, o.type, tuple(round(v, 2) for v in o.location), tuple(round(v, 2) for v in o.dimensions), o.parent.name if o.parent else '')
