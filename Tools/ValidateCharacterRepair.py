"""Asset and live simulation checks for the repaired characters (Unreal Python)."""
import json
import math
import sys
from pathlib import Path
import unreal

PROJECT = Path(unreal.Paths.project_dir())
REPAIR = PROJECT / 'Saved/CharacterRepair'
sys.path.insert(0, str(PROJECT / 'Tools'))
from md3_to_gltf import required_morph_names


def validate_assets():
    manifest = json.loads((REPAIR / 'manifest.json').read_text())
    report = []
    for entry in manifest['players']:
        name = entry['model'].capitalize()
        folder = f'/Game/Arena/OA/Players/{name}'
        data = unreal.load_asset(f'{folder}/PMD_{name}')
        assert data and len(data.get_editor_property('anims')) == 25, name
        row = {'model': entry['model'], 'parts': {}, 'skins': []}
        for part in ('lower', 'upper'):
            mesh = unreal.load_asset(f'{folder}/SK_{name}_{part.capitalize()}')
            names = {str(n) for n in mesh.get_all_morph_target_names()}
            required = required_morph_names(entry[f'{part}_gltf'])
            assert not required - names, (name, part, sorted(required - names))
            assert all(n.startswith('frame_') for n in names), (name, part)
            assert all(s.get_editor_property('material_interface') for s in mesh.get_editor_property('materials'))
            row['parts'][part] = {'morphs': len(names), 'required_frames': len(required), 'missing': 0}
        for skin in data.get_editor_property('skins'):
            row['skins'].append(str(skin.get_editor_property('variant')))
            for part in ('lower', 'upper', 'head'):
                assert all(skin.get_editor_property(part + '_materials')), (name, part, 'missing material')
        assert set(row['skins']) == {'default', 'red', 'blue'}, name
        for tag in ('tag_torso', 'tag_head', 'tag_weapon'):
            actual = data.get_editor_property(tag).get_editor_property('frames')
            expected = entry['tag_tracks'][tag]
            assert len(actual) == len(expected)
            for transform, frame in zip(actual, expected):
                if frame is None:
                    continue
                v = transform.translation
                assert max(abs(a-b) for a, b in zip((v.x, v.y, v.z), frame['location'])) < 0.001
                q = transform.rotation
                assert abs(sum(a*b for a, b in zip((q.x, q.y, q.z, q.w), frame['rotation']))) > 0.9999
        report.append(row)
    (REPAIR / 'asset_validation.json').write_text(json.dumps(report, indent=2))
    print('PASS: assets, moving frames, skins and attachment tracks for', len(report), 'models')
    return report


def validate_runtime_phase(phase, animation, state=None):
    manifest = json.loads((REPAIR / 'manifest.json').read_text())
    entries = {p['model']: p for p in manifest['players']}
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    assert world, 'Start simulation in L_CharacterRepairReview first'
    report = []
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ArenaCharacter):
        model = actor.get_actor_label().removeprefix('Repair_')
        if model not in entries:
            continue
        body = actor.get_editor_property('md3_body_component')
        if state is not None:
            assert body.get_legs_state() == state, (model, body.get_legs_state(), state)
        lower = body.get_editor_property('lower_comp')
        mesh = lower.get_skinned_asset()
        active = {str(n): lower.get_morph_target(n) for n in mesh.get_all_morph_target_names() if lower.get_morph_target(n) > 0.0001}
        clip = entries[model]['anims'][animation]
        allowed = set(range(clip['first'], clip['first'] + clip['num']))
        assert all(int(n.removeprefix('frame_')) in allowed for n in active), (model, phase, active, clip)
        assert len(active) <= 2 and sum(active.values()) <= 1.001, (model, active)
        for part in ('lower_comp', 'upper_comp', 'head_comp'):
            comp = body.get_editor_property(part)
            loc = comp.get_world_location()
            scale = comp.get_world_scale()
            assert all(math.isfinite(v) for v in (loc.x, loc.y, loc.z, scale.x, scale.y, scale.z))
            assert max(scale.x, scale.y, scale.z) < 6
        report.append({'model': model, 'state': str(body.get_legs_state()), 'active_frames': active})
    assert len(report) == len(entries), len(report)
    (REPAIR / f'runtime_{phase}.json').write_text(json.dumps(report, indent=2))
    print('PASS:', phase, 'for', len(report), 'live characters')
    return report
