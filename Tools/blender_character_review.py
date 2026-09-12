"""Editable Blender reconstruction of the existing MD3 characters.

Run in Blender Python: import blender_character_review as review;
review.setup(); review.add_character('sarge'); review.finish()
All original frames become shape keys. Existing Blender scenes are preserved.
"""
import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Matrix, Quaternion, Vector

PROJECT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(PROJECT / 'Tools'))
from md3_lib import read_md3, QU_TO_UU

OUTPUT = PROJECT / 'Saved/CharacterRepair'
MANIFEST = json.loads((OUTPUT / 'manifest.json').read_text(encoding='utf-8'))
UNIT = QU_TO_UU / 100


def setup():
    scene = bpy.data.scenes.new('OA_Characters_Repaired')
    bpy.context.window.scene = scene
    scene.unit_settings.system = 'METRIC'
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = 32
    scene.render.resolution_x = 1800
    scene.render.resolution_y = 1000
    scene.render.resolution_percentage = 100
    scene.world = bpy.data.worlds.new('CharacterReview_World')
    scene.world.use_nodes = True
    scene.world.node_tree.nodes['Background'].inputs[0].default_value = (0.1, 0.12, 0.16, 1)
    scene.world.node_tree.nodes['Background'].inputs[1].default_value = 0.5
    return scene.name


def tag_matrix(frame):
    if not frame:
        return Matrix.Identity(4)
    qx, qy, qz, qw = frame['rotation']
    rotation = Quaternion((qw, qx, qy, qz)).to_matrix()
    mirror = Matrix.Diagonal((1, -1, 1))
    rotation = (mirror @ rotation @ mirror) * frame['scale']
    result = rotation.to_4x4()
    x, y, z = frame['location']
    result.translation = (x / 100, -y / 100, z / 100)
    return result


def material(entry):
    path = entry.get('texture') if entry else None
    name = 'Review_' + (Path(path).stem if path else 'Untextured')
    mat = bpy.data.materials.get(name)
    if mat:
        return mat
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    mat.use_backface_culling = not (entry and entry['two_sided'])
    bsdf = mat.node_tree.nodes.get('Principled BSDF')
    bsdf.inputs['Roughness'].default_value = 0.82
    bsdf.inputs['Specular IOR Level'].default_value = 0.2
    if path:
        tex = mat.node_tree.nodes.new('ShaderNodeTexImage')
        tex.image = bpy.data.images.load(path, check_existing=True)
        mat.node_tree.links.new(tex.outputs['Color'], bsdf.inputs['Base Color'])
        if entry['masked']:
            mat.node_tree.links.new(tex.outputs['Alpha'], bsdf.inputs['Alpha'])
    return mat


def add_character(model):
    scene = bpy.context.scene
    entry = next(p for p in MANIFEST['players'] if p['model'] == model)
    index = [p['model'] for p in MANIFEST['players']].index(model)
    collection = bpy.data.collections.new('Repaired_' + model)
    scene.collection.children.link(collection)
    def empty(name, parent=None):
        obj = bpy.data.objects.new(name, None)
        collection.objects.link(obj)
        obj.parent = parent
        obj.empty_display_size = 0.06
        return obj
    root = empty(model)
    root.location = (-3 * (index // 6), (index % 6 - 2.5) * 2.1, 0)
    parts = {}
    idle = entry['anims']['LEGS_IDLE']['first']
    stand = entry['anims']['TORSO_STAND']['first']
    for part in ('lower', 'upper', 'head'):
        data = read_md3(str(PROJECT / 'Saved/OpenArena/assets/models/players' / model / (part + '.md3')))
        parent = root if part == 'lower' else parts['lower' if part == 'upper' else 'upper']
        part_obj = empty(f'{model}_{part}', parent)
        parts[part] = part_obj
        if part != 'lower':
            track = 'tag_torso' if part == 'upper' else 'tag_head'
            part_obj.matrix_basis = tag_matrix(entry['tag_tracks'][track][idle if part == 'upper' else stand])
        skin = {k.lower(): v for k, v in entry['skins']['default'][part].items()}
        for surface in data['surfaces']:
            mesh = bpy.data.meshes.new(f'{model}_{part}_{surface["name"]}')
            mesh.from_pydata([tuple(c * UNIT for c in v) for v in surface['frame_verts'][0]], [],
                             [(a, c, b) for a, b, c in surface['tris']])
            mesh.update()
            obj = bpy.data.objects.new(mesh.name, mesh)
            collection.objects.link(obj)
            obj.parent = part_obj
            uv = mesh.uv_layers.new(name='UVMap')
            for loop in mesh.loops:
                u, v = surface['st'][loop.vertex_index]
                uv.data[loop.index].uv = (u, 1 - v)
            for polygon in mesh.polygons:
                polygon.use_smooth = True
            mesh.materials.append(material(skin.get(surface['name'].lower())))
            if part != 'head':
                obj.shape_key_add(name='Basis', from_mix=False).value = 0
                for f in range(1, len(surface['frame_verts'])):
                    key = obj.shape_key_add(name=f'frame_{f:04d}', from_mix=False)
                    key.value = 0
                    key.data.foreach_set('co', [c * UNIT for v in surface['frame_verts'][f] for c in v])
                frame = idle if part == 'lower' else stand
                if frame:
                    mesh.shape_keys.key_blocks[f'frame_{frame:04d}'].value = 1
                obj['md3_animation_definitions'] = json.dumps(entry['anims'])
        if part == 'lower':
            root.location.z = -min(v[2] * UNIT for s in data['surfaces'] for v in s['frame_verts'][idle])
    weapon = empty(f'{model}_tag_weapon', parts['upper'])
    weapon.matrix_basis = tag_matrix(entry['tag_tracks']['tag_weapon'][stand])
    text_data = bpy.data.curves.new(model + '_label', 'FONT')
    text_data.body = model.upper()
    text_data.align_x = 'CENTER'
    text_data.size = 0.19
    label_mat = bpy.data.materials.get('Review_Label') or bpy.data.materials.new('Review_Label')
    label_mat.diffuse_color = (0.08, 0.10, 0.14, 1)
    label_mat.use_nodes = True
    label_mat.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (0.08, 0.10, 0.14, 1)
    text_data.materials.append(label_mat)
    text_obj = bpy.data.objects.new(model + '_label', text_data)
    collection.objects.link(text_obj)
    text_obj.location = (root.location.x + 0.75, root.location.y, 0.02)
    text_obj.rotation_euler = (0, 0, math.pi / 2)
    root['source'] = 'Existing local OpenArena MD3; reconstructed, not generated'
    root['tags'] = json.dumps(entry['tag_tracks'])
    print('Reconstructed', model, len(collection.objects), 'objects')


def finish():
    scene = bpy.context.scene
    bpy.ops.mesh.primitive_plane_add(size=200, location=(0, 0, -0.02))
    floor = bpy.context.object
    mat = bpy.data.materials.new('Review_Floor')
    mat.diffuse_color = (0.08, 0.10, 0.14, 1)
    floor.data.materials.append(mat)
    for name, location, power, size in [('Key', (5, -4, 10), 2600, 9), ('Fill', (1, 8, 7), 1900, 8), ('Rim', (-5, 0, 8), 2700, 7)]:
        data = bpy.data.lights.new('Review_' + name, 'AREA')
        data.energy = power
        data.shape = 'DISK'
        data.size = size
        obj = bpy.data.objects.new(data.name, data)
        scene.collection.objects.link(obj)
        obj.location = location
        obj.rotation_euler = (Vector((-1, 0, 0.7)) - obj.location).to_track_quat('-Z', 'Y').to_euler()
    data = bpy.data.cameras.new('Review_Camera')
    camera = bpy.data.objects.new('Review_Camera', data)
    scene.collection.objects.link(camera)
    camera.location = (14, -5, 11)
    camera.rotation_euler = (Vector((-1.3, 0, 0.6)) - camera.location).to_track_quat('-Z', 'Y').to_euler()
    data.type = 'ORTHO'
    data.ortho_scale = 14.2
    scene.camera = camera
    scene.render.filepath = str(OUTPUT / 'blender_repaired_lineup.png')
    bpy.ops.file.pack_all()
    for area in bpy.context.screen.areas:
        if area.type == 'VIEW_3D':
            area.spaces.active.region_3d.view_perspective = 'CAMERA'
    bpy.ops.wm.save_as_mainfile(filepath=str(OUTPUT / 'OA_Characters_Repaired.blend'))
    print(scene.render.filepath)
