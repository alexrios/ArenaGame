# Quality shadows in Unreal 5.8.2

Quality now enables Virtual Shadow Maps alongside software Lumen and TSR. Competitive and Balanced explicitly restore conventional shadows when applied. The settings tooltip explains the visual and performance tradeoff. Default profile, exposure, collision, routes, light placement and animation remain unchanged.

The engine checks shader-platform and runtime support before using VSM, retaining its conventional path on unsupported RHIs. No hardware ray tracing is required. No static-cache override is applied to animated characters or moving training targets. Existing shadow scalability supplies page limits and soft-shadow sampling; the project does not raise those budgets.

The training sun already has a 2-degree source angle. VSM resolves its contact detail and distance-dependent penumbra; Crossfire character silhouettes also become more defined than the previous broadly filtered shadows. The six training fill lights still cast no shadows.

## Evidence and reproduction

Local evidence: Saved/VirtualShadowPolish. Content and Saved remain ignored; this change affects native settings and QA only. Official reference: [Virtual Shadow Maps](https://dev.epicgames.com/documentation/unreal-engine/virtual-shadow-maps-in-unreal-engine). The local RenderUtils.cpp platform/runtime checks and VirtualShadowMapArray.cpp runtime switch were inspected on UE 5.8.2.

Build both ArenaGameEditor and ArenaGame in Win64 Development, then package using BuildCookRun. This host needs the existing UBT -UBARootDir workaround documented in earlier passes.

Tools/benchmark_arena.py now accepts --shadow-method preset|conventional|virtual and an optional six-value --camera X Y Z PITCH YAW ROLL. The default follows the product profile: only Quality uses VSM. Explicit conventional/virtual overrides permit an A/B with the same executable. The harness verifies the applied shadow CVar, camera command, PNG resolution, bot count, captured frames and exit status, and rejects missing assets, ensures and shadow overflows. A requested VSM CVar alone is not proof of hardware support; retain the RHI log with the captures.

Training comparison camera: --map L_TrainingCenter --camera 900 -1700 90 -5 30 0 --profiles Quality. Crossfire uses its default overview and seven bots. All A/B runs used the prior training-surface package, changing only the shadow-method override.

## Controlled A/B

RTX 4090, i9-14900K, 64 GB RAM; packaged Win64 Development, D3D12 SM6, 1920×1080, 100% render scale, uncapped/VSync off. Each run captures 4,800 frames and discards 1,200 warmup frames. Editor closed. CSV processing runs on the game thread using the existing host workaround.

| Scene / shadow method | Frame mean ms | Frame p95 ms | Frame p99 ms | GPU mean ms |
|---|---:|---:|---:|---:|
| Training / Conventional | 4.214 | 5.683 | 6.421 | 3.354 |
| Training / Virtual | 4.558 | 5.944 | 6.844 | 3.265 |
| Crossfire / Conventional | 4.452 | 5.806 | 6.765 | 3.455 |
| Crossfire / Virtual | 4.152 | 4.850 | 5.684 | 3.358 |

The training frame mean increased by 0.345 ms while Crossfire decreased by 0.300 ms. GPU means were similar (about 0.09–0.10 ms lower with VSM in these runs). These are single-run smoke measurements with uncontrolled bot/target timing, not proof of a performance gain. Quality stayed within its 8.33 ms p99 reference budget in both scenes. VSM was chosen for improved shadow detail with acceptable observed cost.

## Final package

| Scene / profile | Shadows | Frame mean ms | Frame p95 ms | Frame p99 ms | GPU mean ms |
|---|---|---:|---:|---:|---:|
| Training / Competitive | conventional | 2.798 | 3.613 | 4.355 | 1.637 |
| Training / Balanced | conventional | 3.312 | 4.243 | 4.969 | 2.533 |
| Training / Quality | virtual | 4.503 | 5.943 | 6.654 | 3.271 |
| CTF (seven bots) / Quality | virtual | 4.273 | 5.318 | 6.325 | 3.429 |

These final runs use the same capture settings as the A/B. Competitive p99 (4.355 ms) still misses the 4.17 ms reference for 240 FPS; Balanced and Quality meet their 6.94/8.33 ms references on this machine. This is not a minimum-spec or worst-case-match guarantee.

- Editor and game native builds succeeded; Windows cook, stage and archive exited 0. The local Zen service retried during staging and recovered without changing project configuration.
- The Arena automation filter passed all 23 matched tests with no warnings or failures (22 project tests and one engine RigLogic test). This includes existing workspace tests; unrelated work was preserved.
- Four final benchmark runs exited 0; captures have native 1080p resolution with no missing material/mesh errors, ensures, fatal errors or VSM overflow messages.
- Three fresh packaged launches loaded saved preferences without console overrides for lighting/shadows/AA: Quality on DX12, Balanced on DX12, Quality on DX11. The CVar queries report GameOverride ownership and the expected preset values. DX11/SM5 rendered conventional shadows and exited cleanly; its image is a fallback smoke check, not a claim of Lumen/VSM support there.

Evidence: BuildEditor.log, BuildGame.log, Package.log, Tests/index.json, ABTraining*/ and ABCrossfire*/ (prior-package A/B), FinalTraining/, FinalCTF/, Startup/results.json. Startup includes the exact INI, command line, native CVar logs and image for each launch.

The one-client PIE settings UI also passed Competitive custom settings, Quality/Lumen/VSM with a save/reload, the real 15-second display timeout, keep, manual revert and switching back to Balanced (VSM off). See settings_runtime.json. The original local GameUserSettings.ini and three-client listen-server PIE preferences are restored after QA.
