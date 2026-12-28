@echo off
rem Builds the four plugins into build\ with Visual Studio 2022 (C++ x64 tools).
setlocal
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -version [17.0^,18.0^) -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS echo Visual Studio C++ tools not found & exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
call :one native c++17 || exit /b 1
call :one root c++20 || exit /b 1
call :one owned c++20 || exit /b 1
call :one ammo c++20 || exit /b 1
copy /y config\*.ini build\ >nul
echo Done: build\
exit /b 0

:one
cl /nologo /std:%2 /W4 /WX /O2 /EHsc /MT /LD /utf-8 /Isdk src\coil_shocker_%1.cpp /Fo:build\%1.obj /Fe:build\coil-shocker-%1.asi /link /NOLOGO
exit /b %errorlevel%
