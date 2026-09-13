# ArenaFramework - builds /Game/Arena/Maps/CTF_Face, a mirrored two-base CTF
# arena (plan M7). Red base west, Blue base east, contested middle.
# Run headless:
#   UnrealEditor-Cmd.exe ArenaGame.uproject -ExecutePythonScript="Tools/CreateCTFArena.py"

import unreal

LEVEL_PATH = "/Game/Arena/Maps/CTF_Face"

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

# --- Level ------------------------------------------------------------------------
if unreal.EditorAssetLibrary.does_asset_exist(LEVEL_PATH):
    les.load_level(LEVEL_PATH)
    destroy_types = (
        unreal.StaticMeshActor, unreal.TargetPoint, unreal.PlayerStart,
        unreal.DirectionalLight, unreal.SkyLight, unreal.SkyAtmosphere,
        unreal.ArenaJumpPad, unreal.ArenaTeleporter, unreal.ArenaTeleportDestination,
        unreal.ArenaHurtVolume, unreal.ArenaMoverPlatform, unreal.ArenaPickupSpawner,
        unreal.NavMeshBoundsVolume, unreal.ArenaFlag,
    )
    for actor in list(eas.get_all_level_actors()):
        if isinstance(actor, destroy_types):
            eas.destroy_actor(actor)
elif not les.new_level(LEVEL_PATH):
    raise RuntimeError("failed to create level %s" % LEVEL_PATH)

# --- Field: 12000 x 4000, raised side lanes, base platforms ------------------------
spawn_platform("Field_Main", 0, 0, 0, 120, 40, 1)
spawn_platform("Lane_North", 0, 2200, 50, 100, 8, 0.5)   # flank lanes
spawn_platform("Lane_South", 0, -2200, 50, 100, 8, 0.5)
spawn_platform("Base_Red", -5200, 0, 50, 16, 16, 0.5)   # 50 uu: step-able (max step 56)    # base plinths
spawn_platform("Base_Blue", 5200, 0, 50, 16, 16, 0.5)
# 25-uu half-steps on the field-facing edges: recast refuses the raw 50-uu step
# (plinth tops became disconnected islands - bots camped at the edge), two 25s connect.
spawn_platform("Step_Red", -4300, 0, 25, 2, 8, 0.25)
spawn_platform("Step_Blue", 4300, 0, 25, 2, 8, 0.25)
# Mid cover blocks
for i, (x, y) in enumerate(((0, 0), (-1500, 800), (1500, -800), (-1500, -800), (1500, 800))):
    spawn_platform("Cover_%d" % i, x, y, 250, 3, 3, 2.5)

# --- Flags --------------------------------------------------------------------------
red_flag = spawn(unreal.ArenaFlag, "Flag_Red", vec(-5200, 0, 170))
red_flag.set_editor_property("team_id", 0)
blue_flag = spawn(unreal.ArenaFlag, "Flag_Blue", vec(5200, 0, 170))
blue_flag.set_editor_property("team_id", 1)

# --- Team spawns ---------------------------------------------------------------------
for i, (x, y) in enumerate(((-5600, 600), (-5600, -600), (-4800, 900), (-4800, -900))):
    s = spawn(unreal.PlayerStart, "RedStart_%d" % i, vec(x, y, 200), rot(yaw=0))
    s.set_editor_property("tags", ["Team0"])
for i, (x, y) in enumerate(((5600, 600), (5600, -600), (4800, 900), (4800, -900))):
    s = spawn(unreal.PlayerStart, "BlueStart_%d" % i, vec(x, y, 200), rot(yaw=180))
    s.set_editor_property("tags", ["Team1"])

# --- Items: symmetric economy ---------------------------------------------------------
make_pickup("P_RA_Red", (-4600, 0, 110), unreal.ArenaID_RedArmor)
make_pickup("P_RA_Blue", (4600, 0, 110), unreal.ArenaID_RedArmor)
make_pickup("P_W_RL_Red", (-2500, 0, 60), unreal.ArenaID_WeaponRocketLauncher)
make_pickup("P_W_RL_Blue", (2500, 0, 60), unreal.ArenaID_WeaponRocketLauncher)
make_pickup("P_W_SG_Red", (-3500, 1000, 60), unreal.ArenaID_WeaponShotgun)
make_pickup("P_W_SG_Blue", (3500, -1000, 60), unreal.ArenaID_WeaponShotgun)
make_pickup("P_W_LG_N", (0, 2200, 110), unreal.ArenaID_WeaponLightningGun)
make_pickup("P_W_RG_S", (0, -2200, 110), unreal.ArenaID_WeaponRailgun)
make_pickup("P_Quad_Mid", (0, 0, 360), unreal.ArenaID_Quad)
make_pickup("P_Mega_N", (-800, 2200, 110), unreal.ArenaID_MegaHealth)
make_pickup("P_YA_S", (800, -2200, 110), unreal.ArenaID_YellowArmor)
make_pickup("P_H25_Red", (-3000, -1200, 60), unreal.ArenaID_Health25)
make_pickup("P_H25_Blue", (3000, 1200, 60), unreal.ArenaID_Health25)
make_pickup("P_A_Rockets_Red", (-2300, 0, 60), unreal.ArenaID_AmmoRockets)
make_pickup("P_A_Rockets_Blue", (2300, 0, 60), unreal.ArenaID_AmmoRockets)

# --- Void: kill volume far below the field (knockback off the edge = death, like Q3) ---
void = spawn(unreal.ArenaHurtVolume, "KillVolume_TheVoid", vec(0, 0, -1500))
void.set_editor_property("instant_kill", True)
void.get_editor_property("trigger_volume").set_editor_property("box_extent", vec(20000, 20000, 200))

# --- Navigation + lighting -------------------------------------------------------------
nav = spawn(unreal.NavMeshBoundsVolume, "NavBounds", vec(0, 0, 300))
nav.set_actor_scale3d(vec(70, 30, 10))
# Headless authoring never bakes navmesh tiles into the saved map, and runtime Dynamic
# generation only rebuilds DIRTIED areas - an empty saved navmesh stays empty in -game
# (verified: every bot MoveTo failed with "start point not on navmesh"). Force a full
# rebuild on load so bots can path at all.
for a in eas.get_all_level_actors():
    if a.get_class().get_name() == "RecastNavMesh":
        a.set_editor_property("force_rebuild_on_load", True)

sun = spawn(unreal.DirectionalLight, "Sun", vec(0, 0, 3000), rot(pitch=-55, yaw=30))
sun_comp = sun.get_editor_property("directional_light_component")
sun_comp.set_editor_property("intensity", 8.0)
sun_comp.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
sky = spawn(unreal.SkyLight, "SkyLight", vec(0, 0, 3000))
sky_comp = sky.get_editor_property("light_component")
sky_comp.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
sky_comp.set_editor_property("real_time_capture", True)
spawn(unreal.SkyAtmosphere, "SkyAtmosphere", vec(0, 0, 0))

# --- World settings: this map IS a CTF map (PIE and -game both honor it) --------------
ws = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_world_settings()
ws.set_editor_property("default_game_mode", unreal.ArenaCTFGameMode)

# --- Save --------------------------------------------------------------------------------
if not unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True):
    raise RuntimeError("failed to save %s" % LEVEL_PATH)

unreal.log("CTF_Face created and saved OK")
