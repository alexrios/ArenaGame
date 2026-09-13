"""Import staged Hunyuan3D-2.0 props into /Game/Arena/Hunyuan3D/Props.

Run AFTER Tools/stage_hunyuan3d.py (which runs under the separate Hunyuan3D-2.0
Python install, not this one), headless:
  UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript="Tools/ImportHunyuan3DProps.py"

Reads Saved/Hunyuan3D/staging/manifest.json. Idempotent per-prop (replaces
existing). Unlike the OA map/asset pipelines, these GLBs already carry real
UVs and a baked albedo texture from Hunyuan3D-2.0 itself (verified: trimesh
reports a PBRMaterial with a 2048x2048 baseColorTexture, not vertex colors) -
so, unlike ImportOAAssets.py/ImportOAMaps.py, materials and textures are
imported FROM the glTF, not built manually from a separate manifest.

Each prop becomes a plain SM_<PropName> StaticMesh asset - not a level and
not a full arena. There is no entity manifest to spawn from (no flags, no
spawns, no kill volume): these are set-pieces meant to be hand-placed into
existing hand-authored or imported arenas via a Create*.py-style script or
directly in-editor. AI generates props; placement remains authored for gameplay
balance. See docs/CONTENT_PIPELINE.md for the current optional-tooling scope.
"""
import json
import os

import unreal

STAGING = r'X:\ue5-projects\ArenaGame\Saved\Hunyuan3D\staging'
ROOT = '/Game/Arena/Hunyuan3D/Props'

manifest = json.load(open(os.path.join(STAGING, 'manifest.json')))
tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary


def import_glb(filename, dest_path, asset_name):
    task = unreal.AssetImportTask()
    task.filename = filename
    task.destination_path = dest_path
    task.destination_name = asset_name
    task.automated = True
    task.save = True
    task.replace_existing = True
    tools.import_asset_tasks([task])
    mesh = None
    for p in task.imported_object_paths:
        a = unreal.load_asset(p)
        if isinstance(a, unreal.StaticMesh):
            want = f'{dest_path}/{asset_name}'
            if p.split('.')[0] != want:
                eal.rename_asset(p, want)
                a = unreal.load_asset(want)
            mesh = a
    return mesh


results = {}
for prop_name, entry in manifest['props'].items():
    dest = f'{ROOT}/{prop_name}'
    if eal.does_directory_exist(dest):
        eal.delete_directory(dest)

    glb_path = os.path.join(r'X:\ue5-projects\ArenaGame', entry['glb'].replace('/', os.sep))
    if not os.path.isfile(glb_path):
        unreal.log_warning(f'[ImportHunyuan3DProps] {prop_name}: missing {glb_path}, skipped')
        continue

    mesh = import_glb(glb_path, dest, f'SM_{prop_name}')
    if not mesh:
        unreal.log_warning(f'[ImportHunyuan3DProps] {prop_name}: import produced no StaticMesh')
        continue

    # start simple: exact render-mesh collision. Dense generated meshes (the
    # verified test prop: 311k faces) make convex decomposition worth
    # revisiting later for gameplay feel, same caveat the OA map pipeline
    # documents for its own CTF_USE_COMPLEX_AS_SIMPLE choice.
    body_setup = mesh.get_editor_property('body_setup')
    if body_setup:
        body_setup.set_editor_property(
            'collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)

    # headless-created/imported materials need this explicitly - the
    # interactive editor's auto-usage-flag-detect pass has no headless
    # equivalent (same gotcha ImportOAAssets.py/ImportOAMaps.py hit).
    for slot in mesh.get_editor_property('static_materials'):
        mat = slot.get_editor_property('material_interface')
        if mat and isinstance(mat, unreal.Material):
            mat.set_editor_property('used_with_static_mesh', True)
            eal.save_loaded_asset(mat)

    eal.save_loaded_asset(mesh)
    bounds = mesh.get_bounds()
    extent = bounds.box_extent
    results[prop_name] = {
        'asset_path': f'{dest}/SM_{prop_name}',
        'bounds_extent_uu': [extent.x, extent.y, extent.z],
    }
    unreal.log(f'[ImportHunyuan3DProps] {prop_name}: imported {dest}/SM_{prop_name}, '
               f'bounds extent (uu) = {extent.x:.1f} x {extent.y:.1f} x {extent.z:.1f}')

unreal.log(f'[ImportHunyuan3DProps] done: {len(results)}/{len(manifest["props"])} props imported')
for name, r in results.items():
    unreal.log(f'  {name}: {r["asset_path"]}  extent={r["bounds_extent_uu"]}')
