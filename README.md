# freecam.asi - free camera for SimTractor 3.5 (V3.66f)

*Polski: [README_PL.md](README_PL.md)*

A free-flying camera for the map in normal gameplay. Look at your farm from the air, check distant fields, take screenshots.

## Requirements
* SimTractor 3.5, version **V3.66f** (32-bit).
* The ASI loader for SimTractor V3.66f (separate download: https://github.com/Gbka11/ASI-loader-for-SimTractor-V3.66f).

## Installation
1. Put `freecam.asi` (and optionally `freecam.ini`) into the `mods` folder next to `SimTractor.exe`.
2. Start the game and load the map. The log is `mods\freecam.log`.

To uninstall, delete `freecam.asi` and `freecam.ini`.

## Controls (default)
| Key | Action |
|---|---|
| **Ctrl+Alt+C** | free camera on / off |
| W / S | forward / back |
| A / D | left / right |
| E / Q | up / down |
| + / - (also = and - on the main row) | faster / slower |
| Shift | temporarily faster (x5) |
| Right mouse button + move mouse | look around |

The vehicle keeps reacting to its own keys while the free camera is on. The free camera works only in gameplay (not in menus) and switches itself off when a loading screen starts.

## Settings (`freecam.ini`)
No inline comments after values; comments only on their own lines starting with `;`.

* `Mode` - 0: drives a separate camera (`CameraName`, default `13Cam`); 1: moves the camera the game currently uses (try it if mode 0 gives a black screen).
* `FarPlane`, `NearPlane` - clipping planes of the free camera (0 = unchanged). Raise `FarPlane` (e.g. 6000) if distant terrain disappears.
* `Speed`, `FastMultiplier`, `MouseSensitivity` - movement and mouse look.
* `LockFov` / `FovDegrees` - keeps the field of view constant (0 = use the camera's own FOV).
* `MaxLookDown`, `MaxLookUp` - optional limits in degrees.
* `[Keys]` - virtual-key codes in decimal. `Toggle` is the key; `ToggleCtrl`, `ToggleAlt`, `ToggleShift` say which modifiers must be held. Please avoid F1-F12: the game uses them.

## Notes
* The mod only reads the keyboard and the cursor position; it does not simulate any input.
* Parts of the engine interface are inferred and verified at run time; if anything looks wrong the mod switches itself off and gives the camera back (see `freecam.log`).
* Use together with `skyfix.asi` for a sky that follows the camera exactly.

## Building from source
In the *x86 Native Tools Command Prompt for VS*: `build.bat` or

    cl /nologo /LD /O2 /MT /EHa freecam.cpp /Fe:freecam.asi user32.lib

## Changelog
* **1.3.0** - first public release: English code and docs, default toggle Ctrl+Alt+C, cleaned logging.
* 1.2.1 - fixed stretched/darkened picture when looking down (the camera "up" vector was not perpendicular to the view direction).

## Author / support
Sponge (Gbka). MIT license. Tips are welcome but never required: https://ko-fi.com/gbka1
