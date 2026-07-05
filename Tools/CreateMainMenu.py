# ArenaFramework - builds /Game/Arena/Maps/L_MainMenu, the front-end map:
# an empty room whose WorldSettings run AArenaMenuGameMode (C++ UMG menu).
# Run headless:
#   UnrealEditor-Cmd.exe ArenaGame.uproject -ExecutePythonScript="Tools/CreateMainMenu.py"

import unreal

LEVEL_PATH = "/Game/Arena/Maps/L_MainMenu"

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def vec(x, y, z):
    return unreal.Vector(float(x), float(y), float(z))


if unreal.EditorAssetLibrary.does_asset_exist(LEVEL_PATH):
    les.load_level(LEVEL_PATH)
    destroy_types = (
        unreal.StaticMeshActor, unreal.PlayerStart,
        unreal.DirectionalLight, unreal.SkyLight, unreal.SkyAtmosphere,
    )
    for actor in list(eas.get_all_level_actors()):
        if isinstance(actor, destroy_types):
            eas.destroy_actor(actor)
elif not les.new_level(LEVEL_PATH):
    raise RuntimeError("failed to create level %s" % LEVEL_PATH)

# Minimal dressing: a start (spectator pawn spawns somewhere) + light so the
# viewport isn't pitch black behind the menu.
start = eas.spawn_actor_from_class(unreal.PlayerStart, vec(0, 0, 100))
start.set_actor_label("MenuStart")
sun = eas.spawn_actor_from_class(unreal.DirectionalLight, vec(0, 0, 500))
sun.set_actor_label("MenuLight")

world = unreal.EditorLevelLibrary.get_editor_world()
world_settings = world.get_world_settings()
world_settings.set_editor_property("default_game_mode", unreal.ArenaMenuGameMode)

les.save_current_level()
unreal.log("[Arena] L_MainMenu saved")
