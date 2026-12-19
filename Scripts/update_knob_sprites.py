"""Refresh embedded rotary sprites. Usage: python3 update_knob_sprites.py HTML PNG_DIRECTORY

Requires Pillow. The PNGs are produced by render_knob_assets.py.
"""
import base64
import io
import re
import sys
from pathlib import Path
from PIL import Image, ImageEnhance

html_path, sprite_dir = map(Path, sys.argv[1:3])
html = html_path.read_text()
for name in ('graphite', 'silver', 'brass', 'blue', 'teal', 'red', 'ivory'):
    im = Image.open(sprite_dir / (name + '.png')).convert('RGBA')
    if name in ('blue', 'teal', 'red', 'brass'):
        alpha = im.getchannel('A')
        im = ImageEnhance.Color(im).enhance(.45 if name != 'brass' else .65)
        im = ImageEnhance.Brightness(im).enhance(.78)
        im.putalpha(alpha)
    buf = io.BytesIO()
    im.save(buf, format='PNG', optimize=True)
    uri = 'data:image/png;base64,' + base64.b64encode(buf.getvalue()).decode()
    pattern = r'(<symbol id="knob-render-' + name + r'"[^>]*><image href=")[^"]+'
    html, count = re.subn(pattern, lambda m: m.group(1) + uri, html)
    if count != 1:
        raise ValueError('Expected one sprite symbol for ' + name)
html_path.write_text(html)
