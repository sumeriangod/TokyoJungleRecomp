@echo off
setlocal
rem ==========================================================================
rem  Tokyo Jungle Recompiled - automatic build
rem
rem  Put this file in a folder together with:
rem    - the extracted game folder (with USRDIR and PARAM.SFO inside)
rem    - its license file: UP9000-NPUA80523_00-TOKYOJUNGLE00001.rap (North America)
rem      or EP9000-NPEA00275_00-00000020120613AR.rap (Europe)
rem  and double-click it. TokyoJungle.exe appears in this folder at the end.
rem
rem  Options (passed on to scripts\tj_build_all.ps1): -Rebuild, -Game <folder>,
rem  -Progress. TJ_NO_PAUSE=1 ends without "pause" (RecompLauncher setup).
rem ==========================================================================
set "ROOT=%~dp0"
set "REPO=https://github.com/sumeriangod/tokyojungle.git"
if defined TJ_REPO set "REPO=%TJ_REPO%"
set "SRC=%ROOT%.build\tokyojungle"

where git >nul 2>nul
if errorlevel 1 (
    echo Installing Git...
    winget install -e --id Git.Git --silent --accept-package-agreements --accept-source-agreements --disable-interactivity
    set "PATH=%PATH%;%ProgramFiles%\Git\cmd"
)

if not exist "%SRC%\.git" (
    echo Downloading the project from %REPO% ...
    git clone -q "%REPO%" "%SRC%" || goto :error
) else (
    echo Updating the project...
    git -C "%SRC%" pull -q --ff-only
    if errorlevel 1 (
        echo.
        echo WARNING: could not download the new version. Building the copy already
        echo here. To download everything again, delete the .build folder.
        echo.
    )
)

powershell -NoProfile -ExecutionPolicy Bypass -File "%SRC%\scripts\tj_build_all.ps1" -Root "%ROOT%." %*
if errorlevel 1 goto :error
echo.
if not defined TJ_NO_PAUSE pause
exit /b 0

:error
echo.
echo The build stopped with an error. See build.log in this folder.
if not defined TJ_NO_PAUSE pause
exit /b 1
