# Unreal modernization — verified reference slice

Follow-up: see [Native character roster](MODERNIZATION_ROSTER.md) for the migration of the remaining ten models and its controlled legacy/native comparison. See [Crossfire and weapon presentation](MODERNIZATION_WORLD.md) for the next environment/material milestone. See [Quality shadows](VIRTUAL_SHADOW_POLISH.md) for the later Virtual Shadow Maps integration and packaged A/B measurements. The measurements below describe the earlier reference milestone.

The reference slice is CTF_Face, Sarge, Machinegun and Railgun. The arena retains its routes, collision and pickup positions while presentation, animation, settings and networking use more of Unreal's native systems. Other characters retain the repaired MD3 path; this is not a claim that the entire asset library has been remade.

## Delivered

- CTF_Face: graphite/alloy materials, anti-aliased panel seams, beveled architectural modules, team landmarks and controlled warm lighting. The native asset check preserves all 38 gameplay transforms and 43 gameplay collision actors.
- Sarge: original mesh, skins and animation motion fitted to a 56-bone skeletal mesh with four weights per vertex and no morph targets. Native threaded animation evaluation combines upper/lower clips, blends transitions over 80 ms, applies aim pitch and keeps the weapon attached at unit scale. Network smoothing now reaches the visible body. Other models retain their existing fallback.
- Machinegun and Railgun: metallic/roughness finishes retaining original geometry, textures, sockets and animated/additive details. Existing bounded combat effects remain in use; Niagara or Nanite were not enabled merely to tick a feature box.
- Cooked assets: imported 48 missing announcer/teamplay/music assets (OGG music converted to PCM WAV), disabled Nanite on 11 tiny legacy heads and explicitly compiled Nanite usage for 90 player/team material variants. This removes runtime default-material fallbacks.
- Audio: spatial attenuation for footsteps, actions, pickups, weapons and explosions; bounded concurrency and a separate music level. Weapon bob/sway/recoil intensity is adjustable.
- Settings: Competitive, Balanced and Quality with optional software Lumen; explicit AA, render scale, resolution/window mode, frame cap, VSync, blur and FPS/frame-time display. Display mode changes require confirmation within 15 seconds and recover the last confirmed mode on restart. Older settings migrate to a coherent preset.
- Movement: optional 0/50/80/100 ms jump input buffer; zero remains the classic default. Friction/landing timers use simulation time, saved moves and authoritative correction data. Movement Lab exposes speed, peak speed and jump gain. Core acceleration, gravity, jump, weapon damage and refire balance remain at their existing values.
- Hitscan: server capsule history sampled at 60 Hz, analytic intersections and a 200 ms rewind cap. Remote-human rewind uses server-observed RTT plus 50 ms visual smoothing; geometry still blocks. Aim travels with the GAS fire activation, fixing stale camera direction at higher latency. Origin, damage, range and rewind authority remain on the server.

## Validation

Evidence is saved locally under Saved/Modernization. The repository ignores Content and Saved by design; generated assets and Blender sources remain in the workspace, while the reproducible tools are committed.

- Native rig: 11 pose captures, including aim at ±60 degrees, crouch, air and three deaths. All report 56 bones and unit weapon scale. A real four-case corpse test passed floor, airborne, pickup and ramp settlement and replication; changing the selected model preserved the existing corpse.
- Fit error: lower RMS 0.255 cm / p95 0.535 cm, upper RMS 0.335 cm / p95 0.705 cm. Maximum errors are 3.226 and 5.861 cm respectively. This fitted skeleton preserves the source motion; it is not a conventional production humanoid rig with hand-authored IK.
- Network emulation: 30/80/150 ms configured RTT and 150 ms with 3% packet loss. The matrix covers movement, jump, an authoritative impulse, a hit and a deliberate miss. A separate moving-target comparison runs rewind off/on at each latency. These are local emulation tests, not a public-server competitive playtest.
- CTF asset invariants: Saved/Modernization/ctf_asset_check.json.
- Rig/corpse/network evidence: rig_runtime.json, corpses_runtime.json, network_runtime.json and rewind_moving.json; associated PNG captures remain beside them.

- Final editor build: 23 automation tests passed with zero warnings/failures (22 project tests plus the engine RigLogic test matched by the Arena filter), report TestsVerified/index.json.
- Combat: all seven ranged weapons equipped and fired successfully in two clients; projectile meshes/effects replicated and effects expired after five seconds. Evidence: Saved/VisualRepair/combat_runtime.json.
- Settings: Competitive with custom values, Quality/Lumen, real 15-second timeout, keep and manual revert all passed. Apply remains enabled after either revert path. A 640×480 capture confirms that the controls and Back/Reset remain reachable. Evidence: settings_runtime.json and settings_640x480_00000.png.
- Network final matrix: observed ping 47.1/93.8/169.4/167.8 ms; position error after settling 0 cm in all four cases. Each intended hit dealt 7 damage, each deliberate miss dealt 0. Jump apex was 244–257 cm including the authoritative impulse.
- Moving-target A/B: at 30/80/150 ms configured RTT, rewind-off shots missed and rewind-on shots dealt 7 damage. The target crossed at 1000 cm/s; aim followed the actual smoothed remote body.

Final Windows Development package: RTX 4090, Intel Core i9-14900K, 64 GB RAM; 1920×1080, 100% render scale, seven bots, VSync/frame limit off, 4800 captured frames minus 1200 warmup frames per profile. All three runs exited with code 0 and no missing material/audio/socket errors. Source: Saved/Modernization/BenchmarkFinal/summary.json, raw CSV files, command JSON and PNG evidence.

| Profile | Average FPS | Frame mean ms | Frame p95 ms | Frame p99 ms | GPU mean ms |
|---|---:|---:|---:|---:|---:|
| Competitive | 389.2 | 2.569 | 3.066 | 3.466 | 1.842 |
| Balanced | 313.1 | 3.194 | 3.807 | 4.278 | 2.846 |
| Quality | 221.3 | 4.518 | 5.924 | 6.903 | 3.832 |

The p99 frame times met the reference budgets on this machine in this capture. Bot motion/spawn choices are not a deterministic A/B replay; these numbers characterize the final build and do not prove a before/after gain.

## Reproduce assets and QA

1. Existing extracted OpenArena MD3 sources must be present under Saved/OpenArena/assets; run Tools/fit_sarge_skeleton.py with the project root using Python with NumPy.
2. Run Tools/blender_prepare_modern_assets.py in Blender background mode (see its command-line arguments). It writes Sarge_native_rig.blend, Arena_modules.blend and import files under Saved/Modernization. Tools/blender_sarge_rig.py also provides the assembled source reference scene.
3. Run Tools/prepare_arena_audio.py PROJECT_ROOT with soundfile installed to stage the missing WAV imports. In Unreal Python, execute Tools/ModernizeArenaAssets.py (or call character(), weapons(), ctf(), support_assets()). It imports meshes/audio, assigns the rig/clips/materials and rebuilds the decorative layer of CTF_Face through supported Unreal APIs.
4. Build ArenaGameEditor and run Automation RunTests Arena with a report export path. For network/rig/corpse scripts use a two-client listen-server PIE session on L_TestRange, bots and warmup disabled; see script docstrings and entry points.
5. BuildCookRun a Windows Development package. Close PIE and other GPU workloads, then run Tools/benchmark_arena.py against the packaged game's Binaries/Win64/ArenaGame.exe. Default capture: 4800 frames, discard 1200 warmup frames, 1920×1080 at 100% scale, seven bots, uncapped FPS and VSync off. Keep the CSV, launch command and log together. The harness asserts actual PNG dimensions, measured frame count, seven bot joins, no missing cooked materials/audio and a zero exit status.

## Performance targets and interpretation

Competitive: target 240 FPS / 4.17 ms per frame. Balanced: target 144 FPS / 6.94 ms. Quality: target 120 FPS / 8.33 ms. Compare p95 and p99 against the target, not only average FPS. These are reference targets, not guarantees across hardware. The smoke benchmark uses a spawn camera in CTF_Face and is not a worst-case match traversal.

On this UE 5.8.2 installation, the CSV processing thread crashed during shutdown in FCsvProfilerProcessingThread::Run → FMallocBinned3::ClearTLS; a debugger captured the stack in shutdown_capture_debug.log. The benchmark uses the native -csvNoProcessingThread option and completes with exit 0. CSV work therefore runs on the game thread and its overhead is included in the measurements. Normal game exit without CSV also passed.

The older editor baseline used another resolution and automatic render scaling; it cannot establish a before/after performance gain. Profile selection should be based on the explicit packaged measurements and later measurements on minimum-spec hardware. Software Lumen is optional; no hardware ray tracing requirement is introduced.

## Limits retained deliberately

The reference assets still carry OpenArena's original texture/shape detail. The change establishes a reusable material/animation/presentation path, not a complete new art library. Rewind is bounded and based on observed ping plus the configured visual interpolation; moving blockers are evaluated at their current positions, conservatively. Extensive internet playtests and a minimum-spec GPU sweep remain product validation beyond this local implementation.
