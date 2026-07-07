# ArenaGame / ArenaFramework

A non-commercial recreation of Quake III Arena gameplay in Unreal Engine 5.8, built with
modern UE idioms: Gameplay Ability System, Enhanced Input, CommonUI, and a custom
CharacterMovementComponent. The original Quake III Arena GPL source is used only as a
**design reference** during development — no GPL code is included in this repository.

Optional asset packs from the OpenArena project (GPLv2) can be imported via the tooling in
`Tools/` to add playable character models, weapons, items, and real Q3-format maps. These
assets are never committed to the repo; they're generated locally from a legally obtained
copy of OpenArena (see [Importing OpenArena assets](#importing-openarena-assets) below).

Scale convention: **1 Quake unit = 3.125 Unreal units** (Q3 player 56 qu = 175 uu ≈ UE default
capsule). See `TUNING.md` for movement/feel constants and the reasoning behind them.

## Features

- FFA, Team Deathmatch, Duel, and Capture the Flag game modes
- Q3-style air control/strafe-jumping movement (custom CharacterMovementComponent)
- Bot support with a utility-based FSM (Collect/Engage/Chase) and adjustable skill levels
- Gameplay Ability System-driven weapons, damage, and status effects
- In-game menus for match creation, settings (key rebinding, FOV/sensitivity), and pause
- Optional OpenArena asset integration: playable character models, weapons/pickups, and real
  Q3 BSP maps with full entity/navmesh support

## Requirements

- Unreal Engine 5.8
- Visual Studio 2022 (or another UE-supported C++ toolchain) for building from source
- Windows (the build/tooling commands below are PowerShell; the project itself has no other
  platform-specific dependencies)
- Python 3 (system install) — only needed if you plan to regenerate OpenArena assets/maps

## Getting started

1. Clone the repository.
2. Generate project files and build the editor target:

   ```powershell
   & "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" ArenaGameEditor Win64 Development -project="<repo>\ArenaGame.uproject" -waitmutex
   ```

   (The editor must be closed for a full build; use Live Coding for `.cpp`-only edits while
   the editor is open.)
3. Open `ArenaGame.uproject` in the editor. It boots to `L_MainMenu`, from which you can host
   or join a match on the hand-authored levels (`DM_Crossfire`, `CTF_Face`, `L_MovementGym`).

Without the optional OpenArena import pass (see below), the project is fully playable using
its hand-authored maps and the default Manny/Quinn mannequin character.

## Layout

- `Plugins/ArenaFramework/` — the reusable framework, plugin-first:
  - `ArenaCore` — tags, attribute sets, damage execution, periodic effects, weapon/item
    definitions (assets-as-code CDOs), custom CharacterMovementComponent (Q3 air accelerate +
    CPM air control), developer settings.
  - `ArenaGameplay` — character, PlayerState (ASC owner), controllers, HUD, game modes
    (FFA/TDM/Duel/CTF), flags, weapons/projectiles, pickups, map kit (jump pads, teleporters,
    hurt volumes, movers).
  - `ArenaAI` — bot controller (utility FSM: Collect/Engage/Chase, skill 1-5), bot subsystem
    (auto-fill, `Arena.AddBot n skill`).
  - `ArenaUI` — main menu, create-game screen, pause menu, settings screen, end-game screen,
    match HUD.
- `Source/ArenaGame/` — thin project shell.
- `Content/Arena/Maps/` — hand-authored levels: `L_MainMenu`, `L_MovementGym` (movement
  regression fixture), `DM_Crossfire` (FFA/TDM/Duel), `CTF_Face` (two-base CTF).
- `Content/Arena/Maps/OA/`, `Content/Arena/OA/`, `Content/Arena/OAMaps/` — generated when the
  optional OpenArena import pipeline is run (see below). Git-ignored.
- `Tools/` — the Unreal MCP HTTP bridge (`mcp.sh`), idempotent map-authoring scripts
  (`Create*.py`, run headless), and the OpenArena import pipeline
  (`extract_oa_pk3.py`, `stage_oa_assets.py`, `stage_oa_maps.py`, `ImportOAAssets.py`,
  `ImportOAMaps.py`, `regen_all.py`).

## Running a match

```powershell
# Rebuild a map after editing its authoring script:
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\ArenaGame.uproject" -ExecutePythonScript="<repo>\Tools\CreateCTFArena.py"

# Headless match (bots fill in; grep the log under Saved/Logs):
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\ArenaGame.uproject" "DM_Crossfire?game=ffa?fraglimit=10?warmup=5?bots=3?botskill=3" -game -nullrhi -nosound -unattended -log LOG=MyTest.log
```

Travel URL options (also exposed by the create-game screen): `?game=ffa|tdm|duel|ctf`,
`?fraglimit=` / `?capturelimit=` (CTF), `?timelimit=` (minutes), `?warmup=` (seconds, 0
skips), `?bots=`, `?botskill=1..5`. Project defaults live in
**Project Settings → Arena Framework** (`Config/DefaultGame.ini`).

Useful log markers: `[Arena] warmup:` / `warmup over - FIGHT` / `[Arena][CTF]` flag events /
`[Arena][Duel]` queue rotation / `MATCH OVER - winner:` / `[Arena] gibbed: spawned N/8 debris
pieces`. Bot diagnostics are `Verbose` — enable with `-LogCmds="LogTemp Verbose"`.

## Importing OpenArena assets

This is optional and only needed if you want the extra playable models and real Q3 maps.
`Content/` and `Saved/OpenArena/` (aside from `Saved/OpenArena/zip/`) are entirely
machine-generated and git-ignored; nothing there is precious, and nothing outside the scripts
should ever be load-bearing.

1. Obtain OpenArena 0.8.8 and place the `baseoa` `.pk3` files at
   `Saved/OpenArena/zip/openarena-0.8.8/baseoa/*.pk3` (`pak0`, `pak1-maps`, `pak2-players`,
   `pak2-players-mature`, `pak4-textures`, `pak5-TA`, `pak6-misc`, `pak6-patch085`,
   `pak6-patch088`).
2. Run the full pipeline:

   ```powershell
   python Tools/regen_all.py            # full regen: wipes Content/+staging, rebuilds
                                         # everything, then a headless smoke matrix
   python Tools/regen_all.py --quick    # reduced map set, for iterating on the script itself
   ```

   Pipeline order: wipe `Content/` + `Saved/OpenArena/{assets,staging,staging_maps}` →
   `extract_oa_pk3.py` → `stage_oa_assets.py` → `stage_oa_maps.py all` → `ImportOAAssets.py`
   → `ImportOAMaps.py` → all `Create*.py` levels → a headless smoke match per game mode. The
   run aborts on the first stage that crashes or exits non-zero; per-item import failures (a
   handful out of dozens of maps/models) are logged but don't abort the run — look for
   `[OA] FAILED mesh <name>` in the logs.

## Testing

- PIE defaults to a listen server with 3 clients — testing only as host will miss
  client-side issues.
- Movement changes: run the `L_MovementGym` checklist (speeds/steps/gaps/pads/teleporters).
- Escape is eaten by PIE; the in-match pause menu is on **P**.
- If you've imported OpenArena assets, also check: the model picker in the settings screen,
  playing a match on a real OA map instead of a hand-authored one, death/gib effects, and
  footstep/voice/announcer/music audio.

## Known limitations

- Custom movement state added on hit/teleport isn't yet captured in a `FSavedMove`, so it can
  desync between server and non-host clients.
- A flag carrier who disconnects (rather than dies) leaves that flag stuck.
- A Duel match can't end if one of the two active duelers disconnects.
- Closing the settings overlay doesn't restore keyboard focus until the mouse is used.
- Imported OpenArena maps can have geometry issues (e.g. inverted collision winding) that
  aren't caught automatically — a full playtest of any newly imported map is recommended
  before relying on it.

## Deferred work

Lag-compensated hitscan rewind, a spectator camera for the duel queue, weapon drop on death,
blood decals/VFX, muzzle/impact VFX (GameplayCue pass), and a lightning-beam loop are not yet
implemented.

## License

This repository contains original code and content only; it does not redistribute Quake III
Arena or OpenArena assets. If you use the optional OpenArena import tooling, you are
responsible for obtaining those assets yourself and complying with their GPLv2 license.
