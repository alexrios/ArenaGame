# Native character roster

This extends the Sarge reference slice from MODERNIZATION.md to all 11 playable models. The ten new rigs reuse the existing MD3 vertices, triangles, UVs, skins and animation motion. No replacement low-poly characters or generated textures were needed.

## Implementation

- One skeletal component with four bone influences per vertex, independent lower/upper clips, native animation evaluation, 80 ms state transitions and a unit-scale hand attachment. Original MD3 assets remain available as a fallback.
- Fitting uses rigid clusters, exact convex skin-weight constraints and a bounded set of residual tracks for cloth, wings and tails. The importer rejects p95 position error above 1 cm or any error above 8 cm. An independent glTF decoder checks the serialized deformation, unit weights/quaternions and head attachments against every source frame.
- Angelyss and Neko store their full body in lower.md3 and have an empty upper mesh. Their upper-body clusters are parented to the spine so aiming moves the body with the head and weapon. Their genuine small-source head scale is baked into geometry; bogus torso/weapon tag scale is removed. Liz and Sorceress keep the earlier repaired head scale.
- Material slots are qualified by body part and duplicate surface slots within a part are merged. This preserves Neko's repeated Hair surfaces and the original default/red/blue material arrays.
- The runtime caches bone classification instead of allocating names for every bone every frame. Model/LOD changes clear stale transition poses; model changes also reset landing state, material overrides and motion vectors.
- The legacy fallback skips empty upper render meshes while retaining their scene/tag attachments. All nine Sarge finish materials explicitly compile Nanite and skeletal usage, including team heads; missing shader variants would otherwise show the default material in a cooked fallback run.
- Arena.Visual.NativeRig defaults to 1 and is read when a model loads. Setting it to 0 selects the original MD3 path for comparison. Arena.Benchmark.Roster exists only in Development/non-Shipping builds and only acts in a standalone game world.

## Deformation error

Values are measured in centimeters over all source vertex/frame samples, including deaths. Sarge retains its previously verified 56-bone asset. The Sarge authoring entry point remains compatible with that bone count.

| Model | Bones | Lower p95 cm | Upper p95 cm | Maximum cm |
|---|---:|---:|---:|---:|
| angelyss | 64 | 0.338 | 0.000 | 4.314 |
| major | 62 | 0.095 | 0.107 | 1.666 |
| gargoyle | 132 | 0.570 | 0.840 | 4.609 |
| kyonshi | 132 | 0.977 | 0.480 | 5.827 |
| liz | 60 | 0.206 | 0.051 | 1.889 |
| neko | 64 | 0.632 | 0.000 | 4.027 |
| beret | 92 | 0.680 | 0.912 | 3.425 |
| assassin | 96 | 0.249 | 0.215 | 3.104 |
| smarine | 57 | 0.056 | 0.048 | 1.971 |
| sorceress | 80 | 0.370 | 0.517 | 3.730 |

The ten replacement skeletal asset sets occupy 32.92 MiB of uncooked .uasset files versus 104.36 MiB for the corresponding legacy meshes/skeletons/physics assets, excluding shared textures/materials and the unchanged PMD data assets. Both sets are retained locally, so this is an asset comparison, not a reduction in the installed package size.

## Reproduction and recovery

1. Keep the extracted source assets in Saved/OpenArena/assets and the repaired texture manifest in Saved/CharacterRepair/manifest.json. Use Python with NumPy to run Tools/fit_player_skeleton.py PROJECT --model NAME. Base lower/upper bone counts: Angelyss and Neko 48/0; Gargoyle and Kyonshi 48/56; Beret 24/40; Assassin 40/28; remaining models 24/28. The default residual budget is 12 per nonempty part.
2. Run Tools/validate_native_rig_exports.py PROJECT. Through Unreal Python/MCP, import ModernizeArenaRoster, call ensure_compatibility(), then import_one(name), or run the script for all ten models. Import checks every skin's slot count and preserves the original materials. No asset bytes are parsed outside Unreal.
3. Run Blender in background mode with Tools/blender_prepare_native_roster.py -- PROJECT. Saved/ModernizationRoster/Arena_native_roster.blend contains all eleven rigs and packed original textures. The file is a review/editing source; its fitted deform bones are not a conventional humanoid control rig.
4. In fresh two-client L_TestRange PIE with bots/warmup disabled, run ValidateArenaRoster.start(). Then use another fresh session for Tools/ValidateThirdPersonWeapons.py. The pose harness fixes actor positions and waits for confirmed aim before sampling. It forces bone updates only during background pose QA because occluded PIE windows can otherwise retain old poses. Weapon QA checks the visible third-person accessories on the server and first-person accessories on the owning client; the owner's hidden third-person skeleton is intentionally culled in normal play.
5. Build ArenaGameEditor and ArenaGame Development, run Automation RunTests Arena, and BuildCookRun a Windows Development package. Close PIE/editor and other GPU work before Tools/benchmark_arena_roster.py EXE --output DIRECTORY. It alternates legacy/native order over three trials per profile, with 22 visible characters running in place, fixed camera, 1080p/100%, 4800 frames and 1200 warmup frames. CSV files, logs, launch commands and resolution evidence are retained. The harness verifies 22 actual native rigs or zero according to the selected mode, zero bots, complete captures and clean exit.

All evidence and backups are under Saved/ModernizationRoster. PMD recovery copies are in asset_before/Content/Arena/OA/Players. Content and Saved remain ignored by this repository; committed tools reproduce the local assets.

## Validation results

Editor/game builds and the Windows package succeeded. The automation report contains 23 passed tests, zero failures and zero warnings. Serialized skinning checks passed for all ten new rigs; the Blender scene contains all eleven original meshes and rigs.

Runtime pose QA passed all 143 unique model/pose/team cases (146 captures including three rechecks). All 22 aim cases verified the evaluated spine against the source attachment orientation, with maximum angular error 0.705 degrees. Weapon/model hot swapping passed 96 cases and 192 world observations; every body used a native rig and maximum weapon scale error was 0.000000031. Evidence: roster_runtime.json, runtime_summary.json and weapons_native.json.

The Blender file was reopened in a separate process: eleven armatures, all 22 animation clips present, and no unpacked file textures. Evidence: blender_reopen_check.json.

The final comparison completed all 18 runs with exit code 0 and no missing-material, empty-LOD, handled-ensure or fatal errors. Hardware: RTX 4090, Core i9-14900K, 64 GB RAM; Windows Development package, L_TestRange, 22 visible characters, no bots, 1920 x 1080 at 100% resolution, uncapped with VSync off. Three trials per variant/profile captured 4800 frames each and excluded the first 1200, totaling 64,800 measured frames. The table reports the median of the three per-run means and percentiles; percentiles are not pooled across trials.

| Profile | Legacy mean ms | Native mean ms | Frame-time reduction | Legacy p95 / p99 ms | Native p95 / p99 ms |
|---|---:|---:|---:|---:|---:|
| Competitive | 2.939 | 2.110 | 28.2% | 3.828 / 4.488 | 2.792 / 3.282 |
| Balanced | 3.618 | 2.448 | 32.3% | 4.560 / 5.481 | 3.155 / 3.660 |
| Quality | 4.746 | 3.529 | 25.6% | 6.154 / 7.091 | 4.652 / 5.390 |

The clearest gain is GPU time. CPU and memory results are mixed; there is no claim of a universal reduction. In particular, Quality game-thread time increased from 1.484 to 1.575 ms, and Competitive physical memory increased from 1394.9 to 1407.2 MB.

| Profile | GPU mean ms, legacy / native | Game-thread mean ms, legacy / native | Physical memory MB, legacy / native |
|---|---:|---:|---:|
| Competitive | 2.207 / 1.323 | 1.206 / 1.026 | 1394.9 / 1407.2 |
| Balanced | 3.183 / 2.055 | 1.306 / 1.129 | 1429.1 / 1405.1 |
| Quality | 4.102 / 2.903 | 1.484 / 1.575 | 1583.9 / 1446.5 |

Evidence: BenchmarkFinal/comparison.json, BenchmarkFinal/trials.json and the per-trial CSV files, screenshots, launch commands and logs. Earlier captures in BenchmarkBeforeCompatibility and BenchmarkBeforeProfilerFix are excluded. The final packaged fallback and native screenshots were visually checked. Automation evidence is in TestsVerified/index.json; the final packaging log is PackageCompatibility.log.

Profiling configuration: -csvNoProcessingThread retains the earlier shutdown workaround. This UE 5.8.2 build also raised an MTAccessDetector ensure in FCsvProfiler::RecordEvent when render-worker PSO events and game-thread deferred commands broadcast concurrently. The harness uses -csvAllCategoriesDisabled -csvCategories=GLOBAL to capture the required frame/CPU/GPU/memory counters without those optional events. PSO compilation, caching and rendering remain enabled. Both variants use identical capture settings. The diagnostic run is retained in BenchmarkBeforeProfilerFix and excluded from the final comparison; no engine files were modified.

## Scope

These rigs preserve the source game's animation vocabulary and visual detail. This stage does not add hand-authored IK, higher-resolution textures or new movement balance. The controlled roster benchmark isolates character presentation and is not a full-match or minimum-spec performance guarantee.
