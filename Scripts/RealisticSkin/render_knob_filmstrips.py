"""
DRENCH knob filmstrips, stage 1 (Blender): for each colourway render
   <outdir>/<variant>_body.png     knob body, no pointer, transparent, with baked contact shadow
   <outdir>/<variant>_pointer.png  pointer only, at 12 o'clock, transparent
Stage 2 (assemble_filmstrips.py) rotates the pointer for each of the 64 frames and packs the vertical strip.
The cap and knurled skirt are rotationally symmetric under a fixed light, so only the pointer visibly changes.

  python render_knob_filmstrips.py <outdir> <variants,comma> [px=384] [samples=32]
"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import drench_common as C

argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else sys.argv[1:]
OUT = argv[0]; VARS = argv[1].split(',')
PX = int(argv[2]) if len(argv) > 2 else 384
SAMPLES = int(argv[3]) if len(argv) > 3 else 32
os.makedirs(OUT, exist_ok=True)
R = 0.34

for v in VARS:
    sc = C.reset(); C.init_materials()
    bpy.ops.mesh.primitive_plane_add(size=6, location=(0, 0, 0)); floor = bpy.context.object
    floor.is_shadow_catcher = True
    C.rig(scale=1.0)
    knob = C.build_knob(0, 0, R, v, 0.0, collar=False)
    knob.rotation_euler[2] = 0.0
    ptr = [o for o in bpy.data.objects if o.name.startswith('Pointer')][0]
    others = [o for o in bpy.data.objects if o.type == 'MESH' and o is not ptr]
    C.render_setup(PX, PX, R * 3.0, SAMPLES, os.path.join(OUT, v + '_body.png'), transparent=True)
    ptr.hide_render = True
    bpy.ops.render.render(write_still=True)                      # body
    for o in others: o.hide_render = True
    ptr.hide_render = False
    sc.cycles.samples = 12
    sc.render.filepath = os.path.join(OUT, v + '_pointer.png')
    bpy.ops.render.render(write_still=True)                      # pointer
    print('DONE', v, flush=True)
