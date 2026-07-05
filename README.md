# ArenaGame / ArenaFramework

Personal, non-commercial recreation of Quake III Arena gameplay in Unreal Engine 5.8 —
modern UE idioms (GAS, Enhanced Input, CommonUI, custom CMC), with the Q3 GPL source at
`C:\dev\Quake-III-Arena` used strictly as a **design spec** (no GPL code is copied).

Scale convention: **1 Quake unit = 3.125 Unreal units** (Q3 player 56 qu = 175 uu ≈ UE default capsule).
Feel constants and why they changed: `TUNING.md`.
Full migration plan + extracted Q3 value tables (weapons/items/damage, file:line cited):
`C:\Users\T-GAMER\.claude\plans\i-want-to-migrate-concurrent-hearth.md`.

## Status (2026-07-05)

All planned milestones complete and tagged: `m0` (bootstrap) → `m1` (movement) → `m2` (combat
core) → `m3` (full roster/economy) → `m4` (FFA loop) → `m5` (bots) → `m6` (TDM/Duel) → `m7` (CTF)
→ `m8` (awards/regen/hit-confirm), plus `backlog-1` (warmup, duel loser-queue, rail penetration,
dry-fire, gib, flag tint, nav links, CTF plinth nav fix, carrier escort) and the UI/UX flow
(menu → create game → warmup → match → end-game screen, pause menu).

**Everything is machine-verified (headless bot matches). Still needs a human playtest pass:**
M1 movement-feel checklist, rocket-jump feel, latency behavior as a PIE client, and click-through
of the menu flow (create game, Escape menu — use **P** in PIE, rematch button).

## Layout

- `Plugins/ArenaFramework/` — the reusable framework, plugin-first:
  - `ArenaCore` — tags, attribute sets, damage execution (G_Damage port), periodic effects,
    weapon/item definitions (assets-as-code CDOs), custom CharacterMovementComponent (Q3 air
    accelerate + CPM air control), developer settings.
  - `ArenaGameplay` — character, PlayerState (ASC owner), controllers, HUD (canvas), game modes
    (FFA/TDM/Duel/CTF), flags, weapons/projectiles, pickups, map kit (jump pads, teleporters,
    hurt volumes, movers).
  - `ArenaAI` — bot controller (utility FSM: Collect/Engage/Chase, skill 1-5), bot subsystem
    (auto-fill, `Arena.AddBot n skill`).
  - `ArenaUI` — main menu + create-game screen, pause menu, settings screen (key rebinding
    via EnhancedInputUserSettings, FOV/sensitivity via `UArenaGameUserSettings`), end-game
    screen, match HUD
    (`AArenaGameHUD`, injected via `ArenaDeveloperSettings::MatchHUDClassOverride`).
- `Source/ArenaGame/` — thin project shell (mannequin-dressed character).
- `Content/Arena/Maps/` — `L_MainMenu` (default scene), `L_MovementGym` (regression fixture),
  `DM_Crossfire` (FFA/TDM/Duel), `CTF_Face` (two-base CTF).
- `Tools/` — `mcp.sh` (Unreal MCP HTTP bridge) and the idempotent map-authoring scripts
  (`Create*.py`, run headless; they purge and rebuild their level including the RecastNavMesh).
- `Content/Arena/OA/` — machine-generated OpenArena asset pass (GPLv2 content, kept out of
  the plugin). Pipeline: `Tools/stage_oa_assets.py` (system Python; extracts curated MD3
  models/textures/sounds from `Saved/OpenArena/assets`, converts MD3→OBJ via
  `Tools/md3_to_obj.py` with the 3.125 scale baked in, resolves Q3 shader scripts to
  textures, writes `staging/manifest.json`) then `Tools/ImportOAAssets.py` (in-editor
  Python, headless; purges `/Game/Arena/OA`, imports meshes/textures/sounds, builds one
  BaseColor material per texture and assigns per-surface). C++ CDO defaults point at the
  imported assets by soft path (pickup meshes+sounds, weapon fire/explosion sounds,
  rocket/grenade projectile meshes, CTF flag models).

## Build & run

```powershell
# Full build (editor must be CLOSED; kill stale UnrealEditor-Cmd if the link fails):
& "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" ArenaGameEditor Win64 Development -project="X:\ue5-projects\ArenaGame\ArenaGame.uproject" -waitmutex
# .cpp-only edits while the editor is open: Live Coding (or via MCP LiveCodingToolset).

# Rebuild a map after editing its script:
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "X:\ue5-projects\ArenaGame\ArenaGame.uproject" -ExecutePythonScript="X:\ue5-projects\ArenaGame\Tools\CreateCTFArena.py"

# Headless verification match (bots fill in; grep the log under Saved/Logs):
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "X:\ue5-projects\ArenaGame\ArenaGame.uproject" "DM_Crossfire?game=ffa?fraglimit=10?warmup=5?bots=3?botskill=3" -game -nullrhi -nosound -unattended -log LOG=MyTest.log
```

Travel URL options (also produced by the create-game screen): `?game=ffa|tdm|duel|ctf`,
`?fraglimit=` / `?capturelimit=` (CTF), `?timelimit=` (minutes), `?warmup=` (seconds, 0 skips),
`?bots=`, `?botskill=1..5`. Project defaults live in **Project Settings → Arena Framework**
(`Config/DefaultGame.ini`).

Useful log markers for verification: `[Arena] warmup:` / `warmup over - FIGHT` /
`[Arena][CTF]` flag events / `[Arena][Duel]` queue rotation / `MATCH OVER - winner:`.
Bot diagnostics are `Verbose` — enable with `-LogCmds="LogTemp Verbose"`.

## Testing discipline

- PIE defaults to listen server + 3 clients (pinned in saved editor settings).
  **If you only tested as host, you didn't test it.**
- Movement changes: run the `L_MovementGym` checklist (speeds/steps/gaps/pads/teleporters).
- Editor opens on `L_MainMenu`; PIE there boots the whole menu → match flow (Escape is eaten
  by PIE — the in-match menu is also on **P**).

## Known deferred work

Announcer + medal
audio (Excellent/Humiliation currently kill-feed text), proper gib cue (currently ragdoll
burst), lag-compensated hitscan rewind, spectator camera for the duel queue, weapon drop on
death. OpenArena asset pass leftovers: attach `WorldMesh` to the character (weapons are
still invisible in hand — the pickup/world meshes are done), player models, muzzle/impact
VFX (GameplayCue pass), lightning beam loop, per-weapon HUD icons (OA icons not imported yet).
