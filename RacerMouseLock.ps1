<#
.SYNOPSIS
  Keeps the mouse inside the Episode I Racer window while it has focus, so a stray click on
  another monitor can't pull focus away mid-race. Alt+Tab / the Windows key release it.

.DESCRIPTION
  Unofficial fan-made fix. Not affiliated with or endorsed by the game's owners. See README.md and LICENSE.

  Use it as a Steam launch option (game > Properties > Launch Options):
     powershell -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "<path>\RacerMouseLock.ps1" %command%
  Steam then starts the game through this script. With no arguments it waits for an
  already-starting game instead. It exits when the game exits.
#>
param([Parameter(ValueFromRemainingArguments = $true)][string[]]$GameCommand)

Add-Type @'
using System; using System.Runtime.InteropServices;
public static class MouseLock {
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern bool IsIconic(IntPtr h);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr h, ref POINT p);
    [DllImport("user32.dll")] static extern bool ClipCursor(ref RECT r);
    [DllImport("user32.dll", EntryPoint = "ClipCursor")] static extern bool ClipCursorNull(IntPtr p);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] static extern bool SetProcessDpiAwarenessContext(IntPtr c);

    // Work in physical pixels so the rectangle is right on scaled (e.g. 200%) displays.
    public static void Init() { SetProcessDpiAwarenessContext(new IntPtr(-4)); }

    // Clips to the foreground window if it belongs to pid; otherwise releases. Returns true if clipped.
    public static bool Update(int pid) {
        IntPtr fg = GetForegroundWindow(); uint owner;
        GetWindowThreadProcessId(fg, out owner);
        RECT c;
        if (fg != IntPtr.Zero && owner == (uint)pid && !IsIconic(fg) && GetClientRect(fg, out c) && c.Right > 0 && c.Bottom > 0) {
            POINT tl = new POINT(); ClientToScreen(fg, ref tl);
            RECT r; r.Left = tl.X; r.Top = tl.Y; r.Right = tl.X + c.Right; r.Bottom = tl.Y + c.Bottom;
            ClipCursor(ref r); return true;
        }
        return false;
    }
    public static void Release() { ClipCursorNull(IntPtr.Zero); }
}
'@
[MouseLock]::Init()

if ($GameCommand) {
    $exe = $GameCommand[0]
    $rest = @($GameCommand | Select-Object -Skip 1)
    $spArgs = @{ FilePath = $exe; WorkingDirectory = (Split-Path $exe) }
    if ($rest.Count) { $spArgs.ArgumentList = $rest }
    Start-Process @spArgs
}

# Wait for the game (Steam may take a moment).
$game = $null
for ($i = 0; $i -lt 120 -and -not $game; $i++) {
    $game = Get-Process SWEP1RCR -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $game) { Start-Sleep -Milliseconds 500 }
}
if (-not $game) { return }

$clipped = $false
try {
    while (-not $game.HasExited) {
        # Re-apply every tick: Windows drops the clip on focus changes and window moves.
        $now = [MouseLock]::Update($game.Id)
        if ($clipped -and -not $now) { [MouseLock]::Release() }
        $clipped = $now
        Start-Sleep -Milliseconds 100
    }
} finally {
    [MouseLock]::Release()
}
