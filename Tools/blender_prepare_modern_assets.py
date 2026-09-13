"""Author reusable beveled arena modules and inspect the fitted Sarge armature in Blender."""
import bpy, sys, os, json, math
from mathutils import Vector
ROOT=sys.argv[sys.argv.index('--')+1];OUT=os.path.join(ROOT,'Saved','Modernization')
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
bpy.ops.import_scene.gltf(filepath=os.path.join(OUT,'sarge_rig.gltf'))
meshes=[o for o in bpy.context.scene.objects if o.type=='MESH'];arm=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE')
manifest=json.load(open(os.path.join(ROOT,'Saved','OpenArena','staging','manifest.json')))
p=next(p for p in manifest['players'] if p['model']=='sarge')
texpath=next(iter(p['skins']['default']['upper'].values()))['texture']
for obj in meshes:
    for mat in obj.data.materials:
        mat.use_nodes=True;bsdf=mat.node_tree.nodes.get('Principled BSDF');bsdf.inputs['Roughness'].default_value=.58;bsdf.inputs['Metallic'].default_value=.16
        tex=mat.node_tree.nodes.new('ShaderNodeTexImage');tex.image=bpy.data.images.load(texpath,check_existing=True);mat.node_tree.links.new(tex.outputs['Color'],bsdf.inputs['Base Color'])
for action in bpy.data.actions:action.use_fake_user=True
arm.animation_data_clear()
for bone in arm.pose.bones: bone.matrix_basis.identity()
bpy.context.view_layer.update()
scene=bpy.context.scene;scene.render.engine='CYCLES';scene.cycles.samples=24
scene.render.resolution_x=720;scene.render.resolution_y=800;scene.render.resolution_percentage=100;scene.world.color=(.12,.12,.12)
bpy.ops.object.camera_add(location=(3,-4,1.8));cam=bpy.context.object;cam.rotation_euler=(Vector((0,0,.25))-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.type='ORTHO';cam.data.ortho_scale=2.6;scene.camera=cam
for loc,power in [((3,-4,4),550),((-3,1,2),350),((0,3,4),500)]:
    bpy.ops.object.light_add(type='AREA',location=loc);l=bpy.context.object;l.data.energy=power;l.data.shape='DISK';l.data.size=4;l.rotation_euler=(-l.location).to_track_quat('-Z','Y').to_euler()
scene.render.image_settings.file_format='PNG';scene.render.filepath=os.path.join(OUT,'sarge_rig_rest.png')
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT,'Sarge_native_rig.blend'))
bpy.ops.render.render(write_still=True)
print('NATIVE_RIG',len(arm.data.bones),'bones',sum(len(m.data.vertices) for m in meshes),'vertices','actions',[a.name for a in bpy.data.actions])
# Bevels give structural trims real edge highlights. Collisions remain on the original blockout.
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
bpy.ops.mesh.primitive_cube_add(size=1);o=bpy.context.object;o.name='SM_BevelModule'
mod=o.modifiers.new('EdgeHighlights','BEVEL');mod.width=.035;mod.segments=3
bpy.context.view_layer.objects.active=o;bpy.ops.object.modifier_apply(modifier=mod.name)
for poly in o.data.polygons:poly.use_smooth=False
bpy.ops.export_scene.gltf(filepath=os.path.join(OUT,'bevel_module.glb'),export_format='GLB',use_selection=True,export_animations=False)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT,'Arena_modules.blend'))
