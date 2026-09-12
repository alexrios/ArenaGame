"""Repair existing OA characters in place, retaining skins and asset references.

Run stage_character_repair.py first. In Unreal Python/MCP:
  exec(open(r'X:/ue5-projects/ArenaGame/Tools/RepairOACharacters.py').read())
  repair_character('sarge')  # one at a time; save waits for each mesh build
  repair_all_characters()

The module defines functions only: loading it never deletes/imports assets.
"""
import json
import sys
from pathlib import Path
import unreal

PROJECT = Path(unreal.Paths.project_dir())
REPAIR = PROJECT / 'Saved/CharacterRepair'
sys.path.insert(0, str(PROJECT / 'Tools'))
from md3_to_gltf import required_morph_names


def make_track(frames):
    transforms = []
    for frame in frames:
        if frame is None:
            transforms.append(unreal.Transform())
            continue
        scale = frame['scale']
        transforms.append(unreal.Transform(
            location=unreal.Vector(*frame['location']),
            rotation=unreal.Quat(*frame['rotation']).rotator(),
            scale=unreal.Vector(scale, scale, scale)))
    track = unreal.ArenaMD3TagTrack()
    track.set_editor_property('frames', transforms)
    return track


def import_part(filename, mesh):
    original_slots = {
        str(s.get_editor_property('imported_material_slot_name')).lower(): s.get_editor_property('material_interface')
        for s in mesh.get_editor_property('materials')}
    path = mesh.get_path_name().split('.')[0]
    folder, name = path.rsplit('/', 1)
    pipeline = unreal.InterchangeGenericAssetsPipeline()
    pipeline.asset_name = name
    pipeline.use_source_name_for_asset = False
    pipeline.mesh_pipeline.import_morph_targets = True
    pipeline.mesh_pipeline.morph_threshold_position = 0.001
    pipeline.mesh_pipeline.import_static_meshes = False
    pipeline.mesh_pipeline.import_skeletal_meshes = True
    pipeline.mesh_pipeline.create_physics_asset = False
    pipeline.material_pipeline.import_materials = False
    pipeline.material_pipeline.texture_pipeline.import_textures = False
    override = unreal.InterchangePipelineStackOverride()
    override.add_pipeline(pipeline)
    task = unreal.AssetImportTask()
    task.filename = filename
    task.destination_path = folder
    task.destination_name = name
    task.automated = True
    task.save = True
    task.replace_existing = True
    task.options = override
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    assert any(p.split('.')[0] == path for p in task.imported_object_paths), task.imported_object_paths
    result = unreal.load_asset(path)
    assert isinstance(result, unreal.SkeletalMesh), path
    slots = list(result.get_editor_property('materials'))
    assert set(original_slots) == {str(s.get_editor_property('imported_material_slot_name')).lower() for s in slots}, path
    for slot in slots:
        slot.set_editor_property('material_interface', original_slots[str(slot.get_editor_property('imported_material_slot_name')).lower()])
    result.set_editor_property('materials', slots)
    assert unreal.EditorAssetLibrary.save_loaded_asset(result), path
    return result


def repair_character(model):
    manifest = json.loads((REPAIR / 'manifest.json').read_text(encoding='utf-8'))
    entry = next(p for p in manifest['players'] if p['model'] == model)
    name = model.capitalize()
    folder = f'/Game/Arena/OA/Players/{name}'
    data = unreal.load_asset(f'{folder}/PMD_{name}')
    assert data, folder
    counts = {}
    for part in ('lower', 'upper'):
        mesh = unreal.load_asset(f'{folder}/SK_{name}_{part.capitalize()}')
        assert mesh, (model, part)
        # Angelyss/Neko upper parts are tag-only rigs with no triangles.
        gltf = json.loads(Path(entry[f'{part}_gltf']).read_text())
        if gltf['meshes'][0]['primitives']:
            mesh = import_part(entry[f'{part}_gltf'], mesh)
        names = [str(n) for n in mesh.get_all_morph_target_names()]
        expected = {f'frame_{f:04d}' for f in range(1, entry[f'{part}_frames'])}
        assert all(n in expected for n in names), (model, part, names[:5])
        missing = required_morph_names(entry[f'{part}_gltf']) - set(names)
        assert not missing, (model, part, 'missing moving frames', sorted(missing))
        counts[part] = len(names)
    data.set_editor_properties({
        'tag_torso': make_track(entry['tag_tracks']['tag_torso']),
        'tag_head': make_track(entry['tag_tracks']['tag_head']),
        'tag_weapon': make_track(entry['tag_tracks']['tag_weapon']),
    })
    assert unreal.EditorAssetLibrary.save_loaded_asset(data)
    counts['model'] = model
    counts['status'] = 'reimported'
    (REPAIR / f'{model}_import.json').write_text(json.dumps(counts, indent=2))
    unreal.log(f'[CharacterRepair] {model}: {counts}')
    return counts


def repair_all_characters():
    manifest = json.loads((REPAIR / 'manifest.json').read_text(encoding='utf-8'))
    return [repair_character(p['model']) for p in manifest['players']]
