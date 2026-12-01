@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0RacerCompatPatch.ps1" -Revert %*
