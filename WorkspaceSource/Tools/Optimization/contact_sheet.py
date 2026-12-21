"""Contact sheet: python -I contact_sheet.py <blender-den> <folder> <out.png> [cols] [cell_w]"""
import sys, os
sys.path.insert(0, os.path.join(sys.argv[1], 'trailer', 'lib'))
from PIL import Image, ImageDraw
d, out = sys.argv[2], sys.argv[3]; cols = int(sys.argv[4]) if len(sys.argv) > 4 else 2; cw = int(sys.argv[5]) if len(sys.argv) > 5 else 640
fs = sorted(f for f in os.listdir(d) if f.lower().endswith('.png'))
ims = [Image.open(os.path.join(d, f)).convert('RGB') for f in fs]
ch = int(cw * ims[0].height / ims[0].width)
sheet = Image.new('RGB', (cw * cols, (ch + 18) * ((len(ims) + cols - 1) // cols)), (8, 8, 8)); dr = ImageDraw.Draw(sheet)
for i, (f, im) in enumerate(zip(fs, ims)):
    x, y = (i % cols) * cw, (i // cols) * (ch + 18)
    sheet.paste(im.resize((cw, ch)), (x, y)); dr.text((x + 6, y + ch + 3), f[:-4], fill=(230, 215, 190))
sheet.save(out)
