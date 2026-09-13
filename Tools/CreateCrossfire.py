# ArenaFramework - builds /Game/Arena/Maps/DM_Crossfire, the first FFA arena
# (plan M3; dm17 "The Longest Yard" flavored: platform tiers over a kill void).
# Run headless:
#   UnrealEditor-Cmd.exe ArenaGame.uproject -ExecutePythonScript="Tools/CreateCrossfire.py"
# Item circuit: RL center deck, Railgun on the high perch, RA on the east tower,
# YA west deck, Mega across the bobbing platform, Quad mid-deck south.

import unreal

LEVEL_PATH = "/Game/Arena/Maps/DM_Crossfire"

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

cube = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube.Cube")
assert cube, "BasicShapes cube not found"

def vec(x, y, z):
    return unreal.Vector(float(x), float(y), float(z))

def rot(pitch=0.0, yaw=0.0, roll=0.0):
    r = unreal.Rotator()
    r.pitch = float(pitch)
    r.yaw = float(yaw)
    r.roll = float(roll)
    return r

def spawn(cls, label, location, rotation=None):
    actor = eas.spawn_actor_from_class(cls, location, rotation or rot())
    actor.set_actor_label(label)
    return actor

def spawn_platform(label, x, y, top_z, sx, sy, sz=1.0):
    half_h = 50.0 * sz
    actor = spawn(unreal.StaticMeshActor, label, vec(x, y, top_z - half_h))
    actor.get_editor_property("static_mesh_component").set_static_mesh(cube)
    actor.set_actor_scale3d(vec(sx, sy, sz))
    return actor

def make_pickup(label, pos, item_class):
    pickup = spawn(unreal.ArenaPickupSpawner, label, vec(*pos))
    pickup.set_editor_property("item_definition", item_class)
    return pickup

def make_jump_pad(label, pad_pos, apex_pos):
    target = spawn(unreal.TargetPoint, label + "_Apex", vec(*apex_pos))
    pad = spawn(unreal.ArenaJumpPad, label, vec(*pad_pos))
    pad.set_editor_property("apex_target", target)
    mesh = pad.get_editor_property("pad_mesh")
    mesh.set_static_mesh(cube)
    mesh.set_relative_scale3d(vec(2, 2, 0.2))
    mesh.set_relative_location(vec(0, 0, -25), False, False)
    return pad

# --- Level ------------------------------------------------------------------------
if unreal.EditorAssetLibrary.does_asset_exist(LEVEL_PATH):
    les.load_level(LEVEL_PATH)
    destroy_types = (
        unreal.StaticMeshActor, unreal.TargetPoint, unreal.PlayerStart,
        unreal.DirectionalLight, unreal.SkyLight, unreal.SkyAtmosphere,
        unreal.ArenaJumpPad, unreal.ArenaTeleporter, unreal.ArenaTeleportDestination,
        unreal.ArenaHurtVolume, unreal.ArenaMoverPlatform, unreal.ArenaPickupSpawner,
        unreal.NavMeshBoundsVolume,
    )
    for actor in list(eas.get_all_level_actors()):
        if isinstance(actor, destroy_types):
            eas.destroy_actor(actor)
elif not les.new_level(LEVEL_PATH):
    raise RuntimeError("failed to create level %s" % LEVEL_PATH)

# --- Void: kill volume far below everything ----------------------------------------
void = spawn(unreal.ArenaHurtVolume, "KillVolume_TheVoid", vec(0, 0, -1500))
void.set_editor_property("instant_kill", True)
void.get_editor_property("trigger_volume").set_editor_property("box_extent", vec(12000, 12000, 200))

# --- Platforms ----------------------------------------------------------------------
spawn_platform("Deck_Main", 0, 0, 0, 20, 26, 1)              # 2000 x 2600 main deck
spawn_platform("Tower_West", -1800, 0, 400, 8, 8, 1)
spawn_platform("Tower_East", 1800, 0, 400, 8, 8, 1)
spawn_platform("Perch_Rail", 0, 1800, 800, 6, 6, 1)          # the dm17 rail perch
spawn_platform("Isle_Mega", 1200, -2600, 300, 4, 4, 1)       # across the bob ride

# Bobbing platform bridging deck south edge -> Mega isle.
bob = spawn(unreal.ArenaMoverPlatform, "Mover_MegaBob", vec(-600, -2600, 250))
bob_mesh = bob.get_editor_property("platform_mesh")
bob_mesh.set_static_mesh(cube)
bob.set_actor_scale3d(vec(3, 3, 0.5))
bob.set_editor_property("mode", unreal.ArenaMoverMode.LOOP)
bob.set_editor_property("move_offset", vec(1400, 0, 0))
bob.set_editor_property("period", 8.0)

# --- Jump pads: deck -> towers, deck -> perch, deck -> bob start --------------------
make_jump_pad("Pad_ToWest", (-1300, 200, 25), (-1800, 0, 800))
make_jump_pad("Pad_ToEast", (1300, 200, 25), (1800, 0, 800))
make_jump_pad("Pad_ToPerch", (0, 1150, 25), (0, 1800, 1250))
make_jump_pad("Pad_ToBob", (-500, -1150, 25), (-700, -2400, 700))

# Teleporter: deck west -> east tower top (fast rotation escape).
tp_dest = spawn(unreal.ArenaTeleportDestination, "TP_Dest_EastTower", vec(1800, 200, 470), rot(yaw=180))
tp = spawn(unreal.ArenaTeleporter, "Teleporter_DeckWest", vec(-900, 800, 100))
tp.set_editor_property("destination", tp_dest)

# --- Item circuit --------------------------------------------------------------------
make_pickup("P_W_Rocket", (0, 0, 60), unreal.ArenaID_WeaponRocketLauncher)
make_pickup("P_A_Rockets", (200, 0, 60), unreal.ArenaID_AmmoRockets)
make_pickup("P_W_Rail", (0, 1800, 860), unreal.ArenaID_WeaponRailgun)
make_pickup("P_A_Slugs", (200, 1800, 860), unreal.ArenaID_AmmoSlugs)
make_pickup("P_W_Shotgun", (-900, -800, 60), unreal.ArenaID_WeaponShotgun)
make_pickup("P_W_Plasma", (900, 800, 60), unreal.ArenaID_WeaponPlasmaGun)
make_pickup("P_W_Grenade", (-1800, 200, 460), unreal.ArenaID_WeaponGrenadeLauncher)
make_pickup("P_RA_EastTower", (1800, -200, 460), unreal.ArenaID_RedArmor)
# NOT at (-900, 800): that is inside the teleporter trigger (150x150 footprint) -
# players got teleported before they could grab the armor.
make_pickup("P_YA_DeckWest", (-500, 800, 60), unreal.ArenaID_YellowArmor)
make_pickup("P_Mega_Isle", (1200, -2600, 360), unreal.ArenaID_MegaHealth)
make_pickup("P_Quad_DeckSouth", (0, -800, 60), unreal.ArenaID_Quad)
make_pickup("P_H25_West", (-1600, 400, 460), unreal.ArenaID_Health25)
make_pickup("P_H25_East", (1600, 400, 460), unreal.ArenaID_Health25)
make_pickup("P_Shard_Perch0", (-150, 1650, 860), unreal.ArenaID_ArmorShard)
make_pickup("P_Shard_Perch1", (-150, 1950, 860), unreal.ArenaID_ArmorShard)

# --- Player starts (deck edges + towers) ---------------------------------------------
starts = ((-800, 1000), (800, 1000), (-800, -1000), (800, -1000),
          (0, 400), (-1800, 300), (1800, 300), (0, -400))
for i, (x, y) in enumerate(starts):
    z = 500 if abs(x) == 1800 else 100
    spawn(unreal.PlayerStart, "Start_%d" % i, vec(x, y, z))

# --- Navigation --------------------------------------------------------------------
nav = spawn(unreal.NavMeshBoundsVolume, "NavBounds", vec(0, -400, 200))
nav.set_actor_scale3d(vec(35, 40, 12))  # covers deck/towers/perch/isle
# Headless authoring saves an empty navmesh and runtime Dynamic generation never does a
# full build - force a rebuild on load so bots can path (see CreateCTFArena.py).
for a in eas.get_all_level_actors():
    if a.get_class().get_name() == "RecastNavMesh":
        a.set_editor_property("force_rebuild_on_load", True)

# --- Lighting (fully dynamic; no lighting builds ever) --------------------------------
sun = spawn(unreal.DirectionalLight, "Sun", vec(0, 0, 3000), rot(pitch=-55, yaw=45))
sun_comp = sun.get_editor_property("directional_light_component")
sun_comp.set_editor_property("intensity", 8.0)
sun_comp.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
sky = spawn(unreal.SkyLight, "SkyLight", vec(0, 0, 3000))
sky_comp = sky.get_editor_property("light_component")
sky_comp.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
sky_comp.set_editor_property("real_time_capture", True)
spawn(unreal.SkyAtmosphere, "SkyAtmosphere", vec(0, 0, 0))

# --- Save ------------------------------------------------------------------------------
if not unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True):
    raise RuntimeError("failed to save %s" % LEVEL_PATH)

unreal.log("DM_Crossfire created and saved OK")
