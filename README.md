# ArenaGame / ArenaFramework

Personal, non-commercial recreation of Quake III Arena gameplay in Unreal Engine 5.8 —
modern UE idioms (GAS, Enhanced Input, CommonUI, custom CMC), with the Q3 GPL source at
`C:\dev\Quake-III-Arena` used strictly as a **design spec** (no GPL code is copied).

Scale convention: **1 Quake unit = 3.125 Unreal units** (Q3 player 56 qu = 175 uu ≈ UE default capsule).
Feel constants and why they changed: `TUNING.md`.
Full migration plan + extracted Q3 value tables (weapons/items/damage, file:line cited):
`C:\Users\T-GAMER\.claude\plans\i-want-to-migrate-concurrent-hearth.md`.

## Status (2026-07-06)

All planned milestones complete, including the full OpenArena asset-integration pass
(`PLAN_OA_INTEGRATION.md`): `m0`-`m8` + `backlog-1` (original framework/gameplay build-out), then
Workstreams A/B/C (animated OA player characters replacing Manny, real Q3 BSP maps with full
entity/navmesh support replacing greybox levels, first-person weapon presentation, HUD/bot glue),
A1 (announcer/footsteps/music/pain/death voices), P1 (in-settings model picker + portraits, OA
bot roster), P2 (gib meshes + physics), and R (this regen gate).

**Everything is machine-verified (headless bot matches + scripted regen, see below). Still needs
a human playtest pass:** M1 movement-feel checklist, rocket-jump feel, latency behavior as a PIE
client, click-through of the menu flow (create game, Escape menu — use **P** in PIE, rematch
button), and the OA-specific checklist under **Testing discipline** below (model selection,
gib visuals, real-map traversal, audio).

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
- `Source/ArenaGame/` — thin project shell (mannequin-dressed character, unused at runtime now
  that `UArenaMD3BodyComponent` renders every real player/bot).
- `Content/Arena/Maps/` — `L_MainMenu` (default scene), `L_MovementGym` (regression fixture),
  `DM_Crossfire` (FFA/TDM/Duel), `CTF_Face` (two-base CTF); `Content/Arena/Maps/OA/<map>` —
  every imported OA map (`aggressor`, `oa_dm1-7`, `oa_bases3`, `ctf_gate1`, etc.), each a
  playable level with the full Q3 entity kit (pickups, teleporters, jump pads, CTF flags/spawns,
  a map-bounds kill volume) and a baked `RecastNavMesh` for bots.
- `Tools/` — `mcp.sh` (Unreal MCP HTTP bridge), the idempotent map-authoring scripts (`Create*.py`,
  run headless; they purge and rebuild their level including the RecastNavMesh), and
  `regen_all.py` (the full clean-checkout pipeline below).
- `Content/Arena/OA/` — machine-generated OpenArena **character/pickup/weapon** asset pass
  (GPLv2 content, kept out of the plugin). Pipeline: `Tools/stage_oa_assets.py` (system Python;
  extracts all 11 playable MD3 models + 11 gib parts + weapons/items/icons/portraits from
  `Saved/OpenArena/assets`, converts MD3→OBJ/glTF via `Tools/md3_to_obj.py`/`md3_to_gltf.py`
  with the 3.125 scale baked in, resolves Q3 shader scripts + `animation.cfg`/`bots.txt` to real
  per-model footstep classes and bot names, writes `staging/manifest.json`) then
  `Tools/ImportOAAssets.py` (in-editor Python, headless; purges `/Game/Arena/OA`, imports
  skeletal/static meshes/textures/sounds, builds one Unlit BaseColor material per texture and
  assigns per-surface, sets `used_with_*` mesh usage flags explicitly since headless creation
  skips the editor's interactive auto-detect). C++ CDO defaults point at the imported assets by
  soft path (pickup meshes+sounds, weapon fire/explosion sounds, projectile meshes, CTF flag
  models, portraits, gib meshes/sounds).
- `Content/Arena/OAMaps/` — machine-generated OpenArena **map** asset pass. Pipeline:
  `Tools/q3bsp.py` (dependency-free IBSP v46 parser) + `Tools/q3shader.py` (`.shader` resolution)
  + `Tools/stage_oa_maps.py` (patch tessellation, brush-winding collision extraction, lightmap
  atlas packing, dependency-free GLB writer) → `Tools/ImportOAMaps.py` (in-editor Python,
  headless, per-map idempotent; builds Unlit emissive masters with a tunable `Overbright` scalar,
  spawns the resolved entity kit, SkyLight/sun, `NavMeshBoundsVolume`, and a map-bounds
  instant-kill volume sized off the BSP's own AABB — Q3 has no engine-level "fell out of the
  world" safety net, so imported maps need an explicit one).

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
`[Arena][CTF]` flag events / `[Arena][Duel]` queue rotation / `MATCH OVER - winner:` /
`[Arena] gibbed: spawned N/8 debris pieces` / `[Arena] mesh <name>` and `[OA] FAILED mesh <name>`
(per-asset import outcome — a handful of logged failures across dozens of maps/models is
expected and non-blocking, not a regression; see `regen_all.py` below).
Bot diagnostics are `Verbose` — enable with `-LogCmds="LogTemp Verbose"`.

## Regen from a clean checkout

`Content/` and all of `Saved/OpenArena/` except `Saved/OpenArena/zip/` are entirely
machine-generated and git-ignored — nothing there is precious, and nothing outside scripts
should ever be load-bearing. `Tools/regen_all.py` is the single scripted proof of that:

```powershell
# One manual prerequisite (GPLv2 assets are never committed) - place the OA 0.8.8 baseoa pk3s at:
#   Saved/OpenArena/zip/openarena-0.8.8/baseoa/*.pk3
#   (pak0, pak1-maps, pak2-players, pak2-players-mature, pak4-textures, pak5-TA, pak6-misc,
#    pak6-patch085, pak6-patch088)

python Tools/regen_all.py            # full regen: wipes Content/+staging, rebuilds everything,
                                      # then a headless ffa/tdm/duel/ctf smoke matrix
python Tools/regen_all.py --quick    # reduced map set, for iterating on the script itself
```

Order: wipe `Content/` + `Saved/OpenArena/{assets,staging,staging_maps}` → `extract_oa_pk3.py` →
`stage_oa_assets.py` → `stage_oa_maps.py all` → `ImportOAAssets.py` → `ImportOAMaps.py` →
all five `Create*.py` levels → a headless smoke match per game mode, log-grepped for
`MATCH OVER`. Aborts on the first stage that crashes or exits non-zero; per-item import
failures (one bad map or model out of dozens) are logged by the underlying scripts but don't
abort the run — see the log markers above.

## Testing discipline

- PIE defaults to listen server + 3 clients (pinned in saved editor settings).
  **If you only tested as host, you didn't test it.**
- Movement changes: run the `L_MovementGym` checklist (speeds/steps/gaps/pads/teleporters).
- Editor opens on `L_MainMenu`; PIE there boots the whole menu → match flow (Escape is eaten
  by PIE — the in-match menu is also on **P**).
- **OA integration checklist** (human pass — headless bot matches can't see or hear any of this):
  - Settings screen: the Model combo lists all 11 bodies, the portrait preview updates on
    selection, and a mid-match change reskins your pawn live (no respawn needed).
  - Play a match on at least one imported OA map (`aggressor`, or any `oa_*`/`ctf_*` level under
    the menu's map list) instead of just the hand-authored arenas — real BSP collision, textures,
    and lighting feel different from a greybox pass.
  - Get yourself gibbed (rocket/splash overkill, or a `trigger_hurt` lava/slime brush) and confirm
    debris actually flies (not just the body vanishing).
  - Audio pass: footsteps vary appropriately underfoot, pain/death voice lines play, the announcer
    calls Fight/Excellent/Humiliation/YouWin/YouLose, and background music loops instead of going
    silent after one track.
  - Deliberately fall off an imported map's edge and confirm a quick death, not an endless fall.

## Known issues (automated eval, 2026-07-06)

A build + headless-playtest + 8-dimension code-review pass (72 agents, adversarially verified; 37/38
findings confirmed) turned up one critical, playtest-only bug and several high-severity code bugs worth
fixing before the human playtest pass called for above:

- **Critical (found by playtest, not code review):** CTF on the imported OA map `oa_bases3` hangs -
  in a 25-minute headless match it reached `warmup over - FIGHT` exactly once and never resolved (no
  flag TAKEN/CAPTURED/DROPPED/RETURNED events, no timelimit/capturelimit end), while every other match
  (hand-authored and the other real OA map, `aggressor`) completed 10+ full rounds in the same window.
  `LogCharacterMovement: ... is stuck and failed to move!` warnings against static collision climbed to
  798 (vs. 0-11 elsewhere), with one bot wedged in place for 1700+ consecutive ticks. Likely contributor:
  `Tools/stage_oa_maps.py`'s brush-to-collision winding is inverted (CW instead of CCW) for every
  imported OA map, tolerated by Chaos for ordinary blocking but not sufficient to explain the size of the
  gap vs. `aggressor` - `oa_bases3` probably also has its own degenerate collision geometry. Don't list it
  as a playable CTF option until someone inspects its collision mesh directly.
- **High severity bugs:** knockback/teleport friction-lockout state (`ArenaCharacterMovementComponent`)
  isn't carried in a custom `FSavedMove`, so it desyncs client vs. server on every hit or teleport for
  non-host clients; picking up a new weapon (`ArenaWeaponComponent::AddWeapon`, auto-equip path) skips
  the switch lockout entirely, letting it fire instantly; a flag carrier who disconnects (not dies)
  leaves that flag stuck forever (`ArenaFlag` has no Logout/EndPlay hook); a live Duel match can never
  end if one of the two active duelers disconnects (`ArenaDuelGameMode::CheckWinConditions` bails before
  checking fraglimit/timelimit); closing the Settings overlay never restores keyboard focus, permanently
  breaking the Escape/P pause-menu shortcut until the mouse is used (`ArenaSettingsWidget`).
- **Environment note:** this checkout's `Content/` only has 2 of the 72 documented OA maps and a partial
  OA asset set regenerated (harmless today - gameplay logic tolerates the missing meshes/sounds without
  crashing - but worth a full `python Tools/regen_all.py` before trusting map/asset completeness again).

12 bugs, 18 risks, and 7 optimizations total came out of the code-review pass; the above are just the
critical/high ones. Full findings (file:line, repro scenario, suggested fix for each) are not checked into
the repo - re-run the same review methodology to regenerate them if needed.

## Known deferred work

Lag-compensated hitscan rewind, spectator camera for the duel queue, weapon drop on death,
blood decals/VFX (needs impact-location multicast — would break the assets-as-code regime as
currently structured, explicitly deferred rather than half-built), muzzle/impact VFX
(GameplayCue pass), lightning beam loop. A harmless pre-existing log warning
(`GetSocketInfoByName(hand_r): No SkeletalMesh for Component(CharacterMesh0)`, spammed every
tick since the base `ACharacter` mesh has been intentionally unused since real players moved to
`UArenaMD3BodyComponent`) is noted in `PLAN_OA_INTEGRATION.md`'s P2 section but not yet cleaned up.
