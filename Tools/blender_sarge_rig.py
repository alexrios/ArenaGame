"""Assemble the original Sarge reference pose for visual and numeric comparison in Blender.
Run with Blender --background --python Tools/blender_sarge_rig.py -- <project>.
Generated content stays under Saved/Modernization; source assets are never overwritten.
"""
import bpy, sys, os, json, math
import numpy as np
from mathutils import Vector, Matrix
ROOT = sys.argv[sys.argv.index('--')+1]
sys.path.insert(0, os.path.join(ROOT,'Tools'))
from md3_lib import read_md3, parse_animation_cfg, parse_skin
OUT = os.path.join(ROOT,'Saved','Modernization'); os.makedirs(OUT,exist_ok=True)
SRC = os.path.join(ROOT,'Saved','OpenArena','assets','models','players','sarge')
S = .03125
parts = {p:read_md3(os.path.join(SRC,p+'.md3')) for p in ['lower','upper','head']}
anims = parse_animation_cfg(os.path.join(SRC,'animation.cfg'))['anims']
rest_frames = {'lower':anims['LEGS_IDLE']['first'],'upper':anims['TORSO_STAND']['first'],'head':0}
def tag_matrix(tag):
    M = np.eye(4); M[:3,:3] = np.array(tag['axis']).T; M[:3,3] = tag['origin']; return M
LT = tag_matrix(parts['lower']['tags_by_frame'][rest_frames['lower']]['tag_torso'])
HT = LT @ tag_matrix(parts['upper']['tags_by_frame'][rest_frames['upper']]['tag_head'])
transforms = {'lower':np.eye(4),'upper':LT,'head':HT}
def transform(v, M):
    a=np.asarray(v); return a @ M[:3,:3].T + M[:3,3]
bpy.ops.object.select_all(action='SELECT'); bpy.ops.object.delete(use_global=False)
summary = {}
objects=[]
for part, data in parts.items():
    skin=parse_skin(os.path.join(SRC,part+'_default.skin'))
    positions=[]
    for surf in data['surfaces']:
        points=transform(surf['frame_verts'][rest_frames[part]],transforms[part])*S
        positions.extend(points.tolist())
        mesh=bpy.data.meshes.new(part+'_'+surf['name']); mesh.from_pydata(points.tolist(),[],[(a,c,b) for a,b,c in surf['tris']]); mesh.update()
        obj=bpy.data.objects.new(part+'_'+surf['name'],mesh); bpy.context.collection.objects.link(obj); objects.append(obj)
        uv=mesh.uv_layers.new(name='UVMap')
        for poly in mesh.polygons:
            poly.use_smooth=True
            for li in poly.loop_indices:
                u,v=surf['st'][mesh.loops[li].vertex_index]; uv.data[li].uv=(u,1-v)
        mat=bpy.data.materials.new(part+'_material');mat.use_nodes=True
        bsdf=mat.node_tree.nodes.get('Principled BSDF'); bsdf.inputs['Roughness'].default_value=.65
        texpath=os.path.join(ROOT,'Saved','OpenArena','assets',skin.get(surf['name'],''))
        if os.path.isfile(texpath):
            tex=mat.node_tree.nodes.new('ShaderNodeTexImage'); tex.image=bpy.data.images.load(texpath,check_existing=True)
            mat.node_tree.links.new(tex.outputs['Color'],bsdf.inputs['Base Color'])
        mesh.materials.append(mat)
    xyz=np.asarray(positions)/S
    summary[part]={'vertices':len(xyz),'min_qu':xyz.min(0).tolist(),'max_qu':xyz.max(0).tolist()}
    np.save(os.path.join(OUT,part+'_rest.npy'),xyz)
print('SARGE_GEOMETRY',json.dumps(summary))
with open(os.path.join(OUT,'sarge_geometry.json'),'w') as f:json.dump(summary,f,indent=2)
scene=bpy.context.scene
scene.render.engine='CYCLES';scene.cycles.samples=24
scene.render.resolution_x=720;scene.render.resolution_y=800;scene.render.resolution_percentage=100
scene.world.color=(.12,.12,.12)
bpy.ops.object.camera_add(location=(3.0,-4.0,1.8));camera=bpy.context.object
camera.rotation_euler=(Vector((0,0,.25))-camera.location).to_track_quat('-Z','Y').to_euler();camera.data.type='ORTHO';camera.data.ortho_scale=2.6;scene.camera=camera
for location,power,size in [((3,-4,4),550,4),((-3,1,2),350,3),((0,3,4),500,3)]:
    bpy.ops.object.light_add(type='AREA',location=location);light=bpy.context.object;light.data.energy=power;light.data.shape='DISK';light.data.size=size
    light.rotation_euler=(-light.location).to_track_quat('-Z','Y').to_euler()
scene.render.image_settings.file_format='PNG';scene.render.filepath=os.path.join(OUT,'sarge_reference.png')
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT,'Sarge_reference.blend'))
bpy.ops.render.render(write_still=True)
