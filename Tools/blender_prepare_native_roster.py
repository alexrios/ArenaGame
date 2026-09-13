"""Create an editable Blender review scene retaining every original mesh, UV and texture."""
import bpy,sys,os,json,math
from mathutils import Vector
ROOT=sys.argv[sys.argv.index('--')+1];OUT=os.path.join(ROOT,'Saved/ModernizationRoster')
manifest=json.load(open(os.path.join(ROOT,'Saved/CharacterRepair/manifest.json')))
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
rows=[]
for index,p in enumerate(manifest['players']):
    key=p['model'];folder=os.path.join(ROOT,'Saved/Modernization') if key=='sarge' else os.path.join(OUT,key.capitalize())
    before=set(bpy.context.scene.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(folder,key+'_rig.gltf'))
    imported=set(bpy.context.scene.objects)-before;arm=next(o for o in imported if o.type=='ARMATURE')
    # Keep imported clips even though the review scene opens in its rest pose.
    for action in bpy.data.actions:action.use_fake_user=True
    arm.animation_data_clear()
    for bone in arm.pose.bones:bone.matrix_basis.identity()
    bpy.context.view_layer.update()
    for obj in imported:
        if obj.type!='MESH':continue
        for material in obj.data.materials:
            slot=material.name.split('.')[0]
            if key=='sarge':part='head' if slot.startswith('h_') else 'lower' if slot.startswith('l_') else 'upper';surface=slot
            else:part,surface=slot.split('_',1)
            skin={n.lower():v for n,v in p['skins']['default'][part].items()};info=skin[surface.lower()]
            material.use_nodes=True;bsdf=material.node_tree.nodes.get('Principled BSDF')
            bsdf.inputs['Roughness'].default_value=.65
            tex=material.node_tree.nodes.new('ShaderNodeTexImage');tex.image=bpy.data.images.load(info['texture'],check_existing=True)
            material.node_tree.links.new(tex.outputs['Color'],bsdf.inputs['Base Color'])
            if info['masked']:material.node_tree.links.new(tex.outputs['Alpha'],bsdf.inputs['Alpha'])
            material.use_backface_culling=not info['two_sided']
    for obj in imported:
        if obj.parent is None:obj.location.y+=(index-5)*1.7
    arm.name=key.capitalize()+'_NativeRig'
    rows.append({'model':key,'bones':len(arm.data.bones),'vertices':sum(len(o.data.vertices) for o in imported if o.type=='MESH')})
scene=bpy.context.scene;scene.render.engine='CYCLES';scene.cycles.samples=24
scene.render.resolution_x=2200;scene.render.resolution_y=550;scene.render.resolution_percentage=100
scene.world.color=(.16,.16,.16)
bpy.ops.object.camera_add(location=(14,0,5));cam=bpy.context.object;cam.rotation_euler=(Vector((0,0,.4))-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.type='ORTHO';cam.data.ortho_scale=20;scene.camera=cam
for loc,power in [((5,0,8),2200),((-3,0,5),1600),((0,8,6),1300)]:
    bpy.ops.object.light_add(type='AREA',location=loc);light=bpy.context.object;light.data.energy=power;light.data.size=10;light.rotation_euler=(Vector((0,0,.4))-light.location).to_track_quat('-Z','Y').to_euler()
bpy.ops.file.pack_all()
scene.render.image_settings.file_format='PNG';scene.render.filepath=os.path.join(OUT,'roster_blender.png')
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT,'Arena_native_roster.blend'))
json.dump(rows,open(os.path.join(OUT,'blender_check.json'),'w'),indent=2)
bpy.ops.render.render(write_still=True)
