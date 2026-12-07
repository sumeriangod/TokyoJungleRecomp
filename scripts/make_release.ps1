# Tokyo Jungle Recompiled -- release zip for GitHub Releases and RecompLauncher.
#
#   powershell -File scripts\make_release.ps1 -Version v0.1.4
#
# Makes dist\TokyoJungle-Recompiled-<version>-Windows-x64.zip with, at the top:
#   TokyoJungle.exe        the launcher, compiled from tools\launcher\launcher.c; it builds
#                          the game from this commit (TJ_COMMIT), so commit and push first
#   recomplauncher.json    how RecompLauncher sets the game up and starts it
#   LICENSE
# No game data: the game itself is built on the player's PC from their own copy.
param(
    [Parameter(Mandatory = $true)][string]$Version
)
$ErrorActionPreference = 'Stop'
$Repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).ProviderPath
$Dist = Join-Path $Repo 'dist'
$Stage = Join-Path $Dist 'stage'
if (Test-Path $Stage) { Remove-Item -Recurse -Force $Stage }
New-Item -ItemType Directory -Force -Path $Stage | Out-Null

# The launcher downloads its own commit from GitHub: it must be committed and pushed.
$Head = (git -C $Repo rev-parse HEAD).Trim()
if (git -C $Repo status --porcelain --untracked-files=no) { throw 'uncommitted changes: commit them first' }
if (-not $env:GITHUB_ACTIONS -and -not (git -C $Repo branch -r --contains $Head)) { throw "commit $Head is not pushed: push it first" }

# MSVC headers and libraries for clang-cl.
if (-not $env:VCINSTALLDIR) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = if (Test-Path $vswhere) {
        & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    }
    if (-not $vs) { $vs = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\2022\BuildTools" }
    $vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
    if (-not (Test-Path $vcvars)) { throw "vcvars64.bat not found (Visual Studio C++ tools): $vcvars" }
    $env:PATH = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer;$env:PATH"   # vcvars calls vswhere
    cmd /c "`"$vcvars`" >nul && set" | ForEach-Object {
        if ($_ -match '^(.*?)=(.*)$') { Set-Item "env:$($matches[1])" $matches[2] }
    }
}
$clang = (Get-Command clang-cl -ErrorAction SilentlyContinue).Source
if (-not $clang) { $clang = "$env:ProgramFiles\LLVM\bin\clang-cl.exe" }

# Same commands as scripts\tj_build_all.ps1 uses for the launcher.
& (Join-Path (Split-Path $clang) 'llvm-rc.exe') /no-preprocess "/FO$Stage\launcher.res" (Join-Path $Repo 'tools\launcher\launcher.rc')
if ($LASTEXITCODE) { throw "llvm-rc failed ($LASTEXITCODE)" }
& $clang /O2 /nologo /MT /utf-8 -D_CRT_SECURE_NO_WARNINGS "-DTJ_COMMIT=$Head" (Join-Path $Repo 'tools\launcher\launcher.c') `
    "/Fe:$Stage\TokyoJungle.exe" "/Fo:$Stage\launcher.obj" /link "$Stage\launcher.res" /SUBSYSTEM:WINDOWS `
    user32.lib gdi32.lib comctl32.lib dwmapi.lib shell32.lib ole32.lib windowscodecs.lib uuid.lib
if ($LASTEXITCODE) { throw "clang-cl failed ($LASTEXITCODE)" }
Remove-Item (Join-Path $Stage 'launcher.obj'), (Join-Path $Stage 'launcher.res')

foreach ($f in 'recomplauncher.json', 'LICENSE') { Copy-Item (Join-Path $Repo $f) $Stage }
Get-Content -Raw (Join-Path $Stage 'recomplauncher.json') | ConvertFrom-Json | Out-Null   # must parse

$zip = Join-Path $Dist "TokyoJungle-Recompiled-$Version-Windows-x64.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path (Join-Path $Stage '*') -DestinationPath $zip
Remove-Item -Recurse -Force $Stage
Write-Host "Made $zip"
