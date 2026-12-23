# Episode I Racer (Steam) – unofficial crash, window and controller fix

> **This is a free, unofficial, fan-made fix.** It is not an official patch or update, and it is not made,
> approved or supported by Disney, Lucasfilm, LucasArts, Aspyr, Valve or anyone else involved with the game.
> It contains no game files, and you need your own copy of the game. See [Legal](#legal).

I wanted to play *Star Wars Episode I Racer* on a modern PC and it kept crashing, so this is the fix that got
it working, shared in case it helps someone else. It is for the **Steam** version (app 808910) on Windows,
and everything it does can be undone.

**Contents:** [What it fixes](#what-it-fixes) · [Install](#install) · [Update](#update) · [Undo](#undo) ·
[Controls](#controls) · [Settings](#settings) · [Troubleshooting](#troubleshooting) ·
[How it works](#how-it-works) · [Safety and privacy](#safety-and-privacy) · [Tested on](#tested-on) · [Legal](#legal)

## What it fixes

| Problem | With the fix |
|---|---|
| The monitors flicker, then the game closes a few seconds after launch | Starts normally. Two separate causes are fixed, see [How it works](#how-it-works) |
| The game changes the monitor's resolution, and other monitors and windows get shuffled around | Fills the screen, or runs in a window, at your normal desktop resolution |
| The mouse slips onto another monitor, and a click there takes you out of the race | The mouse stays in the game until you press Alt+Tab or the Windows key |
| The sky sometimes flashes flat turquoise. Reported on one icy winter track | The bare background color is replaced with the track's own haze color |
| PlayStation controller buttons are mixed up or missing | A full racing layout, see [Controls](#playstation-controller) |
| The pod keeps leaning to one side after a controller disconnects | A missing controller counts as "nothing pressed", and works again when it is reconnected |
| A controller's confirm button is ignored after moving up or left in a menu | One press is enough (PlayStation layout) |
| Uneven speed | A steady limit of 60 frames per second |

It also moves the race display (position, lap and times) to the top edge of the screen. That is a matter of
taste, and one setting turns it off.

It does not add content, change the tracks or the racing, unlock anything, or remove any copy protection.

## Install

**You need:** Windows, the game installed through Steam, and an account that can approve administrator prompts.

1. Open the [latest release](../../releases/latest) and, under **Assets**, download the ZIP whose name starts with
   `episode1-racer-fan-fix`.
2. Right-click the downloaded ZIP and choose **Extract All**. Do not run anything from inside the ZIP.
3. Exit the game if it is running.
4. In the extracted folder, double-click **`Apply.cmd`**.
5. Accept the administrator prompt. It is needed to change the game's settings, which Windows stores for all
   users, and to remove a compatibility database.
6. Read the result. Each step prints `[ok]`. Press Enter to close the window.
7. If you use a controller, connect it now, **before** starting the game.
8. Start the game from Steam as usual.

The game's folder is found through your Steam libraries. If it is not found, see [Troubleshooting](#troubleshooting).

You can delete the downloaded folder afterward, but you need it (or a new download) to undo the fix.

## Update

Download the ZIP from the [latest release](../../releases/latest), extract it, exit the game and run the new `Apply.cmd`. Your `RacerWindow.ini` settings
and the original backup are kept.

If you used the first version of this fix and pasted a line into the game's Steam **Launch Options** for the
mouse lock, clear that box. It is no longer needed.

## Undo

Exit the game and double-click **`Revert.cmd`**. It restores the settings that were backed up and removes the
files this fix added, including its settings file. Saved games are not touched.

If the game crashed before the fix, it will probably crash again after undoing it. Undo the fix **before**
uninstalling the game, so nothing is left behind.

## Controls

### PlayStation controller

This layout is for a PS4 controller (DualShock 4), used directly, with the game's **default** controls.

| Button | In a race | In menus |
|---|---|---|
| **R2** | Accelerate | |
| **L2** | Brake | |
| **Left stick** or **D-pad** | Steer, and tip the nose down (up/forward) or up (down/back) | Move |
| **X** | Tap: thrust and boost. **Hold: charge the boost. Let go: use it** | Confirm |
| **Square** | Slide | |
| **Circle** | Repair | |
| **Triangle** | Brake | Back |
| **L1** / **R1**, or **right stick** left/right | Tilt the pod onto its side | |
| **L3** (press the left stick) | Special | |
| **R3** (press the right stick) | Look back | |
| **Share** | Change camera | |
| **Options** | Pause | |

**How to boost:** get up to high speed with R2, hold **X** until the boost meter is full, then let go. In this
game the meter fills while the pod's nose is held down at high speed. Holding X does that for you, so your left
thumb only has to steer. Pushing the left stick forward still works too.

**Good to know**

- Other controllers are not remapped, and the game treats them as it always did.
- PS5 and other Sony controllers get the same layout, but have not been tested.
- If you changed the joystick controls inside the game, the table above may not match. Reset them to the defaults.
- To turn the layout off, set `PlayStationLayout=0` in the [settings](#settings).

### Keyboard

These are the game's own defaults. The fix does not change them.

| Key | Action | Key | Action |
|---|---|---|---|
| **W** or **Enter** | Accelerate | **R** | Repair |
| **S** | Brake | **E** or **Right Ctrl** | Special |
| **Left / Right arrow** | Steer | **Q** or **Tab** | Look back |
| **Up / Down arrow** | Nose down / up | **~** or **Left Ctrl** | Change camera |
| **A / D** | Tilt left / right | **Esc** | Pause |
| **Left Shift** | Boost | **Space** | Slide |

To charge the boost, hold **Up** at high speed until the meter is full, then press **Left Shift**.

## Settings

Open `RacerWindow.ini` in the game folder with Notepad. (In Steam: right-click the game → **Manage** → **Browse
local files**.) Changes take effect the next time the game starts.

| Setting | Default | Meaning |
|---|---|---|
| `Mode` | `fullscreen` | `fullscreen` fills the main screen without changing its resolution. `window` uses a normal window with a border |
| `HudAtTop` | `1` | `1` moves the race display to the top edge. `0` leaves it where the game puts it |
| `LockMouse` | `1` | `1` keeps the mouse in the game while you are playing. `0` lets it leave |
| `MaxFps` | `60` | Frame limit. `0` turns it off. Only 60 has been tested |
| `SkyFix` | `1` | `1` replaces the turquoise background. `0` leaves it |
| `PlayStationLayout` | `1` | `1` uses the layout above for Sony controllers. `0` leaves them as Windows reports them |
| `Log` | `0` | `1` writes `RacerWindow.log` and `RacerInput.log` for [reporting a problem](#reporting-a-problem) |

### Options for the script

Most people only need `Apply.cmd`. In a PowerShell window opened in the extracted folder, you can also use:

```powershell
# play in a window
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1 -WindowMode window

# only fix the settings, without the two add-ons
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1 -SkipAddOns

# say where the game is
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1 -GameDir "D:\Games\Star Wars Episode I Racer"

# undo
powershell -ExecutionPolicy Bypass -File .\RacerCompatPatch.ps1 -Revert
```

If the add-ons are already installed, run `Revert.cmd` before using `-SkipAddOns`; it does not remove them.

`-SkipVsync` and `-SkipGpuPreference` leave out those two steps. `-Width`, `-Height`, `-Fullscreen` and
`-Windowed` change the game's own display settings; only the default, 1280×960, has been tested with the add-ons.

## Troubleshooting

| What you see | What to try |
|---|---|
| "Could not find the game" | Use `-GameDir` with the folder that contains `SWEP1RCR.EXE`, as shown above |
| "The game is running" | Exit the game. If it is stuck, end `SWEP1RCR.EXE` in Task Manager, then try again |
| "…is missing. Extract the whole download" | Extract the full ZIP first, and check whether antivirus software removed a file |
| Windows or antivirus software warns about the files | The add-ons are not digitally signed, so this can happen. If you are not comfortable with them, do not override the warning. You can read and build the [source](window-fix) yourself, or use `-SkipAddOns` |
| "…from another mod is already in the game folder" | Another mod uses the same file name. It is left alone, and the matching part of this fix is not installed |
| It crashes again after a reinstall or a Steam file check | Run `Apply.cmd` again |
| The controller does nothing | Connect it before starting the game, then restart the game |
| A PlayStation controller works, but the buttons do not match the table | Steam or another program may be presenting it to the game as an Xbox controller. In Steam, open the game's **Properties → Controller** and turn Steam Input off, and close tools such as DS4Windows |
| A menu option is not highlighted and X does nothing | The game highlights whatever the mouse pointer is on. Press any direction to select an option again |
| The mouse will not leave the game | That is the mouse lock. Press Alt+Tab, or set `LockMouse=0` |
| The main monitor is stuck at a low resolution | This can happen if the game is force-closed without the add-ons. Set it back in Windows **Settings → System → Display** |

### Reporting a problem

Open an [issue](../../issues) with the version of this fix you downloaded, your Windows version, graphics card and driver, controller, and what happened.
If you can, set `Log=1`, play until it happens again, and attach `RacerWindow.log` and `RacerInput.log` from the
game folder. They are plain text, so you can look through them before posting.

Please **do not** post game files, or ask for or link to copies of the game.

## How it works

### The two crashes

**1. An old compatibility database.** The game folder includes `StarWarsEpisode1Racer.sdb`, a set of Windows
compatibility settings that Steam's first-run step registers. On Windows 11 with a current NVIDIA driver, those
settings (loaded through `AcLayers.dll`) lead to a memory error inside the 32-bit Direct3D 9 driver just as the
game sets up its display. Event Viewer shows `SWEP1RCR.EXE` failing in `ntdll.dll` with `0xc0000005`.

Removing the database once is not enough. Steam looks for an "already ran" marker that is never written for this
game, so it registers the database again at every launch. The script removes the database **and** sets the
marker. This also stops the administrator prompt at every launch.

**2. Devices that are not controllers.** While looking for controllers, Windows' old `dinput.dll` can overrun its
own memory on some USB devices that are not input devices at all, such as a motherboard's lighting controller.
The game then crashes at startup, sometimes only now and then. The `dinput.dll` add-on hides those devices from
the game.

### What the script changes

| Step | Change | When undone |
|---|---|---|
| 1 | Unregisters the bundled compatibility database. The file itself stays where it is | registered again, if it was before |
| 2 | Sets Steam's "already ran" marker for the game | put back as it was |
| 3 | Fills in the game's Windows registry settings, **only if they are missing** (1280×960, windowed) | restored from the backup |
| 4 | Asks Windows to run the game on the high-performance graphics card | restored |
| 5 | Sets `VSYNC=ON` in the game's `video.cfg` settings file | VSYNC put back; other video settings are kept |
| 6 | Adds `d3d9.dll`, `dinput.dll` and `RacerWindow.ini` to the game folder | removed |

The original settings are saved first, in `_compat_backup` inside the game folder.

### The two add-ons

Both are small files written for this project. The game loads them from its own folder, and they pass its requests
on to the normal Windows files of the same name. The game's program file is not changed on disk. While the game
runs, the add-ons change how some of its requests to Windows are handled, in memory only.

- **`d3d9.dll`** (display): window and screen handling, mouse lock and pointer position, frame limit, sky color, race display position.
- **`dinput.dll`** (input): hides the devices that cause the crash, PlayStation layout, lost controllers, Alt+Tab.

The source is in [`window-fix`](window-fix). To build it yourself, install Visual Studio with the C++ x86 tools,
then run this from the extracted folder with an existing output folder:

```
window-fix\build.cmd C:\path\to\output
```

### Files here

| File | Purpose |
|---|---|
| `Apply.cmd`, `Revert.cmd` | Install and undo |
| `RacerCompatPatch.ps1` | The script both of them run |
| `window-fix\` | Source code of the add-ons, with the built files in `bin` |
| `RacerMouseLock.ps1` | Older mouse-lock helper, only installed with `-SkipAddOns` |

Without the add-ons (`-SkipAddOns`), the game changes your main monitor's resolution while it runs, as it
normally does. Quit from its menu so that it changes back.

## Safety and privacy

- Nothing is downloaded, and nothing is sent anywhere. The script and the add-ons do not use the network.
- Administrator rights are used only by the script, for the changes listed above. The game does not run as administrator because of this fix.
- Logging is off unless you turn it on, and the logs stay in your game folder.
- Saved games are not changed. As with any mod, keeping a copy of your `data\player` folder is still a good idea.
- Online play has not been tested.

## Tested on

One PC, so your results may differ:

- Windows 11 (build 26300), NVIDIA GeForce RTX 4070 Ti SUPER (driver 32.0.16.2124), AMD Ryzen 9 9950X, four monitors, main screen 3840×2160
- PS4 controller (DualShock 4) and keyboard

Before the fix, the game crashed about 8 seconds after every launch. With it, the game starts from Steam and has
run through full races without crashing, including Alt+Tab and unplugging the controller during a race.
AMD and Intel graphics cards and Windows 10 have not been tested.

## Legal

**Unofficial.** This is a personal, non-commercial fan project, made to play a game I own. It is not an official
patch, update or product. It is not affiliated with, authorized, sponsored, endorsed or supported by The Walt
Disney Company, Lucasfilm, LucasArts, Aspyr, Valve, Sony, Microsoft, NVIDIA or any other company named here.
Please do not contact them for help with it.

**Trademarks.** *Star Wars*, *Episode I Racer*, Steam, PlayStation, DualShock, Windows, NVIDIA and all other names
belong to their respective owners. They are used only to say which game, software and hardware this fix is for.

**No game content.** This repository contains no code, artwork, sound, music or other files from the game. It does
not provide the game or help anyone get it without paying, and it does not remove or bypass copy protection.
You need your own legally obtained copy.

**Your agreements still apply.** The game and Steam come with their own license terms, and nothing here changes
them or gives you any rights to the game. Those terms may restrict modifying the game or how it is used. Read them,
and decide for yourself whether to use this fix.

**No warranty.** It is provided as is, and you use it at your own risk. See [LICENSE](LICENSE), which covers only
the original code and text in this repository, not the game or anything belonging to others.

**Rights holders.** If you own rights in the game and have a concern about this project, please open an
[issue](../../issues) and it will be looked at promptly.
