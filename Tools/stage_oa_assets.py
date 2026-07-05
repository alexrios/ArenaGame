"""Stage OpenArena assets for UE import.

Reads extracted pk3 content from Saved/OpenArena/assets, converts curated
MD3 models to OBJ (frame 0), copies their textures and curated sounds into
Saved/OpenArena/staging/, and writes manifest.json describing meshes,
surface->texture bindings, and sounds. Run with system Python 3:
    python Tools/stage_oa_assets.py
Then run Tools/ImportOAAssets.py inside UnrealEditor-Cmd.
"""
import json, os, shutil, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from md3_to_obj import read_md3, write_obj

ASSETS = os.path.join(HERE, '..', 'Saved', 'OpenArena', 'assets')
STAGING = os.path.join(HERE, '..', 'Saved', 'OpenArena', 'staging')

# (md3 path relative to assets, UE asset name, UE folder under /Game/Arena/OA)
MODELS = [
    # weapon world models
    ('models/weapons2/gauntlet/gauntlet.md3',   'SM_W_Gauntlet',    'Weapons'),
    ('models/weapons2/machinegun/machinegun.md3','SM_W_Machinegun', 'Weapons'),
    ('models/weapons2/shotgun/shotgun.md3',     'SM_W_Shotgun',     'Weapons'),
    ('models/weapons2/grenadel/grenadel.md3',   'SM_W_GrenadeLauncher','Weapons'),
    ('models/weapons2/rocketl/rocketl.md3',     'SM_W_RocketLauncher','Weapons'),
    ('models/weapons2/lightning/lightning.md3', 'SM_W_LightningGun','Weapons'),
    ('models/weapons2/railgun/railgun.md3',     'SM_W_Railgun',     'Weapons'),
    ('models/weapons2/plasma/plasma.md3',       'SM_W_PlasmaGun',   'Weapons'),
    ('models/weapons2/bfg/bfg.md3',             'SM_W_BFG',         'Weapons'),
    # projectiles
    ('models/ammo/rocket/rocket.md3',           'SM_P_Rocket',      'Projectiles'),
    ('models/ammo/grenade1.md3',                'SM_P_Grenade',     'Projectiles'),
    # ammo boxes
    ('models/powerups/ammo/machinegunam.md3',   'SM_A_Bullets',     'Ammo'),
    ('models/powerups/ammo/shotgunam.md3',      'SM_A_Shells',      'Ammo'),
    ('models/powerups/ammo/grenadeam.md3',      'SM_A_Grenades',    'Ammo'),
    ('models/powerups/ammo/rocketam.md3',       'SM_A_Rockets',     'Ammo'),
    ('models/powerups/ammo/lightningam.md3',    'SM_A_Lightning',   'Ammo'),
    ('models/powerups/ammo/railgunam.md3',      'SM_A_Slugs',       'Ammo'),
    ('models/powerups/ammo/plasmaam.md3',       'SM_A_Cells',       'Ammo'),
    ('models/powerups/ammo/bfgam.md3',          'SM_A_BFG',         'Ammo'),
    # health
    ('models/powerups/health/small_sphere.md3', 'SM_H_Small',       'Health'),
    ('models/powerups/health/small_cross.md3',  'SM_H_SmallCross',  'Health'),
    ('models/powerups/health/medium_sphere.md3','SM_H_Medium',      'Health'),
    ('models/powerups/health/medium_cross.md3', 'SM_H_MediumCross', 'Health'),
    ('models/powerups/health/large_sphere.md3', 'SM_H_Large',       'Health'),
    ('models/powerups/health/large_cross.md3',  'SM_H_LargeCross',  'Health'),
    ('models/powerups/health/mega_sphere.md3',  'SM_H_Mega',        'Health'),
    ('models/powerups/health/mega_cross.md3',   'SM_H_MegaCross',   'Health'),
    # armor
    ('models/powerups/armor/armor_red.md3',     'SM_AR_Red',        'Armor'),
    ('models/powerups/armor/armor_yel.md3',     'SM_AR_Yellow',     'Armor'),
    ('models/powerups/armor/shard.md3',         'SM_AR_Shard',      'Armor'),
    # powerups
    ('models/powerups/instant/quad.md3',        'SM_PU_Quad',       'Powerups'),
    ('models/powerups/instant/haste.md3',       'SM_PU_Haste',      'Powerups'),
    ('models/powerups/instant/invis.md3',       'SM_PU_Invis',      'Powerups'),
    ('models/powerups/instant/regen.md3',       'SM_PU_Regen',      'Powerups'),
    ('models/powerups/instant/enviro.md3',      'SM_PU_BattleSuit', 'Powerups'),
    ('models/powerups/holdable/medkit.md3',     'SM_PU_Medkit',     'Powerups'),
    ('models/powerups/holdable/teleporter.md3', 'SM_PU_Teleporter', 'Powerups'),
    # flags
    ('models/flags/r_flag.md3',                 'SM_F_RedFlag',     'Flags'),
    ('models/flags/b_flag.md3',                 'SM_F_BlueFlag',    'Flags'),
]

# (wav relative to assets, UE asset name, UE folder)
SOUNDS = [
    ('sound/weapons/melee/fstatck.wav',        'S_Fire_Gauntlet',   'Sounds/Weapons'),
    ('sound/weapons/machinegun/machgf1b.wav',  'S_Fire_Machinegun', 'Sounds/Weapons'),
    ('sound/weapons/shotgun/sshotf1b.wav',     'S_Fire_Shotgun',    'Sounds/Weapons'),
    ('sound/weapons/grenade/grenlf1a.wav',     'S_Fire_GrenadeLauncher','Sounds/Weapons'),
    ('sound/weapons/rocket/rocklf1a.wav',      'S_Fire_RocketLauncher','Sounds/Weapons'),
    ('sound/weapons/lightning/lg_fire.wav',    'S_Fire_LightningGun','Sounds/Weapons'),
    ('sound/weapons/railgun/railgf1a.wav',     'S_Fire_Railgun',    'Sounds/Weapons'),
    ('sound/weapons/plasma/hyprbf1a.wav',      'S_Fire_PlasmaGun',  'Sounds/Weapons'),
    ('sound/weapons/bfg/bfg_fire.wav',         'S_Fire_BFG',        'Sounds/Weapons'),
    ('sound/weapons/rocket/rocklx1a.wav',      'S_Explode_Rocket',  'Sounds/Weapons'),
    ('sound/weapons/grenade/hgrenb1a.wav',     'S_Bounce_Grenade1', 'Sounds/Weapons'),
    ('sound/weapons/plasma/plasmx1a.wav',      'S_Explode_Plasma',  'Sounds/Weapons'),
    ('sound/weapons/noammo.wav',               'S_NoAmmo',          'Sounds/Weapons'),
    ('sound/weapons/change.wav',               'S_WeaponChange',    'Sounds/Weapons'),
    ('sound/misc/w_pkup.wav',                  'S_Pickup_Weapon',   'Sounds/Items'),
    ('sound/misc/am_pkup.wav',                 'S_Pickup_Ammo',     'Sounds/Items'),
    ('sound/misc/ar1_pkup.wav',                'S_Pickup_Armor',    'Sounds/Items'),
    ('sound/items/s_health.wav',               'S_Pickup_HealthS',  'Sounds/Items'),
    ('sound/items/n_health.wav',               'S_Pickup_HealthM',  'Sounds/Items'),
    ('sound/items/l_health.wav',               'S_Pickup_HealthL',  'Sounds/Items'),
    ('sound/items/m_health.wav',               'S_Pickup_Mega',     'Sounds/Items'),
    ('sound/items/quaddamage.wav',             'S_Pickup_Quad',     'Sounds/Items'),
    ('sound/items/haste.wav',                  'S_Pickup_Haste',    'Sounds/Items'),
    ('sound/items/invisibility.wav',           'S_Pickup_Invis',    'Sounds/Items'),
    ('sound/items/regeneration.wav',           'S_Pickup_Regen',    'Sounds/Items'),
    ('sound/items/protect.wav',                'S_Pickup_BattleSuit','Sounds/Items'),
    ('sound/items/poweruprespawn.wav',         'S_Respawn_Powerup', 'Sounds/Items'),
    ('sound/items/respawn1.wav',               'S_Respawn_Item',    'Sounds/Items'),
    ('sound/items/telein.wav',                 'S_TeleportIn',      'Sounds/Items'),
    ('sound/items/teleout.wav',                'S_TeleportOut',     'Sounds/Items'),
    ('sound/items/wearoff.wav',                'S_PowerupWearoff',  'Sounds/Items'),
]

def load_shader_scripts():
    """Parse scripts/*.shader -> {shader_name: first diffuse-ish map path}."""
    table = {}
    sdir = os.path.join(ASSETS, 'scripts')
    for fn in sorted(os.listdir(sdir)):
        if not fn.endswith('.shader'):
            continue
        name, depth, maps = None, 0, []
        for raw in open(os.path.join(sdir, fn), errors='ignore'):
            line = raw.split('//')[0].strip()
            if not line:
                continue
            if line == '{':
                depth += 1
            elif line == '}':
                depth -= 1
                if depth == 0 and name:
                    if name not in table and maps:
                        # prefer a models/ texture, else first non-fx map
                        pick = next((m for m in maps if m.startswith('models/')), None)
                        pick = pick or next((m for m in maps
                                             if not m.startswith(('gfx/', 'textures/sfx'))), maps[0])
                        table[name] = pick
                    name, maps = None, []
            elif depth == 0:
                name = line.lower()
            else:
                toks = line.split()
                if toks and toks[0].lower() in ('map', 'clampmap') and toks[1] != '$lightmap':
                    maps.append(toks[1].replace('\\', '/'))
    return table

SHADER_TABLE = None

def find_file(base):
    base = base.replace('\\', '/').rsplit('.', 1)[0]
    for ext in ('.tga', '.jpg', '.png'):
        if os.path.isfile(os.path.join(ASSETS, base + ext)):
            return base + ext
    return None

def find_texture(shader, md3_rel):
    """Resolve an MD3 shader ref to an image file under ASSETS."""
    global SHADER_TABLE
    if SHADER_TABLE is None:
        SHADER_TABLE = load_shader_scripts()
    hit = find_file(shader)
    if hit:
        return hit
    scripted = SHADER_TABLE.get(shader.replace('\\', '/').lower())
    if scripted:
        hit = find_file(scripted)
        if hit:
            return hit
    # last resort: largest image in the model's own directory
    mdir = os.path.dirname(md3_rel)
    best, best_sz = None, 0
    d = os.path.join(ASSETS, mdir)
    for fn in os.listdir(d):
        if fn.lower().endswith(('.tga', '.jpg', '.png')) and not fn.startswith('f_'):
            sz = os.path.getsize(os.path.join(d, fn))
            if sz > best_sz:
                best, best_sz = mdir + '/' + fn, sz
    return best

def main():
    if os.path.isdir(STAGING):
        shutil.rmtree(STAGING)
    os.makedirs(STAGING)
    manifest = {'meshes': [], 'sounds': []}
    copied_tex = {}

    for rel, name, folder in MODELS:
        src = os.path.join(ASSETS, rel)
        if not os.path.isfile(src):
            print(f'MISSING model: {rel}'); continue
        surfs = read_md3(src)
        out_dir = os.path.join(STAGING, folder)
        os.makedirs(out_dir, exist_ok=True)
        obj_path = os.path.join(out_dir, name + '.obj')
        write_obj(surfs, obj_path)
        entry = {'name': name, 'folder': folder,
                 'obj': os.path.abspath(obj_path), 'surfaces': []}
        for s in surfs:
            tex_rel = find_texture(s['shaders'][0], rel) if s['shaders'] else None
            tex_staged = None
            if tex_rel:
                if tex_rel not in copied_tex:
                    tdir = os.path.join(STAGING, 'Textures')
                    os.makedirs(tdir, exist_ok=True)
                    flat = tex_rel.replace('/', '_')
                    dst = os.path.join(tdir, flat)
                    shutil.copy2(os.path.join(ASSETS, tex_rel), dst)
                    copied_tex[tex_rel] = os.path.abspath(dst)
                tex_staged = copied_tex[tex_rel]
            entry['surfaces'].append({'name': s['name'],
                                      'shader': s['shaders'][0] if s['shaders'] else '',
                                      'texture': tex_staged})
        manifest['meshes'].append(entry)
        print(f'{name}: {len(surfs)} surfaces, '
              f'tex={[os.path.basename(x["texture"]) if x["texture"] else None for x in entry["surfaces"]]}')

    for rel, name, folder in SOUNDS:
        src = os.path.join(ASSETS, rel)
        if not os.path.isfile(src):
            print(f'MISSING sound: {rel}'); continue
        out_dir = os.path.join(STAGING, folder)
        os.makedirs(out_dir, exist_ok=True)
        dst = os.path.join(out_dir, name + '.wav')
        shutil.copy2(src, dst)
        manifest['sounds'].append({'name': name, 'folder': folder,
                                   'wav': os.path.abspath(dst)})

    mpath = os.path.join(STAGING, 'manifest.json')
    with open(mpath, 'w') as f:
        json.dump(manifest, f, indent=1)
    print(f'\nStaged {len(manifest["meshes"])} meshes, {len(copied_tex)} textures, '
          f'{len(manifest["sounds"])} sounds -> {os.path.abspath(STAGING)}')

if __name__ == '__main__':
    main()
