<#
.SYNOPSIS
  Startup-crash / compatibility fix for the Steam release of Star Wars Episode I Racer (app 808910).

.DESCRIPTION
  1. Uninstalls the bundled compatibility shim (StarWarsEpisode1Racer.sdb) that Steam's
     Install.bat registers. On current Windows 10/11 + NVIDIA drivers its shims cause an
     access violation inside the NVIDIA D3D9 driver while the game creates its device:
     screens flicker, then the game closes. Steam re-runs Install.bat on every launch because
     it never records that the step ran, so the script also sets that "already ran" marker.
  2. Fills in the game's registry settings if they are missing (1280x960, windowed setting, by
     default). Existing values are left alone unless you pass -Width/-Height/-Fullscreen/-Windowed.
     Note: the game itself switches the main monitor to its resolution while it runs, even in
     its windowed setting, and switches it back when it exits normally.
  3. Asks Windows to run the game on the high-performance GPU (helps hybrid iGPU + dGPU PCs).
  4. Turns VSYNC on in the game's video.cfg (smooth frame pacing, stable physics).
  5. Copies RacerMouseLock.ps1 into the game folder: an optional helper, started from Steam's
     Launch Options, that keeps the mouse inside the game window while it has focus.

  Nothing is downloaded and no game files are replaced. Everything is backed up first to
  "<game folder>\_compat_backup" and can be undone with -Revert.

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File RacerCompatPatch.ps1
.EXAMPLE
  powershell -ExecutionPolicy Bypass -File RacerCompatPatch.ps1 -Fullscreen -Width 2560 -Height 1440
.EXAMPLE
  powershell -ExecutionPolicy Bypass -File RacerCompatPatch.ps1 -Revert
#>
param(
    [switch]$Revert,
    [switch]$Fullscreen,          # the game's fullscreen setting
    [switch]$Windowed,
    [int]$Width,
    [int]$Height,
    [switch]$SkipGpuPreference,
    [switch]$SkipVsync,
    [switch]$NoPause,
    [string]$GameDir
)
$ErrorActionPreference = 'Stop'
$AppId = '808910'

function Find-GameDir {
    $steam = (Get-ItemProperty 'HKCU:\Software\Valve\Steam' -ErrorAction SilentlyContinue).SteamPath
    if (-not $steam) { return $null }
    $libs = @($steam)
    $vdf = Join-Path $steam 'steamapps\libraryfolders.vdf'
    if (Test-Path $vdf) {
        $libs += Select-String -Path $vdf -Pattern '"path"\s+"([^"]+)"' |
                 ForEach-Object { $_.Matches[0].Groups[1].Value -replace '\\\\', '\' }
    }
    foreach ($lib in $libs | Select-Object -Unique) {
        $acf = Join-Path $lib "steamapps\appmanifest_$AppId.acf"
        if (Test-Path $acf) {
            $dir = (Select-String -Path $acf -Pattern '"installdir"\s+"([^"]+)"').Matches[0].Groups[1].Value
            $full = Join-Path $lib "steamapps\common\$dir"
            if (Test-Path (Join-Path $full 'SWEP1RCR.EXE')) { return $full }
        }
    }
    return $null
}

if (-not $GameDir) { $GameDir = Find-GameDir }
if (-not $GameDir -or -not (Test-Path (Join-Path $GameDir 'SWEP1RCR.EXE'))) {
    throw 'Could not find the game. Pass its folder with -GameDir "<path to Star Wars Episode I Racer>".'
}
$GameDir = (Resolve-Path $GameDir).Path

# --- self-elevate (HKLM settings and shim removal need admin) ---
$admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
          [Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $admin) {
    $argList = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$PSCommandPath`"", '-GameDir', "`"$GameDir`"")
    foreach ($s in 'Revert','Fullscreen','Windowed','SkipGpuPreference','SkipVsync','NoPause') {
        if ((Get-Variable $s -ValueOnly).IsPresent) { $argList += "-$s" }
    }
    if ($Width)  { $argList += '-Width',  $Width }
    if ($Height) { $argList += '-Height', $Height }
    Start-Process powershell.exe -Verb RunAs -ArgumentList $argList -Wait
    return
}

$exe      = Join-Path $GameDir 'SWEP1RCR.EXE'
$sdb      = Join-Path $GameDir 'StarWarsEpisode1Racer.sdb'
$videoCfg = Join-Path $GameDir 'data\config\current\video.cfg'
$backup   = Join-Path $GameDir '_compat_backup'
$regKey   = 'HKLM\SOFTWARE\lucasarts entertainment company llc\Star Wars: Episode I Racer\v1.0'
$regPs    = 'HKLM:\SOFTWARE\WOW6432Node\lucasarts entertainment company llc\Star Wars: Episode I Racer\v1.0'
$gpuKey   = 'HKCU:\Software\Microsoft\DirectX\UserGpuPreferences'
$steamRunKey = "HKLM\Software\Valve\Steam\Apps\$AppId"   # the game's installscript "HasRunKey"
$lockDst  = Join-Path $GameDir 'RacerMouseLock.ps1'

function Done { if (-not $NoPause) { Write-Host ''; Read-Host 'Done. Press Enter to close' | Out-Null } }
function Test-SdbInstalled {
    # sdbinst registers each exe a custom database applies to under AppCompatFlags\Custom\<exe>
    Test-Path 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Custom\SWEP1RCR.EXE'
}

Write-Host "Game folder: $GameDir"

if ($Revert) {
    if (-not (Test-Path $backup)) { Write-Host 'No backup found - nothing to revert.'; Done; return }

    & reg.exe delete $regKey /f /reg:32 2>$null | Out-Null
    & reg.exe import (Join-Path $backup 'racer_registry.reg') /reg:32 2>$null | Out-Null
    Write-Host '[ok] Game registry restored'

    & reg.exe delete $steamRunKey /v SetUpCompability /f /reg:32 2>$null | Out-Null
    Write-Host '[ok] Steam first-run marker removed'

    if ((Get-Content (Join-Path $backup 'sdb_was_installed.txt') -ErrorAction SilentlyContinue) -eq 'True') {
        & sdbinst.exe -q $sdb
        Write-Host '[ok] Bundled compatibility shim re-installed (as it was before)'
    }

    $oldGpu = Get-Content (Join-Path $backup 'gpu_pref.txt') -ErrorAction SilentlyContinue
    if ($oldGpu) { Set-ItemProperty $gpuKey -Name $exe -Value $oldGpu }
    else         { Remove-ItemProperty $gpuKey -Name $exe -ErrorAction SilentlyContinue }
    Write-Host '[ok] GPU preference restored'

    if (Test-Path (Join-Path $backup 'video.cfg')) { Copy-Item (Join-Path $backup 'video.cfg') $videoCfg -Force }
    Write-Host '[ok] video.cfg restored'

    if (Test-Path $lockDst) {
        Remove-Item $lockDst -Force
        Write-Host '[ok] Mouse-lock helper removed. Clear the game''s Steam Launch Options if you set them.'
    }

    Remove-Item $backup -Recurse -Force
    Done; return
}

# --- backups (first run only, so re-running never overwrites the originals) ---
if (-not (Test-Path $backup)) {
    New-Item -ItemType Directory $backup | Out-Null
    & reg.exe export $regKey (Join-Path $backup 'racer_registry.reg') /y /reg:32 2>$null | Out-Null
    if (Test-Path $videoCfg) { Copy-Item $videoCfg (Join-Path $backup 'video.cfg') }
    $cur = (Get-ItemProperty $gpuKey -Name $exe -ErrorAction SilentlyContinue).$exe
    Set-Content (Join-Path $backup 'gpu_pref.txt') ([string]$cur)
    Set-Content (Join-Path $backup 'sdb_was_installed.txt') ([string](Test-SdbInstalled))
    Write-Host "[ok] Backup saved to $backup"
}

# 1. remove the crashing shim
if (Test-SdbInstalled) {
    & sdbinst.exe -q -u $sdb
    Write-Host '[ok] Removed the bundled compatibility shim (the startup-crash cause)'
} else {
    Write-Host '[ok] Bundled compatibility shim is not installed'
}

# 1b. stop Steam from re-registering it. Steam runs Install.bat (which calls SDBInst) on
#     every launch until it finds its "already ran" marker, which it never writes for this game.
& reg.exe add $steamRunKey /v SetUpCompability /t REG_DWORD /d 1 /f /reg:32 | Out-Null
Write-Host '[ok] Steam told the first-run setup is done (it will stop re-installing the shim)'

# 2. registry settings
& reg.exe add $regKey /f /reg:32 | Out-Null
$existing = Get-ItemProperty $regPs -ErrorAction SilentlyContinue
function Set-Val($name, $type, $value, [bool]$force) {
    if ($force -or $null -eq $existing.$name) {
        & reg.exe add $regKey /v $name /t $type /d "$value" /f /reg:32 | Out-Null
    }
}
Set-Val 'Display Width'  REG_DWORD $(if ($Width)  { $Width }  else { 1280 }) ([bool]$Width)
Set-Val 'Display Height' REG_DWORD $(if ($Height) { $Height } else { 960 })  ([bool]$Height)
Set-Val 'FullScreen'     REG_DWORD $(if ($Fullscreen) { 1 } else { 0 }) ($Fullscreen -or $Windowed)
Set-Val 'Display'        REG_SZ    'Primary Display Driver' $false
Set-Val '3D Device'      REG_SZ    'Direct3D HAL' $false
Set-Val 'Fix Flicker'    REG_DWORD 0 $false
Set-Val 'Install Path'   REG_SZ    $GameDir $false
Set-Val 'Source Path'    REG_SZ    $GameDir $false
Set-Val 'CD Path'        REG_SZ    '.' $false
Set-Val 'executable'     REG_SZ    $exe $false
$now = Get-ItemProperty $regPs
$mode = if ($now.FullScreen) { 'fullscreen' } else { 'windowed' }
Write-Host "[ok] Game settings: $($now.'Display Width')x$($now.'Display Height'), $mode"

# 3. high-performance GPU
if (-not $SkipGpuPreference) {
    if (-not (Test-Path $gpuKey)) { New-Item $gpuKey -Force | Out-Null }
    Set-ItemProperty $gpuKey -Name $exe -Value 'GpuPreference=2;'
    Write-Host '[ok] Game set to use the high-performance GPU'
}

# 4. VSYNC on
if (-not $SkipVsync -and (Test-Path $videoCfg)) {
    $cfg = [IO.File]::ReadAllText($videoCfg)
    if ($cfg -match 'VSYNC=OFF') {
        [IO.File]::WriteAllText($videoCfg, ($cfg -replace 'VSYNC=OFF', 'VSYNC=ON '))
    }
    Write-Host '[ok] VSYNC on'
}

# 5. optional mouse lock helper (keeps the cursor inside the game window while it has focus)
$lockSrc = Join-Path $PSScriptRoot 'RacerMouseLock.ps1'
if (Test-Path $lockSrc) {
    Copy-Item $lockSrc $lockDst -Force
    Write-Host '[ok] Mouse-lock helper copied to the game folder. To use it, set this as the'
    Write-Host '     game''s Steam Launch Options (Properties > General > Launch Options):'
    Write-Host ''
    Write-Host "     powershell -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File `"$lockDst`" %command%" -ForegroundColor Cyan
}

Write-Host ''
Write-Host 'If the crash ever comes back (e.g. after reinstalling the game), run this again.'
Done
