# Movement and combat tuning

Scale is **1 Quake unit = 3.125 Unreal units**. The values below describe current C++ defaults, not an exact reproduction of the original engine's simulation.

## Movement defaults

| Parameter | Value |
| --- | ---: |
| Walking speed | 1000 uu/s |
| Crouched speed | 250 uu/s |
| Jump Z velocity | 845 uu/s |
| Gravity scale | 2.55 (about 2500 uu/s²) |
| Maximum step height | 56 uu |
| Ground friction | 6 |
| Walking braking deceleration | 950 uu/s² |
| Maximum ground acceleration | 7000 uu/s² |
| Air acceleration | 1.0 |
| Air control power | 0.3 |
| Standing capsule radius / half-height | 42 / 88 uu |
| Crouched capsule half-height | 62.5 uu |
| Simulated proxy location / rotation smoothing | 50 / 33 ms |

Source: [movement implementation](../Plugins/ArenaFramework/Source/ArenaCore/Private/Movement/ArenaCharacterMovementComponent.cpp), [movement parameters](../Plugins/ArenaFramework/Source/ArenaCore/Public/Movement/ArenaCharacterMovementComponent.h) and [character](../Plugins/ArenaFramework/Source/ArenaGameplay/Private/Player/ArenaCharacter.cpp).

Jump buffering defaults to 0 ms and user settings clamp it to 0–100 ms. A buffered press is consumed once or expires. Knockback friction and landing lockout use simulation time; custom saved moves and server corrections carry movement state across prediction/replay. Recheck remote-client behavior after changing these values, including jump pads and teleporters.

## Combat

Knockback velocity is `normalized_direction * 15.625 * min(damage, 200)`. Its movement lockout is `clamp(2 * min(damage, 200), 50, 200) / 1000` seconds. The shared calculation is covered by automation in `ArenaFramework.Combat.Knockback`.

Hitscan rewind is bounded to 200 ms and uses server-recorded target history. Static world obstruction remains authoritative, and history resets on discontinuities. Rewind does not replace projectile simulation or establish behavior under untested latency/loss conditions. See [ArenaRewindComponent](../Plugins/ArenaFramework/Source/ArenaGameplay/Public/Player/ArenaRewindComponent.h).

Match defaults and bot settings live in `ArenaDeveloperSettings`; URL options override match limits, warmup, bot count and skill. The diagnostic `L_TestRange` supports stationary passive bots; the solo `L_TrainingCenter` has its own training mode.

Use `L_MovementGym` for speeds, steps, gaps, jump pads and teleporters, then repeat with remote clients. Use the weapon range for splash obstruction, cover, recoil/attachments and knockback. Keep gameplay collision checks separate from presentation captures when adjusting arena geometry.
