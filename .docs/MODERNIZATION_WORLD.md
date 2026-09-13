# Crossfire and weapon presentation

This extends the CTF reference and native character roster. Crossfire now uses the same panel/alloy material language, with amber tower routes, cyan rail-perch markings and violet mega-health/mover markings. Original walking surfaces, pickup positions, jump targets, teleporter and moving-platform settings are preserved.

## Changes

- 198 decorative pieces share 14 native static-mesh instance components. The reusable ArenaDecorationBatch actor has no tick, replication, overlaps, navigation influence or collision. Background decoration is separated from the playable surfaces, and the reactor ring is below the kill plane. The former edge dressing is retained but hidden.
- Walking-surface markings are under 1 cm high; thin facade details hug the existing platform sides. They introduce no cover or blocking surfaces. Five grounded destination labels supplement the colors. Materials and a beveled module reuse the earlier reference assets.
- All eight equippable weapons now use the material finish pipeline. This stage covers Gauntlet, Shotgun, GrenadeLauncher, RocketLauncher, LightningGun and PlasmaGun, plus the imported BFG asset and the Gauntlet/BFG barrel meshes: nine additional finish materials. Existing geometry, textures, slots, sockets and collision data remain intact. The shotgun laser, BFG translucent tube and all muzzle-flash assets retain their special materials.
- Cooked Crossfire runs exposed missing Nanite shader variants on death fragments. All eleven small debris meshes now use ordinary static-mesh rendering, preserving their material networks, sockets and physics geometry. Six shared debris materials also persist the Nanite usage flag, because disabling the mesh flag alone did not eliminate cooked Nanite usage warnings. Earlier failed captures are retained under BenchmarkBeforeDebrisFix and BenchmarkBeforeUsageFix and excluded from final measurements.
- The benchmark tool accepts --map DM_Crossfire and places the camera at a fixed overview using the engine Development-only BugItGo command. It asserts that camera placement ran. Its existing CTF and roster modes remain available.

## Evidence

All local evidence is under Saved/ModernizationWorld.

- Editor and game Development builds succeeded.
- Asset checks preserved 36 gameplay actor transforms and all original collision-component settings. A map unload/reload preserved the 14 batches and all 198 instances. Two-client runtime checks verified identical instance transforms, no collision/tick/replication, and ten surface traces still hitting the original five platforms. The background ring does not block visibility traces.
- Four actual jump-pad launches reached their target apex; maximum sampled error was 0.124 cm. Teleport arrived at (1800, 200, 558), including capsule offset, and retained its -1250 cm/s X exit impulse. The moving platform traversed more than 1200 cm in each world during the test. Evidence: crossfire_assets.json and crossfire_runtime.json. The first QA pass checked teleport position after its intentional exit impulse had moved the pawn; crossfire_runtime_firstpass.json is retained as diagnostic evidence and excluded from the pass result.
- Weapon asset checks preserve exact socket transforms, material-slot names, LOD count and collision body references. The bounds tolerance is 0.0001 cm because material recompilation rounds cached bounds from doubles to render-data floats; this does not change mesh vertices. Evidence: weapons_assets.json.

All eleven debris assets passed the rendering-mode check with exact physics-geometry preservation. Representative skull and chest thumbnails were inspected after the change. Evidence: debris_assets.json, debris_skull.png and debris_chest.png.

The 96 model/weapon cases passed in both server/client worlds (192 observations), including all eleven native character rigs and a repeated model swap. First-person captures of the six newly finished equippable weapons were inspected; BFG was checked as an imported asset thumbnail. All seven ranged weapons passed the actual-input firing matrix: expected meshes equipped, effects/projectiles present in both worlds and transient effects gone after five seconds. Evidence: weapons_runtime.json, weapon_*.png and combat_runtime.json.

The generator was rerun after unloading/reloading the map. The normalized report remained identical: 19 generated actors, comprising 14 batches and five signs. Evidence: rerun_check.json. Clean game-view evidence includes crossfire_play_ground_00000.png and crossfire_rail_clean_00000.png. Earlier captures containing editor or unrelated OS overlays are diagnostic only.

The Windows Development build/cook/package completed with exit code 0. Automation passed all 23 matched tests with zero failures, warnings or skipped tests (22 project tests plus the engine RigLogic test matched by the Arena filter). Evidence: BuildEditor.log, BuildGame.log, PackageFinal.log and Tests/index.json. The final package includes both debris corrections; Package.log and PackageVerified.log predate the complete fix.

Final packaged measurements used an RTX 4090, i9-14900K and 64 GB RAM, at 1920 x 1080 and 100% render scale. Each profile captured 4800 frames, discarding 1200 warmup frames. All three exited with code 0, seven bots, verified overview placement and no missing-material/mesh errors, handled ensures or fatal errors. Their rendered captures were inspected. Evidence: BenchmarkFinal/summary.json, runtime_checks.json, CSV files and profile screenshots.

| Profile | Frame mean ms | Frame p95 ms | Frame p99 ms | GPU mean ms | Game thread mean ms |
|---|---:|---:|---:|---:|---:|
| Competitive | 2.912 | 3.738 | 4.327 | 1.774 | 1.562 |
| Balanced | 3.298 | 4.241 | 4.935 | 2.682 | 1.740 |
| Quality | 4.419 | 5.316 | 6.318 | 3.622 | 1.894 |

Balanced and Quality p99 were below their 144/120 FPS reference budgets (6.94/8.33 ms). Competitive p99 was 4.327 ms, slightly above the 240 FPS reference budget of 4.17 ms; this run does not establish sustained 240 FPS. This is one run per profile with a fixed overview and active bots, not a controlled before/after comparison or a worst-case/minimum-spec guarantee. Earlier spawn-camera measurements are excluded because they showed little of the arena.

The Balanced run exercised two deaths with all eight debris pieces spawned each time and no missing shader usage warnings. A separate 12000-frame Quality run exercised 8 such deaths with no missing-material/mesh errors, handled ensures or fatal errors and exit code 0. Evidence: DebrisQualitySoak/runtime_checks.json and Quality.log. This longer functional check is excluded from the table above. Other engine/startup warnings remain in the raw logs, including motion-vector console-variable thread safety, scalability override priority and a missing Recast crowd-navigation instance; the runtime check does not claim completely warning-free logs.

## Reproduction and rollback

With the previous modernization assets installed, build the editor and run Tools/ModernizeArenaWorld.py through Unreal Python/MCP while PIE is stopped. It updates existing batches and material properties instead of creating duplicate level actors. The generator snapshots gameplay transforms and collision settings before writing. Original packages are copied opaquely to Saved/ModernizationWorld/asset_before before changes; all asset inspection uses Unreal APIs.

For runtime QA, start two-client listen-server PIE on DM_Crossfire with bots and warmup disabled, then call ValidateArenaWorld.start(). Use separate fresh L_TestRange sessions for ValidateThirdPersonWeapons.py and ValidateVisualRepair.py. Build/cook a Windows Development package, close editor/PIE and run Tools/benchmark_arena.py EXE --map DM_Crossfire --output DIRECTORY for three profiles. Measurements use 1080p, 100% scale, 4800 frames minus 1200 warmup frames, seven bots and no VSync/frame cap. Crossfire uses a fixed overview at (0, -2700, 1900), pitch -25 and yaw 90, in Ghost mode; CTF retains its spawn camera.

Content and Saved are ignored by the repository. Code, generators and QA tools are committed; generated assets, backup packages and captures remain local. These are presentation changes, with no new weapon/movement balance or claims of minimum-spec/full-match performance.
