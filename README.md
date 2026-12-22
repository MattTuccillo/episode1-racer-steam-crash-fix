# Episode I Racer (Steam) – startup crash fix

A small, reversible PowerShell script that fixes the **Steam** release of *Star Wars Episode I Racer*
(app 808910) crashing on launch on modern Windows. It also makes the game run more smoothly.

**The symptom:** you launch the game, every monitor flickers or goes "wonky" for a moment, and then the
game closes. Windows Event Viewer shows `SWEP1RCR.EXE` failing in `ntdll.dll` with exception `0xc0000005`.

## The cause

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

## What the script does

| Step | Change | Undo |
|---|---|---|
| 1 | Uninstalls the bundled `StarWarsEpisode1Racer.sdb` shim (the crash fix) | `-Revert` re-installs it if it was installed before |
| 1b | Sets Steam's "setup already ran" marker for the game, so Steam stops re-installing the shim on every launch | marker put back as it was |
| 2 | Fills in the game's registry settings **only if they are missing**: 1280×960 in the game's windowed setting by default (see [the note on screen resolution](#heads-up-the-game-changes-your-main-monitors-resolution-while-it-runs)) | restored from backup |
| 3 | Sets the game to use the high-performance GPU (helps PCs with both integrated and dedicated graphics). Skip with `-SkipGpuPreference` | restored from backup |
| 4 | Turns `VSYNC=ON` in `data\config\current\video.cfg` for smoother frame pacing. Skip with `-SkipVsync` | VSYNC put back; your other video settings are kept |
| 5 | Copies the optional mouse-lock helper (`RacerMouseLock.ps1`) into the game folder (see below) | file removed |

Nothing is downloaded and no game files are replaced or redistributed. Before any change, the original
settings are backed up to `<game folder>\_compat_backup`.

## Usage

1. Download this repository (green **Code** button → **Download ZIP**) and extract it.
2. Double-click **`Apply.cmd`**. Windows asks for administrator rights, which the script needs to change
   the game's settings for all users and to remove the compatibility database.
3. Launch the game from Steam.

To undo everything, double-click **`Revert.cmd`**.

From PowerShell, with options:

```powershell
# default: fix the crash, windowed mode
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1

# bigger window
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1 -Windowed -Width 1920 -Height 1440

# fullscreen
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1 -Fullscreen -Width 2560 -Height 1440

# game installed somewhere the script can't find
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1 -GameDir "D:\Games\Star Wars Episode I Racer"

# undo
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1 -Revert
```

The script finds the game through your Steam library folders automatically.

> If the crash ever comes back (for example after uninstalling and reinstalling the game), just run
> `Apply.cmd` again.

## Heads-up: the game changes your main monitor's resolution while it runs

Even in its windowed setting, the game switches your **main monitor** to the game's resolution
(1280×960 by default) while it is running. The window fills that screen, and your other monitors may
flicker or rearrange for a moment. This is how the game itself behaves; the patch does not cause it or
prevent it.

The game switches your monitor back when you **exit it normally** (Quit from the main menu, or closing
its window). If the game is force-closed instead, for example from Task Manager or because it crashed,
your main monitor can be left at the lower resolution. To fix that, start the game and exit it
normally, or set the resolution back in Windows **Settings → System → Display**.

## Optional: keep the mouse inside the window

With more than one monitor, a stray click on another monitor takes focus away from the game, even mid-race.
The game has no setting for this, so the helper `RacerMouseLock.ps1` keeps the mouse pointer inside
the game window whenever the game is the active window. **Alt+Tab** or the **Windows key** still let
you switch away, and the mouse is released at once. The helper closes itself when the game exits.

To turn it on, open the game's **Properties → General → Launch Options** in Steam and paste the line
that `Apply.cmd` prints at the end. It looks like this:

```
powershell -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "C:\Program Files (x86)\Steam\steamapps\common\Star Wars Episode I Racer\RacerMouseLock.ps1" %command%
```

To turn it off, clear the Launch Options box.

## Tested on

- Windows 11 (build 26300), NVIDIA GeForce RTX 4070 Ti SUPER (driver 32.0.16.2124), AMD Ryzen 9 9950X with integrated graphics, four monitors.
  Before: crashed about 8 seconds after every launch. After: launched from Steam, ran normally with no crash.

If it works or doesn't work for you, please open an issue with your Windows version, GPU, and driver.

## Disclaimer

This is an unofficial fan-made fix. It is not affiliated with, endorsed by, or supported by Lucasfilm,
LucasArts, Disney, Aspyr, or Valve. *Star Wars* and *Episode I Racer* are trademarks of their
respective owners and are used here only to identify the game this script is for.

This repository contains no game code, assets, or files. You need your own copy of the game from Steam.
The script only changes Windows settings and one text config file in your own installation, and it can
be undone. Use at your own risk; see [LICENSE](LICENSE).
