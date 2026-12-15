# Gear Management Overhaul

Source for the Gear Management Overhaul native plugin for Door Kickers 2. The DLL implements extended equipment copy/paste, loadout presets, and portrait selection. The Workshop package supplies the game UI and artwork.

## Build and test on Windows

Install [Zig 0.16.0](https://ziglang.org/download/) and make sure `zig` is on PATH. From the repository root in PowerShell, run:

```powershell
.\build.ps1 -RunTests
```

The output is `build/Rake5000GearManagementOverhaul.dll`. The build and tests require no local Door Kickers 2 installation. To try the rebuilt DLL in-game, replace the DLL in the `native` folder of an existing GMO package while the game is closed. Follow the [DK2 Modloader installation instructions](https://github.com/gabrweu/doorkickers-modloader#installation-steps-for-players).

## DK2 1.15 development compatibility (0.5.13-dev)

Static review of the 1.15 EXE/PDB (Steam build 27417332) against 1.14-B and source commit `d446c390` found no need for a version-specific native layout or address profile. See [pinned migration research](https://github.com/rake5000/dk2-symbol-checks/blob/78a6a0254010dd4c62761f8251c925eb8b65a8c9/handover/115/README.md#5-gear-management-overhaul).

- All required symbol names used by extended paste, presets and portraits have matches; the optional legacy ImGui ButtonEx is absent. Prefer the verified Button(const char*, const ImVec2&) decorated signature, with existing plain-name and ButtonEx fallbacks.
- The 1.15 paste handler still calls CopyTrooperLoadoutTo before Roster::Save and the inventory/stat refresh. The string GetEquipment overload remains available.
- Compared roster, inventory, equipment, portrait, GUI fields and required enum values agree with 1.14-B. Continue using dynamic PDB resolution and existing missing-symbol/field diagnostics and layout checks. API 3 and the native plugin manifest gameVersion 113 remain unchanged; no PE-only restriction.
- The package identity, XML layout, roster and preset formats, modal input and portrait behavior are unchanged.
- 0.5.13-dev restores the installed Workshop mod.xml (gameVersion 114, existing description and change notes) in the staged package. The 0.5.12-dev native dry run initialized successfully on 115, but package staging rejected the older repository manifest. The installer remains unchanged; retry staging to confirm the correction.

Runtime compatibility remains pending. With the matching game/Modloader pair, use the unified updater (`"Update DK2 Mods.cmd" -Module GMO`) and restart the game fully. Check `dk2ml.log` for `GMO compatibility: initializing for DK2 115`, the Button resolution line, the matching 0.5.13-dev manifest/load message and the combined gear layout check. Exercise extended paste (including rejected incompatible/locked items), preset save/apply and modal input, portrait selection, and persistence across restarts. Repeat on 1.14-B when practical. Existing tests cover copying, presets, portrait data and modal input; the Button fixture now also covers exact-signature-only resolution. No builds, tests or runtime validation were performed for this revision.

## Compatibility with era's UI Enhancements

Keep [era's UI Enhancements](https://steamcommunity.com/sharedfiles/filedetails/?id=3850719310) enabled and load Gear Management Overhaul after it. The picker grid fits the GMO equipment panel and leaves the operator name and rename pencil visible. The Workshop subscription supplies the picker DLL.

The bundled `package/gui/equipment_picker.xml` is adapted from era's XML and included with permission. The build stages the override and the Workshop manifest under `build/package` for the lean DK2 updater.

## License

Original GMO source is available under the [PolyForm Noncommercial License 1.0.0](LICENSE). The [Door Kickers 2 Modloader SDK header](https://github.com/gabrweu/doorkickers-modloader) retains its bundled MIT license.
