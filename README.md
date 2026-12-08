# Gear Management Overhaul

Source for the Gear Management Overhaul native plugin for Door Kickers 2. The DLL implements extended equipment copy/paste, loadout presets, and portrait selection. The Workshop package supplies the game UI and artwork.

## Build and test on Windows

Install [Zig 0.16.0](https://ziglang.org/download/) and make sure `zig` is on PATH. From the repository root in PowerShell, run:

```powershell
.\build.ps1 -RunTests
```

The output is `build/Rake5000GearManagementOverhaul.dll`. The build and tests require no local Door Kickers 2 installation. To try the rebuilt DLL in-game, replace the DLL in the `native` folder of an existing GMO package while the game is closed. Follow the [DK2 Modloader installation instructions](https://github.com/gabrweu/doorkickers-modloader#installation-steps-for-players).

## DK2 1.13 development port (0.5.10)

This branch addresses the documented ImGui Button/ButtonEx difference between DK2 1.12 and 1.13. Required symbols, fields, sizes and enum lookups log their names when unavailable. API 3 is unchanged. No native offsets or addresses have been guessed.

The DLL has not yet been validated against the matching 1.13 executable/PDB or in-game. In particular, verify CopyTrooperLoadoutTo, GameGUI::Customize_OnPasteLoadout, the remaining ImGui functions and their signatures, equipment and portrait data layouts, and the Workshop XML layout against 1.13. Do not substitute GameGUI::Deploy_OnEvent for the paste handler: it is not the same operation. Confirm that the paste hook still surrounds CopyTrooperLoadoutTo before changing that logic.

Build with `.\build.ps1 -RunTests`, inspect `dk2ml.log` for "GMO compatibility", and exercise copying/pasting (including extra support gear and all cosmetics), preset capture/apply/input and portrait selection, including roster persistence. Test the Workshop package version/layout separately. Retain the last working package and back up the roster and presets before deploying this development DLL.

## Compatibility with era's UI Enhancements

Keep [era's UI Enhancements](https://steamcommunity.com/sharedfiles/filedetails/?id=3850719310) enabled and load Gear Management Overhaul after it. The picker grid fits the GMO equipment panel and leaves the operator name and rename pencil visible. The Workshop subscription supplies the picker DLL.

The bundled `package/gui/equipment_picker.xml` is adapted from era's XML and included with permission. The build stages the override and the Workshop manifest under `build/package` for the lean DK2 updater.

## License

Original GMO source is available under the [PolyForm Noncommercial License 1.0.0](LICENSE). The [Door Kickers 2 Modloader SDK header](https://github.com/gabrweu/doorkickers-modloader) retains its bundled MIT license.
