# ArenaFramework - builds /Game/Arena/Maps/L_TestRange, an offline weapon test
# range: every weapon + ammo laid out on a rack, an obstacle field for splash /
# cover / projectile checks, and two "PassiveBot"-tagged starts downrange where
# ?passivebots target dummies spawn. Run headless:
#   UnrealEditor-Cmd.exe ArenaGame.uproject -ExecutePythonScript="Tools/CreateTestRange.py"
# Jump in from any map with the console command:  Arena.TestRange
# (equivalent URL: L_TestRange?game=ffa?bots=2?botskill=1?passivebots?warmup=0?fraglimit=0?timelimit=0)

import unreal

LEVEL_PATH = "/Game/Arena/Maps/L_TestRange"

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

cube = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube.Cube")
assert cube, "BasicShapes cube not found"

# Idempotent: clear our actor types if the level already exists (see CreateMovementGym.py).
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

def make_pickup(label, pos, item_class):
    pickup = spawn(unreal.ArenaPickupSpawner, label, vec(*pos))
    pickup.set_editor_property("item_definition", item_class)
    return pickup

# --- Main floor: 10000 x 5000 (X -2500..7500), top at Z=0 ----------------------
spawn_platform("Floor_Main", 2500, 0, 0, 100, 50, 1)

# --- Firing line (X=-1500): player starts facing downrange (+X) ----------------
for i, y in enumerate((0, 600, -600)):
    spawn(unreal.PlayerStart, "PlayerStart_FiringLine_%d" % i, vec(-1500, y, 100), rot(yaw=0))

# --- Weapon rack (X=-800): every weapon, its ammo box 200 uu behind ------------
RACK = (
    ("Shotgun",   unreal.ArenaID_WeaponShotgun,         unreal.ArenaID_AmmoShells),
    ("Grenade",   unreal.ArenaID_WeaponGrenadeLauncher, unreal.ArenaID_AmmoGrenades),
    ("Rocket",    unreal.ArenaID_WeaponRocketLauncher,  unreal.ArenaID_AmmoRockets),
    ("Lightning", unreal.ArenaID_WeaponLightningGun,    unreal.ArenaID_AmmoLightning),
    ("Railgun",   unreal.ArenaID_WeaponRailgun,         unreal.ArenaID_AmmoSlugs),
    ("Plasma",    unreal.ArenaID_WeaponPlasmaGun,       unreal.ArenaID_AmmoCells),
)
for i, (name, weapon, ammo) in enumerate(RACK):
    y = -1250 + i * 500
    make_pickup("Rack_W_%s" % name, (-800, y, 60), weapon)
    make_pickup("Rack_A_%s" % name, (-1000, y, 60), ammo)
make_pickup("Rack_A_Bullets", (-1000, 1750, 60), unreal.ArenaID_AmmoBullets)

# Sustain items so a test session never ends for lack of health/armor.
make_pickup("Pickup_Mega", (-400, 0, 60), unreal.ArenaID_MegaHealth)
make_pickup("Pickup_H25_North", (-400, 1200, 60), unreal.ArenaID_Health25)
make_pickup("Pickup_H25_South", (-400, -1200, 60), unreal.ArenaID_Health25)
make_pickup("Pickup_YA", (0, 0, 60), unreal.ArenaID_YellowArmor)

# --- Obstacle field (X 800..2600): cover, splash corners, verticality ----------
# Low crates (waist / head height) for splash-over and crouch-peek checks.
spawn_platform("Crate_Low_A", 900, -400, 50, 1, 1, 0.5)
spawn_platform("Crate_Low_B", 1100, 500, 100, 1.5, 1.5, 1)
spawn_platform("Crate_High", 1400, -700, 200, 2, 2, 2)
# Full-height wall with a doorway gap: peek shots, rail through the gap.
spawn_platform("Wall_North", 1800, 900, 300, 0.5, 14, 3)
spawn_platform("Wall_South", 1800, -1200, 300, 0.5, 8, 3)
# Pillars: circle-strafe target and rocket-splash corner geometry.
spawn_platform("Pillar_A", 2300, 300, 400, 1, 1, 4)
spawn_platform("Pillar_B", 2600, -500, 400, 1, 1, 4)
# Ramp up to an elevated ledge: high-ground shots, bounce-pipe grenade arcs.
spawn_box("Ramp_Ledge", vec(2200, 1700, 0), (6, 3, 0.5), rot(pitch=20))
spawn_platform("Ledge", 3100, 1700, 220, 6, 4, 1)

# --- Target zone (X=4200): pedestals + reserved starts for the passive bots ----
# PlayerStartTag "PassiveBot" makes spawn selection reserve these for target
# dummies (ArenaGameMode::ChoosePlayerStart) - real players never spawn here.
for i, y in enumerate((900, -900)):
    spawn_platform("TargetPedestal_%d" % i, 4200, y, 25, 3, 3, 0.25)
    start = spawn(unreal.PlayerStart, "PlayerStart_Target_%d" % i, vec(4200, y, 125), rot(yaw=180))
    start.set_editor_property("player_start_tag", "PassiveBot")

# Backstop wall so stray shots/projectiles have something to hit behind the targets.
spawn_platform("Backstop", 5600, 0, 500, 1, 46, 5)

# --- Navigation (bots need a navmesh even to stand around; respawns path) ------
nav = spawn(unreal.NavMeshBoundsVolume, "NavBounds", vec(2500, 0, 400))
nav.set_actor_scale3d(vec(55, 27, 10))
# Headless-authored maps save an empty navmesh - force a rebuild on load
# (see CreateCTFArena.py / headless-maps-empty-navmesh).
for a in eas.get_all_level_actors():
    if a.get_class().get_name() == "RecastNavMesh":
        a.set_editor_property("force_rebuild_on_load", True)

# --- Lighting (fully dynamic: no lighting builds) -------------------------------
sun = spawn(unreal.DirectionalLight, "Sun", vec(0, 0, 2000), rot(pitch=-50, yaw=30))
sun_comp = sun.get_editor_property("directional_light_component")
sun_comp.set_editor_property("intensity", 8.0)
sun_comp.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
sky = spawn(unreal.SkyLight, "SkyLight", vec(0, 0, 2000))
sky_comp = sky.get_editor_property("light_component")
sky_comp.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
sky_comp.set_editor_property("real_time_capture", True)
spawn(unreal.SkyAtmosphere, "SkyAtmosphere", vec(0, 0, 0))

# --- Kill volume under the floor: fell-off-the-edge safety net ------------------
kill = spawn(unreal.ArenaHurtVolume, "KillVolume_Void", vec(2500, 0, -1000))
kill.set_actor_scale3d(vec(150, 80, 2))
try:
    kill.set_editor_property("instant_kill", True)
except Exception:
    kill.set_editor_property("b_instant_kill", True)

# --- Save -----------------------------------------------------------------------
if not unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True):
    raise RuntimeError("failed to save %s" % LEVEL_PATH)

unreal.log("L_TestRange created and saved OK")
