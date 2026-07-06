# TUNING.md — feel constants and why

Record every movement/combat constant change here. Baseline = Q3 values converted at 1 qu = 3.125 uu.

| Constant | Q3 source | Baseline | Current | Why changed |
|---|---|---|---|---|
| MaxWalkSpeed | g_speed 320 (g_main.c:142) | 1000 | 1000 | — |
| GravityScale | g_gravity 800 (g_main.c:143) | 2.55 (2500 uu/s²) | 2.55 | — |
| JumpZVelocity | JUMP_VELOCITY 270 (bg_local.h:29) | 845 | 845 | — |
| MaxStepHeight | STEPSIZE 18 (bg_local.h:27) | 56 | 56 | — |
| GroundFriction | pm_friction 6 (bg_pmove.c:44) | 6 | 6 | — |
| MaxAcceleration | pm_accelerate 10 (bg_pmove.c:39) | ~7000 | 7000 | initial guess in 6000-8000 band; retune in M1 |
| BrakingDecelerationWalking | pm_stopspeed 100 (bg_pmove.c:34) | ~950 | 950 | approximates constant-decel region below stopspeed |
| AirAccelerate | pm_airaccelerate 1.0 (bg_pmove.c:40) | 1.0 | 1.0 | Q3 PM_Accelerate air rule is implemented (`ApplyQuakeAirAcceleration`); stock CMC `AirControl` is zeroed out and unused — this is the real knob, not `AirControl` |
| AirControlPower | — (CPM extension, not in Q3 1.32) | 0.30 | 0.30 | CPM-style air-control blend on top of PM_Accelerate; retune in the M1 human pass |
| Capsule | 30x30x56 qu box (g_client.c:27) | R42 / HH88 | R42 / HH88 | widen toward R46 if doorways snag |
| CrouchedHalfHeight | 40 qu crouch box (bg_pmove.c:1300) | 62.5 | 62.5 | — |
