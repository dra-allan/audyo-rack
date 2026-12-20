# Realistic skin (Blender-rendered)

Pipeline that turns the flat `Resources/DrenchVMR.final.html` into the Waves/Softube-style rendered UI.
The generated binaries (knob filmstrips, panel sheets) are **not** committed on this branch. Build them with the steps below, or use the prebuilt `drench_realistic.zip` shared alongside this branch.

## Build

```
# Blender 3.6+ (or `pip install bpy` on Python 3.11) + Pillow + numpy
cd Scripts/RealisticSkin
blender -b -P render_knob_filmstrips.py -- /tmp/frames graphite,silver,brass,blue,teal,red,ivory 384 32
python assemble_filmstrips.py /tmp/frames /tmp/film graphite,silver,brass,blue,teal,red,ivory 64 128
blender -b -P render_panel_assets.py -- /tmp/panel
DRENCH_FILM_DIR=/tmp/film python process_panel_assets.py /tmp/panel /tmp/assets
python apply_realistic_skin.py ../../Resources/DrenchVMR.final.html /tmp/film /tmp/assets ../../Resources/DrenchVMR.realistic.html
```

`apply_realistic_skin.py` always starts from the flat HTML and writes a new self-contained file (assets embedded as base64 WebP, about 1.8 MB), so no CMake or resource-provider changes are needed.

## What it changes in the HTML

- **Knobs**: the vector sprite + rotor line becomes a 64-frame rendered filmstrip (`<use href="#film-<colour>">`); the frame is picked in `renderOne()`. Colourways map 1:1 to the existing `knob-render-*` ids.
- **Panels**: neutral shading sheets are overlay-blended (`mix-blend-mode: overlay`) over each module's existing theme colours: strips, top bar, browser, macro column, headers, footers, nameplates and buttons.
- **Hardware bits**: rendered screws, recessed LCD plate behind readouts / BPM / MAG / search, perforated rack rails, macro dial.

## Notes

- WebP in WKWebView needs macOS 11+.
- If the HTML changes, re-run `apply_realistic_skin.py`; it asserts if a patch target moved.
- Knob filmstrips: the cap and knurl are rotationally symmetric under fixed light, so each colourway renders the body once and the pointer layer is rotated per frame.
