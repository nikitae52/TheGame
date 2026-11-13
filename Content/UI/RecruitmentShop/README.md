# Recruitment shop — visual component

Open `/Game/UI/RecruitmentShop/WBP_RecruitmentShop` in UMG Designer. Set Screen Size to 1920×1080 or 2560×1440. The widget is not connected to Play, a map, HUD, controller or GameInstance.

This is a presentation-only component. All numbers and the City Guard profile are static Designer examples. Each row now has native button hover feedback; no row is permanently selected. No purchase, quantity changes, Max calculation, selection switching, opening or closing behavior exists. Event graphs are empty. There are no bindings or data providers.

## Assets

- `WBP_RecruitmentShop`: fullscreen dimmer, responsive centered two-panel composition, resources, three example rows inside a ScrollBox and recruitment controls.
- `WBP_RecruitmentUnitRow`: reusable clickable row shell and metal frame, used by all three preview rows. Names, prices, portraits and selection decorations are static sibling elements in the main widget's corresponding `RowContent_*` containers. These pass pointer input through to the row button. This arrangement avoids Designer bindings or initialization logic.
- `WBP_RecruitmentProfile`: independent visual profile with the existing portrait and decorative frame, eight statistics and Squad Capacity.
- `Textures/T_Shop_*`: 17 textures imported from the supplied ShopUI PNGs with existing alpha, UI compression and no mipmaps. Source images remain untouched.
- `Fonts/F_ShopSerif`: local composite font referencing the project's existing `/Game/Intro/UI/FantasyMenu/FF_MenuSerif` face.

Existing profile frame, red close button and full-size City Guard portrait are referenced directly. `WBP_UnitProfileWindow` and `WBP_Spellbook` were inspected as visual examples, not duplicated or edited.

The profile frame and quantity field use local clipped image pieces to resize their middle regions while preserving the proportions of the original corners. No source texture is cropped, painted or overwritten on disk. Local materials mask portrait corners and the chamfered row hover outline. `SelectionOutline_CityGuard` has been removed.

## Access for the integrating developer

All listed controls and display fields have Is Variable enabled:

- Main actions: `Btn_Decrease`, `Btn_Increase`, `Btn_Max`, `Btn_Recruit`, `Btn_Close`.
- Resources and amount: `Text_Gold`, `Text_HeroLeadership`, `Text_Quantity`.
- Scroll list: `Scroll_AvailableUnits`. Each example row has `UnitRow_Archer`, `UnitRow_CityGuard`, or `UnitRow_Militia`; obtain its `Btn_SelectUnit` to attach selection behavior later.
- Example content: `RowContent_*`, `MiniPortrait_*`, `UnitName_*`, `UnitPrice_*`, `Selection_*`. All old selection decorations are collapsed. Hover is drawn by each row's native button style.
- Profile: `UnitProfile`, then its `Text_UnitName`, `Image_UnitPortrait`, `Text_Leadership`, `Text_Attack`, `Text_Defence`, `Text_Initiative`, `Text_Speed`, `Text_Health`, `Text_Damage`, `Text_Penetration`, `Text_SquadCapacity`.

Buttons have Normal, Hovered, Pressed and Disabled styles. Pressing darkens the button through the style only. The purchase action contains a checkmark; its English tooltip is Recruit. The close button currently does nothing, as requested.

`Btn_ModalBlocker` is a fullscreen, Visible, native UMG button behind the window, with the same dimming opacity as Spellbook's input blocker (0.304348). It has no callbacks. It participates in UI hit testing. The future integrating developer must configure game input, cursor, focus, opening/closing and restoration of previous input state. This asset does not manage world input.

The integrating developer must supply real unit/resource/army data, populate the ScrollBox, update selection and profile, implement quantity and availability rules, connect purchases and close/open actions. No gameplay rules are assumed here.

## Review

The newest three corrections (selection contour, portrait fill, source-profile separators) are documented in `_Review/Refinement2/Changes.txt`. Current screenshots and the current-task filesystem audit are in that folder. This audit compares against a fresh baseline taken after the editor was closed.

Latest corrections and screenshots are in `_Review/Fixes/`; see `Changes.txt`. Both resolutions were rendered, and actual cursor hover was checked separately for all three rows. Older screenshots below predate these corrections. The filesystem audit uses the original creation baseline: it reports differences outside the shop, which these correction scripts do not write. See the limitation in `Fixes/Changes.txt`.

`_Review/shop_1920x1080.png` and `_Review/shop_2560x1440.png` show the actual UMG render against a neutral test background. `_Review/shop_hovered.png`, `shop_pressed.png`, and `shop_disabled.png` show style comparisons.

Preview uses a disposable stock GameInstance on Engine Entry in a separate process. It never saves a map, attaches listeners, broadcasts button events or configures game input. Hovered/Pressed brushes are rendered by substituting styles on temporary instances; Disabled uses SetIsEnabled(false). This verifies visual states, not physical mouse routing or world-input blocking.

Compilation, preview and filesystem audit reports are in `_Review/`. `CreatedFiles.txt` lists project assets. All authored files for this task are contained within `Content/UI/RecruitmentShop/`. Unreal's ordinary generated caches/logs may also be refreshed outside this folder. No commit, push or repository transfer was performed.
