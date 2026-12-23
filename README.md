# Episode I Racer (Steam) – crash, window and controller fix

A small, reversible patch for the **Steam** release of *Star Wars Episode I Racer* (app 808910) on
modern Windows. It:

- fixes two crashes at startup
- fills the screen, or runs in a window, **without changing your monitor's resolution** or moving your other windows
- keeps the mouse inside the game until you Alt+Tab away
- gives PlayStation controllers a full racing layout, and stops inputs sticking when a controller disconnects
- caps the game at a steady 60 fps, moves the race display to the top of the screen, and stops the sky flashing turquoise

## Quick start

1. Click the green **Code** button → **Download ZIP**, and extract the whole ZIP.
2. Exit the game if it is running.
3. Double-click **`Apply.cmd`** and accept the administrator prompt. It is needed to change the game's
   settings for all users and to remove a compatibility database.
4. Connect your controller **before** starting the game, then launch it from Steam as usual.

To undo everything, exit the game and double-click **`Revert.cmd`**. Your saved games are not touched either way.

If you used an earlier version of this patch, run the new `Apply.cmd` over it, and clear the game's Steam
**Launch Options** if you had set them for the mouse-lock helper. It is no longer needed.

**The symptom:** you launch the game, every monitor flickers or goes "wonky" for a moment, and then the
game closes. Windows Event Viewer shows `SWEP1RCR.EXE` failing in `ntdll.dll` with exception `0xc0000005`.

## The causes

### 1. The bundled compatibility database

The game folder ships a Windows compatibility database, `StarWarsEpisode1Racer.sdb`. Steam's
first-run `Install.bat` registers it with `sdbinst`. On Windows 11 with a current NVIDIA driver, the
shims it applies (loaded through `AcLayers.dll`) lead to a heap access violation inside NVIDIA's 32-bit
Direct3D 9 driver (`nvd3dum.dll`). It happens while the game's DirectDraw-to-D3D9 wrapper is creating
its device, which is the moment the screens flicker.

Uninstalling that database is not enough on its own. Steam runs `Install.bat` on **every** launch,
because it never writes the "already ran" marker that the game's install script asks it to check
(`HKLM\Software\Valve\Steam\Apps\808910`, value `SetUpCompability`). So the database is re-registered
and the game crashes again. The script removes the database **and** sets that marker. After that, the
game starts from Steam and runs normally. It also stops asking for administrator rights on every launch.

### 2. Devices that are not controllers

While looking for controllers, Windows' old `dinput.dll` can overrun its own memory on some USB devices
that are not input devices at all, such as a motherboard's RGB lighting controller. The game then crashes
at startup, sometimes only on some launches. The `dinput.dll` add-on hides those devices from the game.

## What the script does

| Step | Change | Undo |
|---|---|---|
| 1 | Uninstalls the bundled `StarWarsEpisode1Racer.sdb` shim (the crash fix) | `-Revert` re-installs it if it was installed before |
| 1b | Sets Steam's "setup already ran" marker for the game, so Steam stops re-installing the shim on every launch | marker put back as it was |
| 2 | Fills in the game's registry settings **only if they are missing**: 1280×960 in the game's windowed setting by default | restored from backup |
| 3 | Sets the game to use the high-performance GPU (helps PCs with both integrated and dedicated graphics). Skip with `-SkipGpuPreference` | restored from backup |
| 4 | Turns `VSYNC=ON` in `data\config\current\video.cfg` for smoother frame pacing. Skip with `-SkipVsync` | VSYNC put back; your other video settings are kept |
| 5 | Copies two add-ons, `d3d9.dll` and `dinput.dll`, and their settings file `RacerWindow.ini` into the game folder. Skip with `-SkipAddOns`. If another mod already has a file with one of those names there, it is left alone and ours is not installed | files removed |

Nothing is downloaded and no game files are replaced or redistributed. Before any change, the original
settings are backed up to `<game folder>\_compat_backup`.

## Options

From PowerShell, with options:

```powershell
# default: everything, filling the screen
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1

# play in a window instead
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1 -WindowMode window

# only the settings fixes, without the add-ons
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1 -SkipAddOns

# game installed somewhere the script can't find
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1 -GameDir "D:\Games\Star Wars Episode I Racer"

# undo
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1 -Revert
```

The script finds the game through your Steam library folders automatically.

> If the crash ever comes back (for example after uninstalling and reinstalling the game), just run
> `Apply.cmd` again.

### Settings file

After applying, you can edit `RacerWindow.ini` in the game folder with Notepad. Changes take effect the next
time the game starts, and running `Apply.cmd` again keeps them.

| Setting | Meaning |
|---|---|
| `Mode` | `fullscreen` fills the main screen without changing its resolution; `window` uses a normal window |
| `HudAtTop` | `1` moves the race display to the top edge; `0` leaves it where the game puts it |
| `LockMouse` | `1` keeps the mouse in the game while it is the active window. Alt+Tab or the Windows key releases it |
| `MaxFps` | frame limit; `0` turns it off |
| `SkyFix` | `1` replaces the turquoise background with the track's haze color |
| `PlayStationLayout` | `1` uses the layout below for PlayStation controllers; `0` leaves them as Windows reports them |
| `Log` | `1` writes `RacerWindow.log` and `RacerInput.log`, useful when reporting a problem |

## PlayStation controller layout

Made for the game's default controls. Other controllers are not changed.

| Button | In a race | In menus |
|---|---|---|
| R2 / L2 | throttle / brake | |
| Left stick or D-pad | steer and pitch | move |
| X | tap: thrust and boost. **Hold to charge the boost, let go to use it** | confirm |
| Square | slide | |
| Circle | repair | |
| Triangle | brake | back |
| L1 / R1, or right stick | tilt the pod | |
| L3 | special | |
| R3 | look back | |
| Share | change camera | |
| Options | pause | |

The boost meter fills at high speed while the pod's nose is down. Holding X lowers the nose for you;
pushing the left stick forward still works too.

The game's menus ignore the first confirm press after the selection moves up or left. With this layout on,
the add-on sends that one press again if the menu did not react, so a single press of X is enough.

## Known limits

- Connect the controller before starting the game. One that is unplugged mid-game can be plugged back in.
- The add-ons are not digitally signed, so Windows or antivirus software may warn about them. The full source
  is in [`window-fix`](window-fix), and `window-fix\build.cmd <output folder>` builds them with Visual Studio's C++ x86 tools.
- With `-SkipAddOns`, the game switches your main monitor to its own resolution while it runs, and your other
  windows may move. Quit from the game's menu so it switches back. The older `RacerMouseLock.ps1` helper is
  installed in that case, and `Apply.cmd` prints the Steam Launch Options line that starts it.

## Tested on

- Windows 11 (build 26300), NVIDIA GeForce RTX 4070 Ti SUPER (driver 32.0.16.2124), AMD Ryzen 9 9950X with integrated graphics, four monitors.
  Before: crashed about 8 seconds after every launch. After: launched from Steam, ran normally with no crash, at a steady 60 fps and with no monitor changes.
- PlayStation 4 controller over the game's default controls.

If it works or doesn't work for you, please open an issue with your Windows version, GPU, and driver.

## Disclaimer

This is an unofficial fan-made fix. It is not affiliated with, endorsed by, or supported by Lucasfilm,
LucasArts, Disney, Aspyr, or Valve. *Star Wars* and *Episode I Racer* are trademarks of their
respective owners and are used here only to identify the game this script is for.

This repository contains no game code, assets, or files. You need your own copy of the game from Steam.
The patch changes Windows settings and one text config file, and adds its own files to your
installation. It can be undone. Use at your own risk; see [LICENSE](LICENSE).
