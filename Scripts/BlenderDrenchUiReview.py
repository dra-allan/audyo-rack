import bpy, math, os
from mathutils import Vector

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
OUT = os.path.join(ROOT, 'Resources')
BLEND = os.path.join(OUT, 'DRENCH_UI_Review.blend')
PREVIEW = os.path.join(OUT, 'DRENCH_UI_Review.png')

modules = [
('FILTER','HP / LP FILTER','EQ',['LOW CUT','HIGH CUT','AIR / TILT']),
('MOVEMENT','BBD CHORUS','MOD',['DEPTH / MIX','RATE','DETUNE']),
('SPACE','DELAY + REV','SPACE',['MIX','FEEDBACK','DECAY']),
('WIDTH','M/S IMAGER','OUT',['WIDTH','GAIN','ROTATION']),
('UNDERWATER','LPF SWEEP','MOD',['DEPTH','RES (Q)','DRIVE']),
('OUTPUT','MASTER VU','OUT',['THRESHOLD','RELEASE','TRIM']),
('TAPE DRIVE','SATURATION','DYN',['DRIVE','TONE','OUTPUT']),
('VOCAL COMP','VOCAL DYNAMICS','DYN',['GATE','OUTPUT','COMP']),
('PUMP','SIDECHAIN','DYN',['DEPTH','SHAPE','MIX']),
('LO-FI DRIFT','TAPE AGE','MOD',['WOBBLE','NOISE','BIT CRUSH']),
('AUTO-PAN','STEREO PAN','MOD',['DEPTH','PHASE','SMOOTH']),
('INPUT','GAIN / POLARITY','STRIP',['GAIN','PAN','PHASE']),
('EQ','6-BAND PARAMETRIC','EQ',['OUTPUT','HP FREQ','LS FREQ']),
('COMP','PEAK / RMS','DYN',['INPUT','THRESH','RATIO']),
('GATE','NOISE REDUCTION / GATE','DYN',['REDUCTION','THRESH','RANGE']),
('TRANSIENT','ATTACK / SUSTAIN','DYN',['ATTACK','SUSTAIN','TARGET']),
('DE-ESSER','SIBILANCE','DYN',['THRESH','FREQ','RATIO']),
('VOCAL RIDER','AUTO FADER','DYN',['TARGET','RANGE','SPEED']),
('TRACKSPACER','DYNAMIC CARVE','DYN',['AMOUNT','RANGE','ATTACK']),
('C6 MULTIBAND','4-BAND C6','DYN',['XOVER 1','XOVER 2','LOW TH']),
('SILK VOCAL','RESONANCE','EQ',['DEPTH','LOW','HIGH']),
('VOICENTRIC','GREG WELLS','STRIP',['INTENSITY','TONE','DOUBLER']),
('DELAY','TEMPO ECHO','SPACE',['TIME L','TIME R','BPM']),
('REVERB','STEREO ROOM','SPACE',['DECAY','PRE DELAY','DAMPING']),
('RS 56','PASSIVE EQ','EQ',['A BASS','A TREBLE','A TOP']),
('MEQ 5','PASSIVE MIDRANGE EQ','EQ',['LOW BOOST','DIP','HIGH BOOST']),
('MIX BUS','TONE AND BUS DYNAMICS','DYN',['INPUT','BASS','GLUE']),
('MASTER CHAIN','MASTERING DYNAMICS','MASTER',['INPUT','CHARACTER','LIMIT']),
('DRUM BUTTER','DRUM PROCESSING','TEXTURE',['BOOM','SHACK','SPACE']),
('LOUDNESS METER','LOUDNESS ANALYSIS','METER',['TARGET','PEAK','BANDWIDTH']),
('PITCH CORRECTION','REAL-TIME PITCH','PITCH',['SPEED','TRANSITION','AMOUNT']),
]
assert len(modules) == 31

# Clean scene data while preserving no external dependencies.
bpy.ops.object.select_all(action='SELECT'); bpy.ops.object.delete(use_global=False)
for datablocks in (bpy.data.meshes, bpy.data.curves, bpy.data.materials, bpy.data.cameras, bpy.data.lights):
    for d in list(datablocks):
        if d.users == 0: datablocks.remove(d)

palette = {
 'EQ':(0.13,0.64,0.75,1), 'MOD':(0.20,0.72,0.52,1), 'SPACE':(0.45,0.48,0.88,1),
 'OUT':(0.88,0.61,0.22,1), 'DYN':(0.90,0.35,0.27,1), 'STRIP':(0.73,0.48,0.76,1),
 'MASTER':(0.94,0.70,0.24,1), 'TEXTURE':(0.78,0.42,0.23,1), 'METER':(0.22,0.73,0.63,1), 'PITCH':(0.36,0.63,0.91,1)
}
def mat(name, color, metallic=0.0, rough=0.65):
    m=bpy.data.materials.new(name); m.diffuse_color=color; m.use_nodes=True
    bs=m.node_tree.nodes.get('Principled BSDF'); bs.inputs['Base Color'].default_value=color; bs.inputs['Metallic'].default_value=metallic; bs.inputs['Roughness'].default_value=rough
    return m
M_BG=mat('01 | Warm graphite',(.035,.047,.061,1)); M_PANEL=mat('02 | Rack charcoal',(.075,.091,.105,1)); M_FACE=mat('03 | Faceplate',(.115,.135,.148,1)); M_INSET=mat('04 | Recess',(.025,.034,.040,1)); M_TEXT=mat('05 | Soft ivory',(.88,.91,.89,1)); M_MUTED=mat('06 | Muted text',(.45,.53,.55,1)); M_KNOB=mat('07 | Graphite knobs',(.18,.22,.23,1),.22); M_WHITE=mat('08 | Highlight',(.97,.93,.80,1));
def accent(cat): return mat('Accent | '+cat,palette.get(cat,(.3,.7,.8,1)),.18)

def box(name,x,y,w,h,material,z=0.0,depth=.14):
    bpy.ops.mesh.primitive_cube_add(size=1, location=(x,y,z)); o=bpy.context.object; o.name=name; o.dimensions=(w,h,depth); bpy.ops.object.transform_apply(location=False,rotation=False,scale=True); o.data.materials.append(material); return o

def text_obj(body,x,y,size,material=M_TEXT,name=None,align='LEFT'):
    c=bpy.data.curves.new(name or 'Label','FONT'); c.body=body; c.size=size; c.extrude=0.001; c.align_x=align
    o=bpy.data.objects.new(name or ('Text | '+body),c); bpy.context.collection.objects.link(o); o.location=(x,y,.17); o.data.materials.append(material); return o

def knob(x,y,r=.16,ac=None,label=None):
    bpy.ops.mesh.primitive_cylinder_add(vertices=40, radius=r, depth=.09, location=(x,y,.23)); o=bpy.context.object; o.name='Control | '+(label or 'Knob'); o.data.materials.append(M_KNOB)
    # bright indicator line as a small rectangular tick
    a=ac or M_WHITE
    ang=math.radians(42)
    box('Control marker',x+math.cos(ang)*r*.64,y+math.sin(ang)*r*.64,.022,.075,a,.29,.025)
    bpy.ops.mesh.primitive_torus_add(major_radius=r*.84,minor_radius=.014,major_segments=40,minor_segments=8,location=(x,y,.285)); bpy.context.object.name='Control ring'; bpy.context.object.data.materials.append(a)
    if label: text_obj(label,x,y-r-.20,.105,M_MUTED,align='CENTER')

def display(x,y,w,h,lines,ac):
    box('Display well',x,y,w,h,M_INSET,.15,.05)
    box('Display accent bar',x-w*.43,y+h*.30,w*.12,.035,ac,.19,.025)
    for i,line in enumerate(lines[:2]): text_obj(line,x-w*.40,y+h*.13-i*.19,.115,M_TEXT if i==0 else M_MUTED)
    # waveform / meter motif
    for i in range(9):
        hh=.08+((i*17)%7)*.018
        box('Display meter',x-w*.38+i*w*.085,y-h*.25,w*.035,hh,ac,.20,.02)

def module_card(item,x,y,w=3.25,h=1.65,scale=1.0):
    title,sub,cat,controls=item; ac=accent(cat)
    box('Module | '+title,x,y,w,h,M_FACE,.05,.16)
    box('Accent rail | '+title,x-w/2+.055,y,.11,h,ac,.15,.04)
    box('Header line | '+title,x,y+h*.42,w-.18,.025,ac,.15,.025)
    text_obj(title,x-w/2+.20,y+h*.22,.20,M_TEXT,name='Module title | '+title)
    text_obj(sub,x-w/2+.20,y+h*.07,.105,M_MUTED,name='Module descriptor | '+title)
    count=len(controls)
    if count <= 3:
        for i,c in enumerate(controls):
            xx=x-w/2+.56+i*(w-.92)/max(1,count-1)
            knob(xx,y-h*.16,.17,ac,c)
    else:
        display(x-w*.20,y-h*.18,.82,.55,[cat+' / ACTIVE',sub],ac)
        for i,c in enumerate(controls[:3]): knob(x+w*.30+i*.48,y-h*.12,.13,ac,c)
    # status dot
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16,ring_count=8,radius=.045,location=(x+w/2-.20,y+h*.30,.21)); bpy.context.object.name='Enabled LED'; bpy.context.object.data.materials.append(ac)
    return ac

def scene_setup(name, width, height, ortho, center=(0,0), resolution=(1800,1100)):
    scene=bpy.data.scenes.new(name) if name not in bpy.data.scenes else bpy.data.scenes[name]
    # link all objects in current collection to the new scene via shared master collection
    scene.collection.children.link(bpy.data.collections.get(name+'_Collection') or bpy.data.collections.new(name+'_Collection'))
    cam_data=bpy.data.cameras.new(name+' Camera'); cam=bpy.data.objects.new(name+' Camera',cam_data); scene.collection.objects.link(cam); cam.location=(center[0],center[1],25); cam.rotation_euler=(0,0,0); cam_data.type='ORTHO'; cam_data.ortho_scale=ortho; scene.camera=cam
    scene.render.engine='CYCLES'; scene.cycles.samples=12; scene.render.resolution_x=resolution[0]; scene.render.resolution_y=resolution[1]; scene.render.resolution_percentage=100
    scene.render.image_settings.file_format='PNG'; scene.world.color=(.08,.08,.08)
    return scene

# Build objects into named collections. Avoid confusing scene switching: scene membership uses same scene collection.
def use_collection(name):
    col=bpy.data.collections.new(name); bpy.context.scene.collection.children.link(col); bpy.context.view_layer.active_layer_collection=bpy.context.view_layer.layer_collection.children[col.name]; return col

# Main interface concept, sized like a desktop plugin window.
scene=bpy.context.scene; scene.name='01 — Full Plugin'
use_collection('01 | FULL PLUGIN WINDOW')
box('Window background',0,0,16.8,9.6,M_BG,-.2,.18)
box('Top bar',0,4.16,16.5,.72,M_PANEL,.02,.12)
text_obj('AUDYO MACHINE',-7.95,4.13,.24,M_WHITE)
text_obj('DRENCH  /  MODULAR AUDIO RACK',-5.30,4.15,.17,M_TEXT)
text_obj('PRESETS     A/B     SETTINGS',5.42,4.15,.13,M_MUTED)
# left module browser
box('Module browser',-6.27,-.10,3.38,7.55,M_PANEL,.01,.12)
text_obj('MODULE LIBRARY',-7.73,3.38,.19,M_TEXT)
text_obj('31 PROCESSORS  /  DRAG TO RACK',-7.73,3.05,.115,M_MUTED)
for i,item in enumerate(modules[:10]):
    yy=2.58-i*.48; ac=accent(item[2]); box('Browser row '+item[0],-6.25,yy,2.88,.38,M_FACE,.11,.06); box('Browser marker '+item[0],-7.61,yy,.055,.28,ac,.18,.02); text_obj(item[0],-7.46,yy-.045,.14,M_TEXT); text_obj(item[2],-5.20,yy-.035,.095,M_MUTED,align='RIGHT')
text_obj('+ SHOW ALL MODULES',-7.45,-2.55,.115,M_MUTED)
text_obj('DRAG A PROCESSOR TO ADD',-7.45,-2.89,.095,M_MUTED)
# rack panel / sample slot cards
box('Main rack field',2.12,-.12,13.1,7.55,M_PANEL,.01,.12)
text_obj('SIGNAL CHAIN',-4.02,3.38,.19,M_TEXT)
text_obj('8 ACTIVE SLOTS  /  STEREO',2.70,3.40,.12,M_MUTED)
rack_items=[modules[i] for i in [11,0,12,13,6,1,22,5]]
for i,item in enumerate(rack_items):
    row=i//4; column=i%4
    module_card(item,-2.95+column*2.72,1.45-row*2.35,2.42,2.05)
# master output area
box('Master output panel',2.12,-3.05,12.25,1.35,M_FACE,.09,.10)
text_obj('MASTER',-3.65,-2.82,.16,M_TEXT)
for i,label in enumerate(['INPUT','OUTPUT','WIDTH']): knob(-2.20+i*1.16,-3.18,.18,accent('OUT'),label)
display(.10,-3.06,1.7,.78,['OUTPUT / -0.3 dB','PEAK HOLD'],accent('OUT'))
# vertical output meters
for i in range(2):
    xx=1.80+i*.24
    for j in range(9): box('Output meter segment',xx,-3.38+j*.09,.13,.065,accent('METER') if j<6 else accent('DYN'),.22,.025)
text_obj('L',1.80,-3.66,.09,M_MUTED,align='CENTER'); text_obj('R',2.04,-3.66,.09,M_MUTED,align='CENTER')
text_obj('Transport / host sync     •     48 kHz     •     STEREO',3.30,-2.93,.14,M_MUTED)
text_obj('VISUAL DESIGN REVIEW  /  CONCEPT A',3.30,-3.24,.12,M_TEXT)
# Camera / render for full window
cam_data=bpy.data.cameras.new('Full Plugin Camera'); cam=bpy.data.objects.new('Full Plugin Camera',cam_data); scene.collection.objects.link(cam); cam.location=(0,0,25); cam_data.type='ORTHO'; cam_data.ortho_scale=18.0; scene.camera=cam
scene.render.engine='CYCLES'; scene.cycles.samples=8; scene.render.resolution_x=1800; scene.render.resolution_y=1030; scene.render.resolution_percentage=100; scene.render.image_settings.file_format='PNG'; scene.world.color=(.08,.08,.08)
scene.render.filepath=PREVIEW

# Gallery: one editable panel for every module with full labels and three distinct controls.
gallery=bpy.data.scenes.new('02 — All 31 Modules'); col=bpy.data.collections.new('02 | ALL 31 MODULE FACEPLATES'); gallery.collection.children.link(col)
# put gallery contents in this collection via context override after setting current scene
bpy.context.window.scene=gallery
bpy.context.view_layer.active_layer_collection=bpy.context.view_layer.layer_collection.children[col.name]
box('Gallery background',0,0,19.0,16.9,M_BG,-.25,.2)
text_obj('DRENCH  /  COMPLETE MODULE LIBRARY',-8.9,7.85,.28,M_WHITE)
text_obj('31 INDEPENDENT FACEPLATES  •  EDITABLE CONTROLS  •  REVIEW BEFORE APPLICATION',-8.88,7.48,.13,M_MUTED)
cols=4; cw=4.25; ch=1.72; gapx=.22; gapy=.18; startx=-6.52; starty=6.25
for i,item in enumerate(modules):
    row=i//cols; c=i%cols; x=startx+c*(cw+gapx); y=starty-row*(ch+gapy)
    module_card(item,x,y,cw,ch)
# gallery camera
cam_data=bpy.data.cameras.new('Module Gallery Camera'); cam=bpy.data.objects.new('Module Gallery Camera',cam_data); gallery.collection.objects.link(cam); cam.location=(0,-.12,26); cam_data.type='ORTHO'; cam_data.ortho_scale=20.0; gallery.camera=cam
gallery.render.engine='CYCLES'; gallery.cycles.samples=8; gallery.render.resolution_x=2000; gallery.render.resolution_y=1800; gallery.render.resolution_percentage=100; gallery.render.image_settings.file_format='PNG'; gallery.world=bpy.data.worlds.new('Gallery World'); gallery.world.color=(.08,.08,.08)
gallery.render.filepath=os.path.join(OUT,'DRENCH_Module_Gallery.png')

# Soft, even top lighting keeps all faceplate labels readable in rendered previews.
def add_soft_light(target_scene, name):
    data=bpy.data.lights.new(name, type='AREA'); data.energy=5200; data.shape='DISK'; data.size=18
    light=bpy.data.objects.new(name, data); target_scene.collection.objects.link(light); light.location=(0,0,12); light.rotation_euler=(0,0,0)
add_soft_light(scene,'Full window softbox')
add_soft_light(gallery,'Gallery softbox')
scene.cycles.samples=4; scene.render.resolution_x=1500; scene.render.resolution_y=860
gallery.cycles.samples=3; gallery.render.resolution_x=1500; gallery.render.resolution_y=1350
# Keep review scenes easy to find and set gallery as the opening scene; full plugin render is delivered separately.
bpy.context.window.scene=gallery
bpy.ops.wm.save_as_mainfile(filepath=BLEND)
# render both scenes; save a dedicated PNG for each.
for s,path in [(scene,PREVIEW),(gallery,os.path.join(OUT,'DRENCH_Module_Gallery.png'))]:
    bpy.context.window.scene=s; s.render.filepath=path
    bpy.ops.render.render(write_still=True, scene=s.name)
print('Created',BLEND,'with',len(modules),'module faceplates')
