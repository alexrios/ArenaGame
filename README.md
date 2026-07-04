# ArenaGame / ArenaFramework

Personal, non-commercial recreation of Quake III Arena gameplay in Unreal Engine 5.8 —
modern UE idioms (GAS, Enhanced Input, CommonUI, CMC), with the Q3 GPL source at
`C:\dev\Quake-III-Arena` used strictly as a **design spec** (no GPL code is copied).

- `Plugins/ArenaFramework/` — the reusable framework (ArenaCore, ArenaGameplay, ArenaAI, ArenaUI, ArenaEditor).
- Project root — thin shell: maps, tuning assets, config defaults.
- Migration plan + extracted gameplay spec: `C:\Users\T-GAMER\.claude\plans\i-want-to-migrate-concurrent-hearth.md`.
- Feel constants and why they changed: `TUNING.md`.

Scale convention: **1 Quake unit = 3.125 Unreal units** (Q3 player 56 qu = 175 uu ≈ UE default capsule).

Milestones: M0 bootstrap → M1 movement slice → M2 combat core (MG/Rail/RL) → M3 full roster/economy →
M4 FFA loop → M5 bots → M6 TDM/Duel → M7 CTF → M8 polish. Tags `m0`..`m8`.

Testing discipline: PIE defaults to listen server + 3 players. **If you only tested as host, you didn't test it.**
