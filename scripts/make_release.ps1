# Tokyo Jungle Recomp -- release zip for GitHub Releases and RecompLauncher.
#
#   powershell -File scripts\make_release.ps1 -Version v0.2.0 -Zig <dir> -Python <dir> `
#       -Packages <site-packages> -CMake <dir> -Ninja <ninja.exe> -FFmpeg <ffmpeg.exe>
#
# Makes dist\TokyoJungle-Recomp-<version>-Windows-x64.zip with, at the top:
#   TokyoJungle.exe        the launcher (compiled here with zig, TJ_COMMIT = this commit)
#   recomplauncher.json, LICENSE, THIRD-PARTY.txt
#   source\tokyojungle\    this commit (git archive) and COMMIT
#   source\ps3recomp\      ps3recomp at the pinned commit with the patches applied (.tj-patched)
#   tools\zig\             zig with lib\libcxx and lib\libcxxabi: the C/C++ compiler
#   tools\python\          a portable CPython 3.12, requirements.txt's packages in Lib\site-packages
#   tools\cmake\           cmake.exe and its modules
#   tools\ninja.exe        with its license, tools\ninja-COPYING.txt (scripts\ninja-COPYING.txt)
#   tools\ffmpeg.exe       FFmpeg for the movies (RecompLauncher builds install nothing, so the
#                          zip must bring it)
# The launcher builds the game with these (scripts\tj_build_all.ps1 -Bundled): no winget,
# no Git, no Visual Studio. No game data: the game is built from the player's own copy.
# -Test takes the working tree instead of the commit and skips the committed/pushed checks.
param(
    [Parameter(Mandatory = $true)][string]$Version,
    [Parameter(Mandatory = $true)][string]$Zig,       # folder with zig.exe and lib\ (with libcxx)
    [Parameter(Mandatory = $true)][string]$Python,    # folder with python.exe, python312.dll, Lib\
    [Parameter(Mandatory = $true)][string]$Packages,  # a cp312 site-packages with requirements.txt
    [Parameter(Mandatory = $true)][string]$CMake,     # CMake's folder (bin\cmake.exe, share\cmake-*)
    [Parameter(Mandatory = $true)][string]$Ninja,     # ninja.exe
    [Parameter(Mandatory = $true)][string]$FFmpeg,    # ffmpeg.exe (the movies)
    [string]$Ps3recomp = '',                          # a ps3recomp Git clone; default ..\ps3recomp
    [switch]$Test
)
$ErrorActionPreference = 'Stop'
$Repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).ProviderPath
if (-not $Ps3recomp) { $Ps3recomp = Join-Path (Split-Path $Repo) 'ps3recomp' }
$Dist = Join-Path $Repo 'dist'
New-Item -ItemType Directory -Force -Path $Dist | Out-Null
# Staged outside the repository: git apply inside it would patch relative to this project.
$Stage = Join-Path $env:TEMP 'tj-release-stage'
if (Test-Path $Stage) { Remove-Item -Recurse -Force $Stage }
New-Item -ItemType Directory -Force -Path $Stage | Out-Null
function Copy-Tree($from, $to) {
    robocopy $from $to /E /NFL /NDL /NJH /NJS /NP | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "copy failed: $from" }
}

$Head = (git -C $Repo rev-parse HEAD).Trim()
if (-not $Test) {
    if (git -C $Repo status --porcelain --untracked-files=no) { throw 'uncommitted changes: commit them first' }
    if (-not (git -C $Repo branch -r --contains $Head)) { throw "commit $Head is not pushed: push it first" }
}

# --- source\: this project and the patched ps3recomp, read from tj_build_all.ps1 -----------
$build = Get-Content -Raw (Join-Path $Repo 'scripts\tj_build_all.ps1')
$Pinned = [regex]::Match($build, "\`$PinnedRecomp = '([0-9a-f]{40})'").Groups[1].Value
$Patches = [regex]::Matches([regex]::Match($build, '(?s)\$Patches = @\((.*?)\)').Groups[1].Value, "'([^']+)'") |
    ForEach-Object { $_.Groups[1].Value }
if (-not $Pinned -or -not $Patches) { throw 'could not read $PinnedRecomp / $Patches from tj_build_all.ps1' }
$Src = Join-Path $Stage 'source\tokyojungle'
New-Item -ItemType Directory -Force -Path $Src | Out-Null
$tar = Join-Path $Dist 'src.tar'
if ($Test) {
    # The working tree's tracked and new (not ignored) files.
    git -C $Repo ls-files -co --exclude-standard | ForEach-Object {
        $f = Join-Path $Repo $_
        if (Test-Path -LiteralPath $f -PathType Leaf) {
            $d = Join-Path $Src $_
            New-Item -ItemType Directory -Force -Path (Split-Path $d) | Out-Null
            Copy-Item -LiteralPath $f -Destination $d
        }
    }
} else {
    git -C $Repo archive --format=tar -o $tar $Head
    tar -xf $tar -C $Src
}
Set-Content -LiteralPath (Join-Path $Src 'COMMIT') -Value $Head -Encoding ASCII
$Rc = Join-Path $Stage 'source\ps3recomp'
New-Item -ItemType Directory -Force -Path $Rc | Out-Null
git -C $Ps3recomp -c core.autocrlf=false archive --format=tar -o $tar $Pinned   # LF, like the patches
if ($LASTEXITCODE) { throw "ps3recomp $Pinned not found in $Ps3recomp" }
tar -xf $tar -C $Rc
Remove-Item $tar
foreach ($p in $Patches) {
    git -C $Rc apply --whitespace=nowarn (Join-Path $Src "patches\ps3recomp\$p")
    if ($LASTEXITCODE) { throw "patch $p does not apply" }
}
($Patches | ForEach-Object { (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $Src "patches\ps3recomp\$_")).Hash }) -join ' ' |
    Set-Content -LiteralPath (Join-Path $Rc '.tj-patched') -Encoding ASCII

# --- tools\ -----------------------------------------------------------------------------------
$T = Join-Path $Stage 'tools'
Copy-Tree $Zig (Join-Path $T 'zig')
if (-not (Test-Path (Join-Path $T 'zig\lib\libcxx\include\cstdio'))) { throw "$Zig has no lib\libcxx (C++ headers)" }
Copy-Tree $Python (Join-Path $T 'python')
Copy-Tree $Packages (Join-Path $T 'python\Lib\site-packages')
foreach ($m in 'Crypto', 'capstone', 'construct', 'tabulate', 'tqdm') {
    if (-not (Test-Path (Join-Path $T "python\Lib\site-packages\$m"))) { throw "$Packages has no $m" }
}
New-Item -ItemType Directory -Force -Path (Join-Path $T 'cmake\bin') | Out-Null
Copy-Item (Join-Path $CMake 'bin\cmake.exe') (Join-Path $T 'cmake\bin')
Get-ChildItem (Join-Path $CMake 'share') -Directory -Filter 'cmake-*' | ForEach-Object { Copy-Tree $_.FullName (Join-Path $T "cmake\share\$($_.Name)") }
Get-ChildItem (Join-Path $CMake 'doc') -Recurse -Filter 'Copyright.txt' | Select-Object -First 1 |
    ForEach-Object { Copy-Item $_.FullName (Join-Path $T 'cmake\Copyright.txt') }
Copy-Item $Ninja (Join-Path $T 'ninja.exe')
Copy-Item (Join-Path $PSScriptRoot 'ninja-COPYING.txt') $T    # Apache-2.0 asks for a copy of the license
if ($FFmpeg) { Copy-Item $FFmpeg (Join-Path $T 'ffmpeg.exe') }

# --- the launcher (same command as tj_build_all.ps1 -Bundled) ----------------------------------
$env:ZIG_GLOBAL_CACHE_DIR = Join-Path $Dist 'zig-cache'; $env:ZIG_LOCAL_CACHE_DIR = $env:ZIG_GLOBAL_CACHE_DIR
& (Join-Path $Zig 'zig.exe') cc -target x86_64-windows-gnu -O2 -municode '-Wl,--subsystem,windows' "-DTJ_COMMIT=$Head" `
    (Join-Path $Src 'tools\launcher\launcher.c') (Join-Path $Src 'tools\launcher\launcher.rc') `
    -luser32 -lgdi32 -lcomctl32 -ldwmapi -lshell32 -lole32 -lwindowscodecs -luuid -o (Join-Path $Stage 'TokyoJungle.exe')
if ($LASTEXITCODE) { throw "zig cc (launcher) failed ($LASTEXITCODE)" }
Remove-Item (Join-Path $Stage 'TokyoJungle.pdb') -ErrorAction SilentlyContinue   # zig's debug info

foreach ($f in 'recomplauncher.json', 'LICENSE') { Copy-Item (Join-Path $Src $f) $Stage }
Get-Content -Raw (Join-Path $Stage 'recomplauncher.json') | ConvertFrom-Json | Out-Null   # must parse
@"
Tokyo Jungle Recomp $Version -- third-party software in this zip
https://github.com/sumeriangod/TokyoJungleRecomp (MIT, see LICENSE)

source\ps3recomp   ps3recomp, MIT (source\ps3recomp\LICENSE), github.com/sp00nznet/ps3recomp,
                   with this project's patches (source\tokyojungle\patches\ps3recomp)
source\tokyojungle\third_party\smaa
                   SMAA by Jorge Jimenez et al., MIT (third_party\smaa\LICENSE.txt),
                   github.com/iryoku/smaa
tools\zig          Zig, MIT (tools\zig\LICENSE), ziglang.org; contains LLVM/Clang, libc++ and
                   libc++abi (Apache-2.0 with LLVM exception) and mingw-w64 (tools\zig\lib\libc\mingw)
tools\python       CPython 3.12, PSF License (tools\python\LICENSE.txt), python.org; packages in
                   Lib\site-packages with their licenses in *.dist-info: capstone (BSD-3-Clause),
                   pycryptodome (BSD-2-Clause / public domain), construct (MIT), tabulate (MIT),
                   tqdm (MPL-2.0 and MIT), colorama (BSD-3-Clause)
tools\cmake        CMake, BSD-3-Clause (tools\cmake\Copyright.txt), cmake.org
tools\ninja.exe    Ninja, Apache-2.0 (tools\ninja-COPYING.txt), ninja-build.org
$(if ($FFmpeg) { "tools\ffmpeg.exe   FFmpeg, GPL (gyan.dev build), source at ffmpeg.org and github.com/GyanD/codexffmpeg" })
"@ | Set-Content -LiteralPath (Join-Path $Stage 'THIRD-PARTY.txt') -Encoding ASCII

$zip = Join-Path $Dist "TokyoJungle-Recomp-$Version-Windows-x64.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
$top = (Get-ChildItem -LiteralPath $Stage).Name   # Windows' tar doesn't expand *
tar -a -c -f $zip -C $Stage @top                  # it writes zip; much faster than Compress-Archive
if ($LASTEXITCODE) { throw "zip failed ($LASTEXITCODE)" }
Remove-Item -Recurse -Force $Stage
Write-Host "Made $zip ($([int]((Get-Item $zip).Length / 1MB)) MB)"
