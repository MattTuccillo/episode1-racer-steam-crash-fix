@echo off
rem Usage: build.cmd <output folder>. Needs Visual Studio with the C++ x86 tools.
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set VS=%%i
call "%VS%\VC\Auxiliary\Build\vcvars32.bat" >nul
cl /nologo /LD /O2 /MT /W3 /EHsc "/Fo%~1\\" "/Fe%~1\d3d9.dll" "%~dp0d3d9.cpp" user32.lib gdi32.lib winmm.lib /link /DEF:"%~dp0d3d9.def"
cl /nologo /LD /O2 /MT /W3 /EHsc "/Fo%~1\\" "/Fe%~1\dinput.dll" "%~dp0dinput.cpp" hid.lib user32.lib dxguid.lib /link /DEF:"%~dp0dinput.def"
