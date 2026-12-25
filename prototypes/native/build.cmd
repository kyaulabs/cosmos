@echo off
setlocal
pushd "%~dp0"
if not defined VSCMD_VER (
  set "PATH=%SystemRoot%\System32;%SystemRoot%;%SystemRoot%\System32\WindowsPowerShell\v1.0"
  for /f "usebackq tokens=*" %%V in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%V\Common7\Tools\VsDevCmd.bat" -host_arch=x64 -arch=x64 -no_logo
)
if not exist build mkdir build
if not exist dist mkdir dist
set "icons="
if /i "%~1"=="compact" set "icons=/d COMPACT_ICON"
rc /nologo %icons% /fo build\cosmos.res src\cosmos.rc || exit /b 1
if /i "%~1"=="test" (
  cl /nologo /std:c++20 /EHsc /GR- /utf-8 /MT /W4 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /Fo:build\ /Fe:build\checks.exe tests\checks.cpp user32.lib || exit /b 1
  build\checks.exe || exit /b 1
  cl /nologo /std:c++20 /EHsc /GR- /utf-8 /MT /W4 /permissive- /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /Fo:build\ /Fe:build\ui.exe tests\ui.cpp build\cosmos.res /link /SUBSYSTEM:CONSOLE d2d1.lib dwrite.lib windowscodecs.lib ole32.lib user32.lib gdi32.lib shell32.lib dwmapi.lib uuid.lib crypt32.lib bcrypt.lib || exit /b 1
  build\ui.exe || exit /b 1
  exit /b 0
)
cl /nologo /std:c++20 /EHsc /GR- /utf-8 /O1 /GL /Gy /Gw /MT /W4 /permissive- /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /Fo:build\ /Fe:dist\COSMOS.exe src\main.cpp build\cosmos.res /link /LTCG /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:src\cosmos.manifest d2d1.lib dwrite.lib windowscodecs.lib ole32.lib user32.lib gdi32.lib shell32.lib dwmapi.lib uuid.lib crypt32.lib bcrypt.lib || exit /b 1
dumpbin /nologo /dependents dist\COSMOS.exe
popd
