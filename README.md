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

With that database uninstalled, the game starts and runs normally. That database also makes the game
ask for administrator rights on every launch; that stops too.

## What the script does

| Step | Change | Undo |
|---|---|---|
| 1 | Uninstalls the bundled `StarWarsEpisode1Racer.sdb` shim (the crash fix) | `-Revert` re-installs it if it was installed before |
| 2 | Fills in the game's registry settings **only if they are missing**: windowed 1280×960 by default, so your desktop resolution and monitor layout are never changed | restored from backup |
| 3 | Sets the game to use the high-performance GPU (helps PCs with both integrated and dedicated graphics). Skip with `-SkipGpuPreference` | restored from backup |
| 4 | Turns `VSYNC=ON` in `data\config\current\video.cfg` for smoother frame pacing. Skip with `-SkipVsync` | restored from backup |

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

# fullscreen at your monitor's native resolution, so the desktop doesn't change mode
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1 -Fullscreen -Width 2560 -Height 1440

# game installed somewhere the script can't find
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1 -GameDir "D:\Games\Star Wars Episode I Racer"

# undo
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1 -Revert
```

The script finds the game through your Steam library folders automatically.

> If Steam reinstalls or verifies the game, it may register the compatibility database again.
> Just run `Apply.cmd` again.

## Tested on

- Windows 11 (build 26300), NVIDIA GeForce RTX 4070 Ti SUPER (driver 32.0.16.2124), AMD Ryzen 9 9950X with integrated graphics, four monitors.

If it works or doesn't work for you, please open an issue with your Windows version, GPU, and driver.

## Disclaimer

This is an unofficial fan-made fix. It is not affiliated with, endorsed by, or supported by Lucasfilm,
LucasArts, Disney, Aspyr, or Valve. *Star Wars* and *Episode I Racer* are trademarks of their
respective owners and are used here only to identify the game this script is for.

This repository contains no game code, assets, or files. You need your own copy of the game from Steam.
The script only changes Windows settings and one text config file in your own installation, and it can
be undone. Use at your own risk; see [LICENSE](LICENSE).
