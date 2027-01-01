"""Render the DRENCH module-browser tiles with Blender.

Run from the repository root with:
  /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --gpu-backend opengl --python Scripts/BlenderModuleAtlas.py

The script reads module IDs from the embedded editor and writes a reproducible
Blender scene plus its transparent PNG atlas into Resources/.
"""
import bpy
import math
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HTML = os.path.join(ROOT, "Resources", "DrenchVMR.final.html")
PNG = os.path.join(ROOT, "Resources", "BlenderModuleAtlas.png")
BLEND = os.path.join(ROOT, "Resources", "BlenderModuleAtlas.blend")
TILE_W, TILE_H, COLS = 112, 88, 8
CELL_X, CELL_Y = 1.60, 1.30
source = open(HTML, encoding="utf-8").read()
ids = []
for module_id in re.findall(r"id:\s*'([A-Za-z][A-Za-z0-9]*)',\s*name:", source):
    if module_id not in ids:
        ids.append(module_id)
for module_id in re.findall(r'"id":"([A-Za-z][A-Za-z0-9]*)","name":', source):
    if module_id not in ids:
        ids.append(module_id)
if not ids:
    raise RuntimeError("No module IDs found in editor HTML")

for obj in list(bpy.data.objects):
    bpy.data.objects.remove(obj, do_unlink=True)

def material(name, color, metallic=0.0, roughness=0.4):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1.0)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (*color, 1.0)
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = roughness
    return mat

black = material("Chassis | graphite", (0.027, 0.035, 0.047), 0.72, 0.28)
face = material("Panel | anodized charcoal", (0.095, 0.115, 0.14), 0.62, 0.32)
bezel = material("Bezel | brushed steel", (0.24, 0.29, 0.34), 0.82, 0.24)
screen = material("Display | deep ink", (0.012, 0.027, 0.035), 0.32, 0.24)
cap = material("Knob | satin aluminum", (0.43, 0.48, 0.52), 0.86, 0.22)
light = material("Pointer | ivory", (0.83, 0.87, 0.86), 0.28, 0.25)
palette = [(0.12,0.72,0.88),(0.56,0.40,0.92),(0.97,0.61,0.12),
           (0.18,0.55,0.94),(0.28,0.82,0.66),(0.91,0.33,0.23),
           (0.89,0.72,0.32),(0.30,0.68,0.83),(0.75,0.38,0.77)]

def build_tile(module_id, index, cx, cy, accent):
    vertices, faces, material_ids = [], [], []
    def box(x, y, z, sx, sy, sz, mat_index):
        start = len(vertices)
        vertices.extend([(x+dx*sx/2, y+dy*sy/2, z+dz*sz/2)
                         for dx,dy,dz in [(-1,-1,-1),(1,-1,-1),(1,1,-1),(-1,1,-1),
                                          (-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1)]])
        for f in [(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]:
            faces.append(tuple(start+v for v in f)); material_ids.append(mat_index)
    def cylinder(x, y, z, radius, depth, mat_index, sides=20):
        start = len(vertices)
        for zz in (z-depth/2, z+depth/2):
            vertices.extend([(x+radius*math.cos(k*2*math.pi/sides),
                              y+radius*math.sin(k*2*math.pi/sides), zz) for k in range(sides)])
        faces.append(tuple(start+k for k in range(sides-1,-1,-1))); material_ids.append(mat_index)
        faces.append(tuple(start+sides+k for k in range(sides))); material_ids.append(mat_index)
        for k in range(sides):
            faces.append((start+k,start+(k+1)%sides,start+sides+(k+1)%sides,start+sides+k))
            material_ids.append(mat_index)
    # One combined mesh per tile keeps the Blender source compact and renders fast.
    box(cx,cy,0,1.42,1.08,0.16,0)
    box(cx,cy,0.095,1.34,1.00,0.045,1)
    box(cx,cy+0.405,0.125,1.17,0.035,0.018,6)
    box(cx,cy+0.115,0.131,0.95,0.32,0.028,2)
    box(cx,cy+0.115,0.151,0.89,0.255,0.018,3)
    for j in range(13):
        x=cx-0.39+j*0.065
        height=0.025+0.073*(0.5+0.5*math.sin(j*(0.65+(index%5)*0.11)+index*0.7))
        box(x,cy+0.115+height*0.38,0.165,0.023,height,0.012,6)
    for j,xoff in enumerate((-0.38,0.0,0.38)):
        x,y=cx+xoff,cy-0.245
        cylinder(x,y,0.148,0.145,0.034,2)
        cylinder(x,y,0.174,0.119,0.045,0)
        cylinder(x,y,0.205,0.094,0.036,4)
        angle=-1.0+(index*0.37+j*0.8)%2.0
        box(x+math.sin(angle)*0.056,y+math.cos(angle)*0.056,0.228,0.014,0.054,0.009,5)
    cylinder(cx+0.53,cy+0.405,0.135,0.040,0.024,0,16)
    cylinder(cx+0.53,cy+0.405,0.154,0.022,0.018,6,16)
    mesh=bpy.data.meshes.new(module_id+" face geometry")
    mesh.from_pydata(vertices,[],faces); mesh.materials.clear()
    mats=[black,face,bezel,screen,cap,light,accent]
    for mat in mats: mesh.materials.append(mat)
    mesh.update()
    for poly,mat_index in zip(mesh.polygons,material_ids): poly.material_index=mat_index
    obj=bpy.data.objects.new(module_id+" | machined module face",mesh)
    bpy.context.scene.collection.objects.link(obj)
    return obj

scene=bpy.context.scene
for i,module_id in enumerate(ids):
    accent=material("Accent | "+module_id,palette[i%len(palette)],0.38,0.25)
    build_tile(module_id,i,(i%COLS)*CELL_X,-(i//COLS)*CELL_Y,accent)

rows=math.ceil(len(ids)/COLS)
scene.render.engine="CYCLES"
scene.cycles.device="CPU"
scene.cycles.samples=8
scene.render.resolution_x=COLS*TILE_W
scene.render.resolution_y=rows*TILE_H
scene.render.resolution_percentage=100
scene.render.image_settings.file_format="PNG"
scene.render.image_settings.color_mode="RGBA"
scene.render.film_transparent=True
scene.render.filepath=PNG
scene.display.shading.light="STUDIO"
scene.display.shading.color_type="MATERIAL"
scene.display.shading.show_shadows=True
scene.display.shading.show_cavity=True
scene.display.shading.cavity_type="BOTH"
scene.display.shading.curvature_ridge_factor=1.25
scene.display.shading.curvature_valley_factor=1.1
scene.display.shading.show_specular_highlight=True
scene.display.shading.show_object_outline=False
camera_data=bpy.data.cameras.new("Atlas camera")
camera=bpy.data.objects.new("Atlas camera",camera_data)
scene.collection.objects.link(camera)
camera.location=((COLS-1)*CELL_X/2,-((rows-1)*CELL_Y)/2,16)
camera.rotation_euler=(0,0,0)
camera.data.type="ORTHO"
camera.data.ortho_scale=COLS*CELL_X
scene.camera=camera
light_data=bpy.data.lights.new("Softbox",type="AREA")
light_obj=bpy.data.objects.new("Softbox",light_data)
scene.collection.objects.link(light_obj)
light_obj.location=(camera.location.x-2.0,camera.location.y+2.0,10)
light_obj.data.energy=220
light_obj.data.shape="DISK"
light_obj.data.size=8
fill_data=bpy.data.lights.new("Fill",type="AREA")
fill_obj=bpy.data.objects.new("Fill",fill_data)
scene.collection.objects.link(fill_obj)
fill_obj.location=(camera.location.x+4.0,camera.location.y-1.5,8)
fill_obj.data.energy=75
fill_obj.data.size=7
scene.view_settings.view_transform="Standard"
scene.view_settings.look="Medium High Contrast"
scene.view_settings.exposure=-0.65
scene.render.resolution_percentage=100
bpy.ops.wm.save_as_mainfile(filepath=BLEND)
bpy.ops.render.render(write_still=True)
print("Rendered Blender module atlas:",len(ids),"modules ->",PNG,flush=True)
