"""Stage OpenArena assets for UE import.

Reads extracted pk3 content from Saved/OpenArena/assets, converts curated
MD3 models to OBJ (frame 0), copies their textures and curated sounds into
Saved/OpenArena/staging/, and writes manifest.json describing meshes,
surface->texture bindings, and sounds. Run with system Python 3:
    python Tools/stage_oa_assets.py
Then run Tools/ImportOAAssets.py inside UnrealEditor-Cmd.
"""
import json, math, os, shutil, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from md3_to_obj import read_md3, write_obj
from md3_lib import read_md3 as read_md3_full, tag_to_ue, parse_animation_cfg, parse_skin, QU_TO_UU
from md3_to_gltf import write_gltf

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

# (main weapon world-mesh UE name, main md3 rel path, flash md3 rel path or
#  None, barrel md3 rel path or None). Main model's tag_flash/tag_barrel
# become sockets on the already-staged SM_W_* mesh; flash/barrel md3s have
# no tags of their own (verified: pure geometry, attach point lives on the
# parent weapon model).
WEAPON_FLASH_BARREL = [
    ('SM_W_Gauntlet', 'models/weapons2/gauntlet/gauntlet.md3',
     None, 'models/weapons2/gauntlet/gauntlet_barrel.md3'),
    ('SM_W_Machinegun', 'models/weapons2/machinegun/machinegun.md3',
     'models/weapons2/machinegun/machinegun_flash.md3', 'models/weapons2/machinegun/machinegun_barrel.md3'),
    ('SM_W_Shotgun', 'models/weapons2/shotgun/shotgun.md3',
     'models/weapons2/shotgun/shotgun_flash.md3', None),
    ('SM_W_GrenadeLauncher', 'models/weapons2/grenadel/grenadel.md3',
     'models/weapons2/grenadel/grenadel_flash.md3', None),
    ('SM_W_RocketLauncher', 'models/weapons2/rocketl/rocketl.md3',
     'models/weapons2/rocketl/rocketl_flash.md3', None),
    ('SM_W_LightningGun', 'models/weapons2/lightning/lightning.md3',
     'models/weapons2/lightning/lightning_flash.md3', None),
    ('SM_W_Railgun', 'models/weapons2/railgun/railgun.md3',
     'models/weapons2/railgun/railgun_flash.md3', None),
    ('SM_W_PlasmaGun', 'models/weapons2/plasma/plasma.md3',
     'models/weapons2/plasma/plasma_flash.md3', None),
    ('SM_W_BFG', 'models/weapons2/bfg/bfg.md3',
     'models/weapons2/bfg/bfg_flash.md3', 'models/weapons2/bfg/bfg_barrel.md3'),
]

# (md3 relative to assets, UE asset name)
GIBS = [
    ('models/gibs/abdomen.md3', 'SM_Gib_Abdomen'),
    ('models/gibs/arm.md3', 'SM_Gib_Arm'),
    ('models/gibs/brain.md3', 'SM_Gib_Brain'),
    ('models/gibs/chest.md3', 'SM_Gib_Chest'),
    ('models/gibs/fist.md3', 'SM_Gib_Fist'),
    ('models/gibs/foot.md3', 'SM_Gib_Foot'),
    ('models/gibs/forearm.md3', 'SM_Gib_Forearm'),
    ('models/gibs/intestine.md3', 'SM_Gib_Intestine'),
    ('models/gibs/intestines.md3', 'SM_Gib_Intestines'),
    ('models/gibs/leg.md3', 'SM_Gib_Leg'),
    ('models/gibs/skull.md3', 'SM_Gib_Skull'),
]

# (image relative to assets, UE asset name, UE folder) - no materials, plain
# textures for canvas/HUD draws (ArenaDebugHUD, H1).
TEXTURES2D = [
    ('icons/iconw_gauntlet.tga', 'T_Icon_W_Gauntlet', 'UI/Icons'),
    ('icons/iconw_machinegun.tga', 'T_Icon_W_Machinegun', 'UI/Icons'),
    ('icons/iconw_shotgun.tga', 'T_Icon_W_Shotgun', 'UI/Icons'),
    ('icons/iconw_grenade.tga', 'T_Icon_W_GrenadeLauncher', 'UI/Icons'),
    ('icons/iconw_rocket.tga', 'T_Icon_W_RocketLauncher', 'UI/Icons'),
    ('icons/iconw_lightning.tga', 'T_Icon_W_LightningGun', 'UI/Icons'),
    ('icons/iconw_railgun.tga', 'T_Icon_W_Railgun', 'UI/Icons'),
    ('icons/iconw_plasma.tga', 'T_Icon_W_PlasmaGun', 'UI/Icons'),
    ('icons/iconw_bfg.tga', 'T_Icon_W_BFG', 'UI/Icons'),
    ('icons/icona_machinegun.tga', 'T_Icon_A_Bullets', 'UI/Icons'),
    ('icons/icona_shotgun.tga', 'T_Icon_A_Shells', 'UI/Icons'),
    ('icons/icona_grenade.tga', 'T_Icon_A_Grenades', 'UI/Icons'),
    ('icons/icona_rocket.tga', 'T_Icon_A_Rockets', 'UI/Icons'),
    ('icons/icona_lightning.tga', 'T_Icon_A_Lightning', 'UI/Icons'),
    ('icons/icona_railgun.tga', 'T_Icon_A_Slugs', 'UI/Icons'),
    ('icons/icona_plasma.tga', 'T_Icon_A_Cells', 'UI/Icons'),
    ('icons/icona_bfg.tga', 'T_Icon_A_BFG', 'UI/Icons'),
    ('icons/iconh_red.tga', 'T_Icon_H_Small', 'UI/Icons'),
    ('icons/iconh_yellow.tga', 'T_Icon_H_SmallCross', 'UI/Icons'),
    ('icons/iconh_green.tga', 'T_Icon_H_Medium', 'UI/Icons'),
    ('icons/iconh_mega.tga', 'T_Icon_H_Mega', 'UI/Icons'),
    ('icons/iconr_red.tga', 'T_Icon_AR_Red', 'UI/Icons'),
    ('icons/iconr_yellow.tga', 'T_Icon_AR_Yellow', 'UI/Icons'),
    ('icons/iconr_shard.tga', 'T_Icon_AR_Shard', 'UI/Icons'),
    ('icons/quad.tga', 'T_Icon_PU_Quad', 'UI/Icons'),
    ('icons/haste.tga', 'T_Icon_PU_Haste', 'UI/Icons'),
    ('icons/invis.tga', 'T_Icon_PU_Invis', 'UI/Icons'),
    ('icons/regen.tga', 'T_Icon_PU_Regen', 'UI/Icons'),
    ('icons/envirosuit.tga', 'T_Icon_PU_BattleSuit', 'UI/Icons'),
    ('icons/medkit.tga', 'T_Icon_PU_Medkit', 'UI/Icons'),
    ('icons/teleporter.tga', 'T_Icon_PU_Teleporter', 'UI/Icons'),
    ('gfx/2d/select.tga', 'T_Select', 'UI/HUD'),
] + [
    (f'gfx/2d/crosshair{c}.tga', f'T_Crosshair_{c.upper()}', 'UI/Crosshairs')
    for c in 'abcdefghij'
]

# Portraits: (model, skin suffix or None for default) -> icon_default/red/blue.tga
PORTRAIT_MODELS = ['sarge', 'angelyss', 'major', 'gargoyle', 'kyonshi', 'liz',
                    'neko', 'beret', 'assassin', 'smarine', 'sorceress']

# announcer/feedback VO (curated subset - full match-flow coverage)
ANNOUNCER_SOUNDS = [
    ('sound/feedback/fight.wav', 'S_VO_Fight', 'Sounds/Announcer'),
    ('sound/feedback/1_minute.wav', 'S_VO_1Minute', 'Sounds/Announcer'),
    ('sound/feedback/5_minute.wav', 'S_VO_5Minute', 'Sounds/Announcer'),
    ('sound/feedback/sudden_death.wav', 'S_VO_SuddenDeath', 'Sounds/Announcer'),
    ('sound/feedback/prepare.wav', 'S_VO_Prepare', 'Sounds/Announcer'),
    ('sound/feedback/one.wav', 'S_VO_Count1', 'Sounds/Announcer'),
    ('sound/feedback/two.wav', 'S_VO_Count2', 'Sounds/Announcer'),
    ('sound/feedback/three.wav', 'S_VO_Count3', 'Sounds/Announcer'),
    ('sound/feedback/impressive.wav', 'S_VO_Impressive', 'Sounds/Announcer'),
    ('sound/feedback/excellent.wav', 'S_VO_Excellent', 'Sounds/Announcer'),
    ('sound/feedback/humiliation.wav', 'S_VO_Humiliation', 'Sounds/Announcer'),
    ('sound/feedback/denied.wav', 'S_VO_Denied', 'Sounds/Announcer'),
    ('sound/feedback/perfect.wav', 'S_VO_Perfect', 'Sounds/Announcer'),
    ('sound/feedback/takenlead.wav', 'S_VO_TakenLead', 'Sounds/Announcer'),
    ('sound/feedback/lostlead.wav', 'S_VO_LostLead', 'Sounds/Announcer'),
    ('sound/feedback/tiedlead.wav', 'S_VO_TiedLead', 'Sounds/Announcer'),
    ('sound/feedback/teamstied.wav', 'S_VO_TeamsTied', 'Sounds/Announcer'),
    ('sound/feedback/redleads.wav', 'S_VO_RedLeads', 'Sounds/Announcer'),
    ('sound/feedback/blueleads.wav', 'S_VO_BlueLeads', 'Sounds/Announcer'),
    ('sound/feedback/youwin.wav', 'S_VO_YouWin', 'Sounds/Announcer'),
    ('sound/feedback/youlose.wav', 'S_VO_YouLose', 'Sounds/Announcer'),
    ('sound/feedback/hit.wav', 'S_HitConfirm', 'Sounds/Announcer'),
    ('sound/feedback/vote_now.wav', 'S_VO_VoteNow', 'Sounds/Announcer'),
    ('sound/feedback/vote_passed.wav', 'S_VO_VotePassed', 'Sounds/Announcer'),
    ('sound/feedback/vote_failed.wav', 'S_VO_VoteFailed', 'Sounds/Announcer'),
]

# Teamplay flag VO (16, matches OA's teamplay/ dir exactly).
TEAMPLAY_SOUNDS = [
    ('sound/teamplay/flagcapture_yourteam.wav', 'S_Flag_CaptureOurs', 'Sounds/Teamplay'),
    ('sound/teamplay/flagcapture_opponent.wav', 'S_Flag_CaptureTheirs', 'Sounds/Teamplay'),
    ('sound/teamplay/flagreturn_yourteam.wav', 'S_Flag_ReturnOurs', 'Sounds/Teamplay'),
    ('sound/teamplay/flagreturn_opponent.wav', 'S_Flag_ReturnTheirs', 'Sounds/Teamplay'),
    ('sound/teamplay/flagtaken_yourteam.wav', 'S_Flag_TakenOurs', 'Sounds/Teamplay'),
    ('sound/teamplay/flagtaken_opponent.wav', 'S_Flag_TakenTheirs', 'Sounds/Teamplay'),
    ('sound/teamplay/voc_base_attack.wav', 'S_VO_BaseAttack', 'Sounds/Teamplay'),
    ('sound/teamplay/voc_blue_returned.wav', 'S_VO_BlueReturned', 'Sounds/Teamplay'),
    ('sound/teamplay/voc_blue_scores.wav', 'S_VO_BlueScores', 'Sounds/Teamplay'),
    ('sound/teamplay/voc_red_returned.wav', 'S_VO_RedReturned', 'Sounds/Teamplay'),
    ('sound/teamplay/voc_red_scores.wav', 'S_VO_RedScores', 'Sounds/Teamplay'),
    ('sound/teamplay/voc_enemy_1flag.wav', 'S_VO_EnemyHas1Flag', 'Sounds/Teamplay'),
    ('sound/teamplay/voc_enemy_flag.wav', 'S_VO_EnemyHasFlag', 'Sounds/Teamplay'),
    ('sound/teamplay/voc_team_1flag.wav', 'S_VO_TeamHas1Flag', 'Sounds/Teamplay'),
    ('sound/teamplay/voc_team_flag.wav', 'S_VO_TeamHasFlag', 'Sounds/Teamplay'),
    ('sound/teamplay/voc_you_flag.wav', 'S_VO_YouHaveFlag', 'Sounds/Teamplay'),
]

# Footsteps: 7 sets x 4 variants + land + gib (matches sound/player/footsteps/).
FOOTSTEP_SETS = ['boot', 'clank', 'energy', 'flesh', 'mech', 'splash', 'step']
FOOTSTEP_SOUNDS = [
    (f'sound/player/footsteps/{fs}{i}.wav', f'S_Step_{fs.capitalize()}{i}', 'Sounds/Footsteps')
    for fs in FOOTSTEP_SETS for i in (1, 2, 3, 4)
] + [
    ('sound/player/land1.wav', 'S_Land', 'Sounds/Footsteps'),
    ('sound/player/gibsplt1.wav', 'S_GibSplat', 'Sounds/Footsteps'),
    ('sound/player/gibimp1.wav', 'S_GibImpact1', 'Sounds/Footsteps'),
    ('sound/player/gibimp2.wav', 'S_GibImpact2', 'Sounds/Footsteps'),
    ('sound/player/gibimp3.wav', 'S_GibImpact3', 'Sounds/Footsteps'),
]

# Per-model voice set (Q3 standard: death1-3, drown, fall1, falling1, gasp,
# jump1, pain100/75/50/25_1, taunt). Extension varies per model (neko/
# sorceress ship .ogg instead of .wav - both handled, see stage_voice()).
VOICE_MODELS = ['sarge', 'angelyss', 'major', 'gargoyle', 'kyonshi', 'liz',
                'neko', 'beret', 'assassin', 'smarine', 'sorceress']
VOICE_FILES = ['death1', 'death2', 'death3', 'drown', 'fall1', 'falling1',
               'gasp', 'jump1', 'pain100_1', 'pain75_1', 'pain50_1', 'pain25_1', 'taunt']

# Music (attempt-stage; ImportOAAssets.py's OGG test decides if usable).
MUSIC_TRACKS = ['OA01', 'OA02', 'OA06', 'OA07', 'OA08', 'OA13', 'OA14']

# 11 models with a genuine distinct playable body (verified via pk3 audit -
# see PLAN_OA_INTEGRATION.md: "Grism" is a sarge skin, "Hunter"/hnt has no
# .md3 at all). Bot-name round-robin (13 display names) happens in C++.
PLAYER_MODELS = ['sarge', 'angelyss', 'major', 'gargoyle', 'kyonshi', 'liz',
                  'neko', 'beret', 'assassin', 'smarine', 'sorceress']
SKIN_VARIANTS = ['default', 'red', 'blue']


def load_shader_scripts():
    """Parse scripts/*.shader -> {shader_name: {'map': first diffuse-ish map
    path, 'masked': any-stage alphaFunc (Q3 alpha-test cutout), 'two_sided':
    shader-level cull disable/none/twosided}}."""
    table = {}
    sdir = os.path.join(ASSETS, 'scripts')
    for fn in sorted(os.listdir(sdir)):
        if not fn.endswith('.shader'):
            continue
        name, depth, maps = None, 0, []
        masked, two_sided = False, False
        with open(os.path.join(sdir, fn), errors='ignore') as source:
            lines = source.readlines()
        for raw in lines:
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
                        table[name] = {'map': pick, 'masked': masked, 'two_sided': two_sided}
                    name, maps = None, []
                    masked, two_sided = False, False
            elif depth == 0:
                name = line.lower()
            else:
                toks = line.split()
                if len(toks) > 2 and toks[0].lower() == 'animmap':
                    maps.append(toks[2].replace('\\', '/'))
                elif len(toks) > 1 and toks[0].lower() in ('map', 'clampmap') and toks[1] != '$lightmap':
                    maps.append(toks[1].replace('\\', '/'))
                elif toks and toks[0].lower() == 'alphafunc':
                    masked = True
                elif (depth == 1 and len(toks) >= 2 and toks[0].lower() == 'cull'
                      and toks[1].lower() in ('disable', 'none', 'twosided')):
                    two_sided = True
    return table

SHADER_TABLE = None
STATIC_SHADER_TABLE = None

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
    # table keys are extensionless shader names; refs often carry .tga
    scripted = SHADER_TABLE.get(shader.replace('\\', '/').rsplit('.', 1)[0].lower())
    if scripted:
        hit = find_file(scripted['map'])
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

def stage_texture(tex_rel, copied_tex):
    """Copy a resolved texture path under STAGING/Textures, deduped. Returns
    the staged absolute path (or None if tex_rel is None)."""
    if not tex_rel:
        return None
    if tex_rel not in copied_tex:
        tdir = os.path.join(STAGING, 'Textures')
        os.makedirs(tdir, exist_ok=True)
        dst = os.path.join(tdir, tex_rel.replace('/', '_'))
        shutil.copy2(os.path.join(ASSETS, tex_rel), dst)
        copied_tex[tex_rel] = os.path.abspath(dst)
    return copied_tex[tex_rel]


def stage_mesh_entry(rel, name, folder, copied_tex):
    """MD3 (frame 0) -> OBJ + manifest mesh entry, shared by MODELS/GIBS/
    flash+barrel staging."""
    src = os.path.join(ASSETS, rel)
    if not os.path.isfile(src):
        print(f'MISSING model: {rel}')
        return None
    surfs = read_md3(src)
    out_dir = os.path.join(STAGING, folder)
    os.makedirs(out_dir, exist_ok=True)
    obj_path = os.path.join(out_dir, name + '.obj')
    write_obj(surfs, obj_path)
    entry = {'name': name, 'folder': folder, 'obj': os.path.abspath(obj_path), 'surfaces': []}
    for s in surfs:
        tex_rel = find_texture(s['shaders'][0], rel) if s['shaders'] else None
        shader_ref = s['shaders'][0] if s['shaders'] else ''
        flags = (SHADER_TABLE or {}).get(shader_ref.lower().rsplit('.', 1)[0], {})
        from q3shader import load_shader_scripts as load_render_shaders, classify_shader_stages
        global STATIC_SHADER_TABLE
        if STATIC_SHADER_TABLE is None:
            STATIC_SHADER_TABLE = load_render_shaders(ASSETS)
        shader = STATIC_SHADER_TABLE.get(shader_ref.lower())
        blend = classify_shader_stages(shader)
        entry['surfaces'].append({'name': s['name'],
                                  'shader': s['shaders'][0] if s['shaders'] else '',
                                  'blend': blend, 'two_sided': flags.get('two_sided', False),
                                  'texture': stage_texture(tex_rel, copied_tex)})
    print(f'{name}: {len(surfs)} surfaces, '
          f'tex={[os.path.basename(x["texture"]) if x["texture"] else None for x in entry["surfaces"]]}')
    return entry


def stage_weapon_flash_barrel(manifest, copied_tex):
    """Sockets (from the main weapon model's tag_flash/tag_barrel, in FINAL UE
    SPACE) on the already-staged SM_W_* entry, plus SM_X_<W>Flash (additive)
    and SM_W_<W>Barrel meshes."""
    by_name = {m['name']: m for m in manifest['meshes']}
    for main_name, main_rel, flash_rel, barrel_rel in WEAPON_FLASH_BARREL:
        main_entry = by_name.get(main_name)
        if main_entry is None:
            print(f'MISSING main weapon mesh for sockets: {main_name}')
            continue
        main_src = os.path.join(ASSETS, main_rel)
        if not os.path.isfile(main_src):
            print(f'MISSING weapon model: {main_rel}')
            continue
        full = read_md3_full(main_src)
        tags = full['tags_by_frame'][0] if full['num_frames'] else {}
        sockets = []
        for tag_name in ('tag_flash', 'tag_barrel'):
            tag = tags.get(tag_name)
            if not tag:
                continue
            origin_ue, quat, scale = tag_to_ue(tag)
            sockets.append({'name': tag_name, 'location': list(origin_ue),
                            'rotation': list(quat), 'scale': scale})
        if sockets:
            main_entry['sockets'] = sockets

        weapon_key = main_name.replace('SM_W_', '')
        if flash_rel:
            entry = stage_mesh_entry(flash_rel, f'SM_X_{weapon_key}Flash', 'Weapons/Flash', copied_tex)
            if entry:
                entry['additive'] = True
                manifest['meshes'].append(entry)
        if barrel_rel:
            entry = stage_mesh_entry(barrel_rel, f'SM_W_{weapon_key}Barrel', 'Weapons/Barrel', copied_tex)
            if entry:
                manifest['meshes'].append(entry)


def stage_gibs(manifest, copied_tex):
    for rel, name in GIBS:
        entry = stage_mesh_entry(rel, name, 'Gibs', copied_tex)
        if entry:
            manifest['meshes'].append(entry)


def stage_textures2d(manifest):
    manifest['textures2d'] = []
    tdir = os.path.join(STAGING, 'Textures2D')
    os.makedirs(tdir, exist_ok=True)
    for rel, name, folder in TEXTURES2D:
        src = os.path.join(ASSETS, rel)
        if not os.path.isfile(src):
            print(f'MISSING texture2d: {rel}')
            continue
        dst = os.path.join(tdir, name + os.path.splitext(rel)[1])
        shutil.copy2(src, dst)
        manifest['textures2d'].append({'name': name, 'folder': folder, 'file': os.path.abspath(dst)})

    # Portraits: models/players/<model>/icon_default|red|blue.tga -> T_Portrait_<Model>[_Red|_Blue]
    for model in PORTRAIT_MODELS:
        for suffix, tag in (('default', ''), ('red', '_Red'), ('blue', '_Blue')):
            rel = f'models/players/{model}/icon_{suffix}.tga'
            src = os.path.join(ASSETS, rel)
            # Sorceress ships only red/blue icons; its standard drow skin is blue.
            if model == 'sorceress' and suffix == 'default' and not os.path.isfile(src):
                src = os.path.join(ASSETS, 'models/players/sorceress/icon_blue.tga')
            if not os.path.isfile(src):
                continue
            name = f'T_Portrait_{model.capitalize()}{tag}'
            dst = os.path.join(tdir, name + '.tga')
            shutil.copy2(src, dst)
            manifest['textures2d'].append({'name': name, 'folder': 'UI/Portraits', 'file': os.path.abspath(dst)})

    # Levelshots: levelshots/<bsp>.tga -> T_Levelshot_<bsp>
    ls_dir = os.path.join(ASSETS, 'levelshots')
    if os.path.isdir(ls_dir):
        for fn in sorted(os.listdir(ls_dir)):
            if not fn.lower().endswith(('.tga', '.jpg')):
                continue
            bsp_name = os.path.splitext(fn)[0]
            name = f'T_Levelshot_{bsp_name}'
            dst = os.path.join(tdir, name + os.path.splitext(fn)[1])
            shutil.copy2(os.path.join(ls_dir, fn), dst)
            manifest['textures2d'].append({'name': name, 'folder': 'UI/Levelshots', 'file': os.path.abspath(dst)})

    print(f'Staged {len(manifest["textures2d"])} 2D textures (icons/crosshairs/portraits/levelshots)')


def stage_sound_list(manifest, sound_list):
    for rel, name, folder in sound_list:
        src = os.path.join(ASSETS, rel)
        if not os.path.isfile(src):
            print(f'MISSING sound: {rel}')
            continue
        out_dir = os.path.join(STAGING, folder)
        os.makedirs(out_dir, exist_ok=True)
        ext = os.path.splitext(rel)[1]
        dst = os.path.join(out_dir, name + ext)
        shutil.copy2(src, dst)
        manifest['sounds'].append({'name': name, 'folder': folder, 'wav': os.path.abspath(dst)})


def stage_voices(manifest):
    """Per-model voice set; extension varies (neko/sorceress ship .ogg)."""
    staged = 0
    for model in VOICE_MODELS:
        out_dir = os.path.join(STAGING, 'Sounds', 'Voices', model.capitalize())
        for base in VOICE_FILES:
            src = None
            for ext in ('.wav', '.ogg'):
                cand = os.path.join(ASSETS, 'sound', 'player', model, base + ext)
                if os.path.isfile(cand):
                    src = cand
                    break
            if src is None:
                continue
            os.makedirs(out_dir, exist_ok=True)
            name = f'S_Voice_{model.capitalize()}_{base}'
            dst = os.path.join(out_dir, name + os.path.splitext(src)[1])
            shutil.copy2(src, dst)
            manifest['sounds'].append({'name': name, 'folder': f'Sounds/Voices/{model.capitalize()}',
                                       'wav': os.path.abspath(dst)})
            staged += 1
    print(f'Staged {staged} per-model voice lines across {len(VOICE_MODELS)} models')


def stage_music(manifest):
    """Attempt-stage; ImportOAAssets.py's OGG import test decides usability."""
    manifest['music'] = []
    out_dir = os.path.join(STAGING, 'Music')
    for track in MUSIC_TRACKS:
        src = os.path.join(ASSETS, 'music', track + '.ogg')
        if not os.path.isfile(src):
            print(f'MISSING music track: {track}')
            continue
        os.makedirs(out_dir, exist_ok=True)
        dst = os.path.join(out_dir, f'M_{track}.ogg')
        shutil.copy2(src, dst)
        manifest['music'].append({'name': f'M_{track}', 'ogg': os.path.abspath(dst)})
    print(f'Staged {len(manifest["music"])} music tracks (attempt - OGG import gated at import time)')


def skin_ref_entry(shader_ref, main_rel, copied_tex):
    """A .skin/MD3 shader ref -> {'texture': staged path or None, 'masked':
    bool, 'two_sided': bool}. A .skin entry names a Q3 *shader* first, a plain
    image file second: 'models/players/hnt/hair.tga' has no such file anywhere
    - the real engine strips the extension and finds the scripted shader
    models/players/hnt/hair (which maps skin.tga behind an alphaFunc cutout).
    Flags come from the scripted shader even when the plain image file exists
    (hnt/clothes.tga is a real file AND an alpha-tested shader - rendering it
    opaque smears the whole torso, the original angelyss bot-skin bug)."""
    global SHADER_TABLE
    if SHADER_TABLE is None:
        SHADER_TABLE = load_shader_scripts()
    scripted = SHADER_TABLE.get(shader_ref.replace('\\', '/').rsplit('.', 1)[0].lower())
    tex_rel = find_texture(shader_ref, main_rel)
    return {'texture': stage_texture(tex_rel, copied_tex),
            'masked': bool(scripted and scripted['masked']),
            'two_sided': bool(scripted and scripted['two_sided'])}


def skin_surface_map(model_dir, part, variant, main_rel, copied_tex):
    """surfaceName -> skin_ref_entry dict for one model part + skin variant.
    Explicit <part>_<variant>.skin if present; else (only ever 'default')
    fall back to the MD3's own embedded shader per surface, same resolution
    regular pickup meshes use."""
    skin_path = os.path.join(ASSETS, model_dir, f'{part}_{variant}.skin')
    result = {}
    if os.path.isfile(skin_path):
        for surf_name, tex_ref in parse_skin(skin_path).items():
            result[surf_name] = skin_ref_entry(tex_ref, main_rel, copied_tex)
        return result
    # default fallback: embedded MD3 shader per surface (find_texture, same as MODELS)
    full = read_md3_full(os.path.join(ASSETS, main_rel))
    for s in full['surfaces']:
        result[s['name']] = (skin_ref_entry(s['shaders'][0], main_rel, copied_tex)
                             if s['shaders'] else
                             {'texture': None, 'masked': False, 'two_sided': False})
    return result


def stage_players(manifest, copied_tex):
    manifest['players'] = []
    out_root = os.path.join(STAGING, 'Players')
    for model in PLAYER_MODELS:
        model_dir = f'models/players/{model}'
        lower_rel, upper_rel, head_rel = (f'{model_dir}/lower.md3', f'{model_dir}/upper.md3', f'{model_dir}/head.md3')
        cfg_rel = f'{model_dir}/animation.cfg'
        if not all(os.path.isfile(os.path.join(ASSETS, r)) for r in (lower_rel, upper_rel, head_rel, cfg_rel)):
            print(f'MISSING player model parts: {model}')
            continue

        model_out = os.path.join(out_root, model.capitalize())
        os.makedirs(model_out, exist_ok=True)

        lower_full = read_md3_full(os.path.join(ASSETS, lower_rel))
        upper_full = read_md3_full(os.path.join(ASSETS, upper_rel))

        lower_gltf = os.path.join(model_out, 'lower.gltf')
        upper_gltf = os.path.join(model_out, 'upper.gltf')
        write_gltf(lower_full, lower_gltf)
        write_gltf(upper_full, upper_gltf)

        head_surfs = read_md3(os.path.join(ASSETS, head_rel))  # frame-0 shim, head is 1 frame
        head_obj = os.path.join(model_out, 'head.obj')
        write_obj(head_surfs, head_obj)

        cfg = parse_animation_cfg(os.path.join(ASSETS, cfg_rel))

        def tag_track(full, tag_name, force_unit_scale=False):
            track = []
            for frame_tags in full['tags_by_frame']:
                tag = frame_tags.get(tag_name)
                if tag is None:
                    track.append(None)
                    continue
                origin_ue, quat, scale = tag_to_ue(tag)
                track.append({'location': list(origin_ue), 'rotation': list(quat),
                              'scale': 1.0 if force_unit_scale else scale})
            return track

        # tag_head's baked scale is only real when it's correcting a genuinely
        # undersized head.md3 (neko/angelyss: raw head bbox diagonal ~10-13uu,
        # scaled by ~4.67x lands at ~35-60uu - a normal human head). liz and
        # sorceress have head meshes that are ALREADY normal-to-large (raw
        # diagonal ~60-75uu) - the same ~4.67x tag scale on top of that blows
        # them up to a 300-400uu floating head (confirmed live: a giant green
        # lizard head clipping through the map in a headless screenshot test).
        # Only trust the extracted scale when the result stays head-sized.
        head_verts = [v for s in head_surfs for v in s['verts']] if head_surfs else []
        if head_verts:
            hxs = [v[0] for v in head_verts]; hys = [v[1] for v in head_verts]; hzs = [v[2] for v in head_verts]
            head_diag_uu = math.sqrt((max(hxs) - min(hxs)) ** 2 + (max(hys) - min(hys)) ** 2 +
                                      (max(hzs) - min(hzs)) ** 2) * QU_TO_UU
        else:
            head_diag_uu = 0.0
        SANE_HEAD_DIAG_UU = 90.0
        raw_tag_head = tag_track(upper_full, 'tag_head')
        head_scales = [f['scale'] for f in raw_tag_head if f]
        head_scale_is_sane = not head_scales or head_diag_uu * head_scales[0] <= SANE_HEAD_DIAG_UU

        tag_tracks = {
            # tag_torso is unit-scale (1.0) in every model that was actually
            # checked (sarge/major/gargoyle/kyonshi/neko/angelyss/sorceress/
            # assassin/smarine) - only tag_head/tag_weapon ever legitimately
            # carry a baked scale (chibi heads, oversized guns). liz and beret
            # are the outliers: their lower.md3 tag_torso bakes a bogus ~4.7x/
            # ~3.1x scale (bad export in the source MD3, not an intentional
            # chibi torso like anything above) that UpperComp inherits and
            # HeadComp inherits again on top of - compounding into the
            # "gigantic, clips through walls" bots. Force it to identity here
            # rather than trusting tag_to_ue's extraction for this one tag.
            'tag_torso': tag_track(lower_full, 'tag_torso', force_unit_scale=True),
            'tag_head': raw_tag_head if head_scale_is_sane else tag_track(upper_full, 'tag_head', force_unit_scale=True),
            'tag_weapon': tag_track(upper_full, 'tag_weapon'),
        }

        skins = {}
        for variant in SKIN_VARIANTS:
            skins[variant] = {
                'lower': skin_surface_map(model_dir, 'lower', variant, lower_rel, copied_tex),
                'upper': skin_surface_map(model_dir, 'upper', variant, upper_rel, copied_tex),
                'head': skin_surface_map(model_dir, 'head', variant, head_rel, copied_tex),
            }

        icon_rel = f'{model_dir}/icon_default.tga'
        icon_staged = stage_texture(icon_rel, copied_tex) if os.path.isfile(os.path.join(ASSETS, icon_rel)) else None

        manifest['players'].append({
            'model': model,
            'sex': cfg['sex'],
            'footstep_class': cfg['footsteps'],
            'lower_gltf': os.path.abspath(lower_gltf),
            'upper_gltf': os.path.abspath(upper_gltf),
            'head_obj': os.path.abspath(head_obj),
            'head_surfaces': [s['name'] for s in head_surfs],
            'anims': cfg['anims'],
            'tag_tracks': tag_tracks,
            'skins': skins,
            'icon': icon_staged,
            'lower_frames': lower_full['num_frames'],
            'upper_frames': upper_full['num_frames'],
        })
        print(f'{model}: lower {lower_full["num_frames"]}f, upper {upper_full["num_frames"]}f, '
              f'skins={list(skins.keys())}')

    print(f'Staged {len(manifest["players"])} player models')


def main():
    if os.path.isdir(STAGING):
        shutil.rmtree(STAGING)
    os.makedirs(STAGING)
    manifest = {'meshes': [], 'sounds': []}
    copied_tex = {}

    for rel, name, folder in MODELS:
        entry = stage_mesh_entry(rel, name, folder, copied_tex)
        if entry:
            manifest['meshes'].append(entry)

    stage_weapon_flash_barrel(manifest, copied_tex)
    stage_gibs(manifest, copied_tex)
    stage_textures2d(manifest)
    stage_players(manifest, copied_tex)

    stage_sound_list(manifest, SOUNDS)
    stage_sound_list(manifest, ANNOUNCER_SOUNDS)
    stage_sound_list(manifest, TEAMPLAY_SOUNDS)
    stage_sound_list(manifest, FOOTSTEP_SOUNDS)
    stage_voices(manifest)
    stage_music(manifest)

    mpath = os.path.join(STAGING, 'manifest.json')
    with open(mpath, 'w') as f:
        json.dump(manifest, f, indent=1)
    print(f'\nStaged {len(manifest["meshes"])} meshes, {len(copied_tex)} textures, '
          f'{len(manifest["sounds"])} sounds, {len(manifest.get("textures2d", []))} 2D textures, '
          f'{len(manifest.get("music", []))} music tracks -> {os.path.abspath(STAGING)}')

if __name__ == '__main__':
    main()
