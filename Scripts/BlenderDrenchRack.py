"""
BlenderDrenchRack.py - builds the DRENCH (Audyo Machine) rack UI as a real Blender scene.

The whole interface is generated as 3D geometry (no image textures): gradient faceplates,
knurled knobs with spun-metal caps, emissive displays/readouts, brushed badges, perforated
rails - matching Resources/DrenchVMR.final.html + PREVIEW_realistic_rack.png layout.

Run (from anywhere):
  /Applications/Blender.app/Contents/MacOS/Blender -b -P Scripts/BlenderDrenchRack.py -- [--samples 32] [--res 2700x1200] [--no-render]

Outputs:
  Resources/DRENCH_Rack.blend           (the project - open in Blender)
  Resources/DRENCH_Rack_Preview.png     (orthographic camera render)

Design space: 3600 x 1600 "design px" (= 36 x 16 Blender units, 1 px = 0.01 BU). Origin is
the centre of the rack window; helpers take px with y measured from the top edge.
"""
import bpy, bmesh, math, os, sys, time
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
RES_DIR = os.path.join(ROOT, 'Resources')
BLEND_PATH = os.path.join(RES_DIR, 'DRENCH_Rack.blend')
PREVIEW_PATH = os.path.join(RES_DIR, 'DRENCH_Rack_Preview.png')

argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
def arg(flag, default=None):
    if flag in argv:
        i = argv.index(flag)
        return argv[i + 1] if i + 1 < len(argv) else default
    return default
SAMPLES = int(arg('--samples', 32))
RES = arg('--res', '2700x1200')
RES_X, RES_Y = [int(v) for v in RES.lower().split('x')]
DO_RENDER = '--no-render' not in argv
EXPOSURE = float(arg('--exposure', 0.0))

W_PX, H_PX = 3600.0, 1600.0
ZF = 0.10          # top surface of the six faceplates (BU)
TEXT_SCALE = 1.49  # Blender OTF curves render at ~0.67x em -> compensate so `size` = design px em
def L(v): return v / 100.0                      # design px -> Blender units
def X(px): return (px - W_PX * 0.5) / 100.0
def Y(py): return (H_PX * 0.5 - py) / 100.0

# ============================================================================ colour helpers
def srgb(hexstr):
    h = hexstr.lstrip('#')
    r, g, b = (int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4))
    f = lambda c: c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    return (f(r), f(g), f(b))

def _rgba(hexstr):
    return (*srgb(hexstr), 1.0)

# ============================================================================ scene reset
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.name = 'DRENCH_Rack'

MET = bpy.data.materials
MAT = {}
EMIT = {}

def _setin(node, name, val):
    if name in node.inputs:
        node.inputs[name].default_value = val

def _nodes(mat):
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    return nt

def _principled(nt, loc=(200, 100)):
    bs = nt.nodes.new('ShaderNodeBsdfPrincipled'); bs.location = loc
    return bs

def emit(hexcol, strength=1.6):
    key = (hexcol, round(strength, 2))
    if key in EMIT: return EMIT[key]
    m = bpy.data.materials.new('Emit %s @%.1f' % (hexcol, strength)); nt = _nodes(m)
    em = nt.nodes.new('ShaderNodeEmission'); em.inputs['Color'].default_value = _rgba(hexcol)
    em.inputs['Strength'].default_value = strength
    out = nt.nodes.new('ShaderNodeOutputMaterial')
    nt.links.new(em.outputs[0], out.inputs['Surface'])
    m.diffuse_color = _rgba(hexcol)
    EMIT[key] = m
    return m

def m_ui(name, stops, rough=0.5, metal=0.0, emit_fac=0.55, emit_strength=1.0, spec=0.35,
         coat=0.0, bump=None, brushed=0.0, brushed_scale=(2.0, 160.0), coat_rough=0.08, horiz=0.0):
    """UI surface: vertical gradient along local Y (0 = top). Mostly emission (keeps the design
    colours exact) mixed with a Principled lobe for shading/reflection."""
    if isinstance(stops, str): stops = [(0.0, stops), (1.0, stops)]
    m = bpy.data.materials.new(name); nt = _nodes(m)
    out = nt.nodes.new('ShaderNodeOutputMaterial'); out.location = (640, 0)
    bs = _principled(nt)
    tc = nt.nodes.new('ShaderNodeTexCoord'); tc.location = (-980, 40)
    sep = nt.nodes.new('ShaderNodeSeparateXYZ'); sep.location = (-800, 40)
    inv = nt.nodes.new('ShaderNodeMath'); inv.operation = 'SUBTRACT'; inv.location = (-620, 40)
    inv.inputs[0].default_value = 1.0
    ramp = nt.nodes.new('ShaderNodeValToRGB'); ramp.location = (-440, 40)
    nt.links.new(tc.outputs['Generated'], sep.inputs[0])
    nt.links.new(sep.outputs['Y'], inv.inputs[1])
    nt.links.new(inv.outputs[0], ramp.inputs['Fac'])
    el = ramp.color_ramp.elements
    el[0].position = stops[0][0]; el[0].color = _rgba(stops[0][1])
    el[1].position = stops[-1][0]; el[1].color = _rgba(stops[-1][1])
    for pos, hx in stops[1:-1]:
        e = el.new(pos); e.color = _rgba(hx)
    col_out = ramp.outputs['Color']
    if horiz:
        # side-light falloff: multiply colour by (1 - horiz * X) so the right side of a faceplate sits
        # in shade, matching the reference's top-left -> bottom-right diagonal gradient.
        mx = nt.nodes.new('ShaderNodeMath'); mx.operation = 'MULTIPLY_ADD'; mx.location = (-620, -220)
        mx.inputs[1].default_value = -horiz; mx.inputs[2].default_value = 1.0
        nt.links.new(sep.outputs['X'], mx.inputs[0])
        hm = nt.nodes.new('ShaderNodeMixRGB'); hm.blend_type = 'MULTIPLY'; hm.inputs['Fac'].default_value = 1.0
        hm.location = (-260, -160)
        nt.links.new(ramp.outputs['Color'], hm.inputs['Color1']); nt.links.new(mx.outputs[0], hm.inputs['Color2'])
        col_out = hm.outputs['Color']
    nt.links.new(col_out, bs.inputs['Base Color'])
    _setin(bs, 'Roughness', rough); _setin(bs, 'Metallic', metal); _setin(bs, 'Specular', spec)
    if coat:
        _setin(bs, 'Coat Weight', coat); _setin(bs, 'Coat Roughness', coat_rough)
    if bump:
        strength, scale, dist = bump
        nz = nt.nodes.new('ShaderNodeTexNoise'); nz.inputs['Scale'].default_value = scale
        nz.inputs['Detail'].default_value = 5.0
        nt.links.new(tc.outputs['Object'], nz.inputs['Vector'])
        bp = nt.nodes.new('ShaderNodeBump'); bp.inputs['Strength'].default_value = strength
        bp.inputs['Distance'].default_value = dist
        nt.links.new(nz.outputs['Fac'], bp.inputs['Height']); nt.links.new(bp.outputs['Normal'], bs.inputs['Normal'])
    if brushed:
        mp = nt.nodes.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value = (brushed_scale[0], brushed_scale[1], 1.0)
        nz = nt.nodes.new('ShaderNodeTexNoise'); nz.inputs['Scale'].default_value = 2.5; nz.inputs['Detail'].default_value = 3.0
        bp = nt.nodes.new('ShaderNodeBump'); bp.inputs['Strength'].default_value = brushed; bp.inputs['Distance'].default_value = 0.004
        nt.links.new(tc.outputs['Object'], mp.inputs['Vector']); nt.links.new(mp.outputs['Vector'], nz.inputs['Vector'])
        nt.links.new(nz.outputs['Fac'], bp.inputs['Height']); nt.links.new(bp.outputs['Normal'], bs.inputs['Normal'])
    # emission lobe
    if emit_fac > 0:
        em = nt.nodes.new('ShaderNodeEmission'); em.location = (200, -180)
        em.inputs['Strength'].default_value = emit_strength
        nt.links.new(col_out, em.inputs['Color'])
        mix = nt.nodes.new('ShaderNodeMixShader'); mix.location = (440, 0)
        mix.inputs['Fac'].default_value = emit_fac
        nt.links.new(bs.outputs[0], mix.inputs[1]); nt.links.new(em.outputs[0], mix.inputs[2])
        nt.links.new(mix.outputs[0], out.inputs['Surface'])
    else:
        nt.links.new(bs.outputs[0], out.inputs['Surface'])
    m.diffuse_color = _rgba(stops[0][1])
    return m

def m_metal(name, hexcol, rough=0.25, aniso=0.7, rings=90.0, bump_strength=0.2, coat=0.0):
    """Spun / machined metal (knob caps, silver skirts)."""
    m = bpy.data.materials.new(name); nt = _nodes(m)
    out = nt.nodes.new('ShaderNodeOutputMaterial'); bs = _principled(nt)
    _setin(bs, 'Base Color', _rgba(hexcol)); _setin(bs, 'Metallic', 1.0); _setin(bs, 'Roughness', rough)
    if coat:
        _setin(bs, 'Coat Weight', coat); _setin(bs, 'Coat Roughness', 0.12)
    if aniso:
        _setin(bs, 'Anisotropic', aniso)
        tg = nt.nodes.new('ShaderNodeTangent'); tg.direction_type = 'RADIAL'; tg.axis = 'Z'
        if 'Tangent' in bs.inputs: nt.links.new(tg.outputs['Tangent'], bs.inputs['Tangent'])
    if rings:
        tc = nt.nodes.new('ShaderNodeTexCoord')
        wv = nt.nodes.new('ShaderNodeTexWave'); wv.wave_type = 'RINGS'; wv.rings_direction = 'Z'; wv.wave_profile = 'SAW'
        wv.inputs['Scale'].default_value = rings; wv.inputs['Distortion'].default_value = 0.0; wv.inputs['Detail'].default_value = 0.0
        bp = nt.nodes.new('ShaderNodeBump'); bp.inputs['Strength'].default_value = bump_strength; bp.inputs['Distance'].default_value = 0.003
        nt.links.new(tc.outputs['Object'], wv.inputs['Vector']); nt.links.new(wv.outputs['Fac'], bp.inputs['Height'])
        nt.links.new(bp.outputs['Normal'], bs.inputs['Normal'])
    nt.links.new(bs.outputs[0], out.inputs['Surface'])
    m.diffuse_color = _rgba(hexcol)
    return m

def m_cap(name, light, mid, dark, deep, emit_fac=0.78, rough=0.34, metal=0.35, glow=0.6, wedges=7.0, rad=0.27, offset=0.0):
    """Spun-metal knob cap: conic starburst of bright/dark wedges (ARCTAN2 on centred object coords),
    fine radial micro-streaks and a darkened rim. Emission-led so the cap reads as machined metal."""
    m = bpy.data.materials.new(name); nt = _nodes(m)
    out = nt.nodes.new('ShaderNodeOutputMaterial'); bs = _principled(nt)
    tc = nt.nodes.new('ShaderNodeTexCoord')
    sep = nt.nodes.new('ShaderNodeSeparateXYZ')
    nt.links.new(tc.outputs['Object'], sep.inputs[0])
    ang = nt.nodes.new('ShaderNodeMath'); ang.operation = 'ARCTAN2'
    nt.links.new(sep.outputs['Y'], ang.inputs[0]); nt.links.new(sep.outputs['X'], ang.inputs[1])
    ao = nt.nodes.new('ShaderNodeMath'); ao.operation = 'ADD'; ao.inputs[1].default_value = offset
    nt.links.new(ang.outputs[0], ao.inputs[0])
    # main conic wedges
    mw = nt.nodes.new('ShaderNodeMath'); mw.operation = 'MULTIPLY'; mw.inputs[1].default_value = wedges
    nt.links.new(ao.outputs[0], mw.inputs[0])
    sw = nt.nodes.new('ShaderNodeMath'); sw.operation = 'SINE'
    nt.links.new(mw.outputs[0], sw.inputs[0])
    ramp = nt.nodes.new('ShaderNodeValToRGB'); el = ramp.color_ramp.elements
    el[0].position = 0.0; el[0].color = _rgba(deep)
    el[1].position = 1.0; el[1].color = _rgba(light)
    sector = abs(wedges - 1.0) < 1e-6
    for pos, hx in (((0.09, dark), (0.16, mid), (0.30, light), (0.9, light)) if sector else ((0.16, dark), (0.34, mid), (0.55, light), (0.9, light))):
        e = el.new(pos); e.color = _rgba(hx)
    su = nt.nodes.new('ShaderNodeMath'); su.operation = 'MULTIPLY_ADD'; su.inputs[1].default_value = 0.5; su.inputs[2].default_value = 0.5
    nt.links.new(sw.outputs[0], su.inputs[0]); nt.links.new(su.outputs[0], ramp.inputs['Fac'])
    # fine spun micro-streaks: brightness factor 0.93..1.07
    mh = nt.nodes.new('ShaderNodeMath'); mh.operation = 'MULTIPLY'; mh.inputs[1].default_value = 41.0
    nt.links.new(ao.outputs[0], mh.inputs[0])
    sh = nt.nodes.new('ShaderNodeMath'); sh.operation = 'SINE'
    nt.links.new(mh.outputs[0], sh.inputs[0])
    mic = nt.nodes.new('ShaderNodeMath'); mic.operation = 'MULTIPLY_ADD'
    mic.inputs[1].default_value = 0.035; mic.inputs[2].default_value = 1.0
    nt.links.new(sh.outputs[0], mic.inputs[0])
    mb = nt.nodes.new('ShaderNodeCombineXYZ')
    for k in ('X', 'Y', 'Z'): nt.links.new(mic.outputs[0], mb.inputs[k])
    mul = nt.nodes.new('ShaderNodeMixRGB'); mul.blend_type = 'MULTIPLY'; mul.inputs['Fac'].default_value = 1.0
    nt.links.new(ramp.outputs['Color'], mul.inputs['Color1']); nt.links.new(mb.outputs[0], mul.inputs['Color2'])
    # rim darkening by radius
    ln = nt.nodes.new('ShaderNodeVectorMath'); ln.operation = 'LENGTH'
    cx = nt.nodes.new('ShaderNodeCombineXYZ')
    nt.links.new(sep.outputs['X'], cx.inputs['X']); nt.links.new(sep.outputs['Y'], cx.inputs['Y'])
    nt.links.new(cx.outputs[0], ln.inputs[0])
    nr = nt.nodes.new('ShaderNodeMath'); nr.operation = 'DIVIDE'; nr.inputs[1].default_value = rad
    nt.links.new(ln.outputs['Value'], nr.inputs[0])
    mr = nt.nodes.new('ShaderNodeMapRange'); mr.clamp = True
    mr.inputs['From Min'].default_value = 0.45; mr.inputs['From Max'].default_value = 1.0
    mr.inputs['To Min'].default_value = 0.0; mr.inputs['To Max'].default_value = 0.38
    nt.links.new(nr.outputs[0], mr.inputs['Value'])
    rim = nt.nodes.new('ShaderNodeMixRGB'); rim.blend_type = 'MIX'
    nt.links.new(mr.outputs['Result'], rim.inputs['Fac'])
    nt.links.new(mul.outputs['Color'], rim.inputs['Color1']); rim.inputs['Color2'].default_value = _rgba(dark)
    nt.links.new(rim.outputs['Color'], bs.inputs['Base Color'])
    _setin(bs, 'Roughness', rough); _setin(bs, 'Metallic', metal); _setin(bs, 'Specular', 0.4)
    em = nt.nodes.new('ShaderNodeEmission'); em.inputs['Strength'].default_value = 1.0
    nt.links.new(rim.outputs['Color'], em.inputs['Color'])
    mix = nt.nodes.new('ShaderNodeMixShader'); mix.inputs['Fac'].default_value = emit_fac
    nt.links.new(bs.outputs[0], mix.inputs[1]); nt.links.new(em.outputs[0], mix.inputs[2])
    nt.links.new(mix.outputs[0], out.inputs['Surface'])
    m.diffuse_color = _rgba(mid)
    return m

def m_alpha_shadow(name, alpha):
    """Flat dark translucent overlay for soft drop shadows."""
    m = bpy.data.materials.new(name); nt = _nodes(m)
    out = nt.nodes.new('ShaderNodeOutputMaterial')
    em = nt.nodes.new('ShaderNodeEmission'); em.inputs['Color'].default_value = (0.0, 0.0, 0.0, 1.0); em.inputs['Strength'].default_value = 0.0
    tr = nt.nodes.new('ShaderNodeBsdfTransparent')
    mix = nt.nodes.new('ShaderNodeMixShader'); mix.inputs['Fac'].default_value = alpha
    nt.links.new(tr.outputs[0], mix.inputs[1]); nt.links.new(em.outputs[0], mix.inputs[2])
    nt.links.new(mix.outputs[0], out.inputs['Surface'])
    m.blend_method = 'BLEND'
    return m

def m_rail(name):
    """Perforated rack rail: voronoi holes on a brushed metal gradient."""
    m = bpy.data.materials.new(name); nt = _nodes(m)
    out = nt.nodes.new('ShaderNodeOutputMaterial'); bs = _principled(nt)
    tc = nt.nodes.new('ShaderNodeTexCoord')
    mp = nt.nodes.new('ShaderNodeMapping')
    mp.inputs['Scale'].default_value = (12.0, 13.5, 1.0)
    vor = nt.nodes.new('ShaderNodeTexVoronoi'); vor.feature = 'F1'; vor.distance = 'EUCLIDEAN'; vor.inputs['Scale'].default_value = 1.0
    nt.links.new(tc.outputs['Object'], mp.inputs['Vector']); nt.links.new(mp.outputs['Vector'], vor.inputs['Vector'])
    ramp = nt.nodes.new('ShaderNodeValToRGB')
    el = ramp.color_ramp.elements
    el[0].position = 0.10; el[0].color = _rgba('#07090c')
    el[1].position = 0.42; el[1].color = _rgba('#34383d')
    e = el.new(0.24); e.color = _rgba('#0a0c10')
    e = el.new(0.30); e.color = _rgba('#565b62')
    nt.links.new(vor.outputs['Distance'], ramp.inputs['Fac'])
    # use the voronoi fac as base colour through a second ramp on 'Color' (F1 distance output)
    nt.links.new(ramp.outputs['Color'], bs.inputs['Base Color'])
    _setin(bs, 'Roughness', 0.45); _setin(bs, 'Metallic', 0.55); _setin(bs, 'Specular', 0.4)
    bp = nt.nodes.new('ShaderNodeBump'); bp.inputs['Strength'].default_value = 0.5; bp.inputs['Distance'].default_value = 0.02
    nt.links.new(ramp.outputs['Color'], bp.inputs['Height']); nt.links.new(bp.outputs['Normal'], bs.inputs['Normal'])
    nt.links.new(bs.outputs[0], out.inputs['Surface'])
    m.diffuse_color = _rgba('#2f3236')
    return m

# ============================================================================ materials
def build_materials():
    # ---- window / chrome
    MAT['backdrop'] = m_ui('UI Backdrop', '#0b0d12', emit_fac=0.85, rough=0.7)
    MAT['window'] = m_ui('UI Window', [(0, '#171b22'), (1, '#0d1015')], emit_fac=0.75, rough=0.55)
    MAT['topbar'] = m_ui('UI Top bar brushed', [(0, '#454b57'), (0.04, '#44464a'), (0.11, '#3a3f46'), (0.38, '#32363c'), (0.70, '#2d3037'), (1, '#292e33')], emit_fac=0.5, rough=0.36, metal=0.4, coat=0.2, brushed=0.4, brushed_scale=(1.5, 220))
    MAT['logo_bg'] = m_ui('UI Logo pill', [(0, '#1a1d23'), (1, '#07080b')], emit_fac=0.62, rough=0.2, coat=0.55)
    MAT['logo_border'] = m_ui('UI Logo border', [(0, '#9aa0a8'), (1, '#6e737b')], emit_fac=0.74, rough=0.4)
    MAT['field'] = m_ui('UI Field', [(0, '#181b21'), (1, '#0a0c10')], emit_fac=0.62, rough=0.3, coat=0.2)
    MAT['field_border'] = m_ui('UI Field border', '#3d4553', emit_fac=0.55, rough=0.5)
    MAT['btn'] = m_ui('UI Button', [(0, '#343b47'), (1, '#1f2530')], emit_fac=0.5, rough=0.38, coat=0.15)
    MAT['btn_dark'] = m_ui('UI Button dark', [(0, '#282e39'), (1, '#151920')], emit_fac=0.55, rough=0.42)
    MAT['open_btn'] = m_ui('UI Button open controls', [(0, '#2c3641'), (1, '#1c232c')], emit_fac=0.6, rough=0.4)
    MAT['blue_btn'] = m_ui('UI Button blue', [(0, '#3f78f2'), (1, '#1e50cf')], emit_fac=0.68, rough=0.3, coat=0.3)
    MAT['green_btn'] = m_ui('UI Button green', [(0, '#2a9a60'), (1, '#156239')], emit_fac=0.55, rough=0.34, coat=0.25)
    MAT['x_red'] = m_ui('UI Button X', [(0, '#c44c4c'), (0.5, '#a83434'), (1, '#8c2424')], emit_fac=0.72, rough=0.38)
    MAT['pill'] = m_ui('UI Pill', [(0, '#343b47'), (0.45, '#262b34'), (1, '#1c2028')], emit_fac=0.66, rough=0.42)
    MAT['pill_active'] = m_ui('UI Pill active', [(0, '#4479f6'), (0.5, '#2150d2'), (1, '#1a43b8')], emit_fac=0.7, rough=0.3, coat=0.3)
    MAT['pill_rim'] = m_ui('UI Pill rim', [(0, '#7fb4ff'), (1, '#5a98f5')], emit_fac=0.85, rough=0.4)
    MAT['pill_border'] = m_ui('UI Pill border', '#444c5a', emit_fac=0.6, rough=0.45)
    MAT['preset_band'] = m_ui('UI Preset band', [(0, '#1b1e24'), (0.4, '#181b21'), (1, '#14161b')], emit_fac=0.72, rough=0.55)
    MAT['sidebar'] = m_ui('UI Left sidebar', [(0, '#1b1e24'), (1, '#0f1115')], emit_fac=0.75, rough=0.55)
    MAT['gutter'] = m_ui('UI Panel gutter', '#0f1014', emit_fac=0.6, rough=0.6)
    MAT['browser_panel'] = m_ui('UI Browser panel', [(0, '#242731'), (0.18, '#1c1f27'), (1, '#0c0d10')], emit_fac=0.62, rough=0.5)
    MAT['macro_panel'] = m_ui('UI Macro panel', [(0, '#2d323d'), (0.12, '#23272f'), (1, '#0e0f12')], emit_fac=0.62, rough=0.5)
    MAT['panel_tab'] = m_ui('UI Side tab', [(0, '#262b35'), (1, '#1a1e26')], emit_fac=0.5, rough=0.45)
    MAT['tab_border'] = m_ui('UI Side tab border', '#3b4250', emit_fac=0.5, rough=0.5)
    MAT['card'] = m_ui('UI Card', [(0, '#1f232b'), (1, '#16191f')], emit_fac=0.62, rough=0.44)
    MAT['rack_floor'] = m_ui('UI Rack floor', [(0, '#171b22'), (0.3, '#111419'), (1, '#0f1217')], emit_fac=0.8, rough=0.6)
    MAT['bottom_bar'] = m_ui('UI Bottom bar', '#0b0d11', emit_fac=0.8, rough=0.6)
    MAT['outline_dark'] = m_ui('UI Outline', '#030507', emit_fac=0.3, rough=0.7)
    MAT['slot_hdr'] = m_ui('UI Slot header', [(0, '#30353f'), (0.5, '#242932'), (1, '#191c21')], emit_fac=0.55, rough=0.42)
    MAT['footer'] = m_ui('UI Strip footer', [(0, '#272c35'), (1, '#171b22')], emit_fac=0.65, rough=0.45)
    MAT['rail'] = m_rail('UI Rail perforated')
    # ---- controls
    MAT['seg_border'] = m_ui('Seg border', '#080a0f', emit_fac=0.2, rough=0.6)
    MAT['seg_off'] = m_ui('Seg off', [(0, '#2c323c'), (1, '#191d24')], emit_fac=0.55, rough=0.42)
    MAT['seg_on_blue'] = m_ui('Seg on blue', [(0, '#2f6bd8'), (1, '#163d88')], emit_fac=0.55, rough=0.35)
    MAT['seg_on_red'] = m_ui('Seg on red', [(0, '#c93a44'), (1, '#781922')], emit_fac=0.55, rough=0.35)
    MAT['seg_on_green'] = m_ui('Seg on green', [(0, '#2f9d57'), (1, '#156137')], emit_fac=0.55, rough=0.35)
    MAT['seg_on_teal'] = m_ui('Seg on teal', [(0, '#2ba69f'), (1, '#125d5a')], emit_fac=0.55, rough=0.35)
    MAT['seg_text'] = m_ui('Seg text', '#dce3ec', emit_fac=0.88)
    MAT['seg_text_on'] = m_ui('Seg text on', '#f7f9fc', emit_fac=0.85)
    MAT['toggle_border'] = m_ui('Toggle border', '#0a0d13', emit_fac=0.2, rough=0.6)
    MAT['toggle_bg'] = m_ui('Toggle bg', [(0, '#2e3440'), (1, '#1b1f27')], emit_fac=0.58, rough=0.42)
    MAT['toggle_label'] = m_ui('Toggle label', '#e2e7ee', emit_fac=0.88)
    MAT['toggle_ring'] = m_ui('Toggle ring', '#a6aeb9', emit_fac=0.75)
    MAT['slider_border'] = m_ui('Slider border', '#3b424e', emit_fac=0.6, rough=0.5)
    MAT['slider_track'] = m_ui('Slider track', [(0, '#131922'), (1, '#090c11')], emit_fac=0.6, rough=0.3, coat=0.3)
    MAT['slider_handle'] = m_ui('Slider handle', [(0, '#ffffff'), (1, '#c2c9d3')], emit_fac=0.5, rough=0.22, metal=0.35)
    MAT['readout_border'] = m_ui('Readout border', [(0, '#111215'), (1, '#1b1d21')], emit_fac=0.82, rough=0.5)
    MAT['readout_well'] = m_ui('Readout well', [(0, '#505255'), (0.12, '#404245'), (0.5, '#2e3033'), (0.85, '#1f2124'), (1, '#16181b')], emit_fac=0.82, rough=0.26, coat=0.3)
    MAT['meter_rail'] = m_ui('Footer meter rail', '#2f3744', emit_fac=0.65, rough=0.4)
    MAT['tag_fill'] = m_ui('Tag fill', [(0, '#262522'), (1, '#1a1a18')], emit_fac=0.62, rough=0.5)
    MAT['seg_off_border'] = m_ui('Seg off border', '#3c4350', emit_fac=0.55, rough=0.5)
    MAT['placeholder'] = m_ui('Placeholder text', '#6f7680', emit_fac=0.74)
    MAT['arrow_blue'] = m_ui('Header arrow icon', '#8fbdf0', emit_fac=0.9)
    MAT['active_glow'] = m_ui('ACTIVE glow border', [(0, '#5fd98c'), (1, '#33a862')], emit_fac=0.72, rough=0.4)
    MAT['amber_dim_text'] = emit('#dc9c1c', 1.12)
    MAT['macro_btn'] = m_ui('Macro button', [(0, '#15181d'), (0.5, '#111419'), (1, '#0b0c0e')], emit_fac=0.6, rough=0.45)
    MAT['macro_btn_border'] = m_ui('Macro button border', '#2e333d', emit_fac=0.6, rough=0.5)
    MAT['macro_btn_active'] = m_ui('Macro button active', [(0, '#1a3680'), (0.25, '#1f3c8e'), (0.8, '#1c3785'), (1, '#122556')], emit_fac=0.72, rough=0.3, coat=0.25)
    MAT['macro_glow'] = m_ui('Macro active glow', '#60a5fa', emit_fac=0.9, rough=0.4)
    # ---- print
    MAT['print_light'] = m_ui('Print light', '#f3f5f8', emit_fac=0.9)
    MAT['print_dim'] = m_ui('Print dim', '#c3ccd8', emit_fac=0.86)
    MAT['print_dark'] = m_ui('Print dark', '#16181d', emit_fac=0.35)
    MAT['print_dim_dark'] = m_ui('Print dim dark', '#3b3e45', emit_fac=0.35)
    MAT['line_dark'] = m_ui('Line dark', '#4b5866', emit_fac=0.55)
    MAT['line_light'] = m_ui('Line light', '#8f8c83', emit_fac=0.4)
    MAT['dot_light'] = m_ui('Dot light', '#dfe6ee', emit_fac=0.88)
    MAT['dot_dark'] = m_ui('Dot dark', '#21252c', emit_fac=0.32)
    MAT['tick_text_light'] = m_ui('Tick text light', '#cfd7e2', emit_fac=0.72)
    MAT['tick_text_dark'] = m_ui('Tick text dark', '#22262d', emit_fac=0.32)
    # ---- badges
    MAT['badge_dark'] = m_ui('Badge dark', [(0, '#2c3139'), (1, '#181b20')], emit_fac=0.62, rough=0.38, coat=0.15)
    MAT['badge_metal'] = m_ui('Badge brushed metal', [(0, '#6c6e71'), (0.5, '#585a5c'), (1, '#444648')], emit_fac=0.62, rough=0.36, metal=0.35, brushed=0.55, brushed_scale=(1.5, 180))
    MAT['badge_text'] = m_ui('Badge text', '#f6f8fa', emit_fac=0.93)
    # ---- knobs
    MAT['knob_shadow'] = m_ui('Knob recess', '#040608', emit_fac=0.0, rough=0.75)
    MAT['cap_silver'] = m_cap('Knob cap spun aluminium', '#ffffff', '#f7f8f9', '#d9dce1', '#8f949c', emit_fac=0.92, rough=0.3, metal=0.1, glow=0.65, wedges=1.0, rad=0.273, offset=0.7854)
    MAT['cap_brass'] = m_cap('Knob cap brass', '#fff2c8', '#f6d27a', '#dfae4c', '#b9872c', emit_fac=0.86, rough=0.3, metal=0.2, glow=0.5, wedges=5.0, rad=0.26)
    MAT['cap_ivory'] = m_ui('Knob cap ivory', [(0, '#fffcf2'), (0.55, '#f3eddb'), (1, '#dcd5bc')], emit_fac=0.9, rough=0.38, coat=0.12)
    MAT['skirt_silver'] = m_ui('Knob skirt silver', [(0, '#f4f5f7'), (0.45, '#e4e6e9'), (1, '#cdd0d5')], emit_fac=0.88, rough=0.36, metal=0.0, coat=0.0)
    MAT['skirt_blue'] = m_ui('Knob skirt blue', [(0, '#86a8f8'), (0.5, '#6084ee'), (1, '#4668d0')], emit_fac=1.0, rough=0.36, coat=0.0)
    MAT['skirt_red'] = m_ui('Knob skirt red', [(0, '#ef7280'), (0.5, '#d44752'), (1, '#a02d38')], emit_fac=0.92, rough=0.36, coat=0.0)
    MAT['skirt_teal'] = m_ui('Knob skirt teal', [(0, '#7ae8e0'), (0.5, '#54d0c8'), (1, '#329c97')], emit_fac=1.0, rough=0.36, coat=0.0)
    MAT['skirt_ivory'] = m_ui('Knob skirt ivory', [(0, '#f6f0de'), (0.5, '#e8e1ca'), (1, '#cfc7aa')], emit_fac=0.9, rough=0.42, coat=0.0)
    MAT['pointer_silver'] = m_ui('Pointer ivory', '#f7f4e8', emit_fac=0.75)
    MAT['pointer_brass'] = m_ui('Pointer ivory brass', '#f7f4e8', emit_fac=0.75)
    MAT['pointer_ivory'] = m_ui('Pointer dark', '#171a21', emit_fac=0.35, rough=0.4)
    # ---- displays
    MAT['display_bezel'] = m_ui('Display bezel', [(0, '#151a22'), (1, '#07090d')], emit_fac=0.45, rough=0.32, coat=0.2)
    MAT['screen_dark'] = m_ui('Screen dark', [(0, '#0c1a29'), (1, '#05090f')], emit_fac=0.78, rough=0.34, coat=0.12, coat_rough=0.3)
    MAT['screen_navy'] = m_ui('Screen navy', [(0, '#0c1421'), (1, '#06080d')], emit_fac=0.78, rough=0.34, coat=0.12, coat_rough=0.3)
    MAT['screen_teal'] = m_ui('Screen teal', [(0, '#082024'), (1, '#030909')], emit_fac=0.78, rough=0.34, coat=0.12, coat_rough=0.3)
    MAT['screen_brown'] = m_ui('Screen brown', [(0, '#1c1206'), (0.5, '#140d04'), (1, '#0a0602')], emit_fac=0.82, rough=0.34, coat=0.12, coat_rough=0.3)
    MAT['meter_cream'] = m_ui('Meter cream backlight', [(0, '#d8b678'), (0.2, '#e6cc9a'), (0.45, '#f2e1b8'), (0.7, '#e8cf9d'), (1, '#d6b374')], emit_fac=0.95, rough=0.38, coat=0.05, coat_rough=0.32)
    MAT['meter_cream_glue'] = m_ui('Meter cream backlight (glue)', [(0, '#e0cfa5'), (0.35, '#ece0c2'), (0.55, '#f3e8ce'), (0.8, '#e6d6b0'), (1, '#e2d2a9')], emit_fac=0.9, rough=0.38, coat=0.05, coat_rough=0.32)
    MAT['screen_frame'] = m_ui('Screen frame line', '#3a4658', emit_fac=0.7)
    MAT['grid_line'] = m_ui('Grid line blue', '#1d4567', emit_fac=0.62)
    MAT['screen_label'] = m_ui('Screen corner label', '#b4c8e0', emit_fac=0.95)
    MAT['grid_teal'] = m_ui('Grid line teal', '#1a5c60', emit_fac=0.85)
    MAT['scope_line'] = m_ui('Scope line', '#24449c', emit_fac=0.85)
    MAT['ink_dark'] = m_ui('Meter ink', '#1a1710', emit_fac=0.25, rough=0.5)
    # ---- module icons (browser cards)
    icons = {
        'filter': ('#e0aa45', '#7a5a1f'), 'movement': ('#e0aa45', '#7a5a1f'), 'width': ('#cfd3da', '#7b8089'),
        'underwater': ('#6f8050', '#36422a'), 'output': ('#a3a9b1', '#4c5158'), 'tapeDrive': ('#b04b55', '#4a1b21'),
        'glueComp': ('#e2dbc6', '#8b8370'), 'pump': ('#31908f', '#14434a'), 'lofiDrift': ('#94884f', '#4a4426'),
        'autoPan': ('#8f959e', '#474c53'), 'input': ('#66754f', '#2a3423'),
    }
    for k, (a, b) in icons.items():
        MAT['icon_' + k] = m_ui('Icon ' + k, [(0, a), (1, b)], emit_fac=0.45, rough=0.4, coat=0.15)
    # ---- faceplates (7-stop gradients sampled from the reference preview)
    faces = {
        'filter': [(0.00, '#697f8f'), (0.035, '#6c8393'), (0.07, '#697f8e'), (0.12, '#627789'), (0.18, '#5c7180'), (0.25, '#556979'), (0.32, '#4c5f6c'), (0.39, '#445562'), (0.46, '#3a4b56'), (0.53, '#34434e'), (0.60, '#2d3b44'), (0.66, '#28353e'), (0.73, '#222e36'), (0.82, '#1c252c'), (0.90, '#171f25'), (0.96, '#121a1f'), (1.00, '#11181d')],
        'width':  [(0.00, '#ecedef'), (0.035, '#edeef1'), (0.07, '#ebedef'), (0.12, '#e9eaed'), (0.18, '#e4e7ea'), (0.25, '#e0e3e7'), (0.32, '#d9dce1'), (0.39, '#d2d6db'), (0.46, '#c9cdd3'), (0.53, '#c1c6cd'), (0.60, '#b6bcc4'), (0.66, '#adb3bc'), (0.73, '#a3a9b2'), (0.82, '#9299a4'), (0.90, '#838a96'), (0.96, '#767e8b'), (1.00, '#6f7784')],
        'tape':   [(0.00, '#9b535d'), (0.035, '#a15560'), (0.07, '#9c525d'), (0.12, '#934d58'), (0.18, '#8b4951'), (0.25, '#80434b'), (0.32, '#733c43'), (0.39, '#68353c'), (0.46, '#5b2e34'), (0.53, '#51282e'), (0.60, '#472227'), (0.66, '#3f1e23'), (0.73, '#371a1d'), (0.82, '#2c1317'), (0.90, '#240f13'), (0.96, '#1e0c0f'), (1.00, '#1b0b0d')],
        'glue':   [(0.00, '#f0ede7'), (0.035, '#f2efe9'), (0.07, '#f0eee8'), (0.12, '#eeece6'), (0.18, '#ece8e2'), (0.25, '#e9e6de'), (0.32, '#e3e0d7'), (0.39, '#dfdad0'), (0.46, '#d9d3c7'), (0.53, '#d3cdbf'), (0.60, '#ccc5b6'), (0.66, '#c6bfad'), (0.73, '#bdb5a5'), (0.82, '#b1a995'), (0.90, '#a69e88'), (0.96, '#9c937d'), (1.00, '#978d76')],
        'pump':   [(0.00, '#438588'), (0.035, '#458a8c'), (0.07, '#438689'), (0.12, '#3f7f82'), (0.18, '#3a7879'), (0.25, '#366f72'), (0.32, '#316366'), (0.39, '#2c5a5d'), (0.46, '#254f51'), (0.53, '#204749'), (0.60, '#1c3e40'), (0.66, '#19383a'), (0.73, '#153131'), (0.82, '#102728'), (0.90, '#0d2122'), (0.96, '#0a1b1c'), (1.00, '#091919')],
        'lofi':   [(0.00, '#888261'), (0.035, '#8c8664'), (0.07, '#898161'), (0.12, '#817a5e'), (0.18, '#787357'), (0.25, '#706b50'), (0.32, '#646049'), (0.39, '#5a5740'), (0.46, '#4f4d38'), (0.53, '#474432'), (0.60, '#3e3b2b'), (0.66, '#383626'), (0.73, '#302e20'), (0.82, '#26251a'), (0.90, '#201f15'), (0.96, '#1b1911'), (1.00, '#18170f')],
    }
    face_horiz = {'filter': 0.38, 'width': 0.12, 'tape': 0.39, 'glue': 0.13, 'pump': 0.39, 'lofi': 0.33}
    for k, stops in faces.items():
        if k == 'width':
            MAT['face_width'] = m_ui('Faceplate WIDTH (brushed light)', stops, emit_fac=0.9, rough=0.42, metal=0.08, brushed=0.35, brushed_scale=(1.5, 170), horiz=face_horiz[k])
        elif k == 'glue':
            MAT['face_glue'] = m_ui('Faceplate GLUE', stops, emit_fac=0.9, rough=0.5, bump=(0.08, 70.0, 0.005), coat=0.0, horiz=face_horiz[k])
        else:
            MAT['face_' + k] = m_ui('Faceplate ' + k.upper(), stops, emit_fac=0.9, rough=0.5, bump=(0.12, 70.0, 0.006), coat=0.0, horiz=face_horiz[k])

# ============================================================================ collections & context
ROOT_COL = bpy.data.collections.new('DRENCH • Audyo Rack UI')
scene.collection.children.link(ROOT_COL)
COL = {}
def new_col(key, name):
    c = bpy.data.collections.new(name); ROOT_COL.children.link(c); COL[key] = c; return c

new_col('window',  '00 • Window & Backdrop')
new_col('topbar',  '01 • Top Bar')
new_col('presets', '02 • Preset Pills')
new_col('browser', '03 • Module Browser')
new_col('macro',   '04 • Macro Column')
new_col('rack',    '05 • Rack Frame & Rails')
for i, nm in enumerate(['FILTER', 'WIDTH', 'TAPE DRIVE', 'GLUE COMP', 'PUMP', 'LO-FI DRIFT']):
    new_col('s%d' % (i + 1), '06.%d • Strip %02d %s' % (i + 1, i + 1, nm))
new_col('cams',    '20 • Cameras')
new_col('lights',  '21 • Studio Lights')

CTX = {'ox': 0.0, 'oy': 0.0, 'parent': None, 'coll': scene.collection}

def begin(name, coll, ox=0.0, oy=0.0):
    """Start an object group rooted at design-px (ox, oy). All helpers below take px coordinates
    in the 3600x1600 design space; children are stored relative to the group empty."""
    CTX['ox'], CTX['oy'], CTX['coll'] = ox, oy, coll
    e = bpy.data.objects.new(name, None)
    e.empty_display_type = 'PLAIN_AXES'; e.empty_display_size = 0.6
    e.location = (X(ox), Y(oy), 0.0)
    coll.objects.link(e)
    CTX['parent'] = e
    return e

def _finish(o, name, mat):
    o.name = name
    if mat is not None: o.data.materials.append(mat)
    for c in list(o.users_collection): c.objects.unlink(o)
    CTX['coll'].objects.link(o)
    if CTX['parent'] is not None: o.parent = CTX['parent']
    return o

def _smooth(o, angle=38.0):
    me = o.data
    for p in me.polygons: p.use_smooth = True
    if hasattr(me, 'use_auto_smooth'):
        me.use_auto_smooth = True; me.auto_smooth_angle = math.radians(angle)
    else:
        try:
            bpy.context.view_layer.objects.active = o
            o.select_set(True); bpy.ops.object.shade_smooth_by_angle(angle=math.radians(angle)); o.select_set(False)
        except Exception: pass

# ============================================================================ primitives (px in, BU out)
def box(name, cx, cy, w, h, z, d, mat, bevel=0.0, seg=2, rz=0.0, smooth_angle=38.0, flat=False):
    """Box: cx,cy centre / w,h / bevel in px; z = centre height, d = thickness in BU."""
    bpy.ops.mesh.primitive_cube_add(size=1)
    o = bpy.context.object
    o.scale = (L(w), L(h), d)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    o.location = (L(cx - CTX['ox']), L(CTX['oy'] - cy), z)
    if bevel > 0:
        b = o.modifiers.new('Bevel', 'BEVEL'); b.width = L(bevel); b.segments = seg
        b.limit_method = 'ANGLE'; b.angle_limit = math.radians(40)
        _smooth(o, smooth_angle)
    if rz: o.rotation_euler[2] = rz
    return _finish(o, name, mat)

def slab(name, cx, cy, w, h, top, thick, mat, bevel=0.0, seg=3, rz=0.0):
    """Rounded panel whose top surface sits at z=top (BU)."""
    return box(name, cx, cy, w, h, top - thick * 0.5, thick, mat, bevel, seg, rz)

def cyl(name, cx, cy, z, r, d, mat, bevel=0.0, verts=56, seg=2, sm=40.0):
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=L(r), depth=d)
    o = bpy.context.object
    if bevel > 0:
        b = o.modifiers.new('Bevel', 'BEVEL'); b.width = L(bevel); b.segments = seg
        b.limit_method = 'ANGLE'; b.angle_limit = math.radians(50)
    o.location = (L(cx - CTX['ox']), L(CTX['oy'] - cy), z)
    _smooth(o, sm)
    return _finish(o, name, mat)

def ball(name, cx, cy, z, r, mat, segs=14, rings=8):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=segs, ring_count=rings, radius=L(r))
    o = bpy.context.object
    o.location = (L(cx - CTX['ox']), L(CTX['oy'] - cy), z)
    _smooth(o, 60.0)
    return _finish(o, name, mat)

def knurl(name, cx, cy, z0, r, h, teeth, mat, bevel=0.0, depth_frac=0.955):
    bm = bmesh.new(); pts = []
    for i in range(teeth * 2):
        a = math.pi * i / teeth; rr = r if i % 2 == 0 else r * depth_frac
        pts.append(bm.verts.new((L(math.cos(a) * rr), L(math.sin(a) * rr), 0.0)))
    f = bm.faces.new(pts)
    ext = bmesh.ops.extrude_face_region(bm, geom=[f])
    vs = [v for v in ext['geom'] if isinstance(v, bmesh.types.BMVert)]
    bmesh.ops.translate(bm, vec=(0.0, 0.0, h), verts=vs)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me); CTX['coll'].objects.link(o)
    o.data.materials.append(mat)
    o.location = (L(cx - CTX['ox']), L(CTX['oy'] - cy), z0)
    if bevel > 0:
        b = o.modifiers.new('Bevel', 'BEVEL'); b.width = bevel; b.segments = 2
        b.limit_method = 'ANGLE'; b.angle_limit = math.radians(55)
    if CTX['parent'] is not None: o.parent = CTX['parent']
    _smooth(o, 50.0)
    return o

# ============================================================================ fonts & text
FONT_PATHS = {
    'bold': ['/Library/Application Support/UJAM/VOXCRAFT/assets/fonts/Inter/Inter Hinted for Windows/Inter-ExtraBold.ttf',
             '/Library/Application Support/UJAM/VOXCRAFT/assets/fonts/Inter-Bold.otf',
             '/Library/Fonts/Sintony-Bold.ttf', '/System/Library/Fonts/Supplemental/Arial Bold.ttf'],
    'semi': ['/Library/Application Support/UJAM/VOXCRAFT/assets/fonts/Inter/Inter Hinted for Windows/Inter-SemiBold.ttf',
             '/Library/Application Support/UJAM/VOXCRAFT/assets/fonts/Inter-SemiBold.ttf'],
    'reg':  ['/Library/Application Support/UJAM/VOXCRAFT/assets/fonts/Inter-Regular.otf',
             '/Library/Fonts/Sintony-Regular.ttf', '/System/Library/Fonts/Supplemental/Arial.ttf'],
    'mono': ['/Library/Fonts/SourceCodePro-Medium.ttf', '/Library/Fonts/SourceCodePro-Regular.ttf'],
}
FONTS = {}
def load_fonts():
    for k, paths in FONT_PATHS.items():
        for p in paths:
            if os.path.exists(p):
                try:
                    FONTS[k] = bpy.data.fonts.load(p, check_existing=True); break
                except Exception as ex:
                    print('font load failed', p, ex)

def text(body, cx, cy, size, mat, align='CENTER', z=0.0, font='bold', tracking=0.0, rz=0.0, name=None, extrude=0.0, fat=None):
    cu = bpy.data.curves.new(name or ('T ' + body[:24]), 'FONT')
    cu.body = body; cu.size = L(size) * TEXT_SCALE; cu.align_x = align; cu.align_y = 'CENTER'
    cu.extrude = extrude; cu.space_character = 1.0 + tracking
    # NOTE: Blender's TextCurve.offset corrupts glyph outlines with overlapping contours (D, e, 0...)
    # even at tiny values, so the `fat` parameter is accepted for API compatibility but ignored.
    if font in FONTS: cu.font = FONTS[font]
    o = bpy.data.objects.new(name or ('T ' + body[:24]), cu)
    CTX['coll'].objects.link(o)
    o.location = (L(cx - CTX['ox']), L(CTX['oy'] - cy), z)
    o.rotation_euler[2] = rz
    if CTX['parent'] is not None: o.parent = CTX['parent']
    o.data.materials.append(mat)
    return o

def text_w(s, size, tracking=0.0, factor=0.63):
    return len(s) * size * (factor + tracking)

# ============================================================================ 2D helpers
def circle_pts(cx, cy, r, n=40, a0=0.0, a1=360.0):
    pts = []
    for i in range(n + (0 if abs(a1 - a0 - 360.0) < 1e-6 else 1)):
        a = math.radians(a0 + (a1 - a0) * i / n)
        pts.append((cx + r * math.cos(a), cy - r * math.sin(a)))
    return pts

def arc_pts(cx, cy, r, a0, a1, n=40):
    """Screen-space arc; angles in degrees clockwise from 12 o'clock."""
    pts = []
    for i in range(n + 1):
        a = math.radians(a0 + (a1 - a0) * i / n)
        pts.append((cx + r * math.sin(a), cy - r * math.cos(a)))
    return pts

def rect_pts(cx, cy, w, h):
    return [(cx - w / 2, cy - h / 2), (cx + w / 2, cy - h / 2), (cx + w / 2, cy + h / 2), (cx - w / 2, cy + h / 2)]

def poly(name, pts, width, mat, z, closed=False, cyclic=False):
    cu = bpy.data.curves.new(name, 'CURVE'); cu.dimensions = '3D'
    cu.bevel_depth = L(width) * 0.5; cu.bevel_resolution = 2; cu.use_fill_caps = True
    sp = cu.splines.new('POLY'); sp.points.add(len(pts) - 1)
    for p, (px_, py_) in zip(sp.points, pts):
        p.co = (L(px_ - CTX['ox']), L(CTX['oy'] - py_), z, 1.0)
    sp.use_cyclic_u = closed or cyclic
    o = bpy.data.objects.new(name, cu); CTX['coll'].objects.link(o)
    o.data.materials.append(mat)
    if CTX['parent'] is not None: o.parent = CTX['parent']
    return o

def chevron(cx, cy, s, mat, z, direction='down', width=2.6):
    if direction == 'down':
        pts = [(cx - s, cy - s * 0.45), (cx, cy + s * 0.5), (cx + s, cy - s * 0.45)]
    elif direction == 'left':
        pts = [(cx + s * 0.45, cy - s), (cx - s * 0.5, cy), (cx + s * 0.45, cy + s)]
    else:
        pts = [(cx - s * 0.45, cy - s), (cx + s * 0.5, cy), (cx - s * 0.45, cy + s)]
    return poly('chevron', pts, width, mat, z)

def plus_screw(cx, cy, r, mat, z, kind='plus'):
    poly('screw ring', circle_pts(cx, cy, r, 24), 1.9, mat, z, closed=True)
    if kind == 'x':
        d = r * 1.06
        box('screw bar d1', cx, cy, r * 1.5, 1.5, z, 0.005, mat, rz=math.radians(45))
        box('screw bar d2', cx, cy, r * 1.5, 1.5, z, 0.005, mat, rz=math.radians(-45))
    else:
        box('screw bar h', cx, cy, r * 1.5, 1.5, z, 0.005, mat)
        box('screw bar v', cx, cy, 1.5, r * 1.5, z, 0.005, mat)

# ============================================================================ more materials (UI-specific)
def build_materials_2():
    MAT['macro_ball'] = m_ui('Macro dial glossy white', [(0, '#ffffff'), (0.4, '#f4f5f7'), (0.72, '#d6d9de'), (1, '#a4aab2')], emit_fac=0.86, rough=0.16, coat=0.5)
    MAT['macro_shadow'] = m_ui('Macro dial shadow', '#0a0c10', emit_fac=0.2, rough=0.6)
    MAT['led_ring'] = m_ui('LED bezel', [(0, '#1b2029'), (1, '#07090d')], emit_fac=0.4, rough=0.4)
    MAT['screw_light'] = m_ui('Screw light', '#dfe5ec', emit_fac=0.8)
    MAT['screw_dark'] = m_ui('Screw dark', '#1d2128', emit_fac=0.5)
    MAT['div_light'] = m_ui('Divider on dark', '#9aa8b8', emit_fac=0.86)
    MAT['div_dark'] = m_ui('Divider on light', '#7c838e', emit_fac=0.7)
    MAT['accent_blue'] = emit('#2563eb', 2.0)
    MAT['amber'] = emit('#ffb547', 1.05)
    MAT['led_blue'] = emit('#38bdf8', 2.6)
    MAT['led_blue2'] = emit('#3b82f6', 2.6)
    MAT['led_red'] = emit('#ef4444', 2.6)
    MAT['led_green'] = emit('#22c55e', 2.6)
    MAT['led_teal'] = emit('#2dd4bf', 2.6)
    MAT['led_yellow'] = emit('#facc15', 2.4)
    MAT['led_pale'] = emit('#e0f2fe', 1.8)
    MAT['scroll_thumb'] = m_ui('Scrollbar thumb', '#3a414c', emit_fac=0.6, rough=0.5)
    MAT['btn_slate'] = m_ui('Button slate', [(0, '#59606b'), (1, '#3a4049')], emit_fac=0.55, rough=0.36, coat=0.15)
    MAT['btn_seg_analog'] = m_ui('Seg Analog', [(0, '#44525f'), (1, '#2a343e')], emit_fac=0.66, rough=0.36, coat=0.15)
    MAT['btn_seg_digital'] = m_ui('Seg Digital', [(0, '#aeb4bd'), (0.5, '#959ba4'), (1, '#7d838c')], emit_fac=0.66, rough=0.34, coat=0.2)
    MAT['pad_border'] = m_ui('PAD border', '#5a4a22', emit_fac=0.65, rough=0.45)
    MAT['green_pill'] = m_ui('ACTIVE green pill', [(0, '#2bb06a'), (0.5, '#1f8a53'), (1, '#146640')], emit_fac=0.7, rough=0.32, coat=0.25)
    MAT['mag_track'] = m_ui('MAG track amber', [(0, '#f7a70c'), (1, '#d98008')], emit_fac=0.95, rough=0.4)
    MAT['mag_knob'] = m_ui('MAG knob amber', [(0, '#ffc93a'), (1, '#f59e0b')], emit_fac=0.95, rough=0.3, coat=0.3)
    MAT['text_white'] = m_ui('Text white', '#f6f8fb', emit_fac=0.93)
    MAT['text_dim'] = m_ui('Text dim', '#a7b0bc', emit_fac=0.92)
    MAT['text_amber'] = emit('#fbbf24', 1.7)
    MAT['text_amber_dim'] = emit('#f59e0b', 1.6)
    MAT['text_dark_ui'] = m_ui('Text dark', '#22262c', emit_fac=0.6)
    MAT['pill_text_dim'] = m_ui('Pill text', '#d6dae1', emit_fac=0.9)
    MAT['seg_dim'] = m_ui('Seg text dim', '#b6bfca', emit_fac=0.86)
    MAT['browser_label'] = m_ui('Browser text', '#f1f3f6', emit_fac=0.92)
    MAT['browser_sub'] = m_ui('Browser subtext', '#aab1bb', emit_fac=0.86)
    MAT['card_border'] = m_ui('Card border', '#3c4350', emit_fac=0.6, rough=0.5)
    MAT['tag_border'] = emit('#9a7420', 1.15)
    MAT['tag_text'] = emit('#f5b82e', 1.22)
    MAT['header_line'] = m_ui('Header border', '#3d4450', emit_fac=0.55, rough=0.5)
    MAT['strip_out_line'] = m_ui('Footer divider', '#232a34', emit_fac=0.6)
    MAT['icon_slot'] = m_ui('Icon amber slot', '#e2a43c', emit_fac=0.7, rough=0.4)
    MAT['icon_knob'] = m_ui('Icon knob', '#a9b0ba', emit_fac=0.55, rough=0.3, metal=0.3)
    MAT['icon_border'] = m_ui('Icon border', '#3e4552', emit_fac=0.58, rough=0.5)
    MAT['stripe_on'] = m_ui('Switch stripe', '#0b0e13', emit_fac=0.4)

# ============================================================================ UI primitives
def flat_poly(name, verts2d, cx, cy, z, mat):
    """Flat filled polygon. verts2d: list of (dx, dy) px offsets in Blender axes (x right, y up)."""
    me = bpy.data.meshes.new(name)
    me.from_pydata([(L(px), L(py), 0.0) for px, py in verts2d], [], [list(range(len(verts2d)))])
    me.update()
    if me.polygons and me.polygons[0].normal.z < 0:
        me.flip_normals()
    o = bpy.data.objects.new(name, me); CTX['coll'].objects.link(o)
    o.location = (L(cx - CTX['ox']), L(CTX['oy'] - cy), z)
    o.data.materials.append(mat)
    if CTX['parent'] is not None: o.parent = CTX['parent']
    return o

def disc(name, cx, cy, z, r, mat, n=18):
    return flat_poly(name, [(r * math.cos(2 * math.pi * i / n), r * math.sin(2 * math.pi * i / n)) for i in range(n)],
                     cx, cy, z, mat)

def ribbon(name, cx, cy, r0, r1, a0, a1, z, mat, n=None, cx2=None, cy2=None):
    """Flat ring sector. Angles in degrees clockwise from 12 o'clock (screen)."""
    cx2 = cx if cx2 is None else cx2; cy2 = cy if cy2 is None else cy2
    if n is None: n = max(4, int(abs(a1 - a0) / 6) + 2)
    verts = []; faces = []
    for i in range(n + 1):
        a = math.radians(a0 + (a1 - a0) * i / n); sa, ca = math.sin(a), math.cos(a)
        verts.append((L(r1 * sa), L(r1 * ca), 0.0))
        verts.append((L(r0 * sa), L(r0 * ca), 0.0))
    for i in range(n):
        faces.append((i * 2, i * 2 + 2, i * 2 + 3, i * 2 + 1))
    me = bpy.data.meshes.new(name); me.from_pydata(verts, [], faces); me.update()
    o = bpy.data.objects.new(name, me); CTX['coll'].objects.link(o)
    o.location = (L(cx - CTX['ox']), L(cy - CTX['oy'] if False else CTX['oy'] - cy), z)
    o.data.materials.append(mat)
    if CTX['parent'] is not None: o.parent = CTX['parent']
    return o

def annulus(name, cx, cy, r0, r1, z, mat, n=48):
    return ribbon(name, cx, cy, r0, r1, 0, 360, z, mat, n=n)

def rounded_box(name, cx, cy, w, h, top, thick, mat, r=8.0, seg=3):
    """Rounded-rectangle prism with a true corner radius (bmesh rounded outline extruded down from
    z=top), independent of slab thickness. Local mesh spans x +-w/2, y +-h/2, z -thick..0 so the
    Generated coords still drive m_ui vertical gradients (top = stop 0)."""
    r = max(0.0, min(r, w * 0.5 - 0.02, h * 0.5 - 0.02))
    bm = bmesh.new(); pts = []
    hw, hh = w * 0.5, h * 0.5
    if r < 0.05:
        pts = [bm.verts.new((L(x_), L(y_), 0.0)) for x_, y_ in ((hw, -hh), (hw, hh), (-hw, hh), (-hw, -hh))]
    else:
        n = max(3, min(14, int(r * 0.9) + 2))
        for ccx, ccy, a0 in ((hw - r, hh - r, 0.0), (-hw + r, hh - r, 90.0), (-hw + r, -hh + r, 180.0), (hw - r, -hh + r, 270.0)):
            for i in range(n + 1):
                a = math.radians(a0 + 90.0 * i / n)
                pts.append(bm.verts.new((L(ccx + r * math.cos(a)), L(ccy + r * math.sin(a)), 0.0)))
    f = bm.faces.new(pts)
    ext = bmesh.ops.extrude_face_region(bm, geom=[f])
    vs = [v for v in ext['geom'] if isinstance(v, bmesh.types.BMVert)]
    bmesh.ops.translate(bm, vec=(0.0, 0.0, -thick), verts=vs)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me); CTX['coll'].objects.link(o)
    o.data.materials.append(mat)
    o.location = (L(cx - CTX['ox']), L(CTX['oy'] - cy), top)
    if thick > 0.018 and r >= 3.0:
        b = o.modifiers.new('Bevel', 'BEVEL'); b.width = min(0.007, thick * 0.2, L(r) * 0.3); b.segments = 2
        b.limit_method = 'ANGLE'; b.angle_limit = math.radians(55)
    if thick > 0.018:
        _smooth(o, 44.0)
    if CTX['parent'] is not None: o.parent = CTX['parent']
    return o

def rtext(s, x, y, size, mat, align='LEFT', z=None, font='bold', tracking=0.0, rz=0.0):
    return text(s, x, y, size, mat, align=align, z=(ZF + 0.016 if z is None else z), font=font, tracking=tracking, rz=rz)

# ============================================================================ knob
RING_MAT = {'silver': 'skirt_silver', 'blue': 'skirt_blue', 'red': 'skirt_red', 'teal': 'skirt_teal', 'ivory': 'skirt_ivory'}
CAP_MAT = {'silver': 'cap_silver', 'brass': 'cap_brass', 'ivory': 'cap_ivory'}
DOTS = {'light': 'dot_light', 'dark': 'dot_dark'}

def knob(cx, cy, r, val, ring='silver', theme='tone', cap='silver', labels=None, arc='#38bdf8',
         arc_on=True, z0=ZF, pointer=None, dot_kind=None, teeth=None, arc_span=(-135.0, 135.0), cap_scale=0.65, shadow=True):
    """Realistic rack knob: dark recess, knurled coloured skirt, spun-metal cap, pointer, tick dots,
    numeric labels and a coloured value arc."""
    if dot_kind is None:
        dot_kind = 'dark' if theme in ('width', 'glue') else 'light'
    a0, a1 = arc_span
    va = a0 + (a1 - a0) * max(0.0, min(1.0, val))
    # soft drop shadow (layered translucent discs) down-right, then recess
    if shadow:
        for rr, ddx, ddy, an in ((r + 9.5, 6.5, 8.5, '10'), (r + 5.5, 4.6, 6.0, '12'), (r + 2.0, 2.6, 3.5, '14')):
            disc('Knob shadow', cx + ddx, cy + ddy, z0 + 0.004, rr, MAT['shadow_' + an], n=44)
    cyl('Knob recess', cx, cy, z0 + 0.008, r + 2.5, 0.016, MAT['knob_shadow'], verts=64)
    # value arc (outside skirt)
    if arc_on:
        ribbon('Knob arc', cx, cy, r + 2.8, r + 5.2, a0, va, z0 + 0.012, emit(arc, 1.3), n=max(6, int(abs(va - a0) / 5) + 2))
        ribbon('Knob arc bg', cx, cy, r + 2.9, r + 5.3, va, a1, z0 + 0.010, MAT['knob_shadow'], n=max(4, int(abs(a1 - va) / 8) + 2))
    # skirt
    if teeth is None: teeth = int(round(r * 1.45))
    k_mat = MAT[RING_MAT[ring]]
    knurl('Knob skirt', cx, cy, z0 + 0.018, r, 0.092, teeth, k_mat, bevel=0.002, depth_frac=0.996)
    # cap
    cr = r * cap_scale
    cyl('Knob cap', cx, cy, z0 + 0.095, cr, 0.105, MAT[CAP_MAT[cap]], bevel=min(4.0, cr * 0.14), verts=64, seg=3)
    # dark seam ring where the cap meets the skirt
    annulus('Knob cap seam', cx, cy, cr - 0.4, cr + 1.8, z0 + 0.1125, MAT['knob_shadow'], n=64)
    # pointer: tapered wedge laid across the cap top, from the outer skirt inward
    pa = va
    if pointer is None:
        pointer = 'dark' if ring in ('silver', 'ivory') else 'light'
    pm = MAT['pointer_ivory'] if pointer == 'dark' else MAT['pointer_silver']
    ux, uy = math.sin(math.radians(pa)), math.cos(math.radians(pa))
    px_, py_ = uy, -ux
    ro, ri = cr * 0.9, cr * 0.4
    wo, wi = cr * 0.105, cr * 0.03
    wedge = [(ro * ux + wo * px_, ro * uy + wo * py_), (ro * ux - wo * px_, ro * uy - wo * py_),
             (ri * ux - wi * px_, ri * uy - wi * py_), (ri * ux + wi * px_, ri * uy + wi * py_)]
    flat_poly('Knob pointer', wedge, cx, cy, z0 + 0.156, pm)
    # ticks
    dotmat = MAT[DOTS[dot_kind]]; zt = z0 + 0.013
    tick_mat = dotmat
    if labels:
        for a in (-108, -81, -54, -27, 27, 54, 81, 108):
            ar = math.radians(a)
            disc('Knob dot', cx + (r + 12.0) * math.sin(ar), cy - (r + 12.0) * math.cos(ar), zt, 1.8, dotmat, n=12)
        for a, s in zip((a0, 0.0, a1), labels):
            if s is None: continue
            ar = math.radians(a); rr = r + 25.5
            dyc = 0.0 if a == 0.0 else 2.5
            text(s, cx + rr * math.sin(ar), cy - rr * math.cos(ar) + dyc, 12.2, tick_mat, align='CENTER', z=zt + 0.004, font='semi', tracking=0.02)
        for a in (a0, 0.0, a1):
            ar = math.radians(a)
            p1 = (cx + (r + 8.5) * math.sin(ar), cy - (r + 8.5) * math.cos(ar))
            p2 = (cx + (r + 18.0) * math.sin(ar), cy - (r + 18.0) * math.cos(ar))
            poly('Knob tick', [p1, p2], 1.7, dotmat, zt)
    else:
        for a in range(-135, 136, 27):
            ar = math.radians(a)
            disc('Knob dot', cx + (r + 12.0) * math.sin(ar), cy - (r + 12.0) * math.cos(ar), zt, 1.8, dotmat, n=12)
        for a in (a0, 0.0, a1):
            ar = math.radians(a)
            p1 = (cx + (r + 8.5) * math.sin(ar), cy - (r + 8.5) * math.cos(ar))
            p2 = (cx + (r + 18.0) * math.sin(ar), cy - (r + 18.0) * math.cos(ar))
            poly('Knob tick', [p1, p2], 1.7, dotmat, zt)

def readout(cx, cy, s, w=84.0, size=22.0, h=27.0, z=ZF):
    rounded_box('Readout border', cx, cy, w + 5, h + 5, z + 0.008, 0.016, MAT['readout_border'], r=5.5)
    rounded_box('Readout well', cx, cy, w, h, z + 0.016, 0.014, MAT['readout_well'], r=4.5)
    text(s, cx, cy - 0.2, size * 0.88, MAT['amber'], align='CENTER', z=z + 0.028, font='mono', tracking=0.02, name='Readout ' + s)

def divider(cx, y, s, dark_face, x0, x1, z=ZF):
    lm = MAT['div_light'] if dark_face else MAT['div_dark']
    tm = MAT['print_light'] if dark_face else MAT['print_dark']
    tw = text_w(s, 16.4, 0.05, 0.58) + 28
    poly('Divider L', [(x0, y), (cx - tw * 0.5, y)], 1.6, lm, z + 0.01)
    poly('Divider R', [(cx + tw * 0.5, y), (x1, y)], 1.6, lm, z + 0.01)
    text(s, cx, y + 0.5, 16.4, tm, align='CENTER', z=z + 0.014, font='bold', tracking=0.05)

SEG_ON = {'tone': 'seg_on_blue', 'tape': 'seg_on_red', 'glue': 'seg_on_green', 'pump': 'seg_on_teal', 'width': 'seg_on_blue', 'lofi': 'seg_on_teal'}

def segs(x0, x1, cy, h, items, active, theme, size=16.0, gap=5.0, z=ZF):
    n = len(items); cw = (x1 - x0 - gap * (n - 1)) / n
    rounded_box('Seg container', (x0 + x1) * 0.5, cy, (x1 - x0) + 8, h + 8, z + 0.008, 0.02, MAT['outline_dark'], r=9)
    for i, it in enumerate(items):
        cx = x0 + cw * 0.5 + i * (cw + gap)
        on = (i == active)
        if not on:
            rounded_box('Seg border ' + it, cx, cy, cw + 2, h + 2, z + 0.013, 0.016, MAT['seg_off_border'], r=7)
        rounded_box('Seg ' + it, cx, cy, cw, h, z + 0.022 if on else z + 0.018, 0.022, MAT[SEG_ON[theme] if on else 'seg_off'], r=7)
        text(it, cx, cy + 0.6, size * 0.93, MAT['seg_text_on'] if on else MAT['seg_text'], align='CENTER', z=z + 0.036, font='bold', tracking=0.03)

def toggle(x0, x1, cy, h, label, dark_face, z=ZF):
    rounded_box('Toggle frame', (x0 + x1) * 0.5, cy, (x1 - x0) + 6, h + 5, z + 0.01, 0.022, MAT['outline_dark'], r=10)
    rounded_box('Toggle bg', (x0 + x1) * 0.5, cy, x1 - x0, h, z + 0.018, 0.024, MAT['toggle_bg'], r=8)
    text(label, x0 + 22, cy + 0.5, 15.2, MAT['toggle_label'], align='LEFT', z=z + 0.03, font='semi', tracking=0.06)
    lx = x1 - 22
    annulus('Toggle led ring', lx, cy, 8.4, 11.4, z + 0.032, MAT['toggle_ring'], n=30)

def slider_block(oy, cy, y_t1, y_t2, y_box, dark_face, z=ZF, ox=0.0, cx=179.0, x0=38.0, x1=320.0):
    gx0, gx1, gcx = ox + x0, ox + x1, ox + cx
    gy = lambda y: oy + y
    rounded_box('Slider frame', (gx0 + gx1) * 0.5, gy(cy), (gx1 - gx0) + 8, 33, z + 0.012, 0.022, MAT['outline_dark'], r=12)
    rounded_box('Slider track', (gx0 + gx1) * 0.5, gy(cy), gx1 - gx0, 26, z + 0.02, 0.022, MAT['slider_border'], r=9)
    rounded_box('Slider track inner', (gx0 + gx1) * 0.5, gy(cy), gx1 - gx0 - 7, 19, z + 0.03, 0.012, MAT['slider_track'], r=7)
    rounded_box('Slider handle', gcx, gy(cy), 12.5, 36, z + 0.048, 0.03, MAT['slider_handle'], r=5)
    tm = MAT['print_light'] if dark_face else MAT['print_dark']
    text('TARGET · SUSTAIN ← →', gcx, gy(y_t1), 16.6, tm, align='CENTER', z=z + 0.014, font='bold', tracking=0.06)
    text('TRANSIENT', gcx, gy(y_t2), 16.6, tm, align='CENTER', z=z + 0.014, font='bold', tracking=0.08)
    readout(gcx, gy(y_box), '0%', w=76, size=20.5, h=26, z=z)

# ============================================================================ displays
def display_frame(cx, cy, w, h, screen_mat, z=ZF):
    rounded_box('Display bezel', cx, cy, w + 6, h + 6, z + 0.026, 0.03, MAT['display_bezel'], r=11)
    rounded_box('Display glass', cx, cy, w, h, z + 0.04, 0.022, MAT[screen_mat], r=8)
    return z + 0.046

def disp_filter(cx, cy, w, h, z):
    zs = display_frame(cx, cy, w, h, 'screen_dark', z)
    x0, x1, y0, y1 = cx - w / 2, cx + w / 2, cy - h / 2, cy + h / 2
    for i in range(1, 6):
        poly('EQ grid v', [(x0 + w * i / 6, y0 + 7), (x0 + w * i / 6, y1 - 7)], 1.3, MAT['grid_line'], zs + 0.002)
    for i in range(1, 4):
        poly('EQ grid h', [(x0 + 8, y0 + h * i / 4), (x1 - 8, y0 + h * i / 4)], 1.3, MAT['grid_line'], zs + 0.002)
    text('EQ', x0 + 13, y0 + 15, 11.6, MAT['screen_label'], align='LEFT', z=zs + 0.006, font='semi', tracking=0.06)
    text('20-20k', x1 - 13, y0 + 15, 11.6, MAT['screen_label'], align='RIGHT', z=zs + 0.006, font='semi', tracking=0.04)
    pts = []
    N = 60
    for i in range(N + 1):
        t = i / N
        if t < 0.24:
            u = t / 0.24; yy = (0.88 - 0.59 * (1 - (1 - u) ** 2.4)) * h
        elif t < 0.86:
            yy = (0.29 + 0.012 * math.sin((t - 0.24) * 9)) * h
        else:
            u = (t - 0.86) / 0.14; yy = (0.29 + 0.12 * (u ** 2.0)) * h
        pts.append((x0 + 9 + (w - 18) * t, y0 + yy))
    poly('EQ curve glow', pts, 5.0, emit('#1b6a9e', 0.75), zs + 0.008)
    poly('EQ curve', pts, 2.8, emit('#38bdf8', 1.65), zs + 0.012)

def disp_vector(cx, cy, w, h, z):
    zs = display_frame(cx, cy, w, h, 'screen_navy', z)
    x0, x1, y0, y1 = cx - w / 2, cx + w / 2, cy - h / 2, cy + h / 2
    text('L/R', x0 + 13, y0 + 15, 11.6, MAT['screen_label'], align='LEFT', z=zs + 0.006, font='semi', tracking=0.06)
    text('+1', x1 - 13, y0 + 15, 11.6, MAT['screen_label'], align='RIGHT', z=zs + 0.006, font='semi', tracking=0.04)
    m = MAT['scope_line']; vx = cx; vy = y1 - 15
    poly('Scope L', [(vx - 52, y0 + 12), (vx, vy)], 2.2, m, zs + 0.006)
    poly('Scope R', [(vx + 52, y0 + 12), (vx, vy)], 2.2, m, zs + 0.006)
    poly('Scope L leg', [(vx, vy), (vx - 20, y1 - 1)], 2.2, m, zs + 0.006)
    poly('Scope R leg', [(vx, vy), (vx + 20, y1 - 1)], 2.2, m, zs + 0.006)
    poly('Scope V', [(vx, y0 + 7), (vx, y1 - 3)], 2.2, m, zs + 0.006)

def disp_vu(cx, cy, w, h, z, needle=4.0, caption='J37 · 15 IPS', cream='meter_cream', cap_size=14.0):
    zs = display_frame(cx, cy, w, h, cream, z)
    x0, x1, y0, y1 = cx - w / 2, cx + w / 2, cy - h / 2, cy + h / 2
    rounded_box('VU inner rim', cx, cy, w - 2, h - 2, zs + 0.002, 0.01, MAT['display_bezel'], r=7)
    rounded_box('VU glass', cx, cy, w - 4, h - 4, zs + 0.006, 0.012, MAT[cream], r=6)
    zs += 0.012
    gy0 = cy - (h - 8) * 0.5
    ink = emit('#18120b', 0.4); red = emit('#c8201f', 1.05)
    px_, py_ = cx, gy0 + 106.0
    R = 85.5
    ribbon('VU arc', px_, py_, R - 1.6, R + 1.6, -63, 66, zs + 0.002, ink)
    ribbon('VU arc red', px_, py_, R - 1.9, R + 1.9, 22, 66, zs + 0.004, red)
    for k, a in enumerate(range(-57, 58, 12)):
        ar = math.radians(a); L1 = R - (9 if k % 2 == 0 else 5.5)
        poly('VU tick', [(px_ + L1 * math.sin(ar), py_ - L1 * math.cos(ar)), (px_ + R * math.sin(ar), py_ - R * math.cos(ar))],
             2.4, red if a > 22 else ink, zs + 0.004)
    ar = math.radians(needle)
    tip = (px_ + (R + 7) * math.sin(ar), py_ - (R + 7) * math.cos(ar))
    tail = (px_ - 10 * math.sin(ar), py_ + 10 * math.cos(ar))
    poly('VU needle', [tail, tip], 3.2, ink, zs + 0.008)
    disc('VU pivot', px_, py_, zs + 0.01, 7.2, ink, n=22)
    text(caption, cx, py_ - 13.0, cap_size, ink, align='CENTER', z=zs + 0.008, font='bold', tracking=0.08)

def disp_pump(cx, cy, w, h, z):
    zs = display_frame(cx, cy, w, h, 'screen_teal', z)
    x0, x1, y0, y1 = cx - w / 2, cx + w / 2, cy - h / 2, cy + h / 2
    for i in (1, 2, 3):
        poly('Pump grid v', [(x0 + w * i / 4, y0 + 8), (x0 + w * i / 4, y1 - 8)], 1.3, MAT['grid_teal'], zs + 0.002)
    poly('Pump grid h', [(x0 + 8, y0 + h * 0.62), (x1 - 8, y0 + h * 0.62)], 1.3, MAT['grid_teal'], zs + 0.002)
    text('PUMP', x0 + 13, y0 + 15, 10.5, emit('#5eead4', 2.0), align='LEFT', z=zs + 0.006, font='bold', tracking=0.08)
    text('1/4', x1 - 13, y0 + 15, 10.5, emit('#5eead4', 2.0), align='RIGHT', z=zs + 0.006, font='bold', tracking=0.04)
    pts = []
    for i in range(21):
        t = i / 20
        pts.append((x0 + 8 + (w - 16) * t, y0 + (0.58 - 0.36 * (t ** 0.9)) * h - 1.5 * math.sin(t * 2.4)))
    col = emit('#2dd4bf', 2.4)
    poly('Pump curve glow', pts, 4.6, emit('#0f6f68', 0.8), zs + 0.008)
    poly('Pump curve', pts, 2.8, col, zs + 0.012)
    dx, dy = pts[16]
    disc('Pump dot', dx, dy, zs + 0.016, 5.2, emit('#ccfbf1', 2.6), n=18)

def disp_vinyl(cx, cy, w, h, z):
    zs = display_frame(cx, cy, w, h, 'screen_brown', z)
    x0, x1, y0, y1 = cx - w / 2, cx + w / 2, cy - h / 2, cy + h / 2
    text('VINYL', x0 + 13, y0 + 15, 10.0, emit('#f0c21c', 1.15), align='LEFT', z=zs + 0.006, font='bold', tracking=0.09)
    text('128', x1 - 13, y0 + 15, 10.0, emit('#f0c21c', 1.15), align='RIGHT', z=zs + 0.006, font='bold', tracking=0.04)
    mx, my = cx - 1.5, y0 + 62.0
    for i, rr in enumerate((40.5, 34.5, 28.5, 22.5, 16.5, 10.5, 4.5)):
        ribbon('Vinyl groove', mx, my, rr - 0.62, rr + 0.62, 0, 360, zs + 0.004, emit('#b9881a', 0.84 if rr > 40 else 0.64), n=64)
    poly('Vinyl arm', [(mx, my - 1), (mx - 13, my + 21)], 2.4, emit('#e8b41e', 1.1), zs + 0.01)
    disc('Vinyl hub', mx, my, zs + 0.014, 2.4, emit('#e8b41e', 1.1), n=14)

# ============================================================================ window & top chrome
ZT = 0.16   # top surface of top-bar controls

def build_window():
    begin('Window', COL['window'])
    slider = slab('Backdrop', 1800, 800, 4200, 2200, -0.012, 0.04, MAT['backdrop'])
    slab('Window surface', 1800, 800, 3600, 1600, 0.012, 0.02, MAT['window'])
    box('Window edge left', 1.2, 800, 2.6, 1600, 0.03, 0.02, MAT['tab_border'])
    box('Window edge right', 3598.8, 800, 2.6, 1600, 0.03, 0.02, MAT['tab_border'])
    # rack floor (right of browser, below preset row)
    slab('Rack floor', 2039, 852, 3106, 1412, 0.03, 0.03, MAT['rack_floor'])

def ui_button(cx, cy, w, h, mat, r=7.0, top=ZT, thick=0.07, border=None, z_text=None, mat_obj=None):
    if border:
        rounded_box('Button border', cx, cy, w + 4, h + 4, top - 0.012, thick, MAT[border], r=r + 2)
    rounded_box('Button ' + mat, cx, cy, w, h, top, thick, MAT[mat], r=r)
    return top + 0.014 if z_text is None else z_text

def build_topbar():
    begin('Top bar', COL['topbar'])
    rounded_box('Top bar shadow', 1800, 46, 3604, 98, 0.06, 0.04, MAT['outline_dark'], r=14)
    rounded_box('Top bar brushed', 1800, 44, 3596, 86, 0.085, 0.085, MAT['topbar'], r=9)
    # logo
    rounded_box('Logo border', 182, 45.5, 322, 40, 0.128, 0.055, MAT['logo_border'], r=11)
    rounded_box('Logo pill', 182, 45.5, 317.5, 35.5, 0.135, 0.05, MAT['logo_bg'], r=8.5)
    disc('Logo LED halo', 50.5, 45.5, 0.165, 7.0, emit('#1d4ed8', 0.8), n=24)
    disc('Logo LED', 50.5, 45.5, 0.168, 4.6, emit('#2f7df6', 2.5), n=24)
    disc('Logo LED core', 50, 45, 0.17, 2.2, emit('#bfdbfe', 2.6), n=18)
    text('AUDYO MACHINE', 75, 45.5, 25.0, MAT['text_white'], align='LEFT', z=0.168, font='bold', tracking=0.04, fat=0.85)
    text('DRENCH  AUDYO  RACK', 360, 36, 15.8, MAT['text_white'], align='LEFT', z=0.155, font='bold', tracking=0.07)
    text('AUDIO PROCESSING', 347, 54.5, 14.4, MAT['text_dim'], align='LEFT', z=0.155, font='reg', tracking=0.16)
    # centre preset selector: unified dark field + dark bordered buttons + bright chevrons
    rounded_box('Field border', 1393, 44, 518, 48, 0.142, 0.06, MAT['field_border'], r=11)
    rounded_box('Preset field', 1393, 44, 510, 40, 0.152, 0.05, MAT['field'], r=8)
    ui_button(1112, 44, 43, 39, 'btn_dark', r=8, border='btn_border')
    chevron(1112, 44, 5.8, MAT['text_white'], 0.184, 'left', width=2.4)
    text('01. Default Filter', 1168, 45, 21.0, MAT['text_white'], align='LEFT', z=0.176, font='semi', tracking=0.012)
    chevron(1625, 44, 7.4, MAT['text_white'], 0.184, 'down', width=2.8)
    ui_button(1671, 44, 43, 39, 'btn_dark', r=8, border='btn_border')
    chevron(1671, 44, 5.8, MAT['text_white'], 0.184, 'right', width=2.4)
    # Analog | Digital
    rounded_box('Seg frame AD', 2320, 45.5, 206, 48, 0.142, 0.06, MAT['field_border'], r=11)
    rounded_box('Seg frame AD inner', 2320, 45.5, 200, 42, 0.15, 0.05, MAT['field'], r=8)
    ui_button(2269, 45.5, 92, 38, 'btn_seg_analog', r=7, top=0.162)
    ui_button(2370, 45.5, 88, 38, 'btn_seg_digital', r=7, top=0.162)
    text('Analog', 2269, 46, 19.4, MAT['seg_text'], z=0.176, font='semi', tracking=0.01)
    text('Digital', 2370, 46, 19.4, MAT['text_dark_ui'], z=0.176, font='semi', tracking=0.01)
    # A / B / A-B
    rounded_box('Seg frame AB', 2510, 45.5, 168, 48, 0.142, 0.06, MAT['field_border'], r=11)
    rounded_box('Seg frame AB inner', 2510, 45.5, 162, 42, 0.15, 0.05, MAT['field'], r=8)
    ui_button(2460, 45, 46, 40, 'blue_btn', r=8, top=0.164)
    ui_button(2508, 45, 42, 40, 'btn_dark', r=8, top=0.16, border='btn_border')
    ui_button(2557, 45, 46, 40, 'btn_dark', r=8, top=0.16, border='btn_border')
    text('A', 2460, 46, 16.8, MAT['text_white'], z=0.18, font='semi')
    text('B', 2508, 46, 15.4, MAT['seg_text'], z=0.176, font='semi')
    text('A-B', 2557, 46, 14.8, MAT['seg_text'], z=0.176, font='semi')
    # AUD / PAD
    ui_button(2644, 45, 90, 46, 'btn_dark', r=9, top=0.155, border='btn_border')
    annulus('AUD ring', 2622, 45, 5.8, 8.8, 0.172, MAT['text_amber'], n=22)
    disc('AUD dot', 2622, 45, 0.174, 3.2, MAT['text_amber'], n=14)
    text('AUD', 2658, 46, 16.0, MAT['seg_text'], z=0.174, font='semi', tracking=0.03)
    ui_button(2743, 45, 98, 46, 'btn_dark', r=9, top=0.155, border='pad_border')
    text('PAD', 2726, 46, 15.6, MAT['text_amber'], z=0.174, font='bold', tracking=0.04)
    chevron(2782, 45, 7.0, MAT['text_amber'], 0.176, 'down', width=2.6)
    # SAVE / LOAD
    ui_button(2859, 46, 94, 42, 'btn_slate', r=8, border='btn_border')
    ui_button(2958, 46, 92, 42, 'btn_slate', r=8, border='btn_border')
    text('SAVE', 2859, 46.5, 16.8, MAT['text_white'], z=0.176, font='semi', tracking=0.06)
    text('LOAD', 2958, 46.5, 16.8, MAT['text_white'], z=0.176, font='semi', tracking=0.06)
    # BPM
    ui_button(3090, 45, 154, 46, 'btn_dark', r=9, top=0.155, border='btn_border')
    annulus('BPM ring', 3028, 44.5, 4.6, 7.4, 0.17, MAT['text_amber'], n=22)
    disc('BPM dot', 3028, 44.5, 0.173, 2.8, MAT['text_amber'], n=14)
    text('BPM', 3048, 44.5, 12.5, MAT['seg_dim'], align='LEFT', z=0.176, font='bold', tracking=0.06)
    text('120', 3126, 45, 20.5, MAT['amber'], z=0.176, font='mono', tracking=0.03)
    # MAG
    ui_button(3296, 45, 240, 46, 'btn_dark', r=9, top=0.155, border='btn_border')
    text('MAG', 3190, 44.5, 12.5, MAT['seg_dim'], align='LEFT', z=0.176, font='bold', tracking=0.06)
    rounded_box('MAG track', 3278, 45, 84, 9, 0.17, 0.012, MAT['mag_track'], r=4.5)
    knurl('MAG thumb', 3330, 45, 0.172, 12.5, 0.05, 22, MAT['mag_knob'], bevel=0.003, depth_frac=0.93)
    disc('MAG thumb cap', 3330, 45, 0.185, 8.0, MAT['mag_knob'], n=24)
    text('100%', 3372, 44.5, 14.6, MAT['amber'], align='LEFT', z=0.176, font='mono', tracking=0.02)
    # ACTIVE
    rounded_box('ACTIVE glow', 3504, 45.5, 143, 46, 0.150, 0.06, MAT['active_glow'], r=13)
    rounded_box('ACTIVE rim', 3504, 45.5, 138, 42, 0.156, 0.06, MAT['outline_dark'], r=11)
    rounded_box('ACTIVE pill', 3504, 45.5, 133, 38, 0.162, 0.06, MAT['green_pill'], r=10)
    disc('ACTIVE led halo', 3463, 45.5, 0.178, 6.2, emit('#14532d', 0.7), n=20)
    disc('ACTIVE led', 3463, 45.5, 0.184, 4.6, emit('#bbf7d0', 2.4), n=22)
    text('ACTIVE', 3518, 46.5, 16.8, MAT['text_white'], z=0.186, font='bold', tracking=0.07)

PRESETS = ['Default Filter', 'Velvet Pad', 'Dub Submerged', 'Wide Acoustic', 'Midnight Keys', 'Clean Punch', 'Kick Tight',
           'Snare Crack', 'Bass Round', 'Vocal Clear', 'Drum Bus Glue', 'Mix Bus Polish', 'Vocal Chain Pro', 'C6 Master Bus']

PK = dict(active='pill_active', idle='pill')
PILL_SPANS = [(204, 342), (358, 548), (568, 742), (758, 932), (950, 1109), (1126, 1261), (1276, 1431),
              (1448, 1601), (1618, 1764), (1780, 1962), (1980, 2160), (2178, 2367), (2384, 2560)]

def build_presets():
    begin('Preset pills', COL['presets'])
    slab('Preset band', 1800, 122, 3600, 68, 0.036, 0.03, MAT['preset_band'])
    slab('Preset band line', 1800, 156.5, 3600, 2.6, 0.042, 0.02, MAT['outline_dark'])
    for i, name in enumerate(PRESETS):
        active = (i == 0)
        x0, x1 = (26, 202) if active else PILL_SPANS[i - 1]
        w = x1 - x0 + 1; cx = (x0 + x1) * 0.5
        if active:
            rounded_box('Preset rim', cx, 124.5, w + 4, 45, 0.056, 0.07, MAT['pill_rim'], r=22.5)
            rounded_box('Preset ' + name, cx, 124.5, w, 41, 0.062, 0.075, MAT['pill_active'], r=20.5)
        else:
            rounded_box('Preset border ' + name, cx, 124.5, w + 3, 43, 0.052, 0.075, MAT['pill_border'], r=21.5)
            rounded_box('Preset ' + name, cx, 124.5, w - 1, 39, 0.058, 0.075, MAT['pill'], r=19.5)
        text(name, cx, 124.5, 18.9, MAT['text_white'] if active else MAT['pill_text_dim'], z=0.078 if active else 0.07, font='bold', tracking=0.01, fat=0.72)
    text('Added  LO-FI  DRIFT', 3578, 124.5, 19.0, MAT['amber_dim_text'], align='RIGHT', z=0.07, font='bold', tracking=0.05, fat=0.6)

BROWSER_CARDS = [
    ('FILTER', 'HP / LP FILTER', True, ('#2c3740', '#1b242b'), '#8c621b'),
    ('MOVEMENT', 'BBD CHORUS', False, ('#2a2d34', '#171a1f'), '#d58c10'),
    ('WIDTH', 'M/S IMAGER', True, ('#8b8e95', '#6d7178'), '#9a6f27'),
    ('UNDERWATER', 'LPF SWEEP', False, ('#34433d', '#1b2521'), '#d78f11'),
    ('OUTPUT', 'MASTER VU', False, ('#23262c', '#121418'), '#d48b0f'),
    ('TAPE DRIVE', 'SATURATION', True, ('#40232a', '#26161b'), '#8f5f18'),
    ('GLUE COMP', 'SSL G-BUSS', True, ('#908e89', '#77756d'), '#9b6f26'),
    ('PUMP', 'SIDECHAIN', True, ('#1b383c', '#132327'), '#89621a'),
    ('LO-FI DRIFT', 'TAPE AGE', True, ('#38362d', '#21211d'), '#8d6218'),
    ('AUTO-PAN', 'STEREO PAN', False, ('#343a43', '#1d2026'), '#d78e12'),
    ('INPUT', 'GAIN / POLARITY', False, ('#2b362b', '#171c17'), '#d68d0f'),
]

def browser_pill(cx, cy, w, h, label, active=False, size=14.5):
    if active:
        rounded_box('Pill glow', cx, cy, w + 4, h + 4, 0.076, 0.04, MAT['blue_btn'], r=h * 0.5 + 2)
        rounded_box('Category pill ' + label, cx, cy, w, h, 0.086, 0.045, MAT['pill_active'], r=h * 0.5)
    else:
        rounded_box('Category pill border ' + label, cx, cy, w + 2, h + 2, 0.064, 0.04, MAT['pill_border'], r=h * 0.5 + 1)
        rounded_box('Category pill ' + label, cx, cy, w - 2, h - 2, 0.07, 0.045, MAT['card'], r=h * 0.5)
    text(label, cx, cy + 0.5, size, MAT['text_white'] if active else MAT['seg_text'], z=0.102 if active else 0.086, font='bold', tracking=0.02)

def build_browser():
    begin('Module browser', COL['browser'])
    # left sidebar slab, gutter and panels
    slab('Left sidebar', 25.5, 877, 47, 1442, 0.05, 0.05, MAT['sidebar'])
    box('Sidebar gutter', 50.5, 877, 2.4, 1436, 0.07, 0.02, MAT['gutter'])
    rounded_box('Browser panel', 221, 877, 338, 1442, 0.052, 0.06, MAT['browser_panel'], r=7)
    rounded_box('Macro panel', 443, 877, 86, 1442, 0.050, 0.06, MAT['macro_panel'], r=7)
    box('Right panel gutter', 389.5, 877, 2.4, 1436, 0.07, 0.02, MAT['gutter'])
    # Modules tab
    rounded_box('Modules tab border', 25.5, 250, 46, 143, 0.086, 0.05, MAT['tab_border'], r=10)
    rounded_box('Modules tab', 25.5, 250, 42, 139, 0.094, 0.05, MAT['panel_tab'], r=8)
    text('Modules', 25.5, 250, 17.2, MAT['text_white'], z=0.12, font='bold', tracking=0.05, rz=math.radians(90))
    text('Macro', 27.5, 410, 13.4, MAT['text_dim'], z=0.09, font='reg', tracking=0.10, rz=math.radians(90))
    # category pills
    browser_pill(94, 186.7, 46, 28, 'All', True, 14.8)
    browser_pill(156, 186.7, 64, 28, 'Strip', False, 14.6)
    browser_pill(218, 186.7, 52, 28, 'EQ', False, 14.5)
    browser_pill(279.5, 186.7, 61, 28, 'Dyn', False, 14.1)
    browser_pill(344.5, 186.7, 63, 28, 'Mod', False, 14.0)
    browser_pill(107, 224, 77, 28, 'Space', False, 14.4)
    browser_pill(176.5, 224, 50, 28, 'Out', False, 14.4)
    # search box
    rounded_box('Search border', 222.5, 274, 320, 52, 0.062, 0.04, MAT['field_border'], r=12)
    rounded_box('Search field', 222.5, 274, 312, 44, 0.07, 0.04, MAT['slider_track'], r=9)
    text('Search modules...', 78, 274.5, 17.8, MAT['placeholder'], align='LEFT', z=0.086, font='reg', tracking=0.04)
    # cards
    tops = [310.5 + 118.0 * k for k in range(11)]
    for (name, sub, in_rack, cols, slot_col), top in zip(BROWSER_CARDS, tops):
        cy = top + 51.5
        if 'icon_' + name not in MAT:
            MAT['icon_' + name] = m_ui('Icon ' + name, [(0, cols[0]), (1, cols[1])], emit_fac=0.62, rough=0.42, coat=0.12)
        if 'slot_' + name not in MAT:
            MAT['slot_' + name] = m_ui('Icon slot ' + name, slot_col, emit_fac=0.7, rough=0.4)
        rounded_box('Card border ' + name, 221.5, cy, 314, 103, 0.064, 0.045, MAT['card_border'], r=10)
        rounded_box('Card ' + name, 221.5, cy + 0.5, 308, 97, 0.074, 0.045, MAT['card'], r=9)
        # icon
        icy = top + 53
        rounded_box('Icon border ' + name, 97.5, icy, 42, 86, 0.084, 0.045, MAT['icon_border'], r=7)
        rounded_box('Icon ' + name, 97.5, icy, 37, 81, 0.092, 0.045, MAT['icon_' + name], r=5.5)
        rounded_box('Icon slot', 97.5, top + 29, 23, 11, 0.104, 0.02, MAT['slot_' + name], r=3.0)
        disc('Icon knob well 1', 97.5, top + 48.5, 0.102, 8.5, MAT['outline_dark'], n=20)
        disc('Icon knob 1', 97.5, top + 48.5, 0.106, 6.6, MAT['icon_knob'], n=20)
        disc('Icon knob well 2', 97.5, top + 73, 0.102, 8.5, MAT['outline_dark'], n=20)
        disc('Icon knob 2', 97.5, top + 73, 0.106, 6.6, MAT['icon_knob'], n=20)
        # text
        text(name, 135, top + 25.5, 21.2, MAT['browser_label'], align='LEFT', z=0.094, font='semi', tracking=0.035)
        text(sub, 135, top + 50.5, 15.6, MAT['browser_sub'], align='LEFT', z=0.094, font='semi', tracking=0.10)
        if in_rack:
            rounded_box('Tag border', 173, top + 76, 73, 23, 0.09, 0.02, MAT['tag_border'], r=6)
            rounded_box('Tag fill', 173, top + 76, 70, 20, 0.094, 0.02, MAT['tag_fill'], r=5)
            text('IN RACK', 173, top + 76.5, 11.6, MAT['tag_text'], z=0.104, font='semi', tracking=0.10)

MACRO_BUTTONS = [('M1', 301.5, True), ('M2', 365.5, False), ('M3', 429.5, False), ('M4', 493.5, False)]

def build_macro():
    begin('Macro column', COL['macro'])
    mx = 442.5; my = 234.0
    text('MACRO', 440, 179, 13.2, MAT['text_dim'], z=0.085, font='semi', tracking=0.20)
    # dial: dark knurled ring (r 27) + glossy spun cap (r 18.5) with dark pointer notch upper-left
    disc('Macro dial shadow', mx + 3.0, my + 3.5, 0.060, 31.5, MAT['shadow_14'], n=48)
    disc('Macro dial shadow 2', mx + 2.0, my + 2.6, 0.064, 29.0, MAT['macro_shadow'], n=48)
    knurl('Macro dial ring', mx, my, 0.086, 27.0, 0.06, 54, MAT['macro_shadow'], bevel=0.003, depth_frac=0.94)
    cyl('Macro dial cap', mx, my, 0.12, 18.5, 0.085, MAT['macro_ball'], bevel=5.0, verts=64, seg=3)
    annulus('Macro cap seam', mx, my, 17.7, 19.3, 0.134, MAT['macro_shadow'], n=64)
    pa = -36.0; ar = math.radians(pa); pr = 14.2
    box('Macro pointer notch', mx + pr * math.sin(ar), my - pr * math.cos(ar), 2.6, 11.0, 0.170, 0.02, MAT['knob_shadow'], bevel=0.8, rz=-ar)
    # M buttons
    for label, cy, active in MACRO_BUTTONS:
        if active:
            rounded_box('Macro btn glow', mx, cy, 64, 52, 0.070, 0.05, MAT['macro_glow'], r=11)
            rounded_box('Macro btn rim ' + label, mx, cy, 62, 50, 0.078, 0.05, MAT['knob_shadow'], r=10.5)
            rounded_box('Macro btn ' + label, mx, cy, 59.5, 47.5, 0.084, 0.05, MAT['macro_btn_active'], r=9)
        else:
            rounded_box('Macro btn border ' + label, mx, cy, 60, 48, 0.066, 0.05, MAT['macro_btn_border'], r=10)
            rounded_box('Macro btn ' + label, mx, cy, 56, 44, 0.072, 0.05, MAT['macro_btn'], r=8)
        text(label, mx, cy + 0.5, 14.5, MAT['text_white'] if active else MAT['text_dim'], z=0.1 if active else 0.086, font='bold', tracking=0.03)

# ============================================================================ extra materials + perforated rail
def m_rail_perf(name, nx=200.0, ny=2.0, metal_col='#33373b', metal_hi='#42464b'):
    """Perforated rack rail: regular staggered grid of square holes (chebychev voronoi, zero randomness)."""
    m = bpy.data.materials.new(name); nt = _nodes(m)
    out = nt.nodes.new('ShaderNodeOutputMaterial'); bs = _principled(nt)
    tc = nt.nodes.new('ShaderNodeTexCoord')
    mp = nt.nodes.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value = (nx, ny, 1.0)
    mp.inputs['Location'].default_value = (0.25, 0.5, 0.0)
    vor = nt.nodes.new('ShaderNodeTexVoronoi'); vor.feature = 'F1'; vor.distance = 'CHEBYCHEV'
    vor.inputs['Scale'].default_value = 1.0; vor.inputs['Randomness'].default_value = 0.0
    nt.links.new(tc.outputs['Generated'], mp.inputs['Vector']); nt.links.new(mp.outputs['Vector'], vor.inputs['Vector'])
    ramp = nt.nodes.new('ShaderNodeValToRGB'); el = ramp.color_ramp.elements
    el[0].position = 0.0; el[0].color = _rgba('#14171a')
    el[1].position = 1.0; el[1].color = _rgba(metal_col)
    for pos, hx in ((0.17, '#14171a'), (0.205, metal_hi), (0.28, metal_col), (0.47, metal_hi), (0.56, metal_col)):
        e = el.new(pos); e.color = _rgba(hx)
    nt.links.new(vor.outputs['Distance'], ramp.inputs['Fac'])
    nt.links.new(ramp.outputs['Color'], bs.inputs['Base Color'])
    _setin(bs, 'Roughness', 0.46); _setin(bs, 'Metallic', 0.3); _setin(bs, 'Specular', 0.35)
    bp = nt.nodes.new('ShaderNodeBump'); bp.inputs['Strength'].default_value = 0.35; bp.inputs['Distance'].default_value = 0.008
    nt.links.new(ramp.outputs['Color'], bp.inputs['Height']); nt.links.new(bp.outputs['Normal'], bs.inputs['Normal'])
    em = nt.nodes.new('ShaderNodeEmission'); em.inputs['Strength'].default_value = 1.0
    nt.links.new(ramp.outputs['Color'], em.inputs['Color'])
    mix = nt.nodes.new('ShaderNodeMixShader'); mix.inputs['Fac'].default_value = 0.5
    nt.links.new(bs.outputs[0], mix.inputs[1]); nt.links.new(em.outputs[0], mix.inputs[2])
    nt.links.new(mix.outputs[0], out.inputs['Surface'])
    m.diffuse_color = _rgba(metal_col)
    return m

def build_materials_3():
    MAT['skirt_dark'] = m_ui('Knob skirt dark', [(0, '#4a4e55'), (1, '#2a2d33')], emit_fac=0.55, rough=0.36, coat=0.1)
    MAT['select_border'] = m_ui('Select border', '#040508', emit_fac=0.35, rough=0.6)
    MAT['select_field'] = m_ui('Select field', [(0, '#1e232b'), (1, '#0b0e13')], emit_fac=0.65, rough=0.3, coat=0.25)
    MAT['btn_border'] = m_ui('Control border', '#424b58', emit_fac=0.62, rough=0.45)
    MAT['screw'] = MAT['screw_light']
    MAT['rail_top'] = m_rail_perf('UI Rail perforated top', metal_col='#2f3236', metal_hi='#3b3f43')
    MAT['rail_bottom'] = m_rail_perf('UI Rail perforated bottom', metal_col='#3a3d40', metal_hi='#464a4e')
    for an, a in (('10', 0.09), ('12', 0.12), ('14', 0.16)):
        MAT['shadow_' + an] = m_alpha_shadow('Soft shadow ' + an, a)
    MAT['label_num'] = emit('#5aa7f0', 1.12)
    MAT['meter_fill'] = emit('#3b82f6', 1.15)
    MAT['x_white'] = m_ui('X glyph', '#ffffff', emit_fac=0.93)
    MAT['x_border'] = m_ui('X border', [(0, '#c86464'), (1, '#9a3e3e')], emit_fac=0.82, rough=0.45)
    MAT['arrow_icon'] = MAT['arrow_blue']

RING_MAT['dark'] = 'skirt_dark'

def build_rack_frame():
    begin('Rack rails & labels', COL['rack'])
    rounded_box('Rail top', 2039, 173, 3106, 30, 0.056, 0.03, MAT['rail_top'], r=4)
    rounded_box('Rail bottom', 2039, 1539, 3106, 34, 0.056, 0.03, MAT['rail_bottom'], r=4)
    rounded_box('Label bar', 2039, 1578, 3106, 38, 0.056, 0.04, MAT['bottom_bar'], r=5)
    box('Label bar edge', 2039, 1597.4, 3106, 2.2, 0.062, 0.012, MAT['tab_border'])
    for xsep in (864, 1236, 1608, 1980, 2352, 2724):
        box('Label separator', xsep, 1578, 1.6, 30, 0.064, 0.01, MAT['header_line'])
    cells = [(486, '01', 'FILTER'), (864, '02', 'WIDTH'), (1236, '03', 'TAPE DRIVE'), (1608, '04', 'GLUE COMP'),
             (1980, '05', 'PUMP'), (2352, '06', 'LO-FI DRIFT')]
    for x, num, nm in cells:
        text(num, x + 22, 1577, 15.5, MAT['label_num'], align='LEFT', z=0.07, font='bold', tracking=0.02, fat=0.6)
        text(nm, x + 58, 1577, 15.0, MAT['print_light'], align='LEFT', z=0.07, font='bold', tracking=0.05, fat=0.6)

STRIPS = [
    dict(name='FILTER', sub='HP / LP FILTER', preset='Default', theme='tone', dark=True, accent='#38bdf8', led='led_blue',
         sub_col='#e2ebf2', preset_col='#c6d3df'),
    dict(name='WIDTH', sub='M/S IMAGER', preset='Custom', theme='width', dark=False, accent='#2563eb', led='led_blue2',
         sub_col='#242931', preset_col='#8e96a1'),
    dict(name='TAPE DRIVE', sub='SATURATION', preset='Custom', theme='tape', dark=True, accent='#fbbf24', led='led_red',
         sub_col='#f6dfe1', preset_col='#ecc6ca'),
    dict(name='GLUE COMP', sub='SSL G-BUSS', preset='Custom', theme='glue', dark=False, accent='#16a34a', led='led_green',
         sub_col='#242931', preset_col='#8e96a1'),
    dict(name='PUMP', sub='SIDECHAIN', preset='Custom', theme='pump', dark=True, accent='#2dd4bf', led='led_teal',
         sub_col='#d6f3ef', preset_col='#a8d6d2'),
    dict(name='LO-FI DRIFT', sub='TAPE AGE', preset='Custom', theme='lofi', dark=True, accent='#eab308', led='led_yellow',
         sub_col='#ece3c6', preset_col='#c7be9f'),
]

def strip_header_footer(i, cfg):
    sx = 500 + 364 * i; oy = 248
    begin('Strip %02d %s' % (i + 1, cfg['name']), COL['s%d' % (i + 1)], ox=sx, oy=oy)
    # slot background column + rounded inset header bar
    box('Slot frame', sx + 175, 870, 378, 1380, 0.016, 0.03, MAT['outline_dark'])
    rounded_box('Slot header border', sx + 176.5, 222, 354, 46, 0.110, 0.05, MAT['outline_dark'], r=11)
    rounded_box('Slot header', sx + 176.5, 222, 350, 42, 0.117, 0.055, MAT['slot_hdr'], r=9)
    # header LED badge (rounded square with glowing dot)
    rounded_box('LED border', sx + 24.5, 220, 31, 37, 0.142, 0.03, MAT['header_line'], r=8)
    rounded_box('LED badge', sx + 24.5, 220, 28, 34, 0.148, 0.03, MAT['btn_dark'], r=6.5)
    disc('Header LED halo', sx + 24.5, 221.2, 0.158, 5.0, emit(cfg['accent'], 0.2), n=22)
    disc('Header LED', sx + 24.5, 221.2, 0.162, 4.6, emit(cfg['accent'], 2.3), n=22)
    disc('Header LED core', sx + 24.0, 220.6, 0.165, 1.6, MAT['led_pale'], n=14)
    # S button
    rounded_box('S border', sx + 60.5, 222, 31, 31, 0.142, 0.03, MAT['header_line'], r=7)
    rounded_box('S button', sx + 60.5, 222, 28, 28, 0.149, 0.03, MAT['btn_dark'], r=6)
    text('S', sx + 60.5, 222.5, 14.5, MAT['text_white'], z=0.164, font='bold', fat=0.62)
    # arrow icon
    ax, ay = sx + 263.5, 222
    rounded_box('Arrow border', ax, ay, 29, 29, 0.142, 0.03, MAT['header_line'], r=7)
    rounded_box('Arrow bg', ax, ay, 26, 26, 0.149, 0.03, MAT['btn_dark'], r=5.5)
    poly('Arrow shaft', [(ax - 4.4, ay + 4.4), (ax + 4.4, ay - 4.4)], 2.6, MAT['arrow_blue'], 0.162)
    poly('Arrow head', [(ax - 0.4, ay - 4.9), (ax + 4.9, ay - 4.9), (ax + 4.9, ay + 0.4)], 2.6, MAT['arrow_blue'], 0.162)
    # slot number + red X button
    text('%02d' % (i + 1), sx + 306, 222, 15.5, MAT['seg_text'], align='RIGHT', z=0.16, font='bold', tracking=0.03, fat=0.6)
    rounded_box('X border', sx + 331.5, 222, 30, 30, 0.142, 0.03, MAT['x_border'], r=7.5)
    rounded_box('X button', sx + 331.5, 222, 26.5, 26.5, 0.150, 0.03, MAT['x_red'], r=6)
    poly('X stroke a', [(sx + 331.5 - 4.5, 222 - 4.5), (sx + 331.5 + 4.5, 222 + 4.5)], 2.6, MAT['x_white'], 0.168)
    poly('X stroke b', [(sx + 331.5 - 4.5, 222 + 4.5), (sx + 331.5 + 4.5, 222 - 4.5)], 2.6, MAT['x_white'], 0.168)
    # footer bar (rounded inset)
    rounded_box('Strip footer', sx + 176.5, 1494, 340, 38, 0.082, 0.045, MAT['footer'], r=10)
    text('OUT', sx + 18, 1493.5, 12.6, MAT['print_dim'], align='LEFT', z=0.094, font='bold', tracking=0.05, fat=0.5)
    rounded_box('Foot meter rail', sx + 176.5, 1494.5, 232, 6, 0.09, 0.01, MAT['meter_rail'], r=3)
    rounded_box('Foot meter fill', sx + 122.5, 1494.5, 124, 6, 0.097, 0.01, MAT['meter_fill'], r=3)
    text('0.0dB', sx + 336, 1493.5, 15.5, MAT['print_dim'], align='RIGHT', z=0.094, font='mono', tracking=0.0, fat=0.36)

def strip_face_common(i, cfg):
    """Faceplate slab, screws, subtitle, accent line, badge, preset controls and bottom screws."""
    sx = 500 + 364 * i; oy = 248
    gx = lambda x: sx + x
    gy = lambda y: oy + y
    rounded_box('Faceplate ' + cfg['name'], gx(176.5), gy(612), 354, 1228, ZF, 0.085,
                MAT['face_' + ('filter' if cfg['theme'] == 'tone' else cfg['theme'])], r=11)
    scr = MAT['screw_light'] if cfg['dark'] else MAT['screw_dark']
    plus_screw(gx(25), gy(22), 7.8, scr, ZF + 0.014)
    plus_screw(gx(329), gy(22), 7.8, scr, ZF + 0.014)
    plus_screw(gx(25), gy(1206), 7.8, scr, ZF + 0.014)
    plus_screw(gx(329), gy(1206), 7.8, scr, ZF + 0.014, kind='x')
    text(cfg['sub'], gx(176.5), gy(20), 16.2, emit(cfg['sub_col'], 0.94), z=ZF + 0.016, font='semi', tracking=0.16)
    rounded_box('Accent line', gx(176.5), gy(41.5), 344, 3.4, ZF + 0.016, 0.014, emit(cfg['accent'], 1.28), r=1.7)
    # nameplate badge
    badge_mat = MAT['badge_metal'] if cfg['dark'] else MAT['badge_dark']
    rounded_box('Badge border', gx(176.5), gy(62.5), 330, 41, ZF + 0.024, 0.03, MAT['header_line'], r=8)
    rounded_box('Nameplate badge', gx(176.5), gy(62.5), 324, 36.5, ZF + 0.032, 0.03, badge_mat, r=6)
    poly('Badge sheen', [(gx(20), gy(50.2)), (gx(334), gy(50.2))], 1.0, MAT['header_line'], ZF + 0.05)
    text(cfg['name'], gx(188.5), gy(63.2), 21.6, MAT['badge_text'], z=ZF + 0.062, font='bold', tracking=0.03)
    lx, ly = gx(188.5 - 0.343 * len(cfg['name']) * 21.6 - 10.5), gy(63.2)
    disc('Badge LED halo', lx, ly, ZF + 0.05, 6.0, emit(cfg['accent'], 0.5), n=20)
    disc('Badge LED', lx, ly, ZF + 0.055, 4.6, emit(cfg['accent'], 2.5), n=20)
    disc('Badge LED core', lx - 1.0, ly - 1.1, ZF + 0.058, 1.8, MAT['led_pale'], n=12)
    # PRESET + select + open controls
    text('PRESET', gx(31), gy(113.5), 17.8, emit(cfg['preset_col'], 1.0), align='LEFT', z=ZF + 0.016, font='semi', tracking=0.14)
    rounded_box('Select border', gx(176.5), gy(160.5), 314, 51, ZF + 0.018, 0.03, MAT['select_border'], r=11)
    rounded_box('Select field', gx(176.5), gy(160.5), 306, 43, ZF + 0.028, 0.032, MAT['select_field'], r=8)
    text(cfg['preset'], gx(51), gy(161.5), 21.2, MAT['print_light'], align='LEFT', z=ZF + 0.046, font='semi', tracking=0.01)
    chevron(gx(314), gy(161.5), 8.4, MAT['print_light'], ZF + 0.046, 'down', width=3.4)
    rounded_box('Open border', gx(176.5), gy(214), 314, 47, ZF + 0.016, 0.03, MAT['btn_border'], r=10)
    rounded_box('Open controls', gx(176.5), gy(214), 308, 41, ZF + 0.026, 0.03, MAT['open_btn'], r=8)
    text('Open controls', gx(176.5), gy(215), 18.0, MAT['print_light'], z=ZF + 0.044, font='semi', tracking=0.04)

def strip_display(i, cfg):
    sx = 500 + 364 * i; oy = 248
    n = cfg['name']
    if n == 'TAPE DRIVE':
        disp_vu(sx + 179, oy + 323, 318, 126, ZF, needle=5.0, caption='J37 · 15 IPS', cream='meter_cream', cap_size=13.2)
    elif n == 'GLUE COMP':
        disp_vu(sx + 179, oy + 323, 318, 126, ZF, needle=-12.0, caption='SSL G-BUSS · 4:1', cream='meter_cream_glue', cap_size=10.4)
    else:
        cx, cy, w, h = sx + 179, oy + 305, 315, 95
        if n == 'FILTER': disp_filter(cx, cy, w, h, ZF)
        elif n == 'WIDTH': disp_vector(cx, cy, w, h, ZF)
        elif n == 'PUMP': disp_pump(cx, cy, w, h, ZF)
        else: disp_vinyl(cx, cy, w, h, ZF)

def klabel(sx, oy, x, y, s, dark, size=17.5, tracking=0.04):
    text(s, sx + x, oy + y, size * 0.955, MAT['print_light'] if dark else MAT['print_dark'], z=ZF + 0.016, font='bold', tracking=tracking)

def strip_filter(i):
    cfg = STRIPS[i]; sx = 500 + 364 * i; oy = 248
    strip_header_footer(i, cfg); strip_face_common(i, cfg); strip_display(i, cfg)
    gx = lambda x: sx + x; gy = lambda y: oy + y
    knob(gx(94), gy(434), 42, 0.22, 'silver', 'tone', 'silver', ('20', '100', '500'), '#38bdf8')
    knob(gx(268), gy(434), 42, 0.80, 'silver', 'tone', 'silver', ('1k', '4k', '20k'), '#38bdf8')
    klabel(sx, oy, 94, 513, 'LOW CUT', True, 18); klabel(sx, oy, 268, 513, 'HIGH CUT', True, 18)
    readout(gx(94), gy(544), '55Hz', 84, 22); readout(gx(268), gy(544), '16.5k', 86, 22)
    slider_block(oy, 598, 632, 655, 684, True, ox=sx)
    divider(gx(179), gy(712), 'FOCUS', True, gx(12), gx(346))
    toggle(gx(14), gx(344), gy(732), 32, 'FOCUS ON', True)
    knob(gx(94), gy(806), 32, 0.5, 'silver', 'tone', 'silver', None, '#38bdf8')
    knob(gx(268), gy(806), 32, 0.5, 'silver', 'tone', 'silver', None, '#38bdf8')
    klabel(sx, oy, 94, 872, 'FOCUS LO', True); klabel(sx, oy, 268, 872, 'FOCUS HI', True)
    readout(gx(94), gy(904), '200Hz', 84, 21); readout(gx(268), gy(904), '8.00k', 84, 21)
    divider(gx(179), gy(940), 'SLOPE', True, gx(12), gx(346))
    segs(gx(16), gx(340), gy(973), 34, ['12dB', '24dB', '36dB'], 1, 'tone', 15.5)
    divider(gx(179), gy(1012), 'TRIM', True, gx(12), gx(346))
    knob(gx(94), gy(1070), 32, 0.5, 'silver', 'tone', 'silver', None, '#38bdf8')
    klabel(sx, oy, 94, 1132, 'AIR / TILT', True)
    readout(gx(94), gy(1164), '0.0dB', 84, 21)

def strip_width(i):
    cfg = STRIPS[i]; sx = 500 + 364 * i; oy = 248
    strip_header_footer(i, cfg); strip_face_common(i, cfg); strip_display(i, cfg)
    gx = lambda x: sx + x; gy = lambda y: oy + y
    knob(gx(94), gy(434), 42, 0.59, 'blue', 'width', 'silver', ('0', '100', '200'), '#2563eb')
    klabel(sx, oy, 94, 513, 'WIDTH', False, 18)
    readout(gx(94), gy(544), '118%', 84, 22)
    divider(gx(179), gy(592), 'FINE TUNE', False, gx(12), gx(346))
    knob(gx(94), gy(640), 32, 0.5, 'blue', 'width', 'silver', None, '#2563eb')
    knob(gx(268), gy(640), 32, 0.5, 'blue', 'width', 'silver', None, '#2563eb')
    klabel(sx, oy, 94, 704, 'MONO LF', False); klabel(sx, oy, 268, 704, 'M/S BAL', False)
    readout(gx(94), gy(738), '110Hz', 84, 20); readout(gx(268), gy(738), '0%', 78, 20)
    knob(gx(94), gy(806), 32, 0.5, 'blue', 'width', 'silver', None, '#2563eb')
    klabel(sx, oy, 94, 870, 'PAN', False)
    readout(gx(94), gy(904), 'C', 70, 20)

def strip_tape(i):
    cfg = STRIPS[i]; sx = 500 + 364 * i; oy = 248
    strip_header_footer(i, cfg); strip_face_common(i, cfg); strip_display(i, cfg)
    gx = lambda x: sx + x; gy = lambda y: oy + y
    knob(gx(94), gy(471), 42, 0.40, 'red', 'tape', 'silver', ('0', '50', '100'), '#f59e0b')
    klabel(sx, oy, 94, 550, 'DRIVE', True, 18); readout(gx(94), gy(584), '40%', 84, 22)
    slider_block(oy, 630, 662, 684, 708, True, ox=sx)
    divider(gx(179), gy(740), 'FOCUS', True, gx(12), gx(346))
    toggle(gx(14), gx(344), gy(763), 32, 'FOCUS ON', True)
    knob(gx(94), gy(841), 32, 0.5, 'red', 'tape', 'silver', None, '#f59e0b')
    knob(gx(268), gy(841), 32, 0.5, 'red', 'tape', 'silver', None, '#f59e0b')
    klabel(sx, oy, 94, 903, 'FOCUS LO', True); klabel(sx, oy, 268, 903, 'FOCUS HI', True)
    readout(gx(94), gy(935), '200Hz', 84, 21); readout(gx(268), gy(935), '8.00k', 84, 21)
    divider(gx(179), gy(972), 'SPEED (IPS)', True, gx(12), gx(346))
    segs(gx(16), gx(340), gy(1004), 34, ['7.5', '15', '30'], 1, 'tape', 15.5)
    divider(gx(179), gy(1042), 'BIAS / TRIM', True, gx(12), gx(346))
    knob(gx(94), gy(1103), 32, 0.5, 'red', 'tape', 'silver', None, '#f59e0b')
    knob(gx(268), gy(1103), 32, 0.5, 'red', 'tape', 'silver', None, '#f59e0b')
    klabel(sx, oy, 94, 1164, 'TONE', True); klabel(sx, oy, 268, 1164, 'OUTPUT', True)

def strip_glue(i):
    cfg = STRIPS[i]; sx = 500 + 364 * i; oy = 248
    strip_header_footer(i, cfg); strip_face_common(i, cfg); strip_display(i, cfg)
    gx = lambda x: sx + x; gy = lambda y: oy + y
    knob(gx(94), gy(471), 42, 0.55, 'blue', 'glue', 'silver', ('-40', '-20', '0'), '#22c55e')
    klabel(sx, oy, 94, 550, 'THRESH', False, 18); readout(gx(94), gy(584), '-18.0dB', 96, 21)
    slider_block(oy, 630, 662, 684, 708, False, ox=sx)
    divider(gx(179), gy(740), 'FOCUS', False, gx(12), gx(346))
    toggle(gx(14), gx(344), gy(763), 32, 'FOCUS ON', False)
    knob(gx(94), gy(841), 32, 0.5, 'blue', 'glue', 'silver', None, '#22c55e')
    knob(gx(268), gy(841), 32, 0.5, 'blue', 'glue', 'silver', None, '#22c55e')
    klabel(sx, oy, 94, 903, 'FOCUS LO', False); klabel(sx, oy, 268, 903, 'FOCUS HI', False)
    readout(gx(94), gy(935), '200Hz', 84, 21); readout(gx(268), gy(935), '8.00k', 84, 21)
    divider(gx(179), gy(972), 'RATIO', False, gx(12), gx(346))
    segs(gx(16), gx(340), gy(1004), 34, ['2:1', '4:1', '10:1'], 1, 'glue', 15.5)
    divider(gx(179), gy(1042), 'ENVELOPE', False, gx(12), gx(346))
    knob(gx(94), gy(1113), 32, 0.45, 'dark', 'glue', 'brass', None, '#22c55e')
    knob(gx(268), gy(1113), 32, 0.5, 'red', 'glue', 'silver', None, '#22c55e')
    klabel(sx, oy, 94, 1174, 'ATTACK', False); klabel(sx, oy, 268, 1174, 'RELEASE', False)

def strip_pump(i):
    cfg = STRIPS[i]; sx = 500 + 364 * i; oy = 248
    strip_header_footer(i, cfg); strip_face_common(i, cfg); strip_display(i, cfg)
    gx = lambda x: sx + x; gy = lambda y: oy + y
    knob(gx(94), gy(435), 42, 0.58, 'teal', 'pump', 'silver', ('0', '50', '100'), '#5eead4')
    klabel(sx, oy, 94, 514, 'DEPTH', True, 18); readout(gx(94), gy(548), '58%', 84, 22)
    divider(gx(179), gy(584), 'SYNC RATE', True, gx(12), gx(346))
    segs(gx(16), gx(340), gy(612), 34, ['1/4', '1/2', '1 BAR'], 0, 'pump', 15.5)
    divider(gx(179), gy(646), 'CONTOUR', True, gx(12), gx(346))
    knob(gx(94), gy(708), 32, 0.55, 'teal', 'pump', 'silver', None, '#5eead4')
    knob(gx(268), gy(708), 32, 1.0, 'teal', 'pump', 'silver', None, '#5eead4')
    klabel(sx, oy, 94, 768, 'SHAPE', True); klabel(sx, oy, 268, 768, 'MIX', True)
    readout(gx(94), gy(800), '55%', 78, 20); readout(gx(268), gy(800), '100%', 86, 20)
    divider(gx(179), gy(836), 'FILTER', True, gx(12), gx(346))
    toggle(gx(14), gx(344), gy(862), 32, 'FILTER ON', True)
    knob(gx(94), gy(942), 32, 0.5, 'teal', 'pump', 'silver', None, '#5eead4')
    knob(gx(268), gy(942), 32, 0.8, 'teal', 'pump', 'silver', None, '#5eead4')
    klabel(sx, oy, 94, 1002, 'FILTER LOW', True); klabel(sx, oy, 268, 1002, 'FILTER HIGH', True)
    readout(gx(94), gy(1034), '80Hz', 78, 20); readout(gx(268), gy(1034), '18.0k', 84, 20)
    knob(gx(94), gy(1112), 32, 0.3, 'teal', 'pump', 'silver', None, '#5eead4')
    knob(gx(268), gy(1112), 32, 0.5, 'teal', 'pump', 'silver', None, '#5eead4')
    klabel(sx, oy, 94, 1172, 'RESONANCE', True, 17); klabel(sx, oy, 268, 1172, 'FILTER MIX', True, 17)

def strip_lofi(i):
    cfg = STRIPS[i]; sx = 500 + 364 * i; oy = 248
    strip_header_footer(i, cfg); strip_face_common(i, cfg); strip_display(i, cfg)
    gx = lambda x: sx + x; gy = lambda y: oy + y
    knob(gx(94), gy(471), 42, 0.42, 'ivory', 'lofi', 'ivory', ('0', '50', '100'), '#d9a514')
    klabel(sx, oy, 94, 550, 'WOBBLE', True, 18); readout(gx(94), gy(584), '42%', 84, 22)
    divider(gx(179), gy(620), 'NOISE / CRUSH', True, gx(12), gx(346))
    knob(gx(94), gy(683), 32, 0.22, 'ivory', 'lofi', 'ivory', None, '#d9a514')
    knob(gx(268), gy(683), 32, 0.35, 'ivory', 'lofi', 'ivory', None, '#d9a514')
    klabel(sx, oy, 94, 744, 'NOISE', True); klabel(sx, oy, 268, 744, 'BIT CRUSH', True)
    readout(gx(94), gy(776), '22%', 78, 20); readout(gx(268), gy(776), '12b', 74, 20)
    knob(gx(94), gy(853), 32, 0.6, 'ivory', 'lofi', 'ivory', None, '#d9a514')
    klabel(sx, oy, 94, 914, 'LOW-PASS', True)
    readout(gx(94), gy(946), '10.5k', 84, 20)

STRIP_BUILDERS = [strip_filter, strip_width, strip_tape, strip_glue, strip_pump, strip_lofi]

# ============================================================================ camera, lights, render
CAM_NAME = 'Camera_UI_Ortho'

def build_stage():
    # --- main orthographic camera (what the preview render uses)
    begin('UI Camera', COL['cams'])
    cd = bpy.data.cameras.new('Cam UI Ortho 3600x1600')
    cd.type = 'ORTHO'; cd.ortho_scale = 36.0; cd.clip_start = 0.1; cd.clip_end = 200.0
    cam = bpy.data.objects.new(CAM_NAME, cd); CTX['coll'].objects.link(cam)
    cam.parent = CTX['parent']
    cam.location = (L(1800), -L(800), 40.0)   # local to the group empty (which sits at design px 0,0)
    scene.camera = cam
    # --- secondary 3/4 camera for inspecting the depth (not used for the preview)
    cd2 = bpy.data.cameras.new('Cam Rack 3-4 Perspective')
    cd2.lens = 35.0; cd2.clip_start = 0.1; cd2.clip_end = 300.0
    cam2 = bpy.data.objects.new('Camera_Rack_Perspective', cd2); COL['cams'].objects.link(cam2)
    cam2.parent = CTX['parent']
    cam2.location = (L(1800) - 9.0, -L(800) - 14.0, 12.0)
    d = Vector((L(1800), -L(800), 0.0)) - cam2.location
    cam2.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()

    # --- studio lights (soft top-left key + right fill + bottom bounce)
    def add_area(name, loc, target, size, energy, color=(1.0, 1.0, 1.0)):
        ld = bpy.data.lights.new(name, 'AREA'); ld.shape = 'RECTANGLE'; ld.size = size; ld.size_y = size * 0.6
        ld.energy = energy; ld.color = color
        o = bpy.data.objects.new(name, ld); COL['lights'].objects.link(o)
        o.location = loc; d = Vector(target) - Vector(loc)
        o.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
        return o
    add_area('Light Key Softbox', (-7.5, 7.0, 13.0), (-5.0, 4.0, 0.0), 11.0, 520.0, (1.0, 0.97, 0.94))
    add_area('Light Fill Right', (10.0, 0.5, 12.0), (7.0, 0.0, 0.0), 14.0, 230.0, (0.93, 0.96, 1.0))
    add_area('Light Bottom Bounce', (0.0, -9.0, 9.0), (0.0, -5.0, 0.0), 14.0, 95.0, (1.0, 1.0, 1.0))

    # --- world
    w = bpy.data.worlds.new('World Dark Studio'); w.use_nodes = True
    bg = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND')
    bg.inputs['Color'].default_value = (0.018, 0.02, 0.026, 1.0); bg.inputs['Strength'].default_value = 0.35
    scene.world = w

def setup_render():
    try:
        scene.render.engine = 'CYCLES'
    except TypeError as ex:
        print('engine assign failed:', ex)
        scene.render.engine = [i.identifier for i in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items][-1]
    c = scene.cycles
    c.device = 'CPU'
    c.samples = SAMPLES
    c.use_adaptive_sampling = True; c.adaptive_threshold = 0.04
    c.use_denoising = True
    try: c.denoiser = 'OPENIMAGEDENOISE'
    except Exception: pass
    c.max_bounces = 4; c.diffuse_bounces = 2; c.glossy_bounces = 2; c.transmission_bounces = 1
    c.transparent_max_bounces = 2; c.volume_bounces = 0
    c.caustics_reflective = False; c.caustics_refractive = False
    c.sample_clamp_indirect = 4.0
    r = scene.render
    r.resolution_x = RES_X; r.resolution_y = RES_Y; r.resolution_percentage = 100
    r.film_transparent = False; r.use_persistent_data = True
    r.image_settings.file_format = 'PNG'; r.image_settings.color_mode = 'RGB'; r.image_settings.color_depth = '8'
    r.image_settings.compression = 25
    r.filepath = PREVIEW_PATH
    scene.view_settings.view_transform = 'Standard'
    try: scene.view_settings.look = 'None'
    except Exception: pass
    scene.view_settings.exposure = EXPOSURE; scene.view_settings.gamma = 1.0
    scene.display_settings.display_device = 'sRGB'
    scene.frame_set(1)

def main():
    t0 = time.time()
    load_fonts()
    build_materials(); build_materials_2(); build_materials_3()
    build_window()
    build_topbar()
    build_presets()
    build_browser()
    build_macro()
    build_rack_frame()
    for fn in STRIP_BUILDERS:
        fn(STRIP_BUILDERS.index(fn))
    build_stage()
    setup_render()
    # tidy: leave only the render camera selected-ish state, put cursor at origin
    scene.cursor.location = (0.0, 0.0, 0.0)
    print('[DRENCH] scene built in %.1fs: %d objects, %d materials' % (time.time() - t0, len(bpy.data.objects), len(bpy.data.materials)))
    os.makedirs(RES_DIR, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH)
    print('[DRENCH] saved', BLEND_PATH)
    if DO_RENDER:
        t1 = time.time()
        scene.render.filepath = PREVIEW_PATH
        bpy.ops.render.render(write_still=True)
        print('[DRENCH] rendered %dx%d @ %d spp in %.1fs -> %s' % (RES_X, RES_Y, SAMPLES, time.time() - t1, PREVIEW_PATH))

main()
