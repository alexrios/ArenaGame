"""Import staged OpenArena assets into /Game/Arena/OA.

Run AFTER Tools/stage_oa_assets.py, headless:
  UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript="X:/ue5-projects/ArenaGame/Tools/ImportOAAssets.py"

Reads Saved/OpenArena/staging/manifest.json. Idempotent (replaces existing).
Creates: T_* textures, M_* materials (one per texture, BaseColor hookup),
SM_* static meshes (materials assigned per surface), S_* sound waves.
"""
import json, os, sys, unreal

sys.path.insert(0, os.path.join(unreal.Paths.project_dir(), 'Tools'))
from md3_to_gltf import required_morph_names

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
for p in manifest.get('players', []):
    for variant_skins in p['skins'].values():
        for part_map in variant_skins.values():
            # entries are {'texture': path|None, 'masked': bool, 'two_sided': bool}
            for entry in part_map.values():
                if entry['texture']:
                    tex_files.add(entry['texture'])
# textures whose alpha drives an OpacityMask cutout (player skin manifest
# 'masked' flag): mip-averaged alpha erodes cutouts at distance, so preserve
# alpha coverage. Set at import time, BEFORE any material/mesh references the
# texture - mutating texture build settings mid-import while skeletal meshes
# async-build against it crashes the editor (verified: deterministic AV at
# SK_Neko_Lower 'Waiting for skinned assets').
masked_tex_files = set()
for p in manifest.get('players', []):
    for variant_skins in p['skins'].values():
        for part_map in variant_skins.values():
            for entry in part_map.values():
                if entry['texture'] and entry['masked']:
                    masked_tex_files.add(entry['texture'])
for tf in sorted(tex_files):
    name = 'T_' + os.path.splitext(os.path.basename(tf))[0]
    tex = import_file(tf, f'{ROOT}/Textures', name)
    if tex:
        if tf in masked_tex_files:
            tex.set_editor_property('do_scale_mips_for_alpha_coverage', True)
            tex.set_editor_property('alpha_coverage_thresholds', unreal.Vector4(0.0, 0.0, 0.0, 0.75))
            eal.save_loaded_asset(tex)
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
            # Materials created headless never go through the editor's
            # auto-usage-flag-detect-and-resave prompt (that's an interactive-only
            # nicety), and this fallback is assigned to both static AND skeletal
            # meshes - without this explicit set, skeletal usage renders fine in
            # the editor (which compiles missing permutations on demand) but is
            # invisible/broken in PIE and packaged builds (no on-demand compile).
            # Player parts also drive morph targets (Workstream A's MD3 vertex
            # animation), which is its own separate shader permutation flag -
            # missing it renders body parts flat grey in PIE (editor still looks
            # fine, same on-demand-compile trap).
            fallback_mat.set_editor_property('used_with_skeletal_mesh', True)
            fallback_mat.set_editor_property('used_with_morph_targets', True)
            # An unconnected BaseColor defaults to black, so with no baked GI
            # anywhere in this project (all lights are Movable/dynamic - see
            # Tools/CreateCTFArena.py etc.) the only visible shading on these
            # parts was a specular reflection of the blue SkyAtmosphere/SkyLight
            # ambient - i.e. bots wearing this fallback rendered grey-blue tinted
            # instead of plain grey. Wire an explicit neutral-grey BaseColor and
            # high Roughness so it reads as flat grey instead of a sky mirror.
            color_node = mel.create_material_expression(
                fallback_mat, unreal.MaterialExpressionConstant3Vector, -300, 0)
            color_node.constant = unreal.LinearColor(0.18, 0.18, 0.18, 1.0)
            mel.connect_material_property(color_node, '', unreal.MaterialProperty.MP_BASE_COLOR)
            roughness_node = mel.create_material_expression(
                fallback_mat, unreal.MaterialExpressionConstant, -300, 200)
            roughness_node.r = 0.9
            mel.connect_material_property(roughness_node, '', unreal.MaterialProperty.MP_ROUGHNESS)
            mel.recompile_material(fallback_mat)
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
    roughness_node = mel.create_material_expression(
        mat, unreal.MaterialExpressionConstant, -300, 200)
    roughness_node.r = 0.95  # Q3 models/pickups are diffuse-only; 0.5 default = wet plastic
    mel.connect_material_property(roughness_node, '', unreal.MaterialProperty.MP_ROUGHNESS)
    # See M_OA_Untextured comment above - this is shared between static meshes
    # (weapons/pickups) and skeletal player parts, needs all three flags explicit.
    mat.set_editor_property('used_with_skeletal_mesh', True)
    mat.set_editor_property('used_with_morph_targets', True)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    mat_assets[tex_file] = mat
    return mat


masked_mat_assets = {}
def masked_material_for(tex_file, two_sided, masked=True):
    """Material for Q3 shader-flagged surfaces. masked=True (alphaFunc in the
    shader) -> BLEND_Masked with texture A -> OpacityMask; masked=False with
    two_sided (cull disable but no alpha test, e.g. kyonshi dress) -> stays
    OPAQUE - wiring OpacityMask anyway punches out stray low-alpha texels and
    mip-averaged alpha erodes the surface at distance ('translucent bots').
    Without the mask on truly alpha-tested overlays they render their
    transparent texels opaque - the angelyss smeared-torso bug."""
    if tex_file is None or tex_file not in tex_assets:
        return material_for(tex_file)
    key = (tex_file, two_sided, masked)
    if key in masked_mat_assets:
        return masked_mat_assets[key]
    tex = tex_assets[tex_file]
    name = 'M_' + os.path.splitext(os.path.basename(tex_file))[0]
    name += '_Masked' if masked else '_Opaque'
    if two_sided:
        name += '2S'
    p = f'{ROOT}/Materials/{name}'
    if eal.does_asset_exist(p):
        eal.delete_asset(p)
    mat = tools.create_asset(name, f'{ROOT}/Materials',
                             unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property('two_sided', two_sided)
    node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -300, 0)
    node.texture = tex
    mel.connect_material_property(node, 'RGB', unreal.MaterialProperty.MP_BASE_COLOR)
    if masked:
        mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
        # Q3 alphaFunc GE128 = pass at alpha >= 0.5; UE's default
        # OpacityMaskClipValue is 0.3333 - match the Q3 silhouette.
        mel.connect_material_property(node, 'A', unreal.MaterialProperty.MP_OPACITY_MASK)
        mat.set_editor_property('opacity_mask_clip_value', 0.5)
    roughness_node = mel.create_material_expression(
        mat, unreal.MaterialExpressionConstant, -300, 200)
    roughness_node.r = 0.95  # Q3 models are diffuse-only; default 0.5 reads as wet plastic
    mel.connect_material_property(roughness_node, '', unreal.MaterialProperty.MP_ROUGHNESS)
    # See M_OA_Untextured comment above - shared static/skeletal/morph usage.
    mat.set_editor_property('used_with_skeletal_mesh', True)
    mat.set_editor_property('used_with_morph_targets', True)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    masked_mat_assets[key] = mat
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
    # Preserve additive MD3 surfaces; Nanite cannot render their blend mode.
    nanite = mesh.get_editor_property('nanite_settings')
    nanite.enabled = False
    mesh.set_editor_property('nanite_settings', nanite)
    # assign per-surface materials; OBJ groups become slots named by usemtl
    slot_names = [str(sm.get_editor_property('imported_material_slot_name'))
                  for sm in mesh.get_editor_property('static_materials')]
    pick_material = additive_material_for if m.get('additive') else material_for
    lower_slots = [s.lower() for s in slot_names]
    for surf in m['surfaces']:
        if surf.get('blend') == 'additive':
            mat = additive_material_for(surf['texture'])
        elif surf.get('blend') == 'masked' or surf.get('two_sided'):
            mat = masked_material_for(surf['texture'], surf.get('two_sided', False), surf.get('blend') == 'masked')
        else:
            mat = pick_material(surf['texture'])
        if surf['name'].lower() in lower_slots:
            idx = lower_slots.index(surf['name'].lower())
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

# ---- player models (glTF -> SkeletalMesh w/ morph targets, head OBJ, skins, PMD_*) ----
def import_gltf_skeletal(filename, dest_path, asset_name):
    task = unreal.AssetImportTask()
    task.filename = filename
    task.destination_path = dest_path
    task.destination_name = asset_name
    task.automated = True
    task.save = True
    task.replace_existing = True
    pipeline = unreal.InterchangeGenericAssetsPipeline()
    pipeline.mesh_pipeline.import_morph_targets = True
    pipeline.mesh_pipeline.morph_threshold_position = 0.001
    pipeline.mesh_pipeline.import_static_meshes = False
    pipeline.mesh_pipeline.import_skeletal_meshes = True
    pipeline.material_pipeline.import_materials = False
    pipeline.material_pipeline.texture_pipeline.import_textures = False
    override = unreal.InterchangePipelineStackOverride()
    override.add_pipeline(pipeline)
    task.options = override
    tools.import_asset_tasks([task])
    for p in task.imported_object_paths:
        a = unreal.load_asset(p)
        if isinstance(a, unreal.SkeletalMesh):
            want = f'{dest_path}/{asset_name}'
            if p.split('.')[0] != want:
                eal.rename_asset(p, want)
                a = unreal.load_asset(want)
            return a
    return None


ANIM_NAME_TO_ENUM = {
    'BOTH_DEATH1': unreal.ArenaMD3Anim.BOTH_DEATH1, 'BOTH_DEAD1': unreal.ArenaMD3Anim.BOTH_DEAD1,
    'BOTH_DEATH2': unreal.ArenaMD3Anim.BOTH_DEATH2, 'BOTH_DEAD2': unreal.ArenaMD3Anim.BOTH_DEAD2,
    'BOTH_DEATH3': unreal.ArenaMD3Anim.BOTH_DEATH3, 'BOTH_DEAD3': unreal.ArenaMD3Anim.BOTH_DEAD3,
    'TORSO_GESTURE': unreal.ArenaMD3Anim.TORSO_GESTURE, 'TORSO_ATTACK': unreal.ArenaMD3Anim.TORSO_ATTACK,
    'TORSO_ATTACK2': unreal.ArenaMD3Anim.TORSO_ATTACK2, 'TORSO_DROP': unreal.ArenaMD3Anim.TORSO_DROP,
    'TORSO_RAISE': unreal.ArenaMD3Anim.TORSO_RAISE, 'TORSO_STAND': unreal.ArenaMD3Anim.TORSO_STAND,
    'TORSO_STAND2': unreal.ArenaMD3Anim.TORSO_STAND2, 'LEGS_WALKCR': unreal.ArenaMD3Anim.LEGS_WALK_CR,
    'LEGS_WALK': unreal.ArenaMD3Anim.LEGS_WALK, 'LEGS_RUN': unreal.ArenaMD3Anim.LEGS_RUN,
    'LEGS_BACK': unreal.ArenaMD3Anim.LEGS_BACK, 'LEGS_SWIM': unreal.ArenaMD3Anim.LEGS_SWIM,
    'LEGS_JUMP': unreal.ArenaMD3Anim.LEGS_JUMP, 'LEGS_LAND': unreal.ArenaMD3Anim.LEGS_LAND,
    'LEGS_JUMPB': unreal.ArenaMD3Anim.LEGS_JUMP_B, 'LEGS_LANDB': unreal.ArenaMD3Anim.LEGS_LAND_B,
    'LEGS_IDLE': unreal.ArenaMD3Anim.LEGS_IDLE, 'LEGS_IDLECR': unreal.ArenaMD3Anim.LEGS_IDLE_CR,
    'LEGS_TURN': unreal.ArenaMD3Anim.LEGS_TURN,
}


def make_tag_track(frames):
    track = unreal.ArenaMD3TagTrack()
    transforms = []
    for f in frames:
        if f is None:
            transforms.append(unreal.Transform())
            continue
        lx, ly, lz = f['location']
        qx, qy, qz, qw = f['rotation']
        q = unreal.Quat(qx, qy, qz, qw)
        s = f['scale']
        transforms.append(unreal.Transform(location=unreal.Vector(lx, ly, lz),
                                           rotation=q.rotator(), scale=unreal.Vector(s, s, s)))
    track.set_editor_property('frames', transforms)
    return track


def set_skeletal_materials(mesh, mats):
    """SkeletalMesh has no set_material() (that's StaticMesh-only) - the
    'materials' array holds FSkeletalMaterial structs whose
    material_interface must be mutated then written back as a whole array."""
    slots = list(mesh.get_editor_property('materials'))
    for idx, mat in enumerate(mats):
        if idx >= len(slots):
            break
        slots[idx].set_editor_property('material_interface', mat)
    mesh.set_editor_property('materials', slots)


def materials_for_part(surface_map, slot_names):
    """surfaceName->skin entry dict ({'texture','masked','two_sided'}),
    ordered to match the mesh's own slots. Q3 surface/skin matching is
    case-insensitive (neko's MD3 surfaces are 'Body'/'Skirt' but its .skin
    says 'body'/'skirt') - match lowercased."""
    lower_map = {k.lower(): v for k, v in surface_map.items()}
    out = []
    for slot in slot_names:
        entry = lower_map.get(slot.lower())
        if entry is None:
            out.append(material_for(None))
        elif entry['masked'] or entry['two_sided']:
            out.append(masked_material_for(entry['texture'], entry['two_sided'], entry['masked']))
        else:
            out.append(material_for(entry['texture']))
    return out


for p in manifest.get('players', []):
    model = p['model']
    dest = f'{ROOT}/Players/{model.capitalize()}'

    # Save (= block on the async DDC build) after EACH skeletal import before
    # starting the next one: importing upper while a morph-heavy lower is
    # still async-building crashes deterministically once the DDC is warm
    # (AV at 'Waiting for skinned assets 0/1 (SK_Neko_Lower)' during the
    # SK_Neko_Upper import - timing-dependent engine race, neko lower has 222
    # morphs and a warm cache makes upper's import overtake the build).
    lower_mesh = import_gltf_skeletal(p['lower_gltf'], dest, f'SK_{model.capitalize()}_Lower')
    if isinstance(lower_mesh, unreal.SkeletalMesh):
        eal.save_loaded_asset(lower_mesh)
    upper_mesh = import_gltf_skeletal(p['upper_gltf'], dest, f'SK_{model.capitalize()}_Upper')
    if isinstance(upper_mesh, unreal.SkeletalMesh):
        eal.save_loaded_asset(upper_mesh)
    head_mesh = import_file(p['head_obj'], dest, f'SM_{model.capitalize()}_Head', combine_mesh=True)

    if not (isinstance(lower_mesh, unreal.SkeletalMesh) and isinstance(upper_mesh, unreal.SkeletalMesh)
            and isinstance(head_mesh, unreal.StaticMesh)):
        unreal.log_warning(f'[OA] FAILED player model {model} (lower={type(lower_mesh).__name__}, '
                            f'upper={type(upper_mesh).__name__}, head={type(head_mesh).__name__})')
        continue

    lower_slots = [str(sm.get_editor_property('imported_material_slot_name'))
                   for sm in lower_mesh.get_editor_property('materials')]
    upper_slots = [str(sm.get_editor_property('imported_material_slot_name'))
                   for sm in upper_mesh.get_editor_property('materials')]
    # NOTE: SkeletalMesh material slots use property name 'materials'
    # (StaticMesh uses 'static_materials') - verified via API probe.
    head_slots = [str(sm.get_editor_property('imported_material_slot_name'))
                  for sm in head_mesh.get_editor_property('static_materials')]

    skin_structs = []
    for variant, parts in p['skins'].items():
        sv = unreal.ArenaMD3SkinVariant()
        sv.set_editor_properties({
            'variant': variant,
            'lower_materials': materials_for_part(parts['lower'], lower_slots),
            'upper_materials': materials_for_part(parts['upper'], upper_slots),
            'head_materials': materials_for_part(parts['head'], head_slots),
        })
        skin_structs.append(sv)
        if variant == 'default':
            set_skeletal_materials(lower_mesh, sv.get_editor_property('lower_materials'))
            set_skeletal_materials(upper_mesh, sv.get_editor_property('upper_materials'))
            for idx, mat in enumerate(sv.get_editor_property('head_materials')):
                head_mesh.set_material(idx, mat)
    eal.save_loaded_asset(lower_mesh)
    eal.save_loaded_asset(upper_mesh)
    eal.save_loaded_asset(head_mesh)

    icon = import_file(p['icon'], f'{ROOT}/UI/Portraits', f'T_Icon_{model.capitalize()}') if p.get('icon') else None

    anims = {}
    for name, row in p['anims'].items():
        anim_enum = ANIM_NAME_TO_ENUM.get(name)
        if anim_enum is None:
            unreal.log_warning(f'[OA] {model}: unknown anim name {name}')
            continue
        d = unreal.ArenaMD3AnimDef()
        d.set_editor_properties({'first': row['first'], 'num': row['num'],
                                 'looping': row['looping'], 'fps': row['fps']})
        anims[anim_enum] = d

    pmd_path = f'{dest}/PMD_{model.capitalize()}'
    if eal.does_asset_exist(pmd_path):
        eal.delete_asset(pmd_path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.ArenaPlayerModelData)
    pmd = tools.create_asset(f'PMD_{model.capitalize()}', dest, unreal.ArenaPlayerModelData, factory)
    pmd.set_editor_properties({
        'model_name': model,
        'sex': p['sex'],
        'footstep_class': p['footstep_class'],
        'lower_mesh': lower_mesh,
        'upper_mesh': upper_mesh,
        'head_mesh': head_mesh,
        'anims': anims,
        'tag_torso': make_tag_track(p['tag_tracks']['tag_torso']),
        'tag_head': make_tag_track(p['tag_tracks']['tag_head']),
        'tag_weapon': make_tag_track(p['tag_tracks']['tag_weapon']),
        'skins': skin_structs,
    })
    if icon:
        pmd.set_editor_property('icon', icon)
    eal.save_loaded_asset(pmd)

    # asserts: morph count == frames-1, slot coverage, non-empty fields (S0/A design doc)
    # A part with 0 surfaces (verified: angelyss/neko upper.md3 - pure tag
    # rigs, same idiom as weapon _hand.md3 files) has no geometry to morph
    # at all, so 0 morph targets is CORRECT there, not a failure.
    lower_morphs = lower_mesh.get_all_morph_target_names()
    upper_morphs = upper_mesh.get_all_morph_target_names()
    expect_lower = (p['lower_frames'] - 1) if lower_slots else 0
    expect_upper = (p['upper_frames'] - 1) if upper_slots else 0
    # Exact copies of frame 0 can be omitted by Interchange. Frame names,
    # rather than array indices/counts, keep the sequencer synchronized.
    missing_lower = required_morph_names(p['lower_gltf']) - {str(n) for n in lower_morphs}
    missing_upper = required_morph_names(p['upper_gltf']) - {str(n) for n in upper_morphs}
    ok = (not missing_lower and not missing_upper
          and len(anims) == 25 and len(skin_structs) == len(p['skins']))
    unreal.log(f'[OA] player {model}: {"OK" if ok else "CHECK"} '
               f'lower_morphs={len(lower_morphs)}/{expect_lower} '
               f'upper_morphs={len(upper_morphs)}/{expect_upper} anims={len(anims)}/25 '
               f'skins={len(skin_structs)} slots(lower/upper/head)={len(lower_slots)}/{len(upper_slots)}/{len(head_slots)} '
               f'missing_moving_frames={len(missing_lower)}/{len(missing_upper)}')
    if not ok:
        unreal.log_warning(f'[OA] player {model}: one or more sanity checks failed, see counts above')

unreal.log('[OA] import complete')
