# ArenaGame / ArenaFramework

An arena FPS inspired by Quake III Arena, implemented in Unreal Engine 5.8 with GAS, custom character movement, Enhanced Input and CommonUI. The current Windows build has been validated with Unreal **5.8.2**.

## Current game

- FFA, TDM, Duel and CTF, with five bot skill levels.
- Eight weapons, pickups, projectile and hitscan combat, splash damage, knockback, combat effects and audio.
- Air acceleration, strafe jumping, movement prediction for knockback/teleports, and bounded server-side hitscan rewind.
- Eleven OpenArena character models with native skeletal animation, original skins and a legacy animation fallback. First- and third-person weapon attachments use independent presentation transforms.
- Main menu, match setup, persistent controls/settings, HUD and a solo training center for trying weapons without a match.
- Modernized CTF/Crossfire presentation, instanced decorative geometry, training surfaces and reflection captures. Competitive, Balanced and Quality rendering presets; Quality uses Lumen and Virtual Shadow Maps.
- Explicit runtime asset preparation, selective cooking, audio streaming policy and a Windows DX12 SM6 stable PSO cache.

## Build and content requirements

Use Unreal Engine 5.8.2, its supported Windows C++ toolchain, and Python 3 for the content and validation tools. Native rig fitting also needs NumPy; audio staging needs soundfile; Blender is used for asset preparation and review scenes.

**This is a source/tooling repository. `Content/` is not versioned.** A fresh clone does not contain the maps, character assets or runtime presentation manifest needed to play or package the current game. Restore a compatible local content set or follow the [content pipeline](docs/CONTENT_PIPELINE.md). Keep source archives and generated content locally; do not assume the old base importer reproduces the complete current presentation.

See [development and validation](docs/DEVELOPMENT.md) for build commands, native Unreal MCP, automation and repository policy.

## Maps in the package

| Map | Purpose |
| --- | --- |
| `L_MainMenu` | Frontend and character presentation |
| `L_TrainingCenter` | Solo weapon training |
| `DM_Crossfire` | Deathmatch arena |
| `CTF_Face` | Capture-the-flag arena |
| `L_MovementGym` | Movement regression fixture |
| `L_TestRange` | Weapon/cover fixture with passive target bots |
| `OA/aggressor` | Imported OpenArena arena |
| `OA/oa_bases3` | Imported OpenArena CTF arena |

Review/gallery maps are kept out of the cook. The authoritative package list is in [DefaultGame.ini](Config/DefaultGame.ini).

## Repository layout

| Location | Responsibility |
| --- | --- |
| `Plugins/ArenaFramework/Source/ArenaCore` | Attributes, damage, definitions, movement, settings and runtime asset preparation |
| `Plugins/ArenaFramework/Source/ArenaGameplay` | Players, weapons, modes, map kit and network gameplay |
| `Plugins/ArenaFramework/Source/ArenaAI` | Bot behavior and spawning |
| `Plugins/ArenaFramework/Source/ArenaUI` | Menus, settings and HUD |
| `Source/ArenaGame` | Project integration |
| `Tools` | Source converters, content generators, validation and packaging tools |
| `Build/Windows/PipelineCaches` | Stable PSO descriptions consumed by the cook |
| `docs` | Current development, content, tuning and performance documentation |

[Movement/combat tuning](docs/TUNING.md) records the current constants. [Performance](docs/PERFORMANCE.md) records the active policies, a bounded baseline and remaining validation gates. Detailed logs, screenshots, benchmark captures and session investigations belong under ignored `Saved/`.

## Source assets

Quake III is a gameplay reference; its code and assets are not distributed in this repository. The import tools expect a separately obtained OpenArena 0.8.8 content set. Keep the source archive's license notices and provenance with any content you distribute. Optional Hunyuan3D tooling uses a separate local installation and is not required by the current runtime manifest.
