"""Stage 2: build <variant> filmstrips. Frame n (0..N-1) shows the knob at value n/(N-1), pointer sweeping -135..+135 deg.
   python assemble_filmstrips.py <framesdir> <outdir> <variants,comma> [frames=64] [frame_px=128]"""
import sys, os
from PIL import Image
src, out, variants = sys.argv[1], sys.argv[2], sys.argv[3].split(',')
N = int(sys.argv[4]) if len(sys.argv) > 4 else 64
FP = int(sys.argv[5]) if len(sys.argv) > 5 else 128
os.makedirs(out, exist_ok=True)
for v in variants:
    body = Image.open(os.path.join(src, v + '_body.png')).convert('RGBA')
    ptr = Image.open(os.path.join(src, v + '_pointer.png')).convert('RGBA')
    strip = Image.new('RGBA', (FP, FP * N), (0, 0, 0, 0))
    for n in range(N):
        a = -135 + 270 * n / (N - 1)                       # clockwise degrees from 12 o'clock
        frame = body.copy()
        frame.alpha_composite(ptr.rotate(-a, resample=Image.BICUBIC, center=(ptr.width / 2, ptr.height / 2)))
        strip.paste(frame.resize((FP, FP), Image.LANCZOS), (0, n * FP))
    strip.save(os.path.join(out, f'film_{v}.png'))
    strip.save(os.path.join(out, f'film_{v}.webp'), quality=92, alpha_quality=100, method=6)
    print(v, os.path.getsize(os.path.join(out, f'film_{v}.png')) // 1024, 'KB png', os.path.getsize(os.path.join(out, f'film_{v}.webp')) // 1024, 'KB webp')
