# TheGame Battle Constructor

## Open the visual tool

1. Open `/Game/BattleConstructor/Maps/L_BattleConstructorTest` in Unreal Editor.
2. Open the Unreal console and run `TGBattle.Builder`.
3. Alternatively select **Battle Constructor - Demo Setup** in the Outliner and press **Open Constructor** in Details.

The constructor is a native Slate editor window, not a Widget Blueprint. It is compiled into the editor module and is excluded from packaged-game UI. There is no global input binding or new startup setting.

## Use the window

- The left column contains independently sized allied and enemy army lists. **+ Add**, **Duplicate**, and **Remove** change the number of squads.
- Select a squad to edit its unit type, soldier count, wounded soldier HP, persistent ID, starting position, and facing. Unit types and read-only base stats come from the configured unit table (default `/Game/DT_HumanUnits`).
- The board depicts the currently opened arena's real hex centers/corners. Coordinates are axial Q/R, not array indices or world coordinates.
- **Automatic** uses just the army lists and layout zones. Stored manual pins are ignored in this mode.
- **Manual** requires a fixed hex or named slot for every squad.
- **Mixed** reserves all fixed positions on both sides before placing the remaining squads automatically.
- Clicking the board in **Assign selected squad** pins that squad. If the current mode is Automatic, this explicitly changes it to Mixed.
- **Paint allied zone** / **Paint enemy zone** toggles start cells. Addition order is placement priority. Painting a cell on one side removes it from the other side's explicit zone.
- Empty start-zone arrays mean the default zones: opposite outer thirds of the grid, front rows first, row centers first. **Default zones** restores both defaults.
- **Save preset** saves only the loaded constructor data asset. Draft presets may be saved with validation errors, but **Test battle** refuses to launch them.
- To create a preset, change the asset path to a new name under `/Game/BattleConstructor/Scenarios/` and use **New / Copy**, then **Save preset**. Existing paths are never overwritten by New / Copy.
- **Arena** changes the map reference. **Open arena** opens that map only if the current level is not dirty. The tool never automatically saves an existing level.
- **Test battle** saves the current constructor preset and launches a separate game window. Close that window to end the test. The editable level is not populated with temporary battle actors.

## Data assets

`UTGBattleScenario.Battle` contains an `FTGBattleRequest`:

- `EncounterId`, soft `ArenaMap`, `UnitTable`, soft `DefaultUnitClass`.
- `Allies` and `Enemies`: arrays of `FTGBattleSquad`.
- `Placement`: Automatic, Manual, Mixed.
- `Layout`: ordered start zones, optional named slots, default side facings, random-start-obstacle protection.
- `bReplaceLevelUnits`: in a managed battle, replace demonstration actors already in the arena. This is explicit and defaults to true for the existing prototype arena workflow.

Squad fields:

- `SquadId`: globally unique among both armies; preserve the existing army stack ID when integrating world data. Two archer squads must have different IDs even though their UnitId is identical.
- `UnitId`: row name in the selected unit table.
- `Count`: actual living soldiers, not the number of visible meshes. Exactly one soldier is supported.
- `WoundedUnitHealth`: 0 means full health; positive values represent HP of the one wounded soldier in the existing combat model.
- `bManualHex`, `StartHex`: direct fixed placement.
- `StartSlot`: optional layout slot ID instead of direct coordinates. The slot supplies coordinates, side and default facing.
- `bOverrideFacing`, `FacingYaw`: optional explicit world yaw.

Unit row `UnitClass` is preferred when present. Otherwise the request's default class is used (normally `/Game/Blueprints/BP_TGUnit`). Models, equipment, combat actions and base stats continue to use the existing unit initialization. No copied unit table or parallel unit database is created.

## Connect to open-world logic

### Independent launch API

Blueprint:

1. Read `Battle` from an encounter's scenario asset.
2. Replace `Allies` with a snapshot of the actual hero army, and `Enemies` with that encounter's actual enemy army. Preserve persistent Squad IDs and current living counts.
3. Get Game Instance Subsystem **TGBattleSessionSubsystem**.
4. Call **Launch Battle**, handling the returned success flag and Errors array.

`LaunchScenario` is a shorthand when no arrays need replacing. `LaunchBattle` queues value data and opens the requested arena with `TGBattleGameMode`. It does not implement world travel-return policies, rewards, army persistence, leadership rules or encounter destruction.

### Use the project's existing encounter transition

For the existing transition to `/Game/TopDown/Lvl_TopDown`:

1. Set the request's ArenaMap to that map.
2. Call **Queue Battle** on TGBattleSessionSubsystem.
3. On success, call the existing `JRPGPrototypeGameInstance.BeginEncounter(EncounterId, Traveller)`.
4. If BeginEncounter refuses the transition, call **Cancel Queued Battle**.

This preserves the existing return-position/encounter flow. QueueBattle does not travel by itself. A queued request is claimed only by its specified arena. The constructor does not modify JRPGPrototypeGameInstance, exploration maps, or enemy encounter actors.

### Arena preparation

`TGBattleWorldSubsystem` is active only when a matching queued request, a level-local enabled `TGBattleSetup` actor, or an explicit `-TGBattleScenario=/Game/...` argument is present. A queued request takes priority over the level's test preset.

It waits for one initialized grid and the tactical controller, validates and resolves all positions, loads unit classes, spawns squads, applies exact initial counts/HP/facing after ordinary unit initialization, registers both unit-to-hex and hex-to-unit references, then starts the first round once. All previous demonstrations are removed only after every requested squad has been created.

The controller's legacy automatic timer is skipped only in managed battles. Unmanaged TopDown maps retain their existing startup behavior.

Subscribe to **OnBattlePrepared** on the world subsystem to hide a loading screen or display preparation errors. **IsBattleReady** and **PreparationErrors** are exposed to Blueprint. Avoid using fixed delays to guess readiness.

### Results

Call **Capture Results** on TGBattleWorldSubsystem before leaving the arena. Results contain each original SquadId, UnitId, side, initial count, surviving count, and wounded soldier HP. The snapshot is also copied to `TGBattleSessionSubsystem.LastResults` and survives level travel. The open-world army developer decides how to apply it. No fake purchase, economic or army-persistence logic is included.

## Validation and boundaries

Missing unit types, invalid counts/HP, duplicate persistent IDs, duplicate manual positions, nonexistent/blocked hexes, invalid named slots and insufficient deployment space stop preparation. A manually requested position is never silently moved. Automatic placement skips unusable cells and never drops a squad when space runs out.

Protected start hexes cannot receive the grid's random generated obstacles. Invalid terrain/cliffs remain invalid. Protection is configurable. The editor planner and runtime share the same placement algorithm.

Each arena must provide exactly one TGHexGridManager. Manual coordinates and named slots are tied to that arena's grid. Changing terrain or grid dimensions requires validation again. The test arena is separate and uses a flat surface with random obstacle chance zero.

## Files and checks

Runtime and editor source: `Source/TheGame/Public/Battle/`, `Source/TheGame/Private/Battle/`.

Existing integration points: TGPlayerController.cpp, TGHexGridManager.h/.cpp, TGUnit.h/.cpp, and editor-only build dependencies in TheGame.Build.cs. Existing Blueprint, map, texture, unit-table and project-setting assets are not edited by this task.

Local build/test reports, actual screenshots and baseline audit are in `Saved/BattleConstructor/`. Original integration files were copied to `Saved/BattleConstructor/Originals/` before edits.

No Git commit, push, merge or rebase is performed. The working project is `C:/Unreal projects/TheGame`; the separate GitHub checkout is not modified.
