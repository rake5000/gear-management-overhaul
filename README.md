# Gear Management Overhaul

Source for Gear Management Overhaul for Door Kickers 2. The DLL implements extended equipment copy/paste, loadout presets, and portrait selection. The `package/` directory holds the tracked Workshop assets; the existing Workshop package currently also supplies artwork not yet tracked here.

## Build and test on Windows

Install [Zig 0.16.0](https://ziglang.org/download/) and make sure `zig` is on PATH. From the repository root in PowerShell, run:

```powershell
.\build.ps1 -RunTests
```

The output is `build/Rake5000GearManagementOverhaul.dll`. The build and tests require no local Door Kickers 2 installation. With the game closed, update the DLL in the `native` folder of an existing GMO package and copy the contents of `build/package` into the package root, including the Empty item definitions in `equipment`. Follow the [DK2 Modloader installation instructions](https://github.com/gabrweu/doorkickers-modloader#installation-steps-for-players).

## GMO 0.5.56-dev
- Restores original equipment graphics, keeps card geometry and regular labels in XML, uses the native single-line auto-downsize option for bottom-row names, selects fixed developer-ID areas without moving the cards, and adds a cursor-relative full-ID tooltip. RAC controls remain untouched.

## GMO 0.5.55-dev
- Reorganizes the equipment card graphics and names, keeps separate space for Realistic Ammo Count controls, fits developer IDs to each card, and shows the full hovered item ID for compact attachments.

## GMO 0.5.54-dev

- Places developer XML names between the icon and the regular name (or at the bottom of icon-only cells), reduces text size and contrast, and extends the labels to equipped items in the main inventory. Resolves the native Options::devMode flag directly; picker sort-ID visibility remains a fallback.

## GMO 0.5.53-dev

- Displays the exact equipment XML name in muted text on stock and grid item cards in the game's developer mode, including all UI Enhancements grid sizes. Reuses the native sort-ID visibility flag and the existing item ID label; no equipment logic changes.

## GMO 0.5.52

- Optional integration with braindead12's [Realistic Ammo Count](https://github.com/clueless2000/RealisticAmmoCount) via its published `RAC.LoadoutCounts` interface. Individual slot, whole-loadout and section Paste to All operations transfer supported counts, respecting recipient locks and equipment compatibility even for identical items.
- Trooper, section and unit presets store optional per-member RAC counts (including zero and independent secondary counts). Older presets remain valid; resave them with RAC enabled to capture quantities. Existing saved counts are retained when resaving the same item without RAC's interface. Legacy RAC sidecars are not imported automatically.
- GMO remains usable without RAC or with an older RAC version. The count-aware integration requires the updated RAC interface.
- Unused equipment slots stay hidden after selecting gear.
- In-game testing of 0.5.52-dev confirmed paste, Paste to All, presets, locks and operation without RAC. The stable promotion changes only metadata and documentation.

## GMO 0.5.46-dev

- Same-name paste fallbacks prefer an identical description, then use the first eligible item in the picker.

## GMO 0.5.35-dev

- Adjusts the slot icon positions, moves the NVG controls below the slot, and shows paste results near the click. The Presets window stays open while you change troopers or edit gear.
- Primary and secondary weapon bundles include muzzle, optic and ammo. Incompatible bundles are skipped without changing any part of the slot.

## GMO 0.5.28

- Provides a three-column named equipment grid without era's UI Enhancements when Modloader is enabled. Uses the existing stock selection and unlock logic.
- The standalone grid is adapted from era's MIT-licensed picker (see [upstream attribution](standalone_picker/UPSTREAM.md)). With UI Enhancements enabled, its picker remains in charge.

## GMO 0.5.25

- Use the larger selector and lower equipment stats only while the equipment list is open. The ordinary inventory layout is restored when it closes.
- Reclaim the remaining vertical space, widen the selector and move the item information panel right without reducing its width.
- With era's UI Enhancements, the 2/3/4 weapon-column settings now show 3 named, 4 icon-only, or 6 icon-only columns respectively.

- Extended the equipment selector vertically by moving the mobility and concealment stats down. Works with the stock list and preserves era's 2-, 3- and 4-column picker layouts.
- Track the main customization layout in the repository and stage all tracked package assets.

## GMO 0.5.22

- The standard crowbar can be re-equipped in the third support gear slot after removing it.
- You can now include operator portraits when saving a loadout preset.

## GMO 0.5.18

Uses the DK2 1.15 preset button binding and reduces routine logging. Requires Modloader 2.0.3.

## GMO 0.5.17

- Equipment slots with no usable choices are now hidden automatically.

## GMO 0.5.16

- Choose Empty to clear any of the nine customization slots or three support gear slots, including in modded squads.
- Every squad can now equip the standard crowbar in the third support gear slot, even after removing it.

## DK2 1.15 compatibility (0.5.13)

Static review of the 1.15 EXE/PDB (Steam build 27417332) against 1.14-B and source commit `d446c390` found no need for a version-specific native layout or address profile. See [pinned migration research](https://github.com/rake5000/dk2-symbol-checks/blob/78a6a0254010dd4c62761f8251c925eb8b65a8c9/handover/115/README.md#5-gear-management-overhaul).

- All required symbol names used by extended paste, presets and portraits have matches; the optional legacy ImGui ButtonEx is absent. The current plugin resolves ImGui::Button with the verified reference ABI.
- The 1.15 paste handler still calls CopyTrooperLoadoutTo before Roster::Save and the inventory/stat refresh. The string GetEquipment overload remains available.
- Compared roster, inventory, equipment, portrait, GUI fields and required enum values agree with 1.14-B. Continue using dynamic PDB resolution and existing missing-symbol/field diagnostics and layout checks. The release keeps API 3 and declares game version 115 in both manifests.

The installed 0.5.13-dev DLL matched the local build receipt for 30671f19d36a4e75a14dbcb32a6744c4f54f6c6f. Local regressions and offline initialization passed. The runtime log confirmed the combined layout, portrait controls and extended paste on 1.15. The maintainer confirmed the in-game result. The stable binary has not been built or deployed as part of this promotion.

## Compatibility with era's UI Enhancements

[era's UI Enhancements](https://steamcommunity.com/sharedfiles/filedetails/?id=3850719310) is optional. When it is enabled, load Gear Management Overhaul after it: its DLL supplies the picker and GMO supplies the expanded layout. Without it, GMO uses its own three-column named grid.

The bundled `package/gui/equipment_picker.xml` is adapted from era's XML and included with permission. The build stages the override and the Workshop manifest under `build/package` for the lean DK2 updater.

## License

Original GMO source is available under the [PolyForm Noncommercial License 1.0.0](LICENSE). The [Door Kickers 2 Modloader SDK header](https://github.com/gabrweu/doorkickers-modloader) retains its bundled MIT license. The standalone picker derives from era's MIT-licensed code; see [standalone_picker/LICENSE](standalone_picker/LICENSE).
