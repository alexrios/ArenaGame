# Training center: materials and lighting

This pass improves L_TrainingCenter while preserving its weapon rules, targets, playable geometry and collision. Other maps and the shared modernization materials are unchanged.

## Presentation

- A single Unreal material master supplies four material instances: coated floor panels, graphite, brushed alloy and rubber. World-space panel coordinates avoid stretched UVs on large blocks. The grooves affect the world-space shading normal; fine machining and roughness variation fade with the pixel footprint to limit distant shimmer. No displacement or extra collision is introduced.
- Target pads now have dark rubber centers and thin colored borders. Weapon plinths gain rubber inserts and illuminated edges. Recessed column panels, base trims and visible strip fixtures add depth. The complete decorative layer uses 190 instances in seven components with no actor tick, replication or collision; the previous version used 114 in five.
- Six movable rectangular lights use a 12 m attenuation radius, a 48 m draw limit and a 5 m distance fade. They add no dynamic shadow passes. Warm direct light and skylight fill preserve target and weapon visibility, with the original fixed exposure.
- One baked box reflection capture covers the range. Its separate built-data package is saved and cooked, providing local reflections for the existing Competitive/Balanced rendering path. Quality retains optional software Lumen; no hardware ray tracing requirement or global graphics-preset change is introduced.

## Verification

Local evidence is under Saved/TrainingSurfacePolish.

- surface_assets.json: all 53 original gameplay/display actors retain their transforms and collision settings. All 90 owned actor names are unique; the seven batches, six bounded lights, four material instances and saved reflection data survive a map unload/reload.
- runtime.json: the actual Enhanced Input matrix passed all eight weapons, dealing 7 / 100 / 100 / 100 / 40 / 100 / 20 / 100 damage. Five target destructions reset and ammunition returned to 200. Target tracking remains active.
- ValidateTrainingCenter now establishes game-only input mode and Slate viewport focus before injecting the existing fire action. Merely activating the OS window left the first shot unprocessed in early attempts. Those diagnostic attempts are excluded; the successful matrix uses the normal damage and input paths.
- Package.log: Windows Development cook/stage/archive succeeded. CookedReflectionsEngine.log confirms that the packaged training world loads its MapBuildDataRegistry (1.001 MiB), with exit code 0. This asset-only pass reuses the native binaries built and verified in the previous milestone.
- lanes00000.png and spawn_verified00000.png: actual play-session captures. Shader compilation and material usage checks found no rendering-material failures during training. Loading the editor-only legacy menu gallery still logs its known empty-LOD warnings; those gallery actors are stripped from the packaged game.

Packaged comparison on RTX 4090, i9-14900K and 64 GB RAM, at 1920 x 1080 and 100% scale. Each of the six runs captures 4800 frames and excludes 1200 warmup frames, with the same spawn camera, five targets, no bots, VSync off and no frame cap. All runs exited with code 0 and passed the cooked-asset/runtime checks. All three final profile captures were inspected. Sources: BenchmarkBefore/summary.json and BenchmarkAfter/summary.json, with launch commands, raw CSV and PNG evidence.

| Profile | Before frame mean ms | After frame mean ms | After frame p95 ms | After frame p99 ms | Before GPU mean ms | After GPU mean ms |
|---|---:|---:|---:|---:|---:|---:|
| Competitive | 2.763 | 2.969 | 3.836 | 4.543 | 1.650 | 1.707 |
| Balanced | 3.244 | 3.486 | 4.566 | 5.654 | 2.499 | 2.632 |
| Quality | 4.526 | 4.489 | 6.009 | 6.920 | 3.343 | 3.501 |

The observed additional GPU time is 0.057 / 0.133 / 0.158 ms. This is one run per profile per version, so small timing differences include run variance and do not establish a general performance gain. Balanced and Quality p99 remain below their 144/120 FPS reference budgets (6.94/8.33 ms). Competitive p99 exceeds the 240 FPS reference budget (4.17 ms) both before and after. This stationary range view does not establish minimum-spec or worst-case full-match performance. The existing CSV workaround runs profiling on the game thread, and its overhead is included.

## Reproduction

1. With PIE stopped and the previous modernization assets installed, run Tools/CreateTrainingCenter.py through Unreal Python/MCP. It imports TrainingSurfaceMaterials.py and updates the map's existing TC_ actors and instances.
2. In the editor choose **Build > Build Reflection Captures** (Portuguese UI: **Compilar > Compilar capturas de reflexão**) and save. Wait for L_TrainingCenter_BuiltData to appear in the asset registry. Then run Tools/ValidateTrainingSurfaces.py. The commandlet attempt in this session exited successfully without generating the required built-data package; the editor operation was used and its saved result was explicitly verified. The earlier attempt with shader compilation disabled failed and is diagnostic only.
3. Start fresh standalone PIE with one player, activate its window and run ValidateTrainingCenter.start(). This changes only the temporary play world. Restore the original editor play settings afterward.
4. Cook/package Windows Development. Close the editor and run Tools/benchmark_arena.py EXE --map L_TrainingCenter --output DIRECTORY. The harness checks the training game mode, absence of bots, frame count, resolution, exit code and cooked-asset/runtime failures.

The original map is backed up opaquely as Saved/TrainingSurfacePolish/L_TrainingCenter.before.umap. Content and Saved remain ignored by Git; generators, verification scripts and this report are versioned. Materials were inspected and edited exclusively through Unreal APIs.
