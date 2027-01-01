"""
drench_common.py - shared pieces for the DRENCH realistic-UI render scripts.
Works in Blender 3.6+/4.x/5.x (GUI, `blender -b -P`, or `pip install bpy`).
"""
import bpy, bmesh, math, os

FONT_CANDIDATES = [
    '/usr/share/fonts/opentype/inter/Inter-SemiBold.otf',
    'C:/Windows/Fonts/segoeuib.ttf', 'C:/Windows/Fonts/arialbd.ttf',
    '/System/Library/Fonts/Helvetica.ttc',
]
S = {}          # shared state: scene, font
M = {}          # materials

# knob colourways. Names match the knob-render-* ids already used by DrenchVMR.html
VARIANTS = {
    #            skirt rgb,            skirt metal, skirt rough, cap rgb,            cap metal, pointer rgb
    'graphite': ((0.012, 0.012, 0.014), 0.0, 0.38, (0.86, 0.87, 0.88), 1.0, (0.92, 0.90, 0.82)),
    'silver':   ((0.62, 0.63, 0.65),    1.0, 0.36, (0.80, 0.81, 0.83), 1.0, (0.02, 0.02, 0.025)),
    'brass':    ((0.012, 0.012, 0.014), 0.0, 0.38, (0.90, 0.64, 0.24), 1.0, (0.92, 0.90, 0.82)),
    'blue':     ((0.010, 0.060, 0.30),  0.0, 0.30, (0.86, 0.87, 0.88), 1.0, (0.95, 0.95, 0.95)),
    'teal':     ((0.010, 0.30, 0.27),   0.0, 0.30, (0.86, 0.87, 0.88), 1.0, (0.95, 0.95, 0.95)),
    'red':      ((0.36, 0.020, 0.020),  0.0, 0.30, (0.86, 0.87, 0.88), 1.0, (0.95, 0.95, 0.95)),
    'ivory':    ((0.46, 0.42, 0.30),    0.0, 0.36, (0.56, 0.52, 0.40), 0.0, (0.03, 0.03, 0.035)),
}


# ---------------------------------------------------------------- setup
def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    S['scene'] = bpy.context.scene
    S['font'] = None
    for p in FONT_CANDIDATES:
        if os.path.exists(p):
            S['font'] = bpy.data.fonts.load(p); break
    M.clear()
    return S['scene']


def _set(bs, name, val):
    if name in bs.inputs:
        bs.inputs[name].default_value = val


def pbr(name, color, metallic=0.0, rough=0.5, **kw):
    m = bpy.data.materials.new(name); m.use_nodes = True
    bs = m.node_tree.nodes['Principled BSDF']
    _set(bs, 'Base Color', (*color, 1)); _set(bs, 'Metallic', metallic); _set(bs, 'Roughness', rough)
    for k, v in kw.items(): _set(bs, k.replace('_', ' '), v)
    return m


def add_bump(mat, kind, strength, scale, mapping=(1, 1, 1), dist=0.02, detail=6.0):
    nt = mat.node_tree; bs = nt.nodes['Principled BSDF']
    tc = nt.nodes.new('ShaderNodeTexCoord')
    if kind == 'rings':       # concentric machined grooves (turned aluminium)
        tex = nt.nodes.new('ShaderNodeTexWave'); tex.wave_type = 'RINGS'; tex.rings_direction = 'Z'
        tex.wave_profile = 'SAW'
        tex.inputs['Scale'].default_value = scale; tex.inputs['Distortion'].default_value = 0.0
        tex.inputs['Detail'].default_value = 0.0
        nt.links.new(tc.outputs['Object'], tex.inputs['Vector'])
    else:
        mp = nt.nodes.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value = mapping
        nt.links.new(tc.outputs['Object'], mp.inputs['Vector'])
        tex = nt.nodes.new('ShaderNodeTexNoise'); tex.inputs['Scale'].default_value = scale
        tex.inputs['Detail'].default_value = detail
        nt.links.new(mp.outputs['Vector'], tex.inputs['Vector'])
    bp = nt.nodes.new('ShaderNodeBump'); bp.inputs['Strength'].default_value = strength
    bp.inputs['Distance'].default_value = dist
    nt.links.new(tex.outputs['Fac'], bp.inputs['Height']); nt.links.new(bp.outputs['Normal'], bs.inputs['Normal'])


def radial_aniso(mat, amount=0.75):
    """Spun-metal look: anisotropic highlight following concentric rings."""
    nt = mat.node_tree; bs = nt.nodes['Principled BSDF']
    _set(bs, 'Anisotropic', amount)
    tg = nt.nodes.new('ShaderNodeTangent'); tg.direction_type = 'RADIAL'; tg.axis = 'Z'
    if 'Tangent' in bs.inputs: nt.links.new(tg.outputs['Tangent'], bs.inputs['Tangent'])


def emissive(name, color, strength):
    m = bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree; nt.nodes.clear()
    em = nt.nodes.new('ShaderNodeEmission'); em.inputs['Color'].default_value = (*color, 1)
    em.inputs['Strength'].default_value = strength
    o = nt.nodes.new('ShaderNodeOutputMaterial'); nt.links.new(em.outputs[0], o.inputs[0])
    return m


def glow_disc_mat(name, color, strength):
    """Soft radial halo (emission, alpha falls off with radius) for LEDs."""
    m = bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree; nt.nodes.clear()
    tc = nt.nodes.new('ShaderNodeTexCoord'); g = nt.nodes.new('ShaderNodeTexGradient'); g.gradient_type = 'SPHERICAL'
    mp = nt.nodes.new('ShaderNodeMapping'); mp.inputs['Location'].default_value = (-0.5, -0.5, 0)
    mp.vector_type = 'POINT'
    cr = nt.nodes.new('ShaderNodeValToRGB')
    cr.color_ramp.elements[0].position = 0.5; cr.color_ramp.elements[0].color = (0, 0, 0, 1)
    cr.color_ramp.elements[1].position = 1.0; cr.color_ramp.elements[1].color = (1, 1, 1, 1)
    em = nt.nodes.new('ShaderNodeEmission'); em.inputs['Color'].default_value = (*color, 1); em.inputs['Strength'].default_value = strength
    tr = nt.nodes.new('ShaderNodeBsdfTransparent'); mix = nt.nodes.new('ShaderNodeMixShader')
    o = nt.nodes.new('ShaderNodeOutputMaterial')
    nt.links.new(tc.outputs['UV'], mp.inputs['Vector']); nt.links.new(mp.outputs['Vector'], g.inputs['Vector'])
    nt.links.new(g.outputs['Fac'], cr.inputs['Fac'])
    nt.links.new(cr.outputs['Color'], mix.inputs['Fac'])      # white (centre) -> emission? ramp inverted below
    nt.links.new(tr.outputs[0], mix.inputs[1]); nt.links.new(em.outputs[0], mix.inputs[2])
    nt.links.new(mix.outputs[0], o.inputs[0])
    return m


def init_materials():
    M['panel'] = pbr('Panel powdercoat', (0.016, 0.024, 0.034), 0.15, 0.45)
    add_bump(M['panel'], 'noise', 0.35, 60, (1, 1, 1), 0.004)
    M['strip'] = pbr('Brushed aluminium', (0.36, 0.37, 0.39), 1.0, 0.50, Anisotropic=0.6)
    add_bump(M['strip'], 'noise', 0.45, 3, (4, 700, 1), 0.003)
    M['rubber'] = pbr('Rubber', (0.006, 0.006, 0.008), 0.0, 0.7)
    M['paint'] = pbr('Ivory print', (0.86, 0.84, 0.76), 0.0, 0.55)
    M['print_dk'] = pbr('Dark print', (0.02, 0.025, 0.03), 0.0, 0.5)
    M['screw'] = pbr('Screw steel', (0.55, 0.56, 0.58), 1.0, 0.33)
    M['slot'] = pbr('Screw slot', (0.01, 0.01, 0.012), 0.0, 0.6)
    M['glass'] = pbr('Display glass', (0.003, 0.010, 0.014), 0.0, 0.05, Coat_Weight=1.0, Coat_Roughness=0.02)
    M['bezel'] = pbr('Bezel', (0.015, 0.016, 0.019), 0.3, 0.25)
    M['btn'] = pbr('Button cap', (0.05, 0.055, 0.065), 0.0, 0.3, Coat_Weight=0.4)
    M['btn_on'] = pbr('Button cap lit', (0.06, 0.20, 0.26), 0.0, 0.3, Coat_Weight=0.4)
    M['teal'] = emissive('Teal glow', (0.15, 0.85, 1.0), 9.0)
    M['teal_dim'] = emissive('Teal grid', (0.05, 0.30, 0.38), 1.2)
    M['amber'] = emissive('Amber LCD', (1.0, 0.62, 0.12), 7.0)
    M['led'] = emissive('LED on', (0.2, 1.0, 0.7), 22.0)
    M['led_lens'] = pbr('LED lens', (0.02, 0.35, 0.22), 0.0, 0.08, Coat_Weight=1.0, Coat_Roughness=0.03)
    M['neutral'] = pbr('Neutral shading base', (0.18, 0.18, 0.18), 0.0, 0.5)
    add_bump(M['neutral'], 'noise', 0.25, 110, (1, 1, 1), 0.003)
    M['neutral_brushed'] = pbr('Neutral brushed', (0.18, 0.18, 0.18), 0.0, 0.5)
    add_bump(M['neutral_brushed'], 'noise', 0.9, 3, (4, 900, 1), 0.004)


def knob_mats(variant):
    sk, sk_m, sk_r, cp, cp_m, pt = VARIANTS[variant]
    skirt = pbr('Skirt ' + variant, sk, sk_m, sk_r, Coat_Weight=0.0, Specular_IOR_Level=0.25 if not sk_m else 0.5)
    cap = pbr('Cap ' + variant, cp, cp_m, 0.24 if cp_m else 0.34, Anisotropic=0.0)
    if cp_m:
        add_bump(cap, 'rings', 0.22, 160, dist=0.004); radial_aniso(cap, 0.8)
    if sk_m:
        radial_aniso(skirt, 0.55)
    pointer = pbr('Pointer ' + variant, pt, 0.0, 0.5)
    return skirt, cap, pointer


# ---------------------------------------------------------------- geometry helpers
def _smooth(angle=0.6):
    try: bpy.ops.object.shade_smooth_by_angle(angle=angle)
    except Exception: bpy.ops.object.shade_smooth()


def box(name, x, y, z, w, h, d, mat, bevel=0.0, parent=None, seg=3):
    bpy.ops.mesh.primitive_cube_add(size=1, location=(x, y, z)); o = bpy.context.object
    o.name = name; o.scale = (w, h, d)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    o.data.materials.append(mat)
    if bevel:
        b = o.modifiers.new('Bevel', 'BEVEL'); b.width = bevel; b.segments = seg; b.limit_method = 'ANGLE'
    _smooth()
    if parent: o.parent = parent
    return o


def cyl(name, x, y, z, r, d, mat, bevel=0.0, parent=None, verts=64, seg=4):
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=d, location=(x, y, z)); o = bpy.context.object
    o.name = name; o.data.materials.append(mat)
    if bevel:
        b = o.modifiers.new('Bevel', 'BEVEL'); b.width = bevel; b.segments = seg; b.limit_method = 'ANGLE'
    _smooth()
    if parent: o.parent = parent
    return o


def knurled(name, r, depth, teeth, mat, parent, depth_frac=0.955, bevel=0.012):
    bm = bmesh.new(); pts = []
    for i in range(teeth * 2):
        a = math.pi * i / teeth; rr = r if i % 2 == 0 else r * depth_frac
        pts.append(bm.verts.new((math.cos(a) * rr, math.sin(a) * rr, -depth / 2)))
    f = bm.faces.new(pts)
    ext = bmesh.ops.extrude_face_region(bm, geom=[f])
    vs = [v for v in ext['geom'] if isinstance(v, bmesh.types.BMVert)]
    bmesh.ops.translate(bm, vec=(0, 0, depth), verts=vs)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me); S['scene'].collection.objects.link(o)
    o.data.materials.append(mat)
    bv = o.modifiers.new('Bevel', 'BEVEL'); bv.width = bevel; bv.segments = 3
    o.parent = parent
    bpy.context.view_layer.objects.active = o; o.select_set(True); _smooth(0.9)
    return o


def text(body, x, y, size, mat, parent=None, align='CENTER', z=0.004, extrude=0.002, name=None):
    c = bpy.data.curves.new(name or 'txt', 'FONT'); c.body = body; c.size = size
    c.align_x = align; c.align_y = 'CENTER'; c.extrude = extrude
    if S.get('font'): c.font = S['font']
    o = bpy.data.objects.new(name or ('T ' + body), c); S['scene'].collection.objects.link(o)
    o.location = (x, y, z); o.data.materials.append(mat)
    if parent: o.parent = parent
    return o


def screw(x, y, angle_deg, r=0.085, parent=None):
    e = bpy.data.objects.new('screw', None); S['scene'].collection.objects.link(e); e.location = (x, y, 0)
    s = r / 0.085
    cyl('Screw head', 0, 0, 0.018 * s, 0.085 * s, 0.036 * s, M['screw'], 0.012 * s, e, 40)
    cyl('Screw ring', 0, 0, 0.004 * s, 0.105 * s, 0.008 * s, M['rubber'], 0.0, e, 40)
    box('Slot A', 0, 0, 0.034 * s, 0.12 * s, 0.018 * s, 0.01, M['slot'], 0, e)
    box('Slot B', 0, 0, 0.034 * s, 0.018 * s, 0.12 * s, 0.01, M['slot'], 0, e)
    e.rotation_euler[2] = math.radians(angle_deg)
    return e


def build_knob(x, y, r, variant, value=0.5, collar=True):
    """Machined knob. Skirt: knurled. Cap: turned aluminium. White pointer runs across the skirt's top ring.
    Returns the parent empty; rotate its Z (CW) to turn the knob."""
    sc = S['scene']
    e = bpy.data.objects.new('Knob ' + variant, None); sc.collection.objects.link(e); e.location = (x, y, 0)
    skirt_m, cap_m, ptr_m = knob_mats(variant)
    if collar:
        cyl('Collar', 0, 0, 0.012, r * 1.22, 0.024, M['rubber'], 0.01, e, 64)
    H = r * 0.88
    sk = knurled('Skirt', r, H, 60, skirt_m, e); sk.location = (0, 0, 0.024 + H / 2)
    top = 0.024 + H
    cyl('Cap', 0, 0, top + r * 0.09, r * 0.70, r * 0.18, cap_m, r * 0.07, e, 96, 6)
    cyl('Cap dish', 0, 0, top + r * 0.185, r * 0.52, r * 0.02, cap_m, r * 0.015, e, 96)
    # pointer on skirt top ring: from cap edge toward rim
    p_len = r * 0.20; p_mid = r * (0.70 + 0.96) / 2 + 0.0
    box('Pointer', 0, p_mid, top + 0.004, r * 0.10, p_len, 0.010, ptr_m, 0.003, e)
    e.rotation_euler[2] = -math.radians(-135 + 270 * value)
    return e


# ---------------------------------------------------------------- lighting
def softbox(name, loc, size, rot, strength, band=False):
    bpy.ops.mesh.primitive_plane_add(size=1, location=loc); o = bpy.context.object; o.name = name
    o.scale = size; o.rotation_euler = rot
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    em = nt.nodes.new('ShaderNodeEmission'); em.inputs['Strength'].default_value = strength
    out = nt.nodes.new('ShaderNodeOutputMaterial'); nt.links.new(em.outputs[0], out.inputs[0])
    tc = nt.nodes.new('ShaderNodeTexCoord'); g = nt.nodes.new('ShaderNodeTexGradient')
    cr = nt.nodes.new('ShaderNodeValToRGB')
    if band:     # diagonal glare band, so flat glossy parts show a realistic streak instead of a white-out
        sub = nt.nodes.new('ShaderNodeVectorMath'); sub.operation = 'SUBTRACT'; sub.inputs[1].default_value = (0.5, 0.5, 0)
        mp = nt.nodes.new('ShaderNodeMapping'); mp.inputs['Rotation'].default_value = (0, 0, math.radians(38))
        mp.inputs['Location'].default_value = (0.5, 0.5, 0)
        nt.links.new(tc.outputs['UV'], sub.inputs[0]); nt.links.new(sub.outputs[0], mp.inputs['Vector'])
        nt.links.new(mp.outputs['Vector'], g.inputs['Vector'])
        E = cr.color_ramp.elements
        E[0].position = 0.0; E[0].color = (0.015, 0.015, 0.02, 1)
        E[1].position = 1.0; E[1].color = (0.02, 0.02, 0.025, 1)
        for pos, c in ((0.50, 0.02), (0.64, 1.0), (0.78, 0.04)):
            e = E.new(pos); e.color = (c, c, c * 1.02, 1)
    else:
        nt.links.new(tc.outputs['UV'], g.inputs['Vector'])
        cr.color_ramp.elements[0].color = (0.04, 0.04, 0.05, 1); cr.color_ramp.elements[1].color = (1, 1, 1, 1)
    nt.links.new(g.outputs['Fac'], cr.inputs['Fac']); nt.links.new(cr.outputs['Color'], em.inputs['Color'])
    o.data.materials.append(m)
    o.visible_camera = False; o.visible_shadow = False
    return o


def rig(scale=1.0, center=(0, 0)):
    """Studio rig used for every DRENCH render so all sprites share one light direction (key from upper-left)."""
    sc = S['scene']
    world = bpy.data.worlds.new('World'); sc.world = world; world.use_nodes = True
    bg = world.node_tree.nodes['Background']
    bg.inputs['Color'].default_value = (0.05, 0.055, 0.065, 1); bg.inputs['Strength'].default_value = 0.4
    cx, cy = center
    softbox('Top softbox', (cx - 1.5 * scale, cy + 3.0 * scale, 9.0 * scale), (9 * scale, 16 * scale, 1), (0, 0, 0), 3.2, band=True)
    softbox('Left strip', (cx - 5.0 * scale, cy, 3.0 * scale), (2.0 * scale, 12 * scale, 1), (0, math.radians(-65), 0), 3.5)
    softbox('Right strip', (cx + 5.0 * scale, cy - scale, 3.0 * scale), (1.2 * scale, 12 * scale, 1), (0, math.radians(65), 0), 3.0)
    bpy.ops.object.light_add(type='AREA', location=(cx - 3.2 * scale, cy + 4.2 * scale, 7.0 * scale)); key = bpy.context.object
    key.data.energy = 900 * scale * scale; key.data.size = 3.0 * scale
    key.rotation_euler = (math.radians(-28), math.radians(-24), 0); key.data.use_shadow = True


def render_setup(w, h, ortho, samples, out, center=(0, 0), transparent=False, denoise=True):
    sc = S['scene']
    bpy.ops.object.camera_add(location=(center[0], center[1], 20)); cam = bpy.context.object
    cam.data.type = 'ORTHO'; cam.data.ortho_scale = ortho; sc.camera = cam
    sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = samples
    sc.cycles.use_denoising = denoise
    try: sc.cycles.denoiser = 'OPENIMAGEDENOISE'
    except Exception: pass
    sc.cycles.max_bounces = 4; sc.cycles.glossy_bounces = 4; sc.cycles.transmission_bounces = 1; sc.cycles.diffuse_bounces = 2; sc.cycles.caustics_reflective = False; sc.cycles.caustics_refractive = False; sc.cycles.use_adaptive_sampling = True
    sc.render.resolution_x = w; sc.render.resolution_y = h; sc.render.resolution_percentage = 100
    sc.render.film_transparent = transparent
    sc.view_settings.view_transform = 'Standard'
    sc.render.image_settings.file_format = 'PNG'; sc.render.image_settings.color_mode = 'RGBA'
    sc.render.filepath = out
    sc.render.use_persistent_data = True
    sc.cycles.use_denoising = denoise
    return cam
