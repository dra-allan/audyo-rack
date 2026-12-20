"""
DRENCH panel kit (Blender stage). Renders raw sheets into <outdir>:
  strip_raw.png   neutral faceplate sheet 360x1200 (powder-coat grain, bevelled edges, studio sheen)
  header_raw.png  neutral brushed header/footer sheet 360x48
  btn_raw.png     neutral raised button cap 120x52
  lcd.png         recessed LCD glass plate 168x48 (real colours)
  screw_<n>.png   screw heads at 3 slot angles, transparent with contact shadow
  rail.png        perforated rack rail tile 96x32
process_panel_assets.py then normalises the neutral sheets to mid-grey for CSS 'overlay' blending.
"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import drench_common as C

OUT = sys.argv[sys.argv.index('--') + 1] if '--' in sys.argv else sys.argv[1]
os.makedirs(OUT, exist_ok=True)
Q = float(os.environ.get('DRENCH_Q', '1'))     # quality multiplier for samples

def plate(name, w, h, mat, bevel, seg=5, d=0.14):
    return C.box(name, 0, 0, -d / 2, w, h, d, mat, bevel, seg=seg)

def job(name, w_px, h_px, ortho, samples, build, rig_scale=1.3, transparent=False):
    sc = C.reset(); C.init_materials()
    build()
    C.rig(scale=rig_scale)
    C.render_setup(w_px, h_px, ortho, int(samples * Q), os.path.join(OUT, name + '.png'), transparent=transparent)
    bpy.ops.render.render(write_still=True)
    print('DONE', name, flush=True)

which = os.environ.get('DRENCH_ONLY', 'strip,header,btn,lcd,screw,rail').split(',')

if 'strip' in which:
    job('strip_raw', 360, 1200, 10.0, 20, lambda: plate('Strip', 3.0, 10.0, C.M['neutral'], 0.07), 1.5)
if 'header' in which:
    job('header_raw', 360, 48, 3.0, 24, lambda: plate('Header', 3.0, 0.4, C.M['neutral_brushed'], 0.035, 4, 0.1), 1.0)
if 'btn' in which:
    def b():
        C.box('Btn', 0, 0, 0.0, 2.3, 1.0, 0.12, C.M['neutral'], 0.09, seg=6)
    job('btn_raw', 120, 52, 2.3, 28, b, 0.9, True)
if 'lcd' in which:
    def l():
        C.box('LCD bezel', 0, 0, -0.04, 3.5, 1.0, 0.08, C.M['bezel'], 0.10, seg=5)
        C.box('LCD glass', 0, 0, 0.012, 3.26, 0.76, 0.03, C.M['glass'], 0.06, seg=4)
    job('lcd', 168, 48, 3.5, 40, l, 0.9, True)
if 'screw' in which:
    for i, ang in enumerate((8, 52, 97)):
        def sw(a=ang):
            bpy.ops.mesh.primitive_plane_add(size=2, location=(0, 0, 0)); fl = bpy.context.object; fl.is_shadow_catcher = True
            C.screw(0, 0, a)
        job(f'screw_{i}', 96, 96, 0.34, 40, sw, 0.5, True)

if 'rail' in which:
    def rl():
        steel = C.pbr('Rail steel', (0.075, 0.08, 0.09), 0.7, 0.42, Anisotropic=0.5)
        C.add_bump(steel, 'noise', 0.5, 3, (4, 800, 1), 0.003)
        C.box('Rail', 0, 0, -0.07, 8.0, 1.0, 0.14, steel, 0.07, seg=4)
        for row in (-0.25, 0.25):
            for i in range(8):           # 8 holes per 3 BU tile => seamless repeat-x
                x = -1.5 + 0.1875 + i * 0.375
                C.cyl('Hole rim', x, row, 0.004, 0.125, 0.008, steel, 0.01, None, 32, 2)
                C.cyl('Hole', x, row, 0.009, 0.092, 0.006, C.M['rubber'], 0.0, None, 32, 1)
    job('rail', 96, 32, 3.0, 28, rl, 3.0, False)
