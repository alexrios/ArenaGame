# ArenaFramework - C1 spike: a minimal scene to verify the sarge 3-part MD3
# body (lower/upper/head, morph-target vertex animation) renders and animates
# correctly outside full match gameplay. Not a gameplay level - PMD_Sarge is
# assigned directly via UArenaMD3BodyComponent::SetModel, bypassing
# PlayerState/GameMode entirely.
# Run headless:
#   UnrealEditor-Cmd.exe ArenaGame.uproject -ExecutePythonScript="Tools/CreateSargeViewer.py"

import unreal

LEVEL_PATH = "/Game/Arena/Maps/L_SargeViewer"
PMD_SARGE_PATH = "/Game/Arena/OA/Players/Sarge/PMD_Sarge"

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

cube = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube.Cube")
assert cube, "BasicShapes cube not found"

pmd_sarge = unreal.EditorAssetLibrary.load_asset(PMD_SARGE_PATH)
assert pmd_sarge, f"{PMD_SARGE_PATH} not found - run ImportOAAssets.py first (Workstream A)"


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


# --- Level ------------------------------------------------------------------------
destroy_types = (
    unreal.StaticMeshActor, unreal.PlayerStart, unreal.DirectionalLight,
    unreal.SkyLight, unreal.SkyAtmosphere, unreal.ArenaCharacter,
)
if unreal.EditorAssetLibrary.does_asset_exist(LEVEL_PATH):
    les.load_level(LEVEL_PATH)
    for actor in list(eas.get_all_level_actors()):
        if isinstance(actor, destroy_types):
            eas.destroy_actor(actor)
elif not les.new_level(LEVEL_PATH):
    raise RuntimeError("failed to create level %s" % LEVEL_PATH)

# --- Floor + backdrop ---------------------------------------------------------------
floor = spawn(unreal.StaticMeshActor, "Floor", vec(0, 0, -50))
floor.get_editor_property("static_mesh_component").set_static_mesh(cube)
floor.set_actor_scale3d(vec(20, 20, 1))

backdrop = spawn(unreal.StaticMeshActor, "Backdrop", vec(400, 0, 200))
backdrop.get_editor_property("static_mesh_component").set_static_mesh(cube)
backdrop.set_actor_scale3d(vec(1, 20, 4))

# --- Lighting -------------------------------------------------------------------
sun = spawn(unreal.DirectionalLight, "Sun", vec(0, 0, 600), rot(pitch=-50, yaw=30))
sun.get_editor_property("directional_light_component").set_editor_property("intensity", 5.0)
sun.get_editor_property("directional_light_component").set_editor_property(
    "mobility", unreal.ComponentMobility.MOVABLE)

sky = spawn(unreal.SkyLight, "SkyLight", vec(0, 0, 0))
sky_comp = sky.get_editor_property("light_component")
sky_comp.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
sky_comp.set_editor_property("real_time_capture", True)

spawn(unreal.SkyAtmosphere, "SkyAtmosphere", vec(0, 0, 0))

# --- Player start (for a live PIE walk-around, not required for the static view) ---
spawn(unreal.PlayerStart, "Start", vec(200, 0, 90), rot(yaw=180))

# --- Sarge (capsule half-height 88 - center must clear the floor top at z=0) -------
sarge = spawn(unreal.ArenaCharacter, "Sarge_Viewer", vec(0, 0, 90), rot(yaw=180))
sarge.get_editor_property("md3_body_component").set_model(pmd_sarge)

if not unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True):
    unreal.log_warning("[SargeViewer] save_dirty_packages reported a failure")

unreal.log(f"[SargeViewer] level={LEVEL_PATH} sarge_has_model="
           f"{sarge.get_editor_property('md3_body_component').has_valid_model()}")
