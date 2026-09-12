"""Stage only weapons, items and HUD resources; leave repaired players untouched."""
import json
import os
import stage_oa_assets as oa


def main():
    oa.STAGING = os.path.abspath(os.path.join(oa.HERE, '..', 'Saved', 'VisualRepair', 'staging'))
    os.makedirs(oa.STAGING, exist_ok=True)
    manifest = {'meshes': [], 'sounds': [], 'players': []}
    textures = {}
    for rel, name, folder in oa.MODELS:
        mesh = oa.stage_mesh_entry(rel, name, folder, textures)
        if mesh is None:
            raise RuntimeError('Required model missing: ' + rel)
        manifest['meshes'].append(mesh)
    oa.stage_weapon_flash_barrel(manifest, textures)
    oa.stage_textures2d(manifest)
    oa.stage_sound_list(manifest, oa.SOUNDS)
    with open(os.path.join(oa.STAGING, 'manifest.json'), 'w', encoding='utf-8') as f:
        json.dump(manifest, f, indent=2)
    print('VISUAL_REPAIR_STAGED', {key: len(value) for key, value in manifest.items()})


if __name__ == '__main__':
    main()
