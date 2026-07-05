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
additive_mat_assets = {}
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


def additive_material_for(tex_file):
    """Unlit + Additive material for muzzle flash / flare surfaces (manifest
    'additive' flag) - texture drives Emissive directly, no lighting."""
    if tex_file is None or tex_file not in tex_assets:
        return material_for(tex_file)
    if tex_file in additive_mat_assets:
        return additive_mat_assets[tex_file]
    tex = tex_assets[tex_file]
    name = 'M_' + os.path.splitext(os.path.basename(tex_file))[0] + '_Additive'
    p = f'{ROOT}/Materials/{name}'
    if eal.does_asset_exist(p):
        eal.delete_asset(p)
    mat = tools.create_asset(name, f'{ROOT}/Materials',
                             unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
    node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -300, 0)
    node.texture = tex
    mel.connect_material_property(node, 'RGB', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    additive_mat_assets[tex_file] = mat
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
    pick_material = additive_material_for if m.get('additive') else material_for
    for surf in m['surfaces']:
        mat = pick_material(surf['texture'])
        if surf['name'] in slot_names:
            idx = slot_names.index(surf['name'])
        elif len(slot_names) == 1:
            idx = 0
        else:
            unreal.log_warning(f'[OA] {m["name"]}: no slot "{surf["name"]}" in {slot_names}')
            continue
        mesh.set_material(idx, mat)

    # sockets (tag_flash/tag_barrel, already in final UE space - stage_oa_assets.py)
    for sock in m.get('sockets', []):
        s = unreal.StaticMeshSocket()
        s.set_editor_property('socket_name', sock['name'])
        loc = sock['location']
        s.set_editor_property('relative_location', unreal.Vector(loc[0], loc[1], loc[2]))
        qx, qy, qz, qw = sock['rotation']
        s.set_editor_property('relative_rotation',
                              unreal.Quat(qx, qy, qz, qw).rotator())
        scale = sock.get('scale', 1.0)
        s.set_editor_property('relative_scale', unreal.Vector(scale, scale, scale))
        mesh.add_socket(s)

    eal.save_loaded_asset(mesh)
    unreal.log(f'[OA] mesh {m["name"]} slots={slot_names} sockets={[s["name"] for s in m.get("sockets", [])]}')

# ---- sounds ----
# OGG import test: UE's SoundFactory support for .ogg varies by build/plugin
# config, so the first .ogg import result gates all the rest - if it fails,
# skip remaining OGGs with one warning rather than spamming per-file
# failures (music/voices are explicitly skip-safe features).
ogg_supported = None
for s in manifest['sounds']:
    src = s['wav']
    if src.lower().endswith('.ogg'):
        if ogg_supported is False:
            continue
        snd = import_file(src, f'{ROOT}/{s["folder"]}', s['name'])
        ogg_supported = isinstance(snd, unreal.SoundWave)
        if not ogg_supported:
            unreal.log_warning('[OA] OGG import UNSUPPORTED in this UE build - '
                                'skipping all remaining .ogg sounds (feature is skip-safe)')
            continue
    else:
        snd = import_file(src, f'{ROOT}/{s["folder"]}', s['name'])
    if snd:
        unreal.log(f'[OA] sound {s["name"]}')
    else:
        unreal.log_warning(f'[OA] FAILED sound {s["name"]}')

# ---- 2D textures (icons/crosshairs/portraits/levelshots - no materials) ----
for t in manifest.get('textures2d', []):
    tex = import_file(t['file'], f'{ROOT}/{t["folder"]}', t['name'])
    if tex:
        unreal.log(f'[OA] texture2d {t["name"]}')
    else:
        unreal.log_warning(f'[OA] FAILED texture2d {t["name"]}')

# ---- music (attempt-stage; entirely skip-safe if OGG unsupported) ----
for track in manifest.get('music', []):
    if ogg_supported is False:
        unreal.log_warning(f'[OA] skipping music {track["name"]} (OGG unsupported)')
        continue
    snd = import_file(track['ogg'], f'{ROOT}/Music', track['name'])
    if isinstance(snd, unreal.SoundWave):
        ogg_supported = True
        unreal.log(f'[OA] music {track["name"]}')
    else:
        ogg_supported = False
        unreal.log_warning(f'[OA] FAILED music {track["name"]} - OGG import unsupported, '
                            'music subsystem will run without tracks (skip-safe)')

unreal.log('[OA] import complete')
