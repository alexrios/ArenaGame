# Content pipeline

## Inputs and scope

`Content/` and `Saved/` are local and ignored. Keep a compatible generated content set available to play, run asset tests or cook. The source generators are versioned; the repository does not currently provide a verified single-command rebuild of the entire modernized content set from an empty checkout. The sequence below records the dependencies between the existing tools. Validate each stage before replacing a working content set.

Place the OpenArena 0.8.8 `baseoa/*.pk3` files under `Saved/OpenArena/zip/openarena-0.8.8/baseoa/`. The extraction tools expect the base, map, player, mature-player, texture and patch archives; later patches override earlier paths. The mature-player archive supplies required Angelyss mesh/shared texture inputs. Runtime automatic bots substitute Sorceress geometry for that named roster entry; manual model selection remains available. Preserve source notices alongside these local archives.

Use ordinary Python for extraction/conversion, Python with NumPy for rig fitting, Python with soundfile for audio staging, and Blender for its `blender_*.py` scripts. Scripts importing `unreal` must run inside the built Editor. Never run native asset import scripts in system Python.

## Base content

1. Run `extract_oa_pk3.py`, `stage_oa_assets.py` and `stage_oa_maps.py all` from `Tools/`. They produce extracted sources and staging manifests under `Saved/OpenArena/`.
2. Execute `ImportOAAssets.py` and `ImportOAMaps.py` through Unreal Python. Check individual import failures as well as the process result. The supported cook needs both `aggressor` and `oa_bases3`.
3. Execute `CreateMainMenu.py`, `CreateMovementGym.py`, `CreateCrossfire.py`, `CreateCTFArena.py` and `CreateTestRange.py` through Unreal. `CreateSargeViewer.py` and `CreateCharacterReview.py` are optional review fixtures.

`Tools/regen_all.py` is a **legacy base-content reset helper**. It deletes all of `Content/` and the OA extraction/staging directories, then recreates only its explicitly listed base maps/imports. Its `--quick` flag reduces the map import set; it still deletes the same directories. It does not build the current native roster, training center or runtime manifest. Do not use it to refresh a working modernized content set.

## Repaired and modern presentation

Run these stages in dependency order, with PIE stopped. Base-map generators may replace later presentation, so reapply dependent stages after rebuilding a base map.

| Stage | Preparation outside Unreal | Operation inside Unreal |
| --- | --- | --- |
| Legacy character repair | `stage_character_repair.py` | Import `RepairOACharacters` and call `repair_all_characters()` |
| Missing visual resources | `stage_visual_repair.py` | `RestoreOAVisualAssets.py` |
| Base presentation and imported arena repair | Existing staged maps/textures | `RepairVisualPresentation.py`, then `RepairStrictVisualAssets.py` |
| Sarge rig, modular architecture and audio | `fit_sarge_skeleton.py PROJECT_ROOT`; Blender `blender_prepare_modern_assets.py -- PROJECT_ROOT`; `prepare_arena_audio.py PROJECT_ROOT` | `ModernizeArenaAssets.py` |
| Other ten native rigs | `fit_player_skeleton.py PROJECT_ROOT --model NAME` with the budgets below; `validate_native_rig_exports.py PROJECT_ROOT` | `ModernizeArenaRoster.py` |
| Crossfire, weapon finishes and debris | Previous modernization stages | `ModernizeArenaWorld.py` |
| Solo training center | Previous modernization stages | `CreateTrainingCenter.py` (also uses `TrainingSurfaceMaterials.py`) |
| Runtime package ownership | All eight maps and runtime resources present | `PrepareArenaRuntimeAssets.py` |

Rig fitting uses lower/upper base bone budgets of 48/0 for Angelyss and Neko; 48/56 for Gargoyle and Kyonshi; 24/40 for Beret; 40/28 for Assassin; and 24/28 for the remaining models. Supply `--lower-bones` and `--upper-bones` for non-default budgets. The default residual budget is 12 per nonempty part. Roster import enforces per-part p95 error <= 1 cm and maximum error <= 8 cm. These fitted deform rigs preserve the source animation; they are not conventional humanoid control rigs.

For example, run an Unreal script from the Python console using a project-relative path:

```python
import os, runpy, sys, unreal
tools = os.path.join(unreal.Paths.project_dir(), 'Tools')
sys.path.insert(0, tools)
runpy.run_path(os.path.join(tools, 'PrepareArenaRuntimeAssets.py'), run_name='__main__')
```

After generating the training center, use **Build > Build Reflection Captures** in the Editor and save. Confirm `L_TrainingCenter_BuiltData` exists through the asset registry and run `ValidateTrainingSurfaces.py`; a successful commandlet exit alone does not establish that reflection capture data was written. Refresh menu reference actors with `RepairVisualPresentation.refresh_menu_characters()` when changing the roster.

`blender_prepare_native_roster.py -- PROJECT_ROOT` creates a local review/editing scene containing the eleven rigs and packed source textures. `blender_character_review.py` and `blender_sarge_rig.py` provide additional source comparisons. Keep their `.blend`, renders and export reports under `Saved/`.

## Runtime manifest and validation

`PrepareArenaRuntimeAssets.py` creates `/Game/Arena/Runtime/DA_RuntimePresentation`. Its current ownership is 415 common resources, 33 native rig/animation assets and 33 legacy body assets. A normal game instance prepares common plus the selected presentation path (448 assets); both paths remain cookable. Update this manifest whenever runtime resource paths change. The generator also configures short effect sounds to retain their first chunk and music to prime its first chunk.

Run `Arena.Assets.PresentationCoverage`, the full Arena automation suite, and the relevant `Validate*.py` scripts before packaging. Validate cooked travel/GC and real first-use weapons as described in [performance](PERFORMANCE.md). Native assets are inspected through Unreal; external tools may parse original MD3/BSP/glTF data and copy native packages opaquely.

Optional `stage_hunyuan3d.py` and `ImportHunyuan3DProps.py` use a separate local Hunyuan3D installation to stage/import props. They do not generate gameplay layouts and are not prerequisites for the current eight-map runtime manifest.
