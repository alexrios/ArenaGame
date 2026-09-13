# Solo training center

Open **Training Center** from the main menu. All eight weapons are available immediately; use the mouse wheel or configured next/previous weapon controls. The pause menu offers **Reset Training** and **Main Menu**.

The separate L_TrainingCenter map contains five lanes for close/melee shots, precision, long range, tracking and splash/lead practice. Three targets are stationary and two move laterally. Targets use native character rigs, the normal character capsule and the shared GAS damage path, so hitscan, direct projectiles, grenade contact detonation and radial damage use the match implementation. Targets have 100 health, no armor, no attack input or AI controller, and recover two seconds after destruction. The HUD shows damage dealt and targets cleared; it does not claim shot accuracy or DPS.

The training game mode grants the complete loadout on every player spawn, replenishes ammunition to 200 and health to at least 100 on a 0.25-second timer, and disables bots, warmup, time limits and frag limits. Self-damage and rocket-jump impulse remain active. A recovery volume below the floor returns a fallen player through normal death/respawn, with the full loadout restored. Training rules are confined to this game mode.

The range uses a parameterized panel/alloy/rubber material family, unlit signage and 190 decorative instances in seven components. Six bounded strip lights and a baked box reflection capture support the existing graphic profiles; see [training surface polish](TRAINING_SURFACE_POLISH.md) for the visual and performance verification. Displays of all eight original weapons sit below eye level. The floor, walls, lane dividers, splash cover and jump ledge have visible matching collision. CreateTrainingCenter.py updates its own TC_ actors and leaves the technical L_TestRange and L_MovementGym fixtures intact. A PrimaryAssetLabel explicitly marks the map and target model data for cooking.

## Combat correction discovered during validation

A rocket against the wall beside an exposed target caused zero splash damage. The visibility ray started exactly on the wall face and hit that same face at distance zero. ArenaProjectile now starts an impact explosion 2 cm outward along the contact normal. Cover is still tested; direct-hit damage and weapon tuning are unchanged. The test retains an exposed-wall case and a target behind the wall, as well as a real rocket jump.

## Verification

Evidence is saved under Saved/TrainingCenter (UE 5.8.2, Windows Development):

- BuildEditorFinal.log and BuildGame.log: successful native editor/game builds.
- Tests/index.json: all 23 Arena automation tests in the current workspace passed; zero failures.
- runtime.json: actual Enhanced Input firing for all eight weapons passed. Damage was 7 / 100 / 100 / 100 / 40 / 100 / 20 / 100 for machinegun, shotgun, grenade, rocket, lightning, rail, plasma and gauntlet respectively. Five destructions reset correctly; every ammo pool returned to 200. Moving targets covered their tracks and fixed targets stayed still.
- extras.json: exposed splash 53.5736, splash through cover 0, rocket-jump upward speed 1195.50 cm/s; falling into the recovery volume respawned the player with all eight weapons.
- health_probe.json: a separate slow observation of the normal rocket impact recorded health 100 -> 68.2143 -> 100. Slowing is confined to this diagnostic and restored afterward.
- ffa_isolation.json: after absolute travel back to FFA, the player had only gauntlet/machinegun, 20-frag limit and 99 bullets after firing/waiting (no training refill).
- rerun_final.json: two generator reruns and saved reloads retained the same 80 owned actors and transforms, including the recovery volume. Decorative geometry remains 113 instances in five components.
- PackageFinal.log: final BuildCookRun/cook/stage/archive verification. PackagedMenus.log records main menu -> training -> Reset Training -> main menu, driven through the actual packaged UI. The two training entries restored the spawn/loadout and zero counters.
- packaged_training00000.png: clean engine screenshot from the packaged training map; final_training00000.png is the editor play-session view after the weapon matrix.

The initial package logged an Invalid Lod 0 warning for the legacy SK_Angelyss_Upper menu asset. The [menu and training follow-up](MENU_TRAINING_POLISH.md) resolves it, upgrades the menu figures to native rigs and makes the training welcome sign visible at spawn. That follow-up verifies a fresh package without the LOD warning. Optional profiler DLLs remain absent, and the range logs navigation locked because it has no AI navigation.

Early harness attempts with an unfocused game window, cached camera aiming or a static cover fixture were discarded. The final matrix ran with the game window active, aiming settled and actual Enhanced Input. Surface-blocked splash was reproduced independently and fixed in native gameplay code.

## Reproduction

Build the editor, stop PIE and execute Tools/CreateTrainingCenter.py through Unreal Python/MCP. Use the editor Build > Build Reflection Captures operation and save the map after generation. Start fresh standalone PIE with one player and keep its floating game window active, import ValidateTrainingCenter and call start() for the eight-weapon matrix. In another fresh session call start_extras() for radial damage, cover, rocket jump, recovery and respawn loadout checks. Call start_health_probe() separately to observe self-damage and recovery. These tests change only the play world. Build/cook/package Windows Development and verify entry, reset and return using the menus.

Content and Saved are intentionally ignored by Git. The implementation, generator and validation script are versioned; the generated map, text material, cook label and screenshots remain local.
