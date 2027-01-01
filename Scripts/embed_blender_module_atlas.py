"""Embed the Blender-rendered module browser artwork in the single-file UI."""
import base64
import math
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HTML_PATH = os.path.join(ROOT, "Resources", "DrenchVMR.final.html")
PNG_PATH = os.path.join(ROOT, "Resources", "BlenderModuleAtlas.png")
BEGIN = "<!-- BLENDER_MODULE_ATLAS_BEGIN -->"
END = "<!-- BLENDER_MODULE_ATLAS_END -->"

with open(HTML_PATH, encoding="utf-8") as f:
    html = f.read()
with open(PNG_PATH, "rb") as f:
    atlas = base64.b64encode(f.read()).decode("ascii")

ids = []
for module_id in re.findall(r"id:\s*'([A-Za-z][A-Za-z0-9]*)',\s*name:", html):
    if module_id not in ids:
        ids.append(module_id)
for module_id in re.findall(r'"id":"([A-Za-z][A-Za-z0-9]*)","name":', html):
    if module_id not in ids:
        ids.append(module_id)
if not ids:
    raise RuntimeError("No module IDs found in editor HTML")

cols, tile_w, tile_h = 8, 112, 88
rows = math.ceil(len(ids) / cols)
css = [
    BEGIN,
    '<style id="blender-module-atlas">',
    f":root {{ --blender-module-atlas:url(data:image/png;base64,{atlas}); }}",
    f".mini-strip-thumb {{ width:44px; height:{tile_h / tile_w * 44:.4f}px; flex-shrink:0; border:0; border-radius:3px; padding:0; display:block; background-image:var(--blender-module-atlas); background-repeat:no-repeat; background-size:352px {rows * tile_h / tile_w * 44:.4f}px; box-shadow:0 1px 4px rgba(0,0,0,.65); }}",
    f".blender-module-faceplate {{ width:152px; height:{tile_h / tile_w * 152:.4f}px; flex:0 0 auto; align-self:center; margin:6px 6px 2px; border:1px solid #64748b; border-radius:5px; background-color:#0b1016; background-image:var(--blender-module-atlas); background-repeat:no-repeat; background-size:1216px {rows * tile_h / tile_w * 152:.4f}px; box-shadow:inset 0 1px 5px rgba(0,0,0,.75),0 3px 8px rgba(0,0,0,.55); }}",
]
for i, module_id in enumerate(ids):
    x, y = (i % cols) * 44, (i // cols) * tile_h / tile_w * 44
    css.append(f'.mini-strip-thumb[data-module="{module_id}"] {{ background-position:-{x}px -{y:.4f}px; }}')
    face_x, face_y = (i % cols) * 152, (i // cols) * tile_h / tile_w * 152
    css.append(f'.blender-module-faceplate[data-module="{module_id}"] {{ background-position:-{face_x}px -{face_y:.4f}px; }}')
css.extend(["</style>", END])
block = "\n".join(css)
if BEGIN in html and END in html:
    html = re.sub(re.escape(BEGIN) + r".*?" + re.escape(END), block, html, count=1, flags=re.S)
else:
    if "</head>" not in html:
        raise RuntimeError("Could not find </head> insertion point")
    html = html.replace("</head>", block + "\n</head>", 1)

old_markup = '<div class="mini-strip-thumb ${def.theme}"><div class="mini-meter"></div><div class="mini-knob"></div><div class="mini-knob"></div></div>'
new_markup = '<div class="mini-strip-thumb ${def.theme}" data-module="${id}"></div>'
if old_markup in html:
    html = html.replace(old_markup, new_markup, 1)
elif new_markup not in html:
    raise RuntimeError("Could not find module thumbnail markup")

with open(HTML_PATH, "w", encoding="utf-8") as f:
    f.write(html)
print(f"Embedded Blender artwork for {len(ids)} module tiles")
