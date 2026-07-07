# ArenaGame / ArenaFramework

Quake III Arena's gameplay, rebuilt from scratch in Unreal Engine 5.8. GAS-driven weapons and
damage, a custom CharacterMovementComponent for Q3-style air control and strafe-jumping,
Enhanced Input, CommonUI menus, bots. The original Q3 source is GPL and only ever gets read as
a reference for how things worked; nothing from it is copied into this repo.

There's also an optional pipeline for pulling in OpenArena's (GPLv2) assets: its player
models, weapons, and actual Q3 BSP maps, if you want more than the hand-built content. Those
assets aren't committed anywhere; you generate them locally from your own copy of OpenArena.
See [Importing OpenArena assets](#importing-openarena-assets).

One thing worth knowing up front: scale is **1 Quake unit = 3.125 Unreal units** (a 56 qu Q3
player becomes ~175 uu, close to UE's default capsule). `.docs/TUNING.md` has the rest of the
movement/feel constants and why they ended up where they did.

## What's here

- FFA, TDM, Duel, and CTF
- Q3 movement: air accelerate, CPM-style air control
- Bots with a simple utility FSM (Collect/Engage/Chase), 5 skill levels
- Weapons, damage, and status effects on top of GAS
- Menus for creating a match, settings (rebindable keys, FOV/sensitivity), pause
- Optional: OpenArena character models, weapons/pickups, and real Q3 maps with navmesh

## Requirements

- Unreal Engine 5.8
- Visual Studio 2022 (or whatever C++ toolchain UE is using on your machine)
- Windows: the commands below are PowerShell, though nothing in the project itself is
  Windows-specific
- Python 3, only if you're going to run the OpenArena import pipeline

## Getting started

1. Clone the repo.
2. Build the editor target (close the editor first, or the link will fail):

   ```powershell
   & "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" ArenaGameEditor Win64 Development -project="<repo>\ArenaGame.uproject" -waitmutex
   ```

   Once it's open, Live Coding handles `.cpp`-only edits fine.
3. Open `ArenaGame.uproject`. It boots into `L_MainMenu`, and from there you can host or join
   a match on `DM_Crossfire`, `CTF_Face`, or `L_MovementGym`.

That's it, no OpenArena assets required. Without them you get the hand-built maps and the
stock Manny/Quinn mannequin standing in for a player model.

## Layout

- `Plugins/ArenaFramework/`: the actual framework, split by concern:
  - `ArenaCore`: tags, attribute sets, damage execution, periodic effects, weapon/item
    definitions as assets-as-code CDOs, the custom CharacterMovementComponent, dev settings.
  - `ArenaGameplay`: character, PlayerState (owns the ASC), controllers, HUD, the four game
    modes, flags, weapons/projectiles, pickups, map kit (jump pads, teleporters, hurt volumes,
    movers).
  - `ArenaAI`: bot controller and subsystem (`Arena.AddBot n skill`).
  - `ArenaUI`: main menu, create-game, pause, settings, end-game, match HUD.
- `Source/ArenaGame/`: thin project shell, not much lives here.
- `Content/Arena/Maps/`: the hand-authored levels: `L_MainMenu`, `L_MovementGym` (movement
  regression fixture), `DM_Crossfire`, `CTF_Face`.
- `Content/Arena/Maps/OA/`, `Content/Arena/OA/`, `Content/Arena/OAMaps/`: only exist after you
  run the OpenArena import. Git-ignored.
- `Tools/`: the map-authoring scripts (`Create*.py`, run headless) and the OpenArena import
  pipeline (`extract_oa_pk3.py`, `stage_oa_assets.py`, `stage_oa_maps.py`, `ImportOAAssets.py`,
  `ImportOAMaps.py`, `regen_all.py`).
- `.docs/`: `TUNING.md` (movement/feel constants) and `PLAN_OA_INTEGRATION.md` (the OpenArena
  integration plan).

## Running a match

```powershell
# Re-run a map's authoring script after editing it:
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\ArenaGame.uproject" -ExecutePythonScript="<repo>\Tools\CreateCTFArena.py"

# Headless match with bots (check Saved/Logs afterward):
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\ArenaGame.uproject" "DM_Crossfire?game=ffa?fraglimit=10?warmup=5?bots=3?botskill=3" -game -nullrhi -nosound -unattended -log LOG=MyTest.log
```

Travel URL options (the create-game screen sets these too): `?game=ffa|tdm|duel|ctf`,
`?fraglimit=` / `?capturelimit=` (CTF), `?timelimit=` (minutes), `?warmup=` (seconds, 0
skips it), `?bots=`, `?botskill=1..5`. Defaults for all of these live under
**Project Settings > Arena Framework** (`Config/DefaultGame.ini`).

Grep the log for `[Arena] warmup:`, `warmup over - FIGHT`, `[Arena][CTF]` flag events,
`[Arena][Duel]` queue rotation, `MATCH OVER - winner:`, or `[Arena] gibbed: spawned N/8 debris
pieces` to see what happened in a headless run. Bot decision logging is `Verbose`, so add
`-LogCmds="LogTemp Verbose"` if you need it.

## Importing OpenArena assets

Skip this section unless you want the extra models and real Q3 maps. Everything it produces
lands in `Content/` and `Saved/OpenArena/` (aside from `Saved/OpenArena/zip/`), all of which is
git-ignored and fully regeneratable. Treat none of it as precious.

1. Get OpenArena 0.8.8 yourself and drop the `baseoa` `.pk3` files into
   `Saved/OpenArena/zip/openarena-0.8.8/baseoa/`. You need `pak0`, `pak1-maps`,
   `pak2-players`, `pak2-players-mature`, `pak4-textures`, `pak5-TA`, `pak6-misc`,
   `pak6-patch085`, and `pak6-patch088`.
2. Run it:

   ```powershell
   python Tools/regen_all.py            # wipes Content/+staging, rebuilds everything,
                                         # then runs a headless smoke match per game mode
   python Tools/regen_all.py --quick    # smaller map set, for iterating on the script itself
   ```

   It goes: wipe `Content/` + `Saved/OpenArena/{assets,staging,staging_maps}`, then
   `extract_oa_pk3.py`, `stage_oa_assets.py`, `stage_oa_maps.py all`, `ImportOAAssets.py`,
   `ImportOAMaps.py`, every `Create*.py` level, then smoke matches. It bails on the first stage
   that actually crashes, but a handful of per-item import failures out of dozens of
   maps/models is normal; look for `[OA] FAILED mesh <name>` if you want to see which ones.

## Testing

- PIE defaults to a listen server with 3 clients. If you've only tested as host, you haven't
  really tested it.
- Touching movement? Run through the `L_MovementGym` checklist (speeds, steps, gaps, pads,
  teleporters).
- Escape gets eaten by PIE, so the in-match pause menu is bound to **P** instead.
- If you've pulled in OpenArena assets, also check the model picker in settings, play a match
  on a real OA map instead of a hand-built one, watch a death/gib play out, and listen for
  footsteps/voice lines/announcer/music.

## Known limitations

- Movement state added on hit or teleport isn't captured in a `FSavedMove` yet, so it can
  desync between the server and non-host clients.
- A flag carrier who disconnects (as opposed to dying) leaves the flag stuck where they were.
- A Duel match has no way to end if one of the two active players disconnects.
- Closing the settings overlay doesn't give keyboard focus back until you click something.
- Imported OpenArena maps can carry over geometry issues (inverted collision winding, mostly)
  that nothing catches automatically. Playtest a map before trusting it.

## Not built yet

Lag-compensated hitscan rewind, a spectator camera for the duel queue, weapon drop on death,
blood decals/VFX, muzzle/impact VFX, a lightning-beam loop.

## License

Original code and content only. No Quake III Arena or OpenArena assets are redistributed
here. If you use the OpenArena import tooling, that's on you to source legally and use in line
with its GPLv2 license.
