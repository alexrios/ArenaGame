# Performance policy and validation

## Active implementation

- `UArenaPresentationSubsystem` prepares common resources plus the selected native/legacy character path and retains streamable handles for the lifetime of each game instance. Main-menu preparation is asynchronous; direct map entry uses a loading fence. Teardown releases handles and callbacks. Dedicated servers and commandlets skip this presentation work.
- `DA_RuntimePresentation` explicitly owns common/native/legacy soft references. A normal instance reports `[ArenaAssets] ready assets=448`. `Arena.Assets.Validate` checks residency, including after travel and garbage collection.
- Cooking uses eight explicit maps and the primary asset manifest with `bCookAll=False`, compressed IoStore/Pak output and shared material shader code. Review maps and editor-only NNEDenoiser content are excluded.
- Short effects retain the first audio chunk; music primes it. This changes resource preparation, not audio quality.
- Windows enables stable shader keys and retains global compute PSOs with `r.PSOPrecache.KeepGlobalComputePSOsInMemory=1`, alongside the engine's active-material PSO retention. Automatic component precaching remains enabled.
- The [versioned DX12 SM6 stable cache](../Build/Windows/PipelineCaches/README.md) produced 234 runtime PSOs (227 graphics, 7 compute), with no rejected entries in the validated cook. It is not a GPU-driver cache and does not cover every possible shader permutation or graphics API.

Do not combine `r.PSOPrecache.KeepInMemoryUntilUsed=1/2` with the active-material retention policy on the validated UE 5.8.2 path: that combination caused a pipeline-cache refcount assertion. Global compute retention also has a RAM cost; include memory in comparisons. Navigation currently rebuilds at map startup for script-authored maps; its loading/runtime cost remains a profiling target.

## Verified baseline

Reference validation: 2026-09-13, Unreal 5.8.2, Windows 11, Core i9-14900K, RTX 4090 and 64 GB RAM. Runtime measurements used a packaged **Development** build with warm OS/driver caches. These are reference measurements on one high-end machine, not hardware requirements or a performance guarantee.

The final CTF benchmark used 1920×1080 at 100% resolution, seven bots, fixed camera, VSync/frame cap off, 4800 captured frames and 1200 discarded warmup frames, with the Editor closed.

| Preset | Average FPS | p99 frame time | Process RAM reported by harness |
| --- | ---: | ---: | ---: |
| Quality (Lumen + VSM) | 219.46 | 6.19 ms | 1826.86 MB |
| Balanced | 296.49 | 4.56 ms | 1763.79 MB |
| Competitive | 334.09 | 4.58 ms | 1738.55 MB |

These final figures are one run per preset; they do not demonstrate a statistically established sustained-FPS improvement. The main IoStore container was 171,797,760 bytes (163.84 MiB), down from 282.50 MiB with broad cooking; this is not the size of the entire packaged installation.

A same-executable PSO retention comparison in enabled/disabled/disabled/enabled order recorded **0 / 10 / 14 / 0** PSO creations over 2 ms after frame 200. Enabled runs used about 1794–1804 MB mean process RAM; disabled runs used about 1598–1729 MB. PSO creation durations alone are not proof of equivalent frame stalls, and startup compilation remains.

A final five-world travel run passed ten residency checks and reported no PSO creation over 2 ms after frame 200. Warm `world_ready` transitions were roughly 53–70 ms. That marker means world initialization/presentation preparation, **not** first visible frame or accepted player input. The 20-scenario PSO collection covered all eight maps, three presets, both character paths and actual training weapon abilities. Three-client listen-server PIE also passed per-instance residency checks across garbage collection and shutdown.

Editor, Development and Shipping builds/cooks succeeded, and the native automation suite passed 24 tests with no failures or warnings. Detailed runtime measurements and travel validation were on Development; full Shipping gameplay acceptance remains outstanding. Raw evidence stays local under `Saved/PerformanceOptimization/` (not versioned).

## Reproduce

Close the Editor, PIE and other GPU workloads. Use a current package and a new output directory for each run:

```powershell
python Tools/benchmark_arena.py <packaged-executable> --output Saved/Benchmarks/CTF --require-prepared
python Tools/benchmark_arena.py <packaged-executable> --map DM_Crossfire --output Saved/Benchmarks/Crossfire --require-prepared
python Tools/benchmark_arena.py <packaged-executable> --map L_TrainingCenter --output Saved/Benchmarks/Training --require-prepared
python Tools/test_arena_travel.py <packaged-executable> --output Saved/Benchmarks/Travel
python Tools/compare_arena_pso.py <packaged-executable> --output Saved/Benchmarks/PSORetention
```

The FPS harness validates actual image dimensions, selected profile, expected bots, frame count and runtime failures. It uses offscreen rendering without audio. Travel and PSO coverage runs use audio and a 120 FPS cap; do not compare their average FPS with uncapped benchmark runs. Preserve launch commands, CSVs, logs, screenshots, summaries and hardware/driver details together.

After material/content changes, follow the stable-cache instructions to collect with a matching Development executable and `Saved/Cooked` shader keys, expand the cache, then cook again. Validate the final package after that second cook. Never mix keys from one cook with the executable from another.

## Remaining acceptance gates

- Measure cold launch and map entry through first presented frame and accepted input, with startup shader/DDC/driver conditions recorded.
- Repeat paired multi-run captures on representative lower-tier CPUs/GPUs and memory budgets, with moving combat and long sessions. Track p95/p99, hitches and peak/resident memory.
- Run full Shipping gameplay and multiplayer acceptance, including latency/loss, travel and repeated join/leave cycles.
- Profile navigation rebuilds, AI queries, HUD/tick work, dynamic sky/reflection updates and draw submission before changing them. Preserve lighting, image quality and gameplay collision in controlled comparisons.
- Establish a reliable broad Unreal Insights capture. A previous broad trace exit failed in CrashReporter; clean CSV runs do not resolve that trace failure.

Do not declare these gates passed based on high-end warm-cache FPS alone.
