"""Stage 2 for the panel kit: normalise neutral sheets to mid-grey (so CSS overlay/soft-light leaves flat areas unchanged)
and pack webp files.   [DRENCH_FILM_DIR=<film dir>] python process_panel_assets.py <rawdir> <outdir>"""
import sys, os
import numpy as np
from PIL import Image, ImageFilter
raw, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)

def normalise(name, gain, q=88):
    im = Image.open(os.path.join(raw, name + '_raw.png')).convert('RGBA')
    a = np.asarray(im).astype(np.float32)
    L = 0.2126 * a[..., 0] + 0.7152 * a[..., 1] + 0.0722 * a[..., 2]
    m = a[..., 3] > 200
    med = np.median(L[m])
    g = np.clip(128 + (L - med) * gain, 0, 255)
    res = np.dstack([g, g, g, a[..., 3]]).astype(np.uint8)
    Image.fromarray(res, 'RGBA').save(os.path.join(out, name + '.webp'), quality=q, alpha_quality=100, method=6)
    print(name, im.size, 'median', round(float(med), 1), os.path.getsize(os.path.join(out, name + '.webp')) // 1024, 'KB')

normalise('strip', 1.9, 84)
normalise('header', 2.2, 88)
normalise('btn', 1.7, 90)
lcd = Image.open(os.path.join(raw, 'lcd.png')).convert('RGBA')
_a = np.asarray(lcd).astype(np.float32); _a[..., :3] *= 0.55          # calm the glare so amber digits stay readable
lcd = Image.fromarray(_a.clip(0, 255).astype(np.uint8), 'RGBA')
lcd.save(os.path.join(out, 'lcd.webp'), quality=92, alpha_quality=100, method=6)
sc = Image.new('RGBA', (48, 48 * 3))
for i in range(3):
    sc.paste(Image.open(os.path.join(raw, f'screw_{i}.png')).convert('RGBA').resize((48, 48), Image.LANCZOS), (0, 48 * i))
sc.save(os.path.join(out, 'screws.webp'), quality=92, alpha_quality=100, method=6)

_r = Image.open(os.path.join(raw, 'rail.png')).convert('RGB')
_w = _r.width
_t = Image.new('RGB', (_w * 3, _r.height)); [_t.paste(_r, (_w * i, 0)) for i in range(3)]
_lp = np.asarray(_t.filter(ImageFilter.GaussianBlur(40))).astype(np.float32)[:, _w:2 * _w]
_a = np.asarray(_r).astype(np.float32)
_a = (_a - _lp + _lp.mean(axis=1, keepdims=True)) * 0.55       # remove the left-right light gradient => seamless repeat-x; match dark rail
Image.fromarray(_a.clip(0, 255).astype(np.uint8)).save(os.path.join(out, 'rail.webp'), quality=90, method=6)
film = os.environ.get('DRENCH_FILM_DIR')
if film:   # static macro-dial sprite = one frame of the graphite knob
    st = Image.open(os.path.join(film, 'film_graphite.webp')).convert('RGBA')
    st.crop((0, 24 * 128, 128, 25 * 128)).save(os.path.join(out, 'macro.webp'), quality=92, alpha_quality=100, method=6)
else:
    print('WARNING: set DRENCH_FILM_DIR to build macro.webp (needed by apply_realistic_skin.py)')
print('done ->', out)
