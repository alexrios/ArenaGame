"""Restore missing OA meshes, textures and weapon audio, without deleting assets.

Run after stage_visual_repair.py, preferably with UnrealEditor-Cmd -nullrhi.
Existing assets (including all repaired player meshes/materials) are preserved.
"""
import json
import os
import unreal

ROOT = '/Game/Arena/OA'
STAGING = os.path.join(unreal.Paths.project_dir(), 'Saved', 'VisualRepair', 'staging')
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def import_missing(filename, folder, name, mesh=False):
    path = f'{ROOT}/{folder}/{name}'
    if EAL.does_asset_exist(path):
        return unreal.load_asset(path), False
    task = unreal.AssetImportTask()
    task.filename = filename
    task.destination_path = f'{ROOT}/{folder}'
    task.destination_name = name
    task.automated = True
    task.save = True
    task.replace_existing = False
    if mesh:
        pipeline = unreal.InterchangeGenericAssetsPipeline()
        pipeline.set_editor_property('asset_name', name)
        pipeline.set_editor_property('use_source_name_for_asset', False)
        pipeline.mesh_pipeline.combine_static_meshes_behavior = unreal.InterchangeCombineStaticMeshesBehavior.ALL
        pipeline.material_pipeline.import_materials = False
        pipeline.material_pipeline.texture_pipeline.import_textures = False
        override = unreal.InterchangePipelineStackOverride()
        override.add_pipeline(pipeline)
        task.options = override
    TOOLS.import_asset_tasks([task])
    asset = unreal.load_asset(path) if EAL.does_asset_exist(path) else None
    if asset is None:
        for imported in task.imported_object_paths:
            candidate = unreal.load_asset(imported)
            if candidate and (not mesh or isinstance(candidate, unreal.StaticMesh)):
                assert EAL.rename_asset(imported, path), (imported, path)
                asset = unreal.load_asset(path)
                break
    if asset is None:
        raise RuntimeError(f'Import failed: {filename} -> {path}')
    return asset, True


def material_for(filename, blend='opaque', two_sided=False):
    stem = os.path.splitext(os.path.basename(filename))[0] if filename else 'Untextured'
    name = 'M_Restore_' + stem + ('_' + blend.title() if blend != 'opaque' else '') + ('2S' if two_sided else '')
    path = f'{ROOT}/Materials/{name}'
    if EAL.does_asset_exist(path):
        return unreal.load_asset(path)
    mat = TOOLS.create_asset(name, f'{ROOT}/Materials', unreal.Material, unreal.MaterialFactoryNew())
    if filename:
        tex, _ = import_missing(filename, 'Textures', 'T_' + stem)
        color = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, 0)
        color.texture = tex
        output = 'RGB'
    else:
        color = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -400, 0)
        color.constant = unreal.LinearColor(0.35, 0.35, 0.35, 1)
        output = ''
    if blend == 'additive':
        mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
        mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
        mat.set_editor_property('two_sided', True)
        MEL.connect_material_property(color, output, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    else:
        mat.set_editor_property('two_sided', two_sided)
        MEL.connect_material_property(color, output, unreal.MaterialProperty.MP_BASE_COLOR)
        if blend in ('masked', 'translucent'):
            mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED if blend == 'masked' else unreal.BlendMode.BLEND_TRANSLUCENT)
            if filename:
                MEL.connect_material_property(color, 'A', unreal.MaterialProperty.MP_OPACITY_MASK if blend == 'masked' else unreal.MaterialProperty.MP_OPACITY)
        roughness = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -400, 200)
        roughness.r = 0.9
        MEL.connect_material_property(roughness, '', unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    return mat


def restore_visual_assets():
    manifest = json.load(open(os.path.join(STAGING, 'manifest.json'), encoding='utf-8'))
    report = {'meshes': [], 'textures': [], 'sounds': []}
    for entry in manifest['meshes']:
        mesh, created = import_missing(entry['obj'], entry['folder'], entry['name'], mesh=True)
        assert isinstance(mesh, unreal.StaticMesh), entry['name']
        # These small MD3 meshes use additive flashes/glass unsupported by Nanite.
        nanite = mesh.get_editor_property('nanite_settings')
        nanite.enabled = False
        mesh.set_editor_property('nanite_settings', nanite)
        unfinished = any(s.material_interface is None or '/Engine/EngineMaterials/' in s.material_interface.get_path_name()
                         or '/M_Restore_' in s.material_interface.get_path_name()
                         for s in mesh.static_materials)
        if created or unfinished:
            slots = [str(s.get_editor_property('imported_material_slot_name')).lower() for s in mesh.static_materials]
            for surface in entry['surfaces']:
                slot = surface['name'].lower()
                if slot not in slots and len(slots) != 1:
                    raise RuntimeError(f'{entry["name"]}: missing material slot {slot} in {slots}')
                index = slots.index(slot) if slot in slots else 0
                old = mesh.get_material(index)
                if created or old is None or '/Engine/EngineMaterials/' in old.get_path_name() or '/M_Restore_' in old.get_path_name():
                    blend = 'additive' if entry.get('additive') else surface.get('blend', 'opaque')
                    mesh.set_material(index, material_for(surface['texture'], blend, surface.get('two_sided', False)))
        for data in entry.get('sockets', []):
            if mesh.find_socket(data['name']):
                continue
            sock = unreal.StaticMeshSocket(outer=mesh)
            sock.set_editor_property('socket_name', data['name'])
            sock.set_editor_property('relative_location', unreal.Vector(*data['location']))
            sock.set_editor_property('relative_rotation', unreal.Quat(*data['rotation']).rotator())
            sock.set_editor_property('relative_scale', unreal.Vector(*([data.get('scale', 1)] * 3)))
            mesh.add_socket(sock)
        EAL.save_loaded_asset(mesh)
        assert all(mesh.get_material(i) for i in range(len(mesh.static_materials))), entry['name']
        for data in entry.get('sockets', []):
            assert mesh.find_socket(data['name']), (entry['name'], data['name'])
        report['meshes'].append({'path': mesh.get_path_name(), 'created': created})
        unreal.log('[VisualRepair] mesh ' + entry['name'])
    for entry in manifest['textures2d']:
        tex, created = import_missing(entry['file'], entry['folder'], entry['name'])
        assert isinstance(tex, unreal.Texture2D), entry['name']
        if created:
            tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
            tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
            tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
            EAL.save_loaded_asset(tex)
        report['textures'].append({'path': tex.get_path_name(), 'created': created})
    for entry in manifest['sounds']:
        sound, created = import_missing(entry['wav'], entry['folder'], entry['name'])
        report['sounds'].append({'path': sound.get_path_name(), 'created': created})
    target = os.path.join(unreal.Paths.project_dir(), 'Saved', 'VisualRepair', 'asset_restore.json')
    with open(target, 'w', encoding='utf-8') as f:
        json.dump(report, f, indent=2)
    unreal.log('[VisualRepair] ASSETS_PASS ' + str({k: len(v) for k, v in report.items()}))
    return report


if __name__ == '__main__':
    restore_visual_assets()
