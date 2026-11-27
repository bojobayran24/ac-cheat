@echo off
rem Builds ac_cheat.dll and the injector (both 32-bit) with the Visual Studio
rem C++ toolset. Run from anywhere: the script cd's into its own folder.
setlocal
cd /d "%~dp0"

set "OUT=build"
if not exist "%OUT%" mkdir "%OUT%"

set "VSWHERE=C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" set "VSWHERE=C:\Program Files\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
  echo [!] vswhere.exe not found - is Visual Studio installed?
  exit /b 1
)

rem Write vswhere output to a file first: its path contains "(x86)", which
rem breaks the cmd parser when used inline inside a for/if block.
set "VSTMP=%TEMP%\ac_cheat_vs.txt"
"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath > "%VSTMP%" 2>nul
set "VSDIR="
for /f "usebackq delims=" %%i in ("%VSTMP%") do set "VSDIR=%%i"
del "%VSTMP%" >nul 2>nul
if not defined VSDIR (
  echo [!] No Visual Studio install with the x86/x64 C++ tools.
  exit /b 1
)

set "VCVARS=%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat"
if not exist "%VCVARS%" (
  echo [!] vcvarsall.bat missing under "%VSDIR%".
  exit /b 1
)

echo [*] using "%VSDIR%"
call "%VCVARS%" x86 >nul
if errorlevel 1 (
  echo [!] vcvarsall x86 failed
  exit /b 1
)

set "CFLAGS=/nologo /std:c++17 /EHsc /O2 /MT /W3 /D_CRT_SECURE_NO_WARNINGS"

echo [*] compiling %OUT%\ac_cheat.dll (x86)
cl %CFLAGS% /LD /I"src" ^
   src\dllmain.cpp ^
   src\hooks\gl_hook.cpp ^
   src\features\esp.cpp ^
   src\features\aimbot.cpp ^
   src\features\recoil.cpp ^
   src\ui\font.cpp ^
   src\ui\menu.cpp ^
   src\util\log.cpp ^
   /Fo:%OUT%\ ^
   /Fe:%OUT%\ac_cheat.dll ^
   /link opengl32.lib gdi32.lib user32.lib
if errorlevel 1 (
  echo [!] dll build failed
  exit /b 1
)

echo [*] compiling %OUT%\inject.exe (x86)
cl %CFLAGS% /Fo:%OUT%\inject\ /Fe:%OUT%\inject.exe tools\inject.cpp
if errorlevel 1 (
  echo [!] injector build failed
  exit /b 1
)

echo [*] done: %OUT%\ac_cheat.dll %OUT%\inject.exe
