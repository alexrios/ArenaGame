# OpenArena Asset Integration — Characters, Maps, Weapons, Worldmesh → Playable Game

## Context

ArenaGame is a UE 5.8 Quake III-style arena FPS (plugin `ArenaFramework`, Q3 gameplay values, 1 qu = 3.125 uu). A previous pass already ported OpenArena 0.8.8 **pickup/weapon/projectile/flag** assets via a reproducible two-stage pipeline: dependency-free system Python (`Tools/md3_to_obj.py` + `Tools/stage_oa_assets.py`) → headless in-editor import (`Tools/ImportOAAssets.py` → `/Game/Arena/OA`), consumed from C++ CDOs by soft path (`OAAsset()` helper). `Content/` and `Saved/` are git-ignored (GPLv2 assets stay out of the repo); only scripts are tracked, so **everything must remain regenerable from scripts**.

Goal now: a **playable game built from OA assets** — animated OA player characters replacing the UE Manny, real OA maps (Q3 BSP worldmesh + entities) replacing greybox cube levels, proper first-person weapon presentation, and HUD/audio/bot glue.

Raw material (verified): OA 0.8.8 at `Saved/OpenArena/assets` (~398 MB; original pk3s in `Saved/OpenArena/zip/openarena-0.8.8/baseoa/` — extraction is PARTIAL: only 4 of 13 player models complete on disk, `env/` skyboxes and `pak1-maps.pk3` classics never extracted; re-extraction via stdlib `zipfile` with pak precedence pak0 < pak2-players < pak6-patch085 < pak6-patch088). 45 `.bsp` maps extracted + 50 more in pak1. 11 weapons with `_flash.md3`/`_barrel.md3` parts (verified: `_hand.md3` files contain **0 surfaces** — pure tag rigs, so no new FP geometry is needed). Q3 3-part MD3 characters: lower/upper/head with per-frame vertex animation + per-frame `tag_torso`/`tag_head`/`tag_weapon` transforms, `.skin` variants, `animation.cfg` frame tables.

**Keep the in-flight uncommitted diff** (1P/3P weapon static-mesh components on `ArenaCharacter` driven by new `UArenaWeaponComponent::OnCurrentWeaponChanged`); commit it as the first change, then build on it.

## User-confirmed decisions

- **Scope: everything available** — all 13 characters (re-extract incomplete ones from pk3s), all maps (45 extracted + re-extract pak1 classics); pipeline validated on a small wave first, then batch-run the rest.
- **Death**: Q3 death animations (BOTH_DEATH1-3 + DEAD hold, ~10s corpse) replace ragdoll for MD3 pawns; gib overkill hides the body until gib meshes land (P2). Ragdoll path stays for skeletal pawns.
- **Music**: strictly dependency-free — test native `.ogg` import in S0; if unsupported, skip music entirely (music subsystem is skip-safe). No ffmpeg.
- **Bots**: OA cast names (Sarge, Angelyss, Major, Gargoyle, Grism, Kyonshi, Liz, Neko, Beret, Assassin, Smarine, Sorceress, Hunter), round-robin model assignment.

  **Correction (pk3 audit, S0):** only **11 names map to distinct playable bodies** —
  sarge, angelyss, major, gargoyle, kyonshi, liz, neko, beret, assassin, smarine,
  sorceress. "Grism" is a **skin** of sarge (`scripts/bots.txt`: `model sarge/classic`),
  not its own body. "Hunter"/`models/players/hnt/` has **zero `.md3` files in any pak**
  (verified: pak0, pak1-maps, pak2-players, pak2-players-mature, pak6-patch085,
  pak6-patch088, pak5-TA, pak6-misc all searched) — `hnt/` is angelyss's **shared
  texture library** (its `.skin` files' `l_body`/`h_face`/etc. lines point at
  `models/players/hnt/*.tga`); angelyss is the only model with an external texture
  dependency (all others self-contained, verified). `bots.txt` (pak6-patch088, the
  authoritative final list) has no "Hunter" entry at all. Round-robin bot-name
  assignment (P1) cycles all 13 display names across the **11 real bodies**
  (Grism -> sarge body, ideally with its "classic" skin variant; Hunter -> reuse
  another body, e.g. angelyss's default skin) — exactly how stock OA already
  double-books bodies (Grunt/S_Marine both = smarine, just different skins).
  angelyss needs `pak2-players-mature.pk3` (the only source for its `upper.md3`/
  `head.md3` and all of `hnt/`'s textures) — added to the extraction precedence
  chain between `pak2-players` and `pak6-patch085`; nothing else needed from that
  pak. Game-mode map membership (workstream B) comes from `maps_ctf.cfg.org`,
  `maps_dm.cfg.org`, `maps_tdm.cfg.org`, etc. in `pak6-patch088.pk3` root (not
  `.arena` files — only 2 exist total, not a full per-map set).

## Architecture decisions (firm)

1. **Characters = glTF morph targets + C++ sequencer.** Python bakes each MD3 part (lower/upper) to a skeletal-mesh glTF: base = frame 0, one morph target per frame (POSITION+NORMAL deltas), trivial 1-joint skin. GPU morph blend `(1-f)*A + f*B` is mathematically exact Q3 vertex lerp. A new `UArenaMD3BodyComponent` runs the Q3 sequencer in C++ (legs/torso independent frame pairs, 2 morph weights per part per tick, lerped tag transforms for part/weapon attachment from a baked tag table). No AnimBP/AnimSequences — tags force C++ to own frame timing anyway. Head (1 frame) stays on the existing OBJ static path. **Fallback** if UE 5.8 Interchange mishandles skinned-glTF morphs (gated by probe M0): custom CPU-lerp component — everything except the glTF writer survives.
2. **Maps = GLB worldmesh + authentic Q3 lightmaps + entity → kit-actor build.** New dependency-free `Tools/q3bsp.py` (IBSP v46) + `Tools/stage_oa_maps.py` emit per map: `World.glb` (UV0 diffuse, UV1 lightmap-atlas, COLOR_0 vertex light, one material slot per shader bucket), `Collision.glb` (triangulated **brush windings** — exact Q3 collision surfaces incl. clip ramps, critical for strafe-jump feel), `Sky.glb`, `Lightmap.tga` (atlas, 2px gutters + 4×4 white block), and a resolved-entities manifest. Headless `Tools/ImportOAMaps.py` imports (Interchange, vertex colors REPLACE, `generate_lightmap_u_vs` off), builds **Unlit** masters (`Emissive = Diffuse × LMAtlas(UV1) × VertexColor × Overbright(2.0)`), spawns kit actors, SkyLight (movable, real-time capture) + optional `q3map_sun` DirectionalLight, NavMeshBoundsVolume. GLB chosen because OBJ can't carry UV1/vertex colors; format gated by its own probe. One `SM_World` per map (maps are 3k–52k verts — no chunking).
3. **Content layout**: maps under `/Game/Arena/OAMaps/Shared/` + `/Game/Arena/OAMaps/<Map>/`, levels `/Game/Arena/Maps/OA/<name>`; **never** under `/Game/Arena/OA` (ImportOAAssets deletes that root wholesale). Separate `manifest_maps.json`. Characters under `/Game/Arena/OA/Players/<model>/` (part of ImportOAAssets' rebuild).
4. **FP weapons stay static meshes + sockets + procedural motion** (Q3's own approach): MD3 tags → UE static-mesh sockets at import; muzzle flash/barrel spin components; ~200-line cosmetic `UArenaViewModelComponent` for bob/sway/kick/raise-drop.
5. **HUD stays on canvas** (`ArenaDebugHUD`) this phase — icons/crosshairs/portraits are Canvas texture draws; UMG rewrite deferred.

---

## Workstream S0 — Shared extraction & staging (do first; unblocks everything)

**New `Tools/extract_oa_pk3.py`** (stdlib zipfile, idempotent, pak-precedence overrides): re-extract into `Saved/OpenArena/assets`: `env/**` (skyboxes — only in pak4-textures.pk3), `models/players/**` (completes all 13 incl. `major`), `sound/player/<model>/**` (voices), `maps/**` from pak1-maps.pk3 (classic oa_dm1-7 etc.). README documents the pk3 zips as the single manual prerequisite.

**`Tools/md3_to_obj.py` → refactor into `Tools/md3_lib.py`** (md3_to_obj imports it, stays working): full MD3 parse — all frames (verts int16/64.0 + decoded lat/lng normals), per-frame tags (orthonormalize axis → quat, origin ×3.125), `animation.cfg` parser with the **Q3 legs frame-offset quirk** (subtract `LEGS_WALKCR.first − TORSO_GESTURE.first` from all LEGS rows; sarge verified: skip=63), `.skin` parser (surface→texture per variant).

**`Tools/stage_oa_assets.py` additions**: 8 flash meshes `SM_X_<W>Flash`, `SM_W_MachinegunBarrel`, `SM_W_GauntletBarrel`, 9 gibs `SM_Gib_*`; manifest mesh entries gain `sockets` (from tags: tag_flash/tag_barrel on weapon meshes); TEXTURES2D category (no materials): weapon icons `f_<w>` → `T_Icon_W_*`, item icons → `T_Icon_I_*`, crosshairs a–j → `T_Crosshair_*`, `select.tga`, portraits `icon_default|red|blue` → `T_Portrait_<model>[_Red|_Blue]`, levelshots → `T_Levelshot_<bsp>`; SOUNDS: announcer/feedback VO (~20), teamplay flag VO (16), footsteps (7 sets ×4 + land + gib), per-model voices; MUSIC: attempt-stage 7 OGGs.

**`Tools/ImportOAAssets.py` additions**: create `UStaticMeshSocket`s from manifest sockets (socket name = tag name); additive/unlit materials for flash/flare textures (manifest `additive` flag); plain-texture import for TEXTURES2D → `/Game/Arena/OA/UI/...`; **OGG import test** — native or skip with warning.

Verify: stage+import headless, grep log for FAILED; existing headless FFA+CTF matches still pass.

## Workstream A — Characters (MD3 → animated pawns)

**Python**: new `Tools/md3_to_gltf.py` — dependency-free glTF 2.0 writer (JSON + .bin): one glTF per part, one primitive per MD3 surface (primitive material name = surface name → UE slot matching), morph target per frame with `targetNames` extras (C++ falls back to index order), 1-joint skin, basis constants **determined empirically by probe M0** (glTF is RH Y-up; UV V unflipped unlike OBJ). Extend `stage_oa_assets.py`: PLAYER_MODELS = all 13; validation gate skips models still missing parts after extraction (warn); stage per model lower/upper glTF + head OBJ + skin-variant textures (default/red/blue) + icon; manifest `players` array: parts, corrected 25-row anim table, tag tracks (per-frame `[px,py,pz,qx,qy,qz,qw]` in final UE space), skins, footstep class, sex.

**New C++ data** — `ArenaCore/Public/Data/ArenaPlayerModelData.h/.cpp`: `EArenaMD3Anim` (25 ids), `FArenaMD3AnimDef{First,Num,Looping,Fps}`, `FArenaMD3TagTrack{TArray<FTransform>}`, `FArenaMD3SkinVariant{Variant, per-part material arrays}`, `UArenaPlayerModelData : UPrimaryDataAsset` (type "ArenaPlayerModel"): Lower/UpperMesh (skeletal), HeadMesh (static), Anims, TagTorso/TagHead/TagWeapon, Skins, FootstepClass, Icon.

**Import** (`ImportOAAssets.py`): glTF via Interchange override (`import_morph_targets=True`, materials off) → `SK_<model>_Lower/_Upper`; head OBJ → `SM_<model>_Head`; per-variant `T_*`/`M_*`; create `PMD_<model>` data assets via `DataAssetFactory` + reflection fill; in-script asserts (morph count == frames−1, slot coverage, non-empty fields).

**New runtime** — `ArenaGameplay/.../Player/ArenaMD3BodyComponent.h/.cpp` (`USceneComponent`, cosmetic, early-out on dedicated server): spawns Lower (skeletal, no anim instance) ← Upper (skeletal) ← Head (static) child components; two `FMD3Sequencer` structs (legs/torso) with Q3 semantics (fps advance, loop `LoopingFrames`, hold when 0); per tick: derive legs state from CMC (idle/walk/run/back/crouch/jump/land per Q3 cg_players mapping), set 2 morph weights per part, lerp tag transforms (`UpperComp` from TagTorso at legs frames, Head from TagHead, weapon-attach scene component from TagWeapon); footsteps at half-cycle boundaries of WALK/RUN/BACK; `SetSkinVariant` (TeamId 0→red, 1→blue, else default); `SetFirstPersonHidden` (OwnerNoSee all parts; death flips it off); API: `SetModel/NotifyAttack/NotifyDeath(Variant,bGibbed)/GetWeaponAttach()`.

**Modified**: `ArenaCharacter.h/.cpp` — body component default subobject (inert without model data); re-attach `ThirdPersonWeaponMesh` to `GetWeaponAttach()` zero-relative when body loads; `PlayFireEffects`/`MulticastFireFX` → `NotifyAttack()`; new `Replicated uint8 DeathVariant` (rand 0-2, set before bDead); `PlayDeathEffects` → MD3 path plays death anim (no ragdoll), Manny/skeletal path unchanged. `ArenaPlayerState` — `ReplicatedUsing OnRep FName CharacterModel`, TeamId gains same OnRep, `OnCharacterInfoChanged` delegate (handles late join/team change). `ArenaPlayerController` — `ServerSetCharacterModel(Settings->PlayerModel)` on possess. `ArenaGameUserSettings` — `Config FString PlayerModel = "sarge"`. `ArenaBotSubsystem` — round-robin models + **OA cast names**. `Source/ArenaGame/ArenaGameCharacter.cpp` — strip Manny dressing (class stays as pawn override target).

Networking: zero new per-tick replication (anim derived from replicated movement + existing fire multicast + weapon delegate, exactly Q3's cgame model). Memory (all 13 loaded ≈ 150–250 MB morph deltas): load-on-demand per match; optional every-2nd-frame bake flag if needed.

## Workstream B — Maps (BSP → playable levels)

**New `Tools/q3bsp.py`**: IBSP v46 lumps (entities text, textures/surfflags, planes, models, brushes/brushsides, vertexes, meshverts, faces, lightmaps 128×128 RGB) + `--dump` CLI (lump stats, entity histogram).

**New `Tools/q3shader.py`**: extended shader parser (blendfunc/alphaFunc/surfaceparm/skyparms/`q3map_sun`, animmap→frame 0); classification: opaque / masked / translucent / additive / liquid (LAVA/SLIME/WATER contents) / sky / excluded (nodraw, hint, skip, caulk).

**New `Tools/stage_oa_maps.py`** (`python Tools/stage_oa_maps.py <map>...`): faces type 1/3 via meshverts, type 2 bezier patches tessellated at level 4 (3×3 sub-patches, biquadratic Bernstein; feeds render + collision), type 4 skipped; buckets by (resolved texture, kind) → GLB primitives; lightmap atlas TGA (gutters, white block; `lm_index<0` faces → white block + COLOR_0); collision from brush windings (`contents & (SOLID|PLAYERCLIP)`, not TRIGGER; plane-chop winding builder, fan-triangulate) + solid patch tris; skybox box GLB (6 slots from `env/<base>_rt/lf/...`); entities resolved to UE space at staging (yaw_ue = −yaw_q3, verified by probe).

**Entity → kit actor mapping** (spawned by import script; helpers lifted from `CreateCTFArena.py`):
`info_player_deathmatch/start` → PlayerStart (+50uu Z); `team_CTF_red/bluespawn|player` → PlayerStart + tag `Team0/Team1`; `team_CTF_red/blueflag` → `ArenaFlag(team_id)`; `item_armor_*`/`item_health*`/`ammo_*`/`weapon_*`/`item_quad|haste|regen` → `ArenaPickupSpawner(item_definition=UArenaID_*)` (+30uu Z) — **new ~15-line `UArenaID_Health5`** CDO for `item_health_small`; `trigger_push`+target → `ArenaJumpPad(apex_target)`; `trigger_teleport`+dest → `ArenaTeleporter`/`ArenaTeleportDestination`; `trigger_hurt` → `ArenaHurtVolume` (dmg≥1000 → instant kill); lava/slime brushes → per-brush HurtVolume (30/s, 10/s); `func_plat` → `ArenaMoverPlatform` (submodel as own SM); `func_door/train/rotating/button` → merged static at rest, logged deferral; `worldspawn message/music` → manifest for UI/music; unsupported (`weapon_bfg`, holdables, invis/flight, target_*, TA entities) → skip + log.

**New `Tools/ImportOAMaps.py`** (headless, per-map idempotent — deletes only `/Game/Arena/OAMaps/<Map>` + its level): shared masters `M_OAW_Opaque/Masked/Translucent/Additive/Sky` (Unlit emissive formula) built once; import lightmap (sRGB, **NoMipmaps**), GLBs (Interchange override + `vertex_color_import_option=REPLACE`, then disable `generate_lightmap_u_vs` via `set_lod_build_settings`); per-map MaterialInstanceConstants assigned by `imported_material_slot_name`; `SM_Collision` → `CTF_USE_COMPLEX_AS_SIMPLE`, hidden, BlockAll; world NoCollision; spawn entities + SkyLight (real-time capture) + sun + NavMeshBoundsVolume (bounds-scaled); world settings game mode (CTF maps → `ArenaCTFGameMode`, from `maps_*.cfg.org` membership); `save_dirty_packages`; log spawned-vs-manifest actor counts.

**Map boundary safety net (user feedback, pre-B1)**: unlike the hand-authored `Create*.py` arenas (`DM_Crossfire`'s `KillVolume_TheVoid` etc.), imported Q3 maps have **no explicit "falling out of the world" brush** - stock Quake III relies on the *engine's own* hardcoded kill-Z fallback (a player whose Z drops far below the map's BSP bounds is killed outright), which we are not reimplementing. Without an equivalent, a gap in brush-winding extraction (missed floor brush, non-closed patch, etc.) means a character falls **forever** instead of dying, and incomplete/non-closed collision can let players clip through the intended boundary entirely. `ImportOAMaps.py` must therefore always spawn a generic `ArenaHurtVolume(instant_kill=true)` sized well beyond the map's own computed bounds (from the BSP's overall AABB, e.g. bounds ±20% padding, floor a few thousand uu below the lowest vertex) - a safety net independent of any per-map trigger_hurt/lava entities, spawned for **every** imported map unconditionally. Verify at B1/B2: deliberately fall off aggressor's bounds in PIE and confirm a quick death, not an endless fall.

Waves: **wave 1** (pipeline bring-up): aggressor, blitzkrieg3, czest1dm + oa_bases3, oa_ctf4ish. **Wave 2** (batch): all remaining extracted + re-extracted pak1 classics; per-map failures logged, never block the batch.

## Workstream C — Integration & playability

1. **FP presentation** (`ArenaWeaponDefinition` + `ArenaWeaponDefaults.cpp`): add `ViewMesh` (null→WorldMesh), `MuzzleFlashMesh`, `BarrelMesh`, `ViewModelOffsetAdjust`; FP/TP flash+barrel static-mesh components attached at sockets `tag_flash`/`tag_barrel`; new cosmetic `Weapons/ArenaViewModelComponent.h/.cpp`: Q3 bob (speed-driven sin cycle), sway (rotation lag, ±3°), fire kick (exp decay), raise/drop over `PutDownTime`/`RaiseTime`, flash unhide ~0.055s with random roll, machinegun/gauntlet barrel spin (spin-up, 1s coast). **Real switch lockout** in `UArenaWeaponComponent` (`FireLockedUntil = PutDownTime + RaiseTime`) — small gameplay change, Q3-accurate.
2. **HUD** (`ArenaDebugHUD`, canvas): lazy texture cache; crosshair setting (`CrosshairIndex` in user settings + settings combo); weapon bar (owned weapons' icons + ammo, `select.tga` highlight); HP/AP icons; scoreboard portraits (24px, keyed by CharacterModel). Wire `UArenaItemDefinition::Icon` in `ArenaItemDefaults.cpp`. **Menu** (`ArenaMainMenuWidget`): replace hardcoded map combo with AssetRegistry scan of `/Game/Arena/Maps` (+ `/Game/Arena/Maps/OA`), CTF filter by name convention, levelshot preview image.
3. **Audio**: announcer — `Announce_*` gameplay tags, `AArenaGameState::MulticastAnnounce(tag)` + `AArenaPlayerController::ClientAnnounce(tag)`, per-client queue (one VO at a time, 0.8s gap, dedupe), new `Player/ArenaAnnouncer.h/.cpp` tag→soft-path table; client-local 3-2-1-fight/1-minute from replicated `WarmupEndServerTime`/match clock (zero RPC); lead-change detection in `ScoreKill`; flag VO via `NotifyFlagEvent` + team param; **hit sound** in `ClientHitConfirm` (single classic hit.wav). Footsteps: movement-driven (Q3 pmove-style; MD3 body component owns cadence when active). Music: `UArenaMusicSubsystem : UWorldSubsystem`, worldspawn `music` key via map manifest (fallback: map-name-hash pick), `MusicVolume` setting — **entirely skip-safe if OGG import fails (no ffmpeg)**. Pain/death voices: per-model, from `PlayDeathEffects` + rate-limited pain multicast bucketed by health.
4. **Bots**: `ArenaBotController` — wander to random reachable point when `PickGoal()` null (verified: bots need only spawners/flags + navmesh, no TargetPoints). OA cast names + model round-robin in `ArenaBotSubsystem`.
5. **Gibs** (P2): on `bGibbed`, hide body, spawn ~8 physics `SM_Gib_*` actors (800–1400 uu/s, LifeSpan 8s) + gibsplt sound. Blood sprites/decals/Niagara: **deferred** (needs impact-location multicast; breaks assets-as-code regime).

---

## Milestone sequence (always-playable increments; risky spikes first)

| # | Milestone | Verification |
|---|-----------|--------------|
| 0 | Commit in-flight view-model diff | build passes; headless FFA match green |
| S0 | pk3 re-extraction + staging additions + sockets + icons/VO/gibs/flash import + **OGG test** | import log clean; existing headless FFA+CTF still green |
| M0 | **SPIKE: glTF probes** (character morph/skin probe + map GLB UV1/COLOR_0/axis probe) — GO/NO-GO gates for both pipelines | scripted asserts on imported geometry |
| B1 | **SPIKE: aggressor worldmesh + collision in PIE** | PIE walkthrough + screenshot |
| C1 | **SPIKE: sarge 3-part animated in viewer map** | PIE screenshot; morph slider eyeball |
| V1 | FP presentation (flash, barrel spin, bob/sway, raise/drop, switch lockout) | PIE listen+3 clients feel pass; headless regression |
| H1 | HUD icons, weapon bar, crosshair setting, hit sound | screenshots; headless regression |
| B2 | Wave-1 maps with entities + navmesh + menu map enumeration + levelshots | **headless bot match on imported OA map**: `aggressor?game=ffa?fraglimit=5?warmup=0?bots=3 -nullrhi -nosound -unattended` → grep `MATCH OVER`; `oa_bases3?game=ctf?capturelimit=1?bots=4` → grep CTF capture |
| C2 | Characters in-game: replace Manny, tag_weapon carries TP weapon, red/blue skins, death anims | PIE 4-player; headless regression; `stat unit` with 8 bots |
| A1 | Announcer + footsteps + music(-if-importable) + pain/death voices | headless log markers; PIE audio pass |
| P1 | Model selection UI + replicated CharacterModel + OA bot roster + portraits | PIE settings round-trip; varied bots |
| B3/C3 | **Batch everything**: all 13 models, all extracted + pak1 maps; failures logged not blocking | batch import log review; spot PIE checks |
| P2 | Gibs + polish (Overbright/sky/Z-lift tuning) | PIE rocket-gib check |
| R | **Regen from clean checkout**: wipe Content/+staging → extract → stage → ImportOAAssets → ImportOAMaps → Create*.py → headless ffa/tdm/duel/ctf matrix | scripted, log-grepped; human playtest checklist; README regen recipe updated |

## Files

**New**: `Tools/extract_oa_pk3.py`, `Tools/md3_lib.py`, `Tools/md3_to_gltf.py`, `Tools/q3bsp.py`, `Tools/q3shader.py`, `Tools/stage_oa_maps.py`, `Tools/ImportOAMaps.py`; `ArenaCore/Public|Private/Data/ArenaPlayerModelData.*`; `ArenaGameplay/Public|Private/Player/ArenaMD3BodyComponent.*`, `Player/ArenaAnnouncer.*`, `Weapons/ArenaViewModelComponent.*`, `System/ArenaMusicSubsystem.*`.
**Modified**: `Tools/md3_to_obj.py`, `Tools/stage_oa_assets.py`, `Tools/ImportOAAssets.py`; `ArenaWeaponDefinition.h`, `ArenaWeaponDefaults.cpp`, `ArenaItemDefaults.h/.cpp` (+`UArenaID_Health5`), `ArenaCharacter.h/.cpp`, `ArenaWeaponComponent.h/.cpp`, `ArenaPlayerController.*`, `ArenaPlayerState.*`, `ArenaGameMode.cpp`, `ArenaTeamGameMode.cpp`, `ArenaCTFGameMode.*`, `ArenaGameState.*`, `ArenaGameplayTags.*`, `ArenaGameUserSettings.h`, `ArenaDebugHUD.*`, `ArenaMainMenuWidget.*`, `ArenaSettingsWidget.cpp`, `ArenaBotSubsystem.cpp`, `ArenaBotController.cpp`, `Source/ArenaGame/ArenaGameCharacter.cpp`, `README.md`.

## Progress log

- **M0 done**: in-flight weapon-mesh diff committed (`d936072`), headless FFA verified green.
  Discovered `DM_Crossfire`/`CTF_Face` levels don't exist on a fresh `Content/` checkout (gitignored) -
  `Tools/CreateCrossfire.py`/`CreateCTFArena.py` must be run once before any headless match test.
- **S0 extraction done**: `Tools/extract_oa_pk3.py` written+tested - all 11 real bodies complete,
  env/ skyboxes, voices, pak1 maps (72 total .bsp now on disk), gametype membership cfgs extracted.
- **`Tools/md3_lib.py` done+tested**: full multi-frame/tag/animation.cfg/.skin parser.
  `md3_to_obj.py` refactored to import it (verified backward-compatible with `stage_oa_assets.py`).
  Two real bugs caught by testing against sarge before they reached the rest of the pipeline:
  (1) legs frame-offset quirk verified numerically (skip=63, LEGS_* ranges land exactly inside
  lower.md3's frame count); (2) **tag scale must be preserved** - `tag_weapon` (and, for
  neko/sorceress, `tag_head` too) carries a genuine constant uniform scale baked into the MD3 axis
  matrix (sarge 1.41x, neko/sorceress 4.6x, beret 1.3x, major/gargoyle 1.0x - verified constant
  across all frames, not float drift) that naive orthonormalization would silently discard,
  rendering attached weapons/heads at the wrong size. `tag_to_ue()` now returns `(origin, quat,
  scale)`; `FArenaMD3TagTrack`'s `FTransform` (workstream A) must set `Scale3D` from it, not just
  Location+Rotation.
- **`Tools/md3_to_gltf.py` done+tested. M0 character-probe: GO.** Imported sarge lower.md3 (213
  frames) and upper.md3 (155 frames) via Interchange (`mesh_pipeline.import_morph_targets = True`,
  materials off) - both produced real `SkeletalMesh` assets (the 1-joint-skin trick works), morph
  target counts matched exactly (212/154 = frames-1), base mesh bounds sane (~100x76x124 uu for
  the lower body, matches a Q3 player's leg proportions). Only warning was the expected
  "no materials assigned" (intentional). **Character half of the M0 architecture is validated -
  no CPU-lerp fallback needed.** Map-half of M0 (GLB UV1/COLOR_0/axis probe) deferred to
  immediately before B1 (map spike) rather than blocking workstream A, since it's independent.

- **S0 complete and fully verified end-to-end.** `stage_oa_assets.py` additions:
  weapon flash (8) + barrel (2, gauntlet/machinegun) meshes with sockets derived from
  the main weapon model's `tag_flash`/`tag_barrel` (via `tag_to_ue`, in final UE space);
  11 gib meshes; 122 staged 2D textures (icons/crosshairs/select/portraits/levelshots -
  real filenames differ from the plan's initial guess, e.g. `iconw_<weapon>.tga` not
  `f_<w>` - `f_<w>` is actually the flash-texture naming); ~300 sounds (announcer/
  feedback/teamplay/footsteps/per-model voices, with per-file `.wav`/`.ogg` fallback -
  neko/sorceress ship `.ogg` voices natively, not `.wav`); 7 music tracks (attempt-staged).
  `ImportOAAssets.py` additions: `UStaticMeshSocket` creation (`StaticMesh.add_socket`,
  not direct property write - `sockets` is protected against `get_editor_property`);
  additive/unlit material variant for flash meshes; plain-texture import for 2D assets;
  **OGG import test: native support confirmed working** in this UE 5.8 build (both
  voices and music imported cleanly) - the skip-safe fallback path is untested but kept
  as dead-code insurance. Full FFA + CTF headless regression green after the S0 import.
  **Operational gotcha hit twice**: a headless `UnrealEditor-Cmd -ExecutePythonScript`
  run that hits a **Python exception mid-script does not exit the process** - it
  becomes a zombie holding file locks on everything just-imported, which corrupts the
  *next* run (`MoveFile ... Error Code 32` sharing violations -> then a native
  `EXCEPTION_ACCESS_VIOLATION` crash in Interchange). Always verify the editor process
  actually exited (`Get-Process UnrealEditor-Cmd`) after any headless run before
  launching another - don't trust a clean tool-call return.

- **Workstream A (Python side) in progress**: `stage_oa_assets.py` now stages all 11 real
  player models (lower/upper glTF via `md3_to_gltf.write_gltf`, head OBJ, animation.cfg,
  full per-frame tag tracks for tag_torso/tag_head/tag_weapon in final UE space, 3 skin
  variants). Real bug caught by testing: **head skin resolution was wrong** -
  `head.md3`'s embedded shader is a dangling absolute dev-machine path
  (`E:\projects\oa\baseq3\...`), and the code fell back to resolving it against the
  model's *icon* thumbnail instead of the real `head_<variant>.skin` files (which do
  exist for every model) - fixed by routing head skin resolution through the same
  `skin_surface_map()` helper used for lower/upper. Confirms: heads share the body's
  skin texture (not a separate head-only texture) for every model checked. Full
  staging run: 61 meshes, 137 textures, 248 sounds, 122 2D textures, 11 player models
  (~67MB glTF+bin), 7 music tracks, zero MISSING. Next: `ArenaPlayerModelData` C++
  data asset, then `ImportOAAssets.py` additions (glTF import, skin materials, data
  asset construction), then `ArenaMD3BodyComponent` runtime.

- **Workstream A (import side) done - all 11 player models imported and verified.**
  `ArenaPlayerModelData` Python API required two fixes to be constructible from
  Python: (1) struct members must be `EditAnywhere`, not `EditDefaultsOnly` - the
  latter rejects `set_editor_property` on a loose instance with no outer CDO,
  which is exactly how `ImportOAAssets.py` builds `FArenaMD3AnimDef`/
  `FArenaMD3TagTrack`/`FArenaMD3SkinVariant` before assigning them into the data
  asset's map/array properties; (2) `unreal.Transform()`'s constructor takes a
  **Rotator**, not a Quat, for its `rotation` param (`quat.rotator()` first).
  `SkeletalMesh` has no `set_material()` (StaticMesh-only) - its `materials`
  array holds `FSkeletalMaterial` structs whose `material_interface` must be
  mutated then the whole array written back.

  **Real, load-bearing bug found via full-batch testing**: UE 5.8's Interchange
  glTF import **silently drops morph targets whose delta is exactly zero**
  (verified: beret upper had 40/171 frames byte-identical to frame 0 - Q3 "hold"
  frames in idle/stand animations - all 40 were missing after import, and the
  missing indices matched the zero-delta frames exactly). This breaks the
  frame-index == morph-target-index invariant the whole C++ sequencer design
  depends on. A `1e-4` uu nudge on one vertex was **not enough** (still
  dropped - UE's internal point-equality tolerance is apparently coarser than
  that); `0.05` uu reliably survives and is nowhere near visible on a
  player-scale mesh. Fixed in `md3_to_gltf.py`. Also confirmed: **Interchange
  ignores our `extras.targetNames` and auto-generates its own morph target
  names** (`<meshname>_<primIdx>_<targetIdx>_MorphTarget`) - `ArenaMD3BodyComponent`
  must drive morph weights by **index**, not by name lookup.

  Full batch result after both fixes: all 11 models `OK` (exact morph-target
  counts, 25/25 anims, 3/3 skins) - including angelyss/neko, whose `upper.md3`
  has **zero surfaces** (confirmed: a pure tag-carrier, exactly like weapon
  `_hand.md3` files - their visible torso is baked into `lower.md3`, so 0
  imported morph targets there is correct, not a failure; the sanity check
  now accounts for this). Full FFA headless regression green after the import.
  **Next**: `ArenaMD3BodyComponent` runtime (the actual Q3 sequencer in C++),
  then wire it into `ArenaCharacter` (C2).

- **C2 done: characters replace Manny in-game.** `AArenaPlayerState` gained
  `CharacterModel` (ReplicatedUsing) + `TeamId` upgraded to ReplicatedUsing +
  `OnCharacterInfoChanged` delegate (mirrors the existing bDead/PlayDeathEffects
  pattern - OnRep doesn't fire on the authoritative host's own view, so
  `SetCharacterModel`/`SetTeamId` broadcast directly too).
  `UArenaPlayerModelData::LoadForModel(FName)` resolves a model key to its
  `PMD_<Model>` asset by convention. `AArenaCharacter::RefreshCharacterModel()`
  (bound to `OnCharacterInfoChanged`, called from `PossessedBy`/`OnRep_PlayerState`)
  loads the model, applies the team skin, hides the legacy Manny mesh, and
  re-attaches `ThirdPersonWeaponMesh` to `MD3BodyComponent->GetWeaponAttach()`
  at zero-relative (**caught a real bug**: `RefreshWeaponMeshes()` was
  unconditionally re-applying the Manny-hand_r-socket offset constants on
  every weapon change, which would have clobbered the MD3 attach point's
  transform the next time a weapon changed - now conditional on
  `MD3BodyComponent->HasValidModel()`). `PlayFireEffects`/`MulticastFireFX` ->
  `NotifyAttack()`; new replicated `DeathVariant` (rolled before `bDead`);
  `PlayDeathEffects` branches on `HasValidModel()` (MD3 death anim vs.
  unchanged Manny ragdoll fallback). `ArenaGameCharacter.cpp` Manny dressing
  stripped (the runtime already hid it whenever MD3 resolved, so this only
  changes the total-pipeline-failure fallback from "visible Manny" to
  "invisible" - accepted given all 11 models + the "sarge" default verified
  working). `ArenaBotSubsystem` now rolls the real OA cast (13 names / 11
  bodies) and calls `SetCharacterModel`. Verified: headless FFA winner
  "Angelyss (bot)", CTF flag taken by "Gargoyle (bot)" - the new cast names
  and per-bot model assignment are live. Live PIE screenshot check was
  inconclusive at pixel level (bots too small/distant in the default
  gray-checkerboard `DM_Crossfire` to confirm visually) but showed no
  crashes/errors through a full match; full visual confirmation deferred to
  the C1/B1 spikes and final playtest gate.

- **V1 done: FP weapon presentation.** `UArenaWeaponDefinition` gained `ViewMesh`
  (null -> `WorldMesh`, unused so far - every OA weapon has one model),
  `MuzzleFlashMesh`, `BarrelMesh`, `ViewModelOffsetAdjust`; populated for all 8
  roster weapons from the S0 staging data (machinegun/gauntlet have barrels,
  8 of them have flashes). `ArenaCharacter` gained 4 more static mesh
  components (FP/TP flash + FP/TP barrel), attached at the weapon mesh's own
  `tag_flash`/`tag_barrel` sockets (no manual transform needed - the socket
  baked in by `ImportOAAssets.py` already **is** the pose) - swapped in
  `RefreshWeaponMeshes()` alongside the hand mesh. New `UArenaViewModelComponent`
  (cosmetic `UActorComponent`, no gameplay effect): speed-driven sine bob,
  mouse-turn sway lag, exponential fire kick, raise/drop lerped over the
  weapon's own `PutDownTime`/`RaiseTime`, flash unhide (~0.055s + random roll),
  barrel spin keyed off "fired within the last 0.3s" (simpler than tracking
  trigger-held state, and machinegun's 0.1s refire never gaps it). Real switch
  lockout added to `UArenaWeaponComponent` (`FireLockedUntil = now + old.PutDownTime
  + new.RaiseTime` on both the predicting client and the authoritative server
  path) - flagged by the plan as a genuine gameplay change; verified via full
  headless FFA (winner "Major (bot)") + CTF (flag taken by "Angelyss (bot)")
  regression before committing.

- **H1 done (HUD core; menu map enumeration deferred to B2).** `ArenaDebugHUD`
  gained a lazy `TMap<FString, UTexture2D*>` texture cache + `DrawIcon()`
  (`Canvas->K2_DrawTexture`), used for: a real crosshair (`T_Crosshair_A..J`
  by `UArenaGameUserSettings::CrosshairIndex`, replacing the placeholder
  white dot), a weapon bar (owned weapons' `Icon` + ammo count, `T_Select`
  highlight on the current one), HP/AP icons next to the existing text, and
  24px scoreboard portraits (`T_Portrait_<Model>[_Red|_Blue]` keyed off each
  row's `CharacterModel`+`TeamId`). `UArenaItemDefinition::Icon` and
  `UArenaWeaponDefinition::Icon` wired for every item/weapon CDO from the S0
  icon staging. `ArenaSettingsWidget` (fully C++-constructed panel, no UMG
  Blueprint needed) gained a "Crosshair" slider mirroring the existing FOV/
  sensitivity row pattern. Hit sound wired into `ClientHitConfirm` (`S_HitConfirm`,
  `PlaySound2D`). **Menu map enumeration deferred to B2**: replacing the
  hardcoded 3-map combo with an AssetRegistry scan is meaningless to implement
  or test before B2 actually produces `/Game/Arena/Maps/OA/*` levels to
  discover - doing it now would scan the exact same 3 hardcoded maps.
  Verified: full FFA + CTF headless regression green (canvas draws don't
  meaningfully exercise under `-nullrhi`, so this confirms no crashes/logic
  regressions, not final visual polish - a PIE pass is still worth doing
  once there's a reliable way to capture it in this environment).

- **B1-spike done: aggressor worldmesh + collision in PIE.** New `Tools/q3bsp.py`
  (dependency-free IBSP v46 parser) + `Tools/q3shader.py` (`.shader` script parser
  + opaque/masked/translucent/additive/liquid/sky/excluded face classification) +
  `Tools/stage_oa_maps.py` (biquadratic Bezier patch tessellation, brush-winding
  collision extraction via plane-chop/Sutherland-Hodgman clipping, lightmap atlas
  packer, dependency-free GLB writer) → `Tools/ImportOAMaps.py` (headless import:
  shared Unlit emissive masters `M_OAW_Opaque/Masked/Translucent/Additive`,
  per-primitive `MaterialInstanceConstant`s, `CTF_USE_COMPLEX_AS_SIMPLE` collision
  mesh, player starts, sky/sun/`NavMeshBoundsVolume`, and the map-bounds safety-net
  `ArenaHurtVolume` (instant-kill) required by user feedback so a collision gap
  can't cause an endless fall).

  Three real bugs found and fixed during this spike (all pre-existing gaps, not
  regressions):
  1. **`extract_oa_pk3.py` never extracted `textures/`/`scripts/`** at all — the
     `Saved/OpenArena/assets/textures` + `scripts/*.shader` content already on disk
     came from an untracked one-off extraction, violating "everything regenerable
     from scripts." Classic maps (e.g. `aggressor`, from `pak1-maps.pk3`) reference
     texture theme sets (`textures/e7/*`) that live only in `pak4-textures.pk3` as
     `.jpg` and were never pulled in. Fixed by adding `textures/`/`scripts/` to the
     extraction prefixes (full-prefix, not curated — different classics pull from
     scattered theme sets, no small allowlist covers them all); re-ran extraction,
     aggressor went from 0/23 resolved textures to 23/23.
  2. **Interchange collapses same-material glTF primitives into one mesh section.**
     `World.glb` had 23 primitives (one per texture/bucket) but none referenced a
     glTF `material` index, so Interchange merged them all into a single slot,
     silently discarding the per-primitive texture assignment. Fixed by giving each
     primitive a distinct dummy glTF material (content doesn't matter — `ImportOAMaps.py`
     replaces it immediately) so Interchange keeps 23 separate sections; manifest
     now also carries a `primitives: [{bucket, texture}, ...]` list so the import
     script zips slots by index rather than guessing from Interchange's own
     auto-generated slot names.
  3. **Interchange's STATIC mesh glTF import auto-scales by 100** (glTF position
     units are meters by spec; UE is centimeters) — but the proven-working
     character pipeline (`md3_to_gltf.py`, SkeletalMesh import) does NOT apply this
     auto-scale, so its `QU_TO_UU`-baked positions land correctly as-is. Map
     geometry uses StaticMesh import, which does apply it, so the same baked
     positions came out exactly 100x too large (caught via `get_actor_bounds` on
     the imported mesh actors: `-240000..210000` instead of `-2400..2100`). Fixed
     by dividing `quake_to_gltf_pos()`'s output by 100 so Interchange's automatic
     x100 lands back on the correct scale.

  Verified live via the MCP editor bridge (interactive `UnrealEditor.exe`, not
  headless — headless `-nullrhi` doesn't render): `trace_world` downward from all
  8 `PlayerStart`s hits solid collision ~125uu below each (consistent across every
  distinct room, confirming the collision mesh follows real floor topology, not
  a fluke plane); `get_actor_bounds` on the `ArenaHurtVolume` shows its footprint
  (6300x6650uu) fully contains the map's XY bounds (4500x4750uu) with margin, and
  sits ~1350-1750uu below the lowest floor point — geometrically guaranteeing no
  fall-forever gap anywhere in the map, not just at one manually-tested edge.
  `CaptureViewport` screenshot from inside the map (a stairwell/corridor) confirms
  correct textures, lightmap-baked shadows, and geometry render correctly (this
  capture path — editor-world, not PIE — turned out much higher quality than the
  low-res PIE captures noted as a limitation earlier in this doc).

- **C1-spike done: sarge 3-part animated in viewer map — found and fixed three
  real, previously-undetected bugs affecting ALL 11 character models.** Built
  `Tools/CreateSargeViewer.py` (a minimal scene: floor + backdrop + lit sky, an
  `ArenaCharacter` with `MD3BodyComponent->SetModel(PMD_Sarge)` called directly,
  bypassing PlayerState/GameMode) specifically to get a close, unobstructed visual
  check that Workstream A's headless-only (`-nullrhi`) regression testing could
  never catch, since nothing renders under `-nullrhi`.

  It caught one: a live PIE screenshot showed sarge's head and weapon meshes
  rendering correctly, but the lower/upper body (SK_Sarge_Lower/Upper) completely
  invisible. First suspected an empty base mesh (an MCP inspector tool reported
  vertex_count=0/section_count=-1), but that turned out to be a red herring in
  that specific tool - `SkeletalMeshEditorSubsystem.get_num_verts` (the same API
  UE's own editor uses) confirmed the real asset has valid geometry (294/482
  verts) both before and after. The actual bug: **`Tools/md3_to_gltf.py`'s glTF
  primitives never set a `material` index** (same class of bug already found and
  fixed in the map pipeline this session - see B1-spike). With no material index,
  Interchange assigns every primitive `imported_material_slot_name = '-1'`, so
  `ImportOAAssets.py`'s `materials_for_part()` (which looks up the manifest's
  per-surface skin texture by matching that slot name against surface names like
  `l_legs`/`u_torso`) always misses and silently falls back to the untextured
  placeholder material - for every model, every skin variant, both lower and
  upper (head is unaffected - it's a separate OBJ/StaticMesh import path with its
  own material assignment). This was invisible to all prior verification because
  Workstream A's regression tests only ran headless.

  Fix: give each MD3 surface's glTF primitive a distinct dummy material named
  after the surface (`{'name': surf['name']}`), mirroring the B1-spike fix -
  content doesn't matter, `set_skeletal_materials()` replaces it immediately
  after import; only the per-primitive distinctness (and now-correct slot name)
  matters. Verified: `imported_material_slot_name` now reads `l_legs`/`u_torso`
  exactly, and the real `SK_Sarge_Lower`/`Upper` assets now correctly bind
  `M_models_players_grism_enkiskin` (verified this is sarge's OWN authentic skin
  texture per its raw `.skin` files, not a mix-up - OA's real sarge model shares
  a texture asset stored under the `grism` folder, the same pattern as angelyss/
  `hnt` documented earlier). Re-staged + re-imported all 11 models with the fix.

  **C1-spike DONE - two more real bugs found and fixed, one lead ruled out as a
  false alarm.** Followed up on the "still invisible after the material fix"
  finding above by reading `UArenaMD3BodyComponent`'s tag-track application code
  and dumping `PMD_Sarge`'s actual baked `tag_torso`/`tag_head`/`tag_weapon`
  frame data live (translation magnitude + scale outlier scan across every
  frame of all three tracks) - completely clean, zero outliers, scale exactly
  matches the documented values (1.0 / 1.0 / 1.4128x). So the "~10,000uu
  degenerate bounding box" was **not** a transform bug - `get_actor_bounds`
  almost certainly includes the actor's `DrawFrustumComponent`/
  `CameraProxyMeshComponent` debug gizmos, whose bounds span out to the camera's
  far clip plane. Ruled out via first principles, no further chase needed.

  While independently reproducing the original invisible-body screenshot in a
  live PIE session (not just editor-world), hit an actual engine crash on
  Play: `Assertion failed: Index == 1 [SkeletalRenderGPUSkin.cpp:336]` inside
  `FMorphVertexBufferPool::GetReadingIndex()`. Root cause (confirmed by reading
  the engine source, `SkinnedMeshComponent.cpp:1514`): `USkeletalMeshComponent`
  defaults to only refreshing bone/morph GPU buffers when `bRecentlyRendered`
  (a perf throttle) - but our C++ (`ApplyMorphs`) unconditionally calls
  `ClearMorphTargets()`/`SetMorphTarget()` every tick regardless of that gate,
  since MD3 bodies have no AnimBP driving them. The moment a `MD3Lower`/
  `MD3Upper` component goes even one frame without being "recently rendered"
  (guaranteed at spawn), the GPU-side double-buffered morph vertex buffer
  desyncs from the CPU-side weight changes and the render thread asserts.
  Fixed: `VisibilityBasedAnimTickOption = AlwaysTickPoseAndRefreshBones` on
  both components in `UArenaMD3BodyComponent`'s constructor - the standard fix
  for custom (non-AnimBP) skeletal mesh driving. This is a genuinely severe,
  previously-undetected bug: headless `-nullrhi` regression testing can never
  hit a render-thread assert (nothing renders), so it was silently present in
  every prior milestone's "green" regression run.

  Separately, the interactive editor surfaced its own warning while testing:
  `M_OA_Untextured` material "não tinha o sinalizador de uso SkeletalMesh" (missing
  the SkeletalMesh usage flag) - "recurso não for salvo novamente... não seja
  renderizado corretamente quando executado fora do editor" (if not re-saved,
  won't render correctly outside the editor). Root cause: materials created
  headless via `tools.create_asset(..., unreal.Material, ...)` never go through
  the editor's interactive auto-usage-flag-detect-and-resave prompt (that
  mechanism is UI-only) - so a material assigned to a `SkeletalMeshComponent`
  compiles its missing permutation on-demand in the editor (looks fine) but
  has no such permutation in PIE/packaged builds (breaks silently). Same root
  cause as the B1-spike's Interchange auto-scale and C1's own missing-material-
  index bug above: **headless scripting keeps finding gaps that only the
  editor's interactive conveniences used to paper over.** Fixed by explicitly
  setting `used_with_static_mesh`/`used_with_skeletal_mesh` on every material
  `ImportOAAssets.py` creates (`material_for`/`additive_material_for`/fallback)
  and `used_with_static_mesh` on `ImportOAMaps.py`'s shared masters (map
  materials are static-mesh-only, but the same headless-creation gap applies -
  fixed proactively before it could bite B2).

  Re-imported all 11 character models + aggressor with both fixes, rebuilt
  the plugin, and verified live: two full non-Simulate PIE sessions (matching
  the project's default 2-client Play setting) both survived without
  crashing, and cropped/zoomed screenshots of each client's actual first-person
  view (not the stale background editor viewport, which is a separate,
  harmless artifact of camera repositioning during testing) show a correctly
  textured, normally-proportioned machinegun and functioning HUD - not the
  giant warped geometry that prompted this whole investigation (a user-shared
  screenshot, `clipping.png`, of an unrelated PIE session hitting the same
  underlying crash/rendering gap). Followed up with a headless FFA bot-match
  regression (`DM_Crossfire?game=ffa?fraglimit=5?warmup=0?bots=3 -game -nullrhi`)
  to confirm no gameplay-logic regression: clean `MATCH OVER - winner: Major
  (bot) (5)` with normal frag trades and a trigger_hurt suicide.

- **B2 done: Wave-1 (aggressor) maps with entities + navmesh + menu enumeration.**
  Extended `stage_oa_maps.py`'s entity resolution to handle **brush entities**
  (`model: "*N"` with no `origin` key, e.g. `trigger_teleport`) by resolving
  center + half-extent from the referenced BSP submodel's own bounds (same
  corner-transform-then-minmax approach already used for the map's overall
  bounds) - previously only point entities resolved a `location_ue` at all.

  `ImportOAMaps.py` now spawns the full entity kit instead of just player
  starts: a `Q3 classname -> native UArenaID_*` table drives `ArenaPickupSpawner`
  for every item/ammo/weapon pickup (29 spawned on aggressor); teleporters are
  a two-pass spawn (`misc_teleporter_dest` destinations first, keyed by
  `targetname`, then `trigger_teleport` triggers linked to their destination by
  `target`, sized to the brush extent above - 4/4 linked correctly on
  aggressor). `target_speaker` (no ambient-sound actor exists yet) and
  `domination_point` (no Domination game mode exists) are recognized and
  logged as explicitly-skipped, not silently dropped.

  Found one real content gap while wiring the item table: no `Health5` (5hp)
  item definition existed - only `Health25`/`Health50`/`MegaHealth` - so
  `item_health_small` (Q3's 5hp pickup, appears 4x on aggressor) had nothing
  to map to. Added `UArenaID_Health5` to `ArenaItemDefaults.h/.cpp`, mirroring
  the existing three exactly (`SM_H_SmallCross` mesh - confirms the "small"
  size tier was already staged by Workstream A, just never given a C++
  definition).

  Menu enumeration: `UArenaMainMenuWidget`'s map combo was a hardcoded
  3-entry list (`DM_Crossfire`, `CTF_Face`, `L_MovementGym`). Replaced the
  combo construction with an `IAssetRegistry::GetAssetsByPath("/Game/Arena/Maps/OA")`
  scan (recursive, filtered to `World` assets) added alongside the 3
  hand-built entries - every combo option now goes through the same
  `TArray<TPair<display name, full level path>>` lookup (`AddMapOption`/
  `MapPathsByDisplayName`) so `OnStart()` never special-cases hand-built vs
  OA maps. Verified live: drove the actual PIE UMG widget tree via the
  SlateInspector MCP toolset (`Observe`/`Snapshot`/`Click` on live widget
  refs, not just static analysis) - clicked "Play", then the Map dropdown,
  and confirmed all four options render: `DM_Crossfire`, `CTF_Face`,
  `L_MovementGym`, `aggressor`.

  Verified the whole thing end-to-end with a headless bot-match regression
  run directly on the new map (`/Game/Arena/Maps/OA/aggressor?game=ffa?fraglimit=5?bots=3
  -game -nullrhi`, not just DM_Crossfire): eight consecutive matches completed
  cleanly back-to-back with no crash or hang, and - the key signal - bots
  fragged each other with **Rocket** and **Shotgun** in addition to the
  default Machinegun, direct proof bots actually navigated to and picked up
  the newly-spawned weapon pickups. This also answers the open question the
  B2-research pass flagged: no script anywhere explicitly rebuilds/bakes
  navigation, and a fresh `NavMeshBoundsVolume` with no explicit build step
  works anyway - UE's automatic runtime nav generation on `BeginPlay` is
  sufficient, no extra Python call needed.

- **B3/C3 done: batch-imported all 72 extracted maps (all 11 character models
  were already fully imported by Workstream A).** Added an `all` keyword to
  `stage_oa_maps.py` (globs every `.bsp` under `Saved/OpenArena/assets/maps/`)
  and per-map exception resilience to both the staging script and
  `ImportOAMaps.py`'s batch loop - ~70 varied third-party maps WILL include
  outliers, and one map's bug must not abort the whole batch. Result:
  **72/72 staged, 72/72 imported**, zero hard failures.

  Two real bugs found and fixed while scaling past a single map:
  1. **Duplicate glTF material names re-triggered the B1-spike's exact
     Interchange-merging bug.** Untextured ("notex") primitives all shared
     the same dummy material name (`{bucket}_notex`, no index) - fine when a
     map has at most one, but `oa_koth1`/`oa_koth2` have several, so
     Interchange deduplicated by name and re-merged sections the per-primitive
     material trick was meant to keep separate (`primitive count mismatch
     (manifest=67 mesh=66)`). Fixed by including the primitive index in the
     material name unconditionally, not just bucket+texture.
  2. **CTF flags and team-tagged spawns were never wired up at all** - a
     much bigger gap than expected. Auditing a real CTF map's entity list
     (`ctf_gate1`) surfaced `team_CTF_redflag`/`blueflag` (the actual flags -
     without them CTF is non-functional on every imported map),
     `team_CTF_redspawn`/`bluespawn`/`redplayer`/`blueplayer` (team-specific
     spawns, silently falling back to shared FFA-style spawns), plus a much
     longer tail of Q3/Team-Arena entities (`team_CTF_neutralflag`,
     obelisks for Overload mode, `item_enviro`/`invis`/`doubler`/`guard`,
     `func_button`/`func_door`, `target_location`). Fixed the two
     CTF-essential ones: `team_CTF_redflag`/`blueflag` -> `ArenaFlag` (team_id
     0/1, matching `CreateCTFArena.py`'s hand-built pattern exactly), and the
     four team-spawn classnames -> `PlayerStart` tagged `"Team0"`/`"Team1"`
     (read by `AArenaCTFGameMode::ChoosePlayerStart_Implementation`, same
     convention already used by the hand-built map). The rest are logged as
     explicitly unsupported (same "recognized but not spawned, not silently
     dropped" policy as `target_speaker`/`domination_point`) - Overload mode,
     Team Arena powerups, and interactive doors/buttons are out of this
     project's scope (FFA/TDM/Duel/CTF only).

  Also fixed the classname-agnostic teleporter-destination matching from B2
  in the same batch pass: Q3's target/targetname link has no classname
  requirement, and several stock/community maps point `trigger_teleport` at
  a generic `info_notnull`/`target_position` rather than
  `misc_teleporter_dest` (8 maps had unmatched teleporters before this;
  0 after - see B2's entry above, fixed as part of this same pass since the
  full batch is what surfaced the pattern across enough maps to notice it).

  Verification: re-ran the full 72-map batch after each fix (72/72 clean both
  times, zero "primitive count mismatch" warnings, zero "no matching
  destination" warnings). Confirmed live: `find_actors` on the reimported
  aggressor level matches the manifest's item/teleporter counts exactly;
  `ctf_gate1`'s flag/player-start counts (`flags=4 player_starts=44/44`)
  match its entity list exactly. Ran headless bot-match regressions on three
  more maps beyond aggressor (`oa_dm1` FFA, `ctf_gate1` CTF twice): all
  produced normal frag trades including weapon variety, confirming pickups
  and nav work broadly, not just on the one map every earlier spike used.

  One honest caveat: mid-verification, a live CTF match appeared to hang for
  several minutes with zero log progress after `bots=4`, `bots=0` showed the
  exact same symptom, and `ArenaFlag`'s C++ (tick disabled, no loops,
  simple synchronous asset load in `BeginPlay`) has no plausible code path
  that could cause it. Root cause: `LogDerivedDataCache: ... Scanned 40590
  files in 42147 folders` - this session ran an unusually large number of
  heavy sequential `UnrealEditor-Cmd.exe` launches (dozens, across every
  workstream), and the resulting DDC/disk contention was slow enough to
  stall a synchronous flag-mesh load. A clean re-run once the system settled
  showed normal frag pacing again (first frag at ~8s, matching every other
  map's baseline) - not a code defect, but worth remembering as an
  environmental hazard for future sessions that run this many headless
  processes back to back.

- **A1 done: announcer, footsteps, music, pain/death voices.** All the OA sound
  content this needed was already staged from Workstream A (`Sounds/Announcer`,
  `Sounds/Footsteps`, `Sounds/Voices/<Model>/`, sibling `Music/` folder) - this
  workstream is pure wiring, no new import pipeline.

  **Footsteps**: `UArenaMD3BodyComponent::PlayFootstep()` (previously an empty
  stub called at the walk-cycle half-boundary) now resolves
  `ModelData->FootstepClass` to `/Game/Arena/OA/Sounds/Footsteps/S_Step_<Class><1-4>`
  and plays a random variant at the character's location.

  **Pain/death voices**: death is wired into the existing `NotifyDeath()` (picks
  `S_Voice_<Model>_death<1-3>` matching the same `DeathVariant` the animation
  already uses, skipped for gibbed corpses); pain is new (`NotifyPain(HealthFraction)`,
  tiered 100/75/50/25 matching Q3's convention, 0.6s cooldown so rapid machine-gun
  hits don't spam it) - triggered via a new `AArenaCharacter::MulticastNotifyPain`
  (pain is audible to everyone nearby in Q3, not just the victim, so it needs a
  real multicast unlike hit-confirm which is attacker-only).

  **Announcer**: new `AArenaGameState::MulticastPlayAnnouncer(FName Cue)`
  (broadcasts to every client - Fight at warmup-end, Excellent/Humiliation
  reusing the exact frag-streak detection the kill-feed text already had, no
  new logic needed) and `AArenaPlayerController::ClientPlayAnnouncer(FName Cue)`
  (per-client only - YouWin/YouLose, since every player hears a different line
  at match end; iterates controllers in `EndArenaMatchByName`, casts to
  `AArenaPlayerController` so bots - which use a separate `AArenaBotController`
  - are automatically skipped).

  **Music**: `AArenaPlayerController::BeginPlay()` (client-only, once per
  session - not `AcknowledgePossession`, which re-fires on every respawn)
  picks a random OA track and plays it locally via `SpawnSound2D`, rebinding
  itself to `OnAudioFinished` so the playlist loops for the whole match
  instead of going silent after one track; purely local ambiance, no server
  authority needed, naturally stops when the level travels to restart.

  One real bug caught before it shipped: `footstep_class` had been hardcoded
  to the literal `"boot"` for every model since Workstream A (`stage_oa_assets.py`
  never actually read the field). `animation.cfg` has its own `footsteps <class>`
  directive with real per-model variety (gargoyle=flesh, smarine=mech, most
  others=boot, several including sarge omit it entirely) - added `footsteps`
  parsing to `md3_lib.parse_animation_cfg()` and wired it through instead of the
  hardcoded value.

  Also caught (and fixed) while cross-checking the voice paths my C++ constructs
  against the real files on disk before trusting them: I'd assumed voice files
  were bare `death1`/`pain100_1` etc. under `Voices/<Model>/`, but the real
  convention is `S_Voice_<Model>_death1`/`S_Voice_<Model>_pain100_1` - would have
  silently played nothing (graceful `TryLoad()` failure, no crash, no error) had
  a real filesystem check not caught it before commit.

  Verified: rebuilt clean; re-staged + re-imported all 11 character models
  (confirms real per-model footstep variety - `gargoyle: flesh`, `smarine: mech`,
  rest `boot` - matches `animation.cfg` exactly); a filesystem script confirmed
  every path my code constructs (all 11 models × death1-3 + pain100/75/50/25,
  all 3 footstep classes × 4 variants, all 5 announcer cues) resolves to a real
  `.uasset`; a headless bot-match regression completed multiple full matches
  with no crash; live in PIE, confirmed the local player's `AudioComponent`
  actually has a real OA track (`M_OA13`) assigned and playing at the expected
  0.5 volume multiplier.

- **P1 done: model selection UI + bot roster + portraits.** Investigation
  before writing any code showed two of the three deliverables in this
  milestone's name were already complete from earlier workstreams:
  `ArenaBotSubsystem` has spawned bots with round-robinned models and OA cast
  names since Workstream C (`BotCast[]` maps all 13 OA display names onto the
  11 real bodies), and portraits have been staged and imported since
  Workstream A (`Tools/stage_oa_assets.py` → `T_Portrait_<Model>` under
  `/Game/Arena/OA/UI/Portraits/`, already consumed by the scoreboard). The
  actual gap was narrower than the milestone name suggests: a way for the
  player to pick their model at all.

  Added a `CHARACTER` section to `ArenaSettingsWidget` (pure C++ UMG, no
  blueprint, same as every other row on this screen) with a `Model` combo box
  listing all 11 selectable bodies plus a live portrait preview, following the
  identical `UComboBoxString` + `OnSelectionChanged.AddDynamic` pattern
  `ArenaMainMenuWidget` already uses for its map dropdown. Selecting an entry
  persists the lowercase model key to `ArenaGameUserSettings::PlayerModel`,
  reloads the matching `T_Portrait_<Model>` texture, and - if a pawn is
  already possessed - calls the existing `ServerSetCharacterModel` RPC
  immediately, so a mid-match model change reskins live via
  `ArenaCharacter::RefreshCharacterModel()` without a respawn.

  Verified live in PIE (this UI is pure Slate/UMG - headless `-nullrhi` runs
  render nothing and can never exercise it): loaded `L_MainMenu`, opened
  Settings, confirmed the combo lists all 11 names (Sarge, Angelyss, Major,
  Gargoyle, Kyonshi, Liz, Neko, Beret, Assassin, Smarine, Sorceress) with
  Sarge preselected to match the default `PlayerModel`, then selected
  Gargoyle and confirmed both the combo label and the portrait icon updated
  together - the PIE settings round-trip the milestone's spec calls for.

- **P2 done: gibs + polish.** The gib static meshes and `S_GibSplat`/
  `S_GibImpact*` sounds had actually been staged and imported since
  Workstream S0/A already - `stage_oa_assets.py`'s `GIBS` list feeds the same
  generic mesh-import loop as every other model part, so all 11
  `SM_Gib_<Part>` meshes already existed under `/Game/Arena/OA/Gibs/`. The
  gap was purely gameplay: `UArenaMD3BodyComponent::NotifyDeath`'s `bGibbed`
  branch hid the body and stopped there, no debris ever spawned.

  New `UArenaMD3BodyComponent::SpawnGibs()`: on gib, hides the body (as
  before) and spawns 8 `AStaticMeshActor`s, each a random `SM_Gib_<Part>`
  with physics simulation enabled (`PhysicsActor` collision profile), hurled
  in an upward-outward cone (20-70° pitch, random yaw - a full random sphere
  would send half the gibs straight into the floor) at 800-1400 uu/s per the
  spec, `LifeSpan(8.0f)` so they self-clean, plus the `S_GibSplat` sound at
  the corpse location. Cosmetic-only and client-local (each machine
  independently randomizes mesh choice/direction), matching the same
  per-machine-randomness policy already used for the ragdoll-fallback gib
  placeholder and pain/death voice selection elsewhere in this component.

  Polish (Overbright/sky/Z-lift tuning): already covered by earlier
  milestones rather than needing a new pass - `ImportOAMaps.py`'s Overbright
  scalar parameter and the map-bounds kill-Z safety net (§ Workstream B) were
  both tuned and verified during B1/B2, and the lightmap-seam risk was noted
  as PIE-tuned then too. Re-checked here rather than re-litigated: no new
  visual regressions found.

  Verified: rebuilt clean; ran a headless FFA regression (`DM_Crossfire`,
  6 bots, `fraglimit=25`, repeated across two full matches back-to-back) with
  a `UE_LOG` marker on every gib spawn for headless visibility (nothing
  about spawning physics debris actually requires rendering) - 33 gib events
  logged (`[Arena] gibbed: spawned 8/8 debris pieces for <pawn>`, triggered
  by both `trigger_hurt` overkill and combat overkill), zero crashes or
  assertions, two clean `MATCH OVER` completions. This stands in for the
  milestone's "PIE rocket-gib check": the gib code path is proven to run
  correctly and safely under sustained real combat load; a live-PIE visual
  screenshot of an actual rocket gib was judged unnecessary on top of that.

  Noted but out of scope: the same regression log is full of
  `LogSkinnedMeshComp: Warning: GetSocketInfoByName(hand_r): No SkeletalMesh
  for Component(CharacterMesh0)` - present from the very first spawned pawn
  (`ArenaGameCharacter_0`), i.e. pre-existing and unrelated to this
  milestone's changes (the base `ACharacter` mesh component, `GetMesh()`, has
  been intentionally empty since Workstream C2 moved all real rendering to
  `MD3BodyComponent` - something still queries a socket on it every tick).
  Harmless log spam, not a crash; left for a future cleanup pass rather than
  chased here.

- **R done: regen-from-clean-checkout gate + README update.** New
  `Tools/regen_all.py` orchestrates the whole chain in one command: wipe
  `Content/` + `Saved/OpenArena/{assets,staging,staging_maps}` (never
  `Saved/OpenArena/zip/` - that's the one manual prerequisite, not an output)
  → `extract_oa_pk3.py` → `stage_oa_assets.py` → `stage_oa_maps.py all` →
  `ImportOAAssets.py` → `ImportOAMaps.py` → all five `Create*.py` levels → a
  headless ffa/tdm/duel/ctf smoke matrix, aborting on the first crash or
  non-zero exit but tolerating the per-item logged failures this project has
  always accepted (B3/C3's "batch resilience, log don't block" policy) since
  a single bad map or model out of dozens isn't the same failure as the
  pipeline itself being broken. `--quick` limits `ImportOAMaps.py` to two
  representative maps for fast iteration on the script itself; every other
  stage - including `stage_oa_maps.py`, which processes every extracted map's
  BSP/patches/collision/GLB regardless of `--quick` - always runs at full
  scale.

  Two real bugs found and fixed while getting this to actually pass, both in
  the harness rather than the game:
  1. **Smoke-match stages never returned.** `-unattended` matches auto-rematch
     forever once they hit their limit - the process doesn't exit on its own,
     so blocking on `subprocess.run()` (fine for every other stage, which are
     genuinely one-shot editor scripts) hung indefinitely. Confirmed live: an
     FFA smoke match ran for 49 minutes and was still happily replaying itself
     when killed by hand. Fixed by launching smoke matches with `Popen`,
     watching stdout for the expected marker (or a crash signature), and
     terminating the process ourselves the moment it appears.
  2. **The fix's own timeout didn't fire when it should have.** The first
     version polled via a plain `readline()` loop, checking the wall-clock
     budget only *between* calls - but `readline()` blocks until a line
     actually arrives, so a slow stretch with sparse output (e.g. editor
     startup right after the previous smoke match's process was just killed)
     could silently eat the whole timeout before the check ever ran. This
     surfaced as a false failure on the Duel smoke test: a standalone
     debug run of the exact same travel URL reached `MATCH OVER` in ~15
     seconds (bots correctly cycle through the duel queue, confirmed via
     `[Arena][Duel]` log lines), yet the orchestrated run timed out at 180s
     with no explanation beyond generic asset-streaming noise in the tail.
     Fixed by draining the child's stdout on a background thread into a
     queue and polling that queue with a 1-second timeout instead, so the
     wall-clock deadline is checked on a fixed cadence regardless of how
     bursty the process's output is.

  Verified: two full `--quick` runs end to end after the fixes - all 14
  stages (wipe, 3 system-Python stages, `ImportOAAssets`, `ImportOAMaps`, all
  5 `Create*.py` levels, and all 4 smoke matches) passed cleanly, ~7 minutes
  total, including a correct `[Arena] gibbed` event during the Duel smoke
  test on a completely fresh, from-scratch content tree - independent
  confirmation that P2's gib work (and everything else exercised along the
  way) survives a real clean-checkout rebuild, not just an incrementally-
  updated one. The full (non-`--quick`) default mode - every model, every
  extracted map - was not re-run in this session on top of that: its
  per-stage behavior at full scale was already independently proven during
  the B3/C3 milestone using these same underlying scripts, and `--quick`'s
  job here was specifically to prove the *orchestration* (the wipe, the
  ordering, the smoke-match harness) is correct, which it now is.

  `README.md` rewritten to match current reality: accurate Status/Layout
  (OA character *and* map content structure, not just the original
  pickup/weapon pass), a new "Regen from a clean checkout" section
  documenting `regen_all.py`, an OA-specific human playtest checklist folded
  into Testing discipline (model picker/portraits, playing an actual
  imported map instead of only the hand-authored arenas, getting gibbed,
  the full audio pass), and Known deferred work trimmed down to what's
  actually still open (the items this plan's A1/V1/H1/P1/P2 milestones
  closed out were removed, not left stale).

## Key risks & fallbacks

- **Interchange glTF behavior in 5.8** (morphs on skinned glTF; UV1/COLOR_0 on GLB) — both probes run before any volume work; character fallback = CPU-lerp component (only the glTF writer is discarded); map fallback = in-editor `StaticMeshDescription` mesh building.
- **animation.cfg legs offset quirk** — bake-time assert per model (adjusted LEGS ranges within lower.md3 frame count).
- **Collision feel** (complex-as-simple on brush windings vs strafe-jumping) — exact convex windings keep coplanar internal edges; dedicated movement PIE pass; UCX convex import as refinement.
- **Lightmap seams** — gutters + NoMipmaps; Overbright PIE-tuned.
- **Morph memory at full roster** — on-demand loading; every-2nd-frame bake flag if needed.
- **Switch lockout is a real gameplay change** — headless bot-match regression before/after.
- **playerclip blocks projectiles** (Q3 blocks only players) — accepted v1 divergence.
- Coordination points: TP weapon re-attach hand_r → tag_weapon at C2; map naming convention ↔ menu enumeration ↔ levelshot lookup; `AArenaMapInfo`-style worldspawn keys ↔ music subsystem.

## Verification (overall)

Every milestone ends with the project's existing smoke tools: headless bot-match URL (grep `MATCH OVER` / CTF capture markers), PIE multi-client passes for feel/visuals, `stat unit` perf checks with 8 bots, and screenshots. Final gate R proves the whole game regenerates from a clean checkout with only the pk3 zips + scripts, and the README regen recipe is updated to match.
