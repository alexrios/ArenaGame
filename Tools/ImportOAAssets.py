"""Import staged OpenArena assets into /Game/Arena/OA.

Run AFTER Tools/stage_oa_assets.py, headless:
  UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript="X:/ue5-projects/ArenaGame/Tools/ImportOAAssets.py"

Reads Saved/OpenArena/staging/manifest.json. Idempotent (replaces existing).
Creates: T_* textures, M_* materials (one per texture, BaseColor hookup),
SM_* static meshes (materials assigned per surface), S_* sound waves.
"""
import json, os, unreal

STAGING = r'X:\ue5-projects\ArenaGame\Saved\OpenArena\staging'
ROOT = '/Game/Arena/OA'

manifest = json.load(open(os.path.join(STAGING, 'manifest.json')))
tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary

# clean slate — the whole OA folder is machine-generated
if eal.does_directory_exist(ROOT):
    eal.delete_directory(ROOT)

def import_file(filename, dest_path, asset_name, combine_mesh=False):
    task = unreal.AssetImportTask()
    task.filename = filename
    task.destination_path = dest_path
    task.destination_name = asset_name
    task.automated = True
    task.save = True
    task.replace_existing = True
    if combine_mesh:
        # Interchange otherwise splits one mesh per OBJ group and invents names
        pipeline = unreal.InterchangeGenericAssetsPipeline()
        pipeline.mesh_pipeline.combine_static_meshes_behavior = \
            unreal.InterchangeCombineStaticMeshesBehavior.ALL
        pipeline.material_pipeline.import_materials = False
        pipeline.material_pipeline.texture_pipeline.import_textures = False
        override = unreal.InterchangePipelineStackOverride()
        override.add_pipeline(pipeline)
        task.options = override
    tools.import_asset_tasks([task])
    paths = list(task.imported_object_paths)
    for p in paths:
        a = unreal.load_asset(p)
        if not combine_mesh or isinstance(a, unreal.StaticMesh):
            # enforce the requested asset name (Interchange may ignore destination_name)
            want = f'{dest_path}/{asset_name}'
            if p.split('.')[0] != want:
                eal.rename_asset(p, want)
                a = unreal.load_asset(want)
            return a
    return None

# ---- textures (shared pool) ----
tex_assets = {}  # staged file path -> texture asset
tex_files = set()
for m in manifest['meshes']:
    for s in m['surfaces']:
        if s['texture']:
            tex_files.add(s['texture'])
for tf in sorted(tex_files):
    name = 'T_' + os.path.splitext(os.path.basename(tf))[0]
    tex = import_file(tf, f'{ROOT}/Textures', name)
    if tex:
        tex_assets[tf] = tex
        unreal.log(f'[OA] texture {name}')
    else:
        unreal.log_warning(f'[OA] FAILED texture {tf}')

# ---- materials (one per texture) ----
mat_assets = {}
fallback_mat = None
def material_for(tex_file):
    global fallback_mat
    if tex_file is None:
        if fallback_mat is None:
            p = f'{ROOT}/Materials/M_OA_Untextured'
            if eal.does_asset_exist(p):
                eal.delete_asset(p)
            fallback_mat = tools.create_asset('M_OA_Untextured', f'{ROOT}/Materials',
                                              unreal.Material, unreal.MaterialFactoryNew())
            eal.save_loaded_asset(fallback_mat)
        return fallback_mat
    if tex_file in mat_assets:
        return mat_assets[tex_file]
    tex = tex_assets.get(tex_file)
    if not tex:
        return material_for(None)
    name = 'M_' + os.path.splitext(os.path.basename(tex_file))[0]
    p = f'{ROOT}/Materials/{name}'
    if eal.does_asset_exist(p):
        eal.delete_asset(p)
    mat = tools.create_asset(name, f'{ROOT}/Materials',
                             unreal.Material, unreal.MaterialFactoryNew())
    node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -300, 0)
    node.texture = tex
    mel.connect_material_property(node, 'RGB', unreal.MaterialProperty.MP_BASE_COLOR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    mat_assets[tex_file] = mat
    return mat

# ---- meshes ----
for m in manifest['meshes']:
    dest = f'{ROOT}/{m["folder"]}'
    mesh = import_file(m['obj'], dest, m['name'], combine_mesh=True)
    if not isinstance(mesh, unreal.StaticMesh):
        unreal.log_warning(f'[OA] FAILED mesh {m["name"]}')
        continue
    # assign per-surface materials; OBJ groups become slots named by usemtl
    slot_names = [str(sm.get_editor_property('imported_material_slot_name'))
                  for sm in mesh.get_editor_property('static_materials')]
    for surf in m['surfaces']:
        mat = material_for(surf['texture'])
        if surf['name'] in slot_names:
            idx = slot_names.index(surf['name'])
        elif len(slot_names) == 1:
            idx = 0
        else:
            unreal.log_warning(f'[OA] {m["name"]}: no slot "{surf["name"]}" in {slot_names}')
            continue
        mesh.set_material(idx, mat)
    eal.save_loaded_asset(mesh)
    unreal.log(f'[OA] mesh {m["name"]} slots={slot_names}')

# ---- sounds ----
for s in manifest['sounds']:
    snd = import_file(s['wav'], f'{ROOT}/{s["folder"]}', s['name'])
    if snd:
        unreal.log(f'[OA] sound {s["name"]}')
    else:
        unreal.log_warning(f'[OA] FAILED sound {s["name"]}')

unreal.log('[OA] import complete')
