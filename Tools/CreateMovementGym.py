# ArenaFramework - builds /Game/Arena/Maps/L_MovementGym, the permanent movement
# regression fixture (plan M1). Run headless:
#   UnrealEditor-Cmd.exe ArenaGame.uproject -ExecutePythonScript="Tools/CreateMovementGym.py"
# Stations: speed lane, step ladder 25-150, gap ladder 400-800, ramps, jump pads,
# teleporter pair, hurt/kill pools, mover row. All on the 25 uu grid (1 qu = 3.125 uu).

import unreal

LEVEL_PATH = "/Game/Arena/Maps/L_MovementGym"

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

cube = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube.Cube")
assert cube, "BasicShapes cube not found"

# Idempotent: if the level already exists (it may even be the loaded startup map,
# which cannot be deleted), load it and clear our actor types; else create it.
REBUILD_TYPES = None  # set after class list below

def clear_existing_level():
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

if unreal.EditorAssetLibrary.does_asset_exist(LEVEL_PATH):
    les.load_level(LEVEL_PATH)
    clear_existing_level()
elif not les.new_level(LEVEL_PATH):
    raise RuntimeError("failed to create level %s" % LEVEL_PATH)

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

def spawn_box(label, location, scale, rotation=None):
    """Cube static mesh; location = CENTER. Cube base size is 100 uu."""
    actor = spawn(unreal.StaticMeshActor, label, location, rotation)
    actor.get_editor_property("static_mesh_component").set_static_mesh(cube)
    actor.set_actor_scale3d(vec(*scale))
    return actor

def spawn_platform(label, x, y, top_z, sx, sy, sz=1.0):
    """Cube platform whose TOP surface sits at top_z."""
    half_h = 50.0 * sz
    return spawn_box(label, vec(x, y, top_z - half_h), (sx, sy, sz))

# --- Main floor: 11000 x 4400 (X -4500..6500), top at Z=0 ----------------------
# Sized so the gap ladder (to X~4825) and ramps stay on solid ground.
spawn_platform("Floor_Main", 1000, 0, 0, 110, 44, 1)

# --- Station: step ladder (Y=-1200): 25..150 in 25 uu steps --------------------
for i, h in enumerate((25, 50, 75, 100, 125, 150)):
    spawn_platform("Step_%03d" % h, 700 + i * 350, -1200, h, 2, 2, h / 100.0)

# --- Station: gap ladder (Y=+1200, elevated to top 300): gaps 400/550/675/800 --
gap_x = 600.0
for i, gap in enumerate((0, 400, 550, 675, 800)):
    gap_x += gap + (400 if i > 0 else 0)
    spawn_platform("GapPlatform_%d" % i, gap_x, 1200, 300, 4, 3, 1)

# --- Station: ramps (Y=0, X 2600..4200): 15/30/45 deg --------------------------
for i, pitch in enumerate((15, 30, 45)):
    spawn_box("Ramp_%ddeg" % pitch, vec(2800 + i * 700, 0, 0), (6, 3, 0.5), rot(pitch=pitch))

# --- Station: jump pads (-X half) ----------------------------------------------
def make_jump_pad(label, pad_pos, apex_pos):
    target = spawn(unreal.TargetPoint, label + "_Apex", vec(*apex_pos))
    pad = spawn(unreal.ArenaJumpPad, label, vec(*pad_pos))
    pad.set_editor_property("apex_target", target)
    mesh = pad.get_editor_property("pad_mesh")
    mesh.set_static_mesh(cube)
    mesh.set_relative_scale3d(vec(2, 2, 0.2))
    mesh.set_relative_location(vec(0, 0, -25), False, False)
    return pad

# Vertical pop to 500; long 1000-uu arc; chain pad onto a high platform (top 600).
make_jump_pad("JumpPad_Vertical", (-1000, 0, 25), (-1000, 0, 500))
make_jump_pad("JumpPad_LongArc", (-1800, 1200, 25), (-2800, 1200, 400))
make_jump_pad("JumpPad_Chain", (-1800, -1200, 25), (-2600, -1200, 700))
spawn_platform("ChainLanding", -3000, -1200, 600, 4, 3, 1)

# --- Station: teleporter pair (momentum NOT preserved; exit 1250 uu/s) ---------
tp_dest = spawn(unreal.ArenaTeleportDestination, "TP_Dest_EastEnd", vec(3000, 1600, 20), rot(yaw=180))
tp = spawn(unreal.ArenaTeleporter, "Teleporter_West", vec(-3200, 1200, 100))
tp.set_editor_property("destination", tp_dest)

# --- Station: hurt pool (5 dmg/s) + kill volume ---------------------------------
hurt = spawn(unreal.ArenaHurtVolume, "HurtPool_Slime", vec(-3200, -1200, 50))
hurt.set_editor_property("damage_per_tick", 5.0)
kill = spawn(unreal.ArenaHurtVolume, "KillVolume_Void", vec(-3800, -400, 50))
try:
    kill.set_editor_property("instant_kill", True)
except Exception:
    kill.set_editor_property("b_instant_kill", True)

# --- Station: mover row ----------------------------------------------------------
def make_mover(label, pos, scale, mode, offset, period, phase=0.0):
    mover = spawn(unreal.ArenaMoverPlatform, label, vec(*pos))
    mesh = mover.get_editor_property("platform_mesh")
    mesh.set_static_mesh(cube)
    mover.set_actor_scale3d(vec(*scale))
    mover.set_editor_property("mode", mode)
    mover.set_editor_property("move_offset", vec(*offset))
    mover.set_editor_property("period", float(period))
    mover.set_editor_property("phase_offset", float(phase))
    return mover

make_mover("Mover_VerticalPlat", (2400, -1400, 25), (3, 3, 0.5), unreal.ArenaMoverMode.LOOP, (0, 0, 500), 6)
make_mover("Mover_HorizontalBob", (3400, -1400, 300), (3, 3, 0.5), unreal.ArenaMoverMode.LOOP, (900, 0, 0), 8)
make_mover("Mover_Rotator", (4400, -1400, 100), (5, 1, 0.5), unreal.ArenaMoverMode.ROTATE, (0, 0, 0), 10)

# --- Pickups (Q3 item economy: health 35s, armor 25s respawn) ------------------
def make_pickup(label, pos, item_class):
    pickup = spawn(unreal.ArenaPickupSpawner, label, vec(*pos))
    pickup.set_editor_property("item_definition", item_class)
    return pickup

make_pickup("Pickup_YA_MainDeck", (500, 0, 60), unreal.ArenaID_YellowArmor)
make_pickup("Pickup_RA_ChainLanding", (-3000, -1200, 660), unreal.ArenaID_RedArmor)
make_pickup("Pickup_Mega_BobRide", (3400, -1400, 400), unreal.ArenaID_MegaHealth)
make_pickup("Pickup_H25_Ramps", (1500, 0, 60), unreal.ArenaID_Health25)
make_pickup("Pickup_H25_Pads", (-1500, 0, 60), unreal.ArenaID_Health25)
make_pickup("Pickup_Shard_Gap0", (600, 1200, 360), unreal.ArenaID_ArmorShard)
make_pickup("Pickup_Shard_Gap1", (750, 1200, 360), unreal.ArenaID_ArmorShard)

# Weapons (5s respawn) with their ammo boxes (40s) nearby.
make_pickup("Pickup_W_Rocket", (-500, 0, 60), unreal.ArenaID_WeaponRocketLauncher)
make_pickup("Pickup_A_Rockets", (-700, 0, 60), unreal.ArenaID_AmmoRockets)
make_pickup("Pickup_W_Rail", (2500, 1200, 360), unreal.ArenaID_WeaponRailgun)
make_pickup("Pickup_A_Slugs", (2700, 1200, 360), unreal.ArenaID_AmmoSlugs)
make_pickup("Pickup_W_Shotgun", (1000, -1200, 60), unreal.ArenaID_WeaponShotgun)
make_pickup("Pickup_A_Shells", (1200, -1200, 60), unreal.ArenaID_AmmoShells)
make_pickup("Pickup_W_Grenade", (3000, 0, 60), unreal.ArenaID_WeaponGrenadeLauncher)
make_pickup("Pickup_A_Grenades", (3200, 0, 60), unreal.ArenaID_AmmoGrenades)
make_pickup("Pickup_W_Lightning", (-2500, 0, 60), unreal.ArenaID_WeaponLightningGun)
make_pickup("Pickup_A_Lightning", (-2700, 0, 60), unreal.ArenaID_AmmoLightning)
make_pickup("Pickup_W_Plasma", (4500, 0, 60), unreal.ArenaID_WeaponPlasmaGun)
make_pickup("Pickup_A_Cells", (4700, 0, 60), unreal.ArenaID_AmmoCells)
make_pickup("Pickup_A_Bullets", (0, -600, 60), unreal.ArenaID_AmmoBullets)

# Powerups at the map extremes (120s respawn).
make_pickup("Pickup_Quad", (5500, 1200, 60), unreal.ArenaID_Quad)
make_pickup("Pickup_Haste", (-3800, 800, 60), unreal.ArenaID_Haste)

# --- Player starts: spread across the gym so farthest-from-killer selection works --
for i, (x, y) in enumerate(((0, 0), (250, 250), (-250, -250),
                            (5500, 0), (4500, 1200), (-3800, 1600))):
    spawn(unreal.PlayerStart, "PlayerStart_%d" % i, vec(x, y, 100))

# --- Navigation: bounds volume covering the whole gym (runtime-generated mesh) -----
nav = spawn(unreal.NavMeshBoundsVolume, "NavBounds", vec(1000, 0, 500))
nav.set_actor_scale3d(vec(60, 25, 15))  # 12000 x 5000 x 3000 around the playfield
# Headless authoring saves an empty navmesh and runtime Dynamic generation never does a
# full build - force a rebuild on load so bots can path (see CreateCTFArena.py).
for a in eas.get_all_level_actors():
    if a.get_class().get_name() == "RecastNavMesh":
        a.set_editor_property("force_rebuild_on_load", True)

# --- Lighting ----------------------------------------------------------------------
sun = spawn(unreal.DirectionalLight, "Sun", vec(0, 0, 2000), rot(pitch=-50, yaw=30))
sun_comp = sun.get_editor_property("directional_light_component")
sun_comp.set_editor_property("intensity", 8.0)
sun_comp.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)  # fully dynamic: no lighting builds
sky = spawn(unreal.SkyLight, "SkyLight", vec(0, 0, 2000))
sky_comp = sky.get_editor_property("light_component")
sky_comp.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
sky_comp.set_editor_property("real_time_capture", True)
spawn(unreal.SkyAtmosphere, "SkyAtmosphere", vec(0, 0, 0))

# --- Save ---------------------------------------------------------------------------
if not unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True):
    raise RuntimeError("failed to save %s" % LEVEL_PATH)

unreal.log("L_MovementGym created and saved OK")
