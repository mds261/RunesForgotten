"""Pack Poly Haven sets into game textures: BaseColor (sRGB), Normal (DX), ORM (R=AO, G=Roughness, B=Height).
Run with Blender's Python (Pillow from blender-den/trailer/lib):  python -I pack_textures.py <blender-den> <src_root> <out_root> <size> id...
"""
import sys, os
sys.path.insert(0, os.path.join(sys.argv[1], 'trailer', 'lib'))
from PIL import Image
src, out, size, ids = sys.argv[2], sys.argv[3], int(sys.argv[4]), sys.argv[5:]
os.makedirs(out, exist_ok=True)
def load(i, k, mode):
    p = os.path.join(src, i, f'{i}_{k}_2k.jpg')
    if not os.path.exists(p): p = p[:-4] + '.png'
    return Image.open(p).convert(mode).resize((size, size), Image.LANCZOS)
for i in ids:
    tag = ''.join(w.capitalize() for w in i.split('_'))
    load(i, 'diff', 'RGB').save(os.path.join(out, f'T_RF_{tag}_BC.png'))
    load(i, 'nor_dx', 'RGB').save(os.path.join(out, f'T_RF_{tag}_N.png'))
    Image.merge('RGB', (load(i, 'ao', 'L'), load(i, 'rough', 'L'), load(i, 'disp', 'L'))).save(os.path.join(out, f'T_RF_{tag}_ORM.png'))
    print('PACKED', tag)
