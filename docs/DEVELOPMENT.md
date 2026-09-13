# Development and validation

## Build

Run these PowerShell commands from the repository root, with the Editor closed before compiling:

```powershell
$ArenaRoot = (Get-Location).Path
$ArenaEngine = 'C:/Program Files/Epic Games/UE_5.8/Engine'
& "$ArenaEngine/Build/BatchFiles/Build.bat" ArenaGameEditor Win64 Development "-Project=$ArenaRoot/ArenaGame.uproject" -WaitMutex -NoHotReloadFromIDE "-UBARootDir=$ArenaRoot/Saved/UnrealBuildAccelerator"
```

Change the target to `ArenaGame` for a game binary, and the configuration to `Shipping` for a release binary. The explicit UBA directory avoids an engine accelerator initialization failure seen on the validated Windows host. Engine association in the project file stays portable (`5.8`), rather than a machine-specific installation GUID.

Once compatible [content](CONTENT_PIPELINE.md) is present, open `ArenaGame.uproject`; the default level is `L_MainMenu`.

## Native Unreal MCP

The project enables Epic's ModelContextProtocol and associated editor toolsets. Launch the Editor with both startup flags:

```powershell
& "$ArenaEngine/Binaries/Win64/UnrealEditor.exe" "$ArenaRoot/ArenaGame.uproject" /Game/Arena/Maps/L_MainMenu -ModelContextProtocolStartServer -ModelContextProtocolPort=8000
```

Connect a local MCP client to `http://127.0.0.1:8000/mcp`. Keep client configuration, credentials and machine paths outside versioned files. `Tools/mcp.sh` is an optional Bash/curl/Python bridge for tool discovery and calls. The local VibeUE plugin is not required by the project.

Inspect and edit Unreal assets through Unreal APIs. Do not parse native package bytes with external scripts. Stop PIE before running content generators; some scripts load other levels and overwrite generated presentation. Use opaque backup copies when needed.

## Play and regression checks

Match URLs accept `?game=ffa|tdm|duel|ctf`, `?bots=`, `?botskill=1..5`, `?warmup=` (seconds), `?timelimit=` (minutes), `?fraglimit=` and `?capturelimit=`. For example:

```powershell
& "$ArenaEngine/Binaries/Win64/UnrealEditor.exe" "$ArenaRoot/ArenaGame.uproject" 'DM_Crossfire?game=ffa?bots=3?botskill=3?warmup=0' -game
```

Use the main-menu training entry for solo weapon practice. `Arena.TestRange` opens the separate diagnostic range with two passive bots and unlimited FFA. The range also recognizes `?passivebots` and reserves tagged target starts. In PIE, use **P** for the pause menu because Escape ends the editor session.

Run the native test suite with generated content present:

```powershell
& "$ArenaEngine/Binaries/Win64/UnrealEditor-Cmd.exe" "$ArenaRoot/ArenaGame.uproject" -NullRHI -NoSound -Unattended -NoP4 '-ExecCmds=Automation RunTests Arena' '-TestExit=Automation Test Queue Empty' "-ReportExportPath=$ArenaRoot/Saved/Automation/Current"
```

The current suite contains 24 tests covering input, knockback, jump pads, prediction/rewind and presentation coverage. Check the exported report's failures and warnings, rather than relying only on the process exit code. Source conversion regressions can run without the Editor:

```powershell
python -m unittest discover -s Tools -p 'test_*conversion.py'
python Tools/test_lightmap_uvs.py
python Tools/test_visual_shaders.py
```

For gameplay changes, also exercise listen-server PIE with remote clients. Check movement, damage, weapon attachments, death/respawn, map travel and asset residency after garbage collection. Use `L_MovementGym` for movement checks and the targeted `Validate*.py` tools for presentation changes; each script documents its required map and PIE state. `Arena.Assets.Validate` checks runtime presentation residency.

## Packaging

After updating the runtime manifest through Unreal, build/cook/audit into a new empty directory:

```powershell
python Tools/package_arena.py --configuration Development --output Saved/Packages/Development
python Tools/package_arena.py --configuration Shipping --output Saved/Packages/Shipping
```

Use `--engine` for a different installation path. Use `--skip-build` only when the game binary already matches the source. The helper audits the IoStore contents, required maps/manifest, excluded review content and bundled PSOs. It excludes the editor-only NNEDenoiser plugin from the cook. It does not run a complete Shipping gameplay acceptance test.

See [performance validation](PERFORMANCE.md) for benchmark, travel and PSO coverage commands.

## What belongs in Git

Keep source, configuration, reusable generators, regression checks and concise current documentation. The stable `.spc` cache is a deliberate build input; retain it and its [regeneration instructions](../Build/Windows/PipelineCaches/README.md).

Do not add local IDE/agent setup, generic skill libraries, MCP client configuration, optional local plugins, source asset archives, generated `Content/`, caches, binaries, packages, screenshots or session/investigation reports. Store evidence under `Saved/`. Historical implementation context remains in Git history; current documents should describe the supported behavior and its limits.
