# Menu rigs and training presentation

The main menu now uses the existing native Sarge and Angelyss rigs. The original 33 loose body parts remain in the level for authoring, marked editor-only so cooked gameplay does not register hidden legacy meshes, including Angelyss's empty upper mesh.

ArenaMD3BodyComponent rebinds a saved model in BeginPlay. Placed figures serialize their model and skeletal mesh, while animation instances and their clip references are transient. Reloading a converted preview previously produced a valid-looking rig with frozen bones. Dedicated servers retain the cosmetic early-out; spawned characters without model data are unaffected.

RepairVisualPresentation.refresh_menu_characters() updates only the existing menu figures and reference flags. The full repair_menu() generator also handles native rigs without applying legacy morph poses or weapon tag offsets to them. Existing geometry, textures, model positions, camera and lighting are retained.

The training welcome board is now in front of the lane headers and supported by the center posts, so the title and basic rules are visible at spawn. Weapon display labels use readable names. The change adds one board and one decorative instance: 81 owned actors and 114 decorative instances in five components. Targets, firing distances, weapons and refill rules are unchanged.

## Verification

Evidence lives in Saved/MenuTrainingPolish. before_runtime.json records a converted menu loaded with the old initialization: both native rigs had exactly zero bone motion over three seconds. menu_runtime.json records the corrected loaded map: both rigs animated, with 56 Sarge bones and 64 Angelyss bones; maximum sampled translations were 1.90 cm and 13.96 cm. The probe forces bone evaluation only in its temporary play world and restores the original update policy afterward.

BuildEditorFinal.log and BuildGame.log record successful builds; Tests/index.json contains 23 successful Arena tests in the current workspace. Package.log records a successful Windows Development cook, stage and archive. runtime.json records all eight weapons firing successfully after the native initialization change. menu_reload.json verifies the 33 editor-only reference flags and both figure bindings after saving/reloading and rerunning the updater.

The packaged D3D12/SM6 session opened the menu, entered Training Center and returned through the pause menu. PackagedRuntime.log contains no Invalid Lod, error, ensure or fatal messages across both menu loads. The native console query obj list class=SkeletalMeshActor returned 0 objects, confirming the old skeletal preview actors are absent from the loaded game. Both displayed figures were observed animating; menu00000.png and training00000.png are clean engine screenshots from editor play.

One input-harness attempt immediately after travel was unfocused and discarded. The successful weapon run reactivated the game window first. No weapon behavior or damage values changed.

Initial UBA launches failed while resolving the default cache directory. The successful builds set an explicit -UBARootDir under Saved/MenuTrainingPolish/UBA. No engine files or global build configuration were changed. Unreal exposes local and distributed UBA separately in its [build configuration documentation](https://dev.epicgames.com/documentation/unreal-engine/build-configuration-for-unreal-engine).

## Reproduction

1. Build the editor and stop PIE. Native roster assets must already be imported and Arena.Visual.NativeRig enabled.
2. Through Unreal Python/MCP, import RepairVisualPresentation and call refresh_menu_characters(); run CreateTrainingCenter.build() for the revised range.
3. Reload L_MainMenu and start one-player standalone PIE. Call ValidateMenuPresentation.start() and inspect its motion report.
4. Travel to training, activate the floating game window again, and run ValidateTrainingCenter.start(). Inspect the map and menus in a Windows Development package.

Content and Saved are ignored by the project. Code, generators and verification scripts are committed; generated maps, rigs, screenshots and packages stay local. Preexisting workspace edits are preserved.
