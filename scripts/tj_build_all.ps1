# Tokyo Jungle Recomp -- full automatic build. TokyoJungle.exe (the launcher) downloads
# this repository at its own commit into .build\tokyojungle and runs this script from there.
#
# Needs only, in -Root:
#   * the extracted game folder (any name; it must contain USRDIR\EBOOT.BIN and PARAM.SFO),
#     North American NPUA80523 or European NPEA00275, v1.00
#   * its license file (UP9000-NPUA80523_00-TOKYOJUNGLE00001.rap or
#     EP9000-NPEA00275_00-00000020120613AR.rap)
# Produces, in -Root:
#   * TokyoJungle.exe        launcher (resolution / full screen screen)
#   * engine\                recompiled game, ffmpeg.exe, decrypted EBOOT.ELF, version.txt
#                            (the commit it was built from: the launcher rebuilds on a new one)
#   * launcher.ini           points the launcher at the game folder
# Work files go to -Root\.build (safe to delete after a successful build).
#
# Steps: tools (winget) -> ps3recomp + patches -> decrypt with RPCS3 ->
# generate PPU/SPU code -> compile -> launcher -> assemble.
#
# The launcher adds -Game <folder> (the game folder, anywhere; the .rap may also sit in it
# or next to it) and -Progress (prints "progress <0..1> <text>" lines for its setup screen
# and RecompLauncher's). From RecompLauncher it may add -Rap <file>, the license the player
# picked; it is used before any other.
param(
    [Parameter(Mandatory = $true)][string]$Root,
    [string]$Rpcs3 = '',        # existing rpcs3.exe; empty = auto-detect or download
    [switch]$Rebuild,           # regenerate and recompile even if the game is built
    [Alias('Game')][string]$GameFolder = '',  # the extracted game folder; empty = found in -Root
    [switch]$Progress,          # print progress lines for RecompLauncher
    [Alias('Rap')][string]$RapFile = '',  # the game's .rap license, anywhere; empty = looked for as below
    [string]$Dlc = '',          # DLC packages (.pkg), '|' between them: adds them to the built game
                                # (tj_import_dlc.ps1) and builds nothing
    [switch]$Bundled            # the release zip's tools\ (zig, Python, CMake, Ninja) and
                                # source\ (this project, patched ps3recomp): no winget, no Git,
                                # no Visual Studio
)
$ErrorActionPreference = 'Continue'
# Python's text in UTF-8 whatever Windows' language: with Japanese Windows (cp932) its print of
# a "—" stopped the build.
$env:PYTHONUTF8 = '1'
$Root = (Resolve-Path -LiteralPath $Root).ProviderPath
$Repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).ProviderPath
$Work = Join-Path $Root '.build'
$Tools = Join-Path $Root 'tools'
$BuildDir = if ($Bundled) { 'build-zig' } else { 'build-clang' }
$Log = Join-Path $Root $(if ($Dlc) { 'dlc.log' } else { 'build.log' })
$PinnedRecomp = 'd7fff845aca42b5083791801a01d150f5f0ec18c'
# Per release: the title id in PARAM.SFO, the license, the SHA-256 of the decrypted v1.00 EBOOT.
$Releases = @{
    US = @{ Id = 'NPUA80523'; Rap = 'UP9000-NPUA80523_00-TOKYOJUNGLE00001.rap'
            ElfSha = '6D253F6429485B43B816FD6884611377626EE95DB5DD9200EA58395C93A0812D' }
    EU = @{ Id = 'NPEA00275'; Rap = 'EP9000-NPEA00275_00-00000020120613AR.rap'
            ElfSha = 'AFD07ED514F7812029E7A12C3C9D843F9F5DDFB008558D7C02BDC3741C4A83F0' }
}
# Under RecompLauncher the build writes only in -Root: nothing in the player's game folder
# (the decrypted tj.edat goes to engine\), only its own RPCS3 in .build\rpcs3, no winget.
$Launcher = $env:RECOMPLAUNCHER -eq '1'
New-Item -ItemType Directory -Force -Path $Work | Out-Null

$script:At = 0.0
function Say-Progress([double]$at, $text) {
    if (-not $Progress) { return }
    if ($at -ge 0) { $script:At = $at }
    Write-Host ('progress {0} {1}' -f $script:At.ToString('0.###', [Globalization.CultureInfo]::InvariantCulture), $text)
}
function Say($text, [double]$at = -1) {
    Write-Host ''
    Write-Host "==> $text" -ForegroundColor Cyan
    Add-Content -LiteralPath $Log -Value "==> $text"
    Say-Progress $at $text
}
function Fail($text) {
    Write-Host ''
    Write-Host "ERROR: $text" -ForegroundColor Red
    Write-Host "Details in: $Log"
    Add-Content -LiteralPath $Log -Value "ERROR: $text"
    Say-Progress -1 "ERROR: $text"
    exit 1
}
# The player's copy is the problem, not the build: RecompLauncher shows its own message for it.
# $id is the recomplauncher.json input it is about: game, or rap (the license).
function Fail-Input($text, $id = 'game') {
    if ($Progress) { Write-Host "wrong-input $id $text" }
    Fail $text
}
# Run a native command, log everything, stop on failure.
function Run($what, [scriptblock]$cmd) {
    & $cmd *>&1 | ForEach-Object { "$_" } | Add-Content -LiteralPath $Log
    if ($LASTEXITCODE) { Fail "$what (exit code $LASTEXITCODE)" }
}
# Adds what installers put in Windows' PATH. It keeps the folders this build put in front (the zip's
# CMake, Ninja and zig): replacing PATH lost them, and the build then needed CMake installed.
function Refresh-Path {
    $have = $env:PATH -split ';'
    $new = ([Environment]::GetEnvironmentVariable('Path', 'Machine') + ';' +
            [Environment]::GetEnvironmentVariable('Path', 'User')) -split ';' |
        Where-Object { $_ -and $have -notcontains $_ }
    $env:PATH = (@($have) + @($new)) -join ';'
}
function Winget-Install($id, $extra) {
    # Under RecompLauncher nothing is installed: the caller then says what is missing.
    if ($Launcher) { Add-Content -LiteralPath $Log -Value "    not installing $id (RecompLauncher)"; return }
    Say "Installing $id (winget)"
    $wargs = @('install', '-e', '--id', $id, '--silent', '--accept-package-agreements',
              '--accept-source-agreements', '--disable-interactivity') + $extra
    & winget @wargs *>&1 | ForEach-Object { "$_" } | Add-Content -LiteralPath $Log
    Refresh-Path
}
function Find-7Zip {
    foreach ($c in @("$env:ProgramFiles\7-Zip\7z.exe", "${env:ProgramFiles(x86)}\7-Zip\7z.exe")) {
        if (Test-Path $c) { return $c }
    }
    $cmd = Get-Command 7z.exe -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    return $null
}
function Find-WingetExe($pattern, $exe) {
    $pkgs = Join-Path $env:LOCALAPPDATA 'Microsoft\WinGet\Packages'
    Get-ChildItem -Path $pkgs -Directory -Filter $pattern -ErrorAction SilentlyContinue |
        ForEach-Object { Get-ChildItem -Path $_.FullName -Recurse -Filter $exe -ErrorAction SilentlyContinue } |
        Select-Object -First 1 -ExpandProperty FullName
}

# The latest portable RPCS3, into .build\rpcs3 over any older copy there.
function Get-Rpcs3 {
    Say 'Downloading the latest RPCS3 (github.com/RPCS3/rpcs3-binaries-win)'
    $rel = curl.exe -sL https://api.github.com/repos/RPCS3/rpcs3-binaries-win/releases/latest | ConvertFrom-Json
    $asset = $rel.assets | Where-Object { $_.name -like '*_win64_msvc.7z' } | Select-Object -First 1
    $hash = $rel.assets | Where-Object { $_.name -like '*_win64_msvc.7z.sha256' } | Select-Object -First 1
    if (-not $asset) { Fail 'could not find the RPCS3 download' }
    $archive = Join-Path $Work 'rpcs3.7z'
    Run 'download RPCS3' { curl.exe -sL -o $archive $asset.browser_download_url }
    if ($hash) {
        $want = ((curl.exe -sL $hash.browser_download_url) -split '\s+')[0].ToUpper()
        if ((Get-FileHash $archive -Algorithm SHA256).Hash -ne $want) { Fail 'the RPCS3 download is corrupt (SHA-256)' }
    }
    $dir = Join-Path $Work 'rpcs3'
    if (Test-Path $dir) { Remove-Item -Recurse -Force -ErrorAction SilentlyContinue $dir }
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    # Windows' own tar opens this .7z only on recent builds; older Windows 10
    # fails with "LZMA codec is unsupported". Then use 7-Zip (installed if missing).
    # Windows' own by its full path: a tar from MSYS2 or Git earlier in PATH reads "D:" as a host.
    & (Join-Path $env:SystemRoot 'System32\tar.exe') -xf $archive -C $dir *>&1 | ForEach-Object { "$_" } | Add-Content -LiteralPath $Log
    if ($LASTEXITCODE -or -not (Test-Path (Join-Path $dir 'rpcs3.exe'))) {
        $sevenZip = Find-7Zip
        if (-not $sevenZip) { Winget-Install '7zip.7zip' @(); $sevenZip = Find-7Zip }
        if (-not $sevenZip) { Fail 'could not extract RPCS3: install 7-Zip (https://7-zip.org) and build again' }
        Run 'extract RPCS3 (7-Zip)' { & $sevenZip x -y "-o$dir" $archive }
    }
    return Join-Path $dir 'rpcs3.exe'
}
# An RPCS3 already here, $null if none. Under RecompLauncher only our own in .build\rpcs3: the
# player's is never used or written to.
function Find-Rpcs3 {
    $cands = if ($Launcher) { @(Join-Path $Work 'rpcs3\rpcs3.exe') }
             else { @('C:\Emulator\PS3\rpcs3.exe', "$env:ProgramFiles\RPCS3\rpcs3.exe", (Join-Path $Work 'rpcs3\rpcs3.exe')) }
    return $cands | Where-Object { Test-Path $_ } | Select-Object -First 1
}
# The folder where this RPCS3 looks for licenses, ready for one.
function Get-Rpcs3Exdata($exe) {
    Add-Content -LiteralPath $Log -Value "    RPCS3: $exe"
    $exdata = Join-Path (Split-Path $exe) 'dev_hdd0\home\00000001\exdata'
    # A new RPCS3 writes no log on its first run unless log\ is already there.
    New-Item -ItemType Directory -Force -Path $exdata, (Join-Path (Split-Path $exe) 'log') | Out-Null
    return $exdata
}
# Decrypts one file next to itself (EBOOT.BIN -> EBOOT.elf, x.edat -> x.edat.unedat). RPCS3's own
# lines about it go to the log, so a failure there says why.
function Invoke-Rpcs3Decrypt($exe, $file) {
    Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -Wait -WindowStyle Hidden `
        -ArgumentList @('--headless', '--decrypt', "`"$file`"") | Out-Null
    # Its log: in log\ in recent builds, next to rpcs3.exe in old ones. First line = its version.
    $rlog = @('log\RPCS3.log', 'RPCS3.log') | ForEach-Object { Join-Path (Split-Path $exe) $_ } |
        Where-Object { Test-Path -LiteralPath $_ } | ForEach-Object { Get-Item -LiteralPath $_ } |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if ($rlog) {
        $lines = @(Get-Content -LiteralPath $rlog.FullName -Encoding UTF8 -ErrorAction SilentlyContinue)
        if ($lines) {
            @($lines[0]) + @($lines | Where-Object { $_ -match 'DECRYPT:|EDAT:|SELF:|^\S[EF] ' }) |
                ForEach-Object { "    $_" } | Add-Content -LiteralPath $Log
        }
    }
}

"Tokyo Jungle build $(Get-Date -Format s)" | Set-Content -LiteralPath $Log
# Its exit ends only the dot-sourced file.
if ($Dlc) { . (Join-Path $PSScriptRoot 'tj_import_dlc.ps1'); exit $LASTEXITCODE }

# --- 0. Inputs ------------------------------------------------------------------
Say 'Looking for the game folder and the .rap license' 0.01
if ($GameFolder) {
    $game = Get-Item -LiteralPath $GameFolder -ErrorAction SilentlyContinue
    if (-not $game -or -not (Test-Path -LiteralPath (Join-Path $game.FullName 'USRDIR\EBOOT.BIN')) -or
        -not (Test-Path -LiteralPath (Join-Path $game.FullName 'PARAM.SFO'))) {
        Fail-Input "the folder $GameFolder has no USRDIR\EBOOT.BIN and PARAM.SFO"
    }
} else {
    $game = Get-ChildItem -LiteralPath $Root -Directory |
        Where-Object { (Test-Path (Join-Path $_.FullName 'USRDIR\EBOOT.BIN')) -and
                       (Test-Path (Join-Path $_.FullName 'PARAM.SFO')) } | Select-Object -First 1
    if (-not $game) { Fail-Input "no folder with USRDIR\EBOOT.BIN and PARAM.SFO in $Root" }
}
$sfo = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes((Join-Path $game.FullName 'PARAM.SFO')))
$region = $Releases.Keys | Where-Object { $sfo.Contains($Releases[$_].Id) } | Select-Object -First 1
if (-not $region) {
    Fail-Input "the folder $($game.Name) is not Tokyo Jungle NPUA80523 (North America) or NPEA00275 (Europe)"
}
$release = $Releases[$region]
$env:TJ_REGION = $region   # read by the Python steps (scripts/tj_region.py)
# The license: next to the launcher, else in the game folder or next to it; this release's by name
# first, so a folder holding both licenses still works.
$rapDirs = @($Root, $game.FullName, (Split-Path $game.FullName)) | Select-Object -Unique
$rap = $null
if ($RapFile) {
    $rap = Get-Item -LiteralPath $RapFile -ErrorAction SilentlyContinue
    if (-not $rap -or $rap.PSIsContainer) { Fail-Input "the license $RapFile was not found: pick $($release.Rap) again" 'rap' }
}
if (-not $rap) {
$rap = @($release.Rap, '*.rap') | ForEach-Object { $filter = $_
    $rapDirs | ForEach-Object { Get-ChildItem -LiteralPath $_ -Filter $filter -ErrorAction SilentlyContinue } } |
    Select-Object -First 1
}
# Else RPCS3's own copy: it keeps the licenses of the games it plays in dev_hdd0\home\<user>\exdata.
# It is portable, so look where it is usually unpacked and where shortcuts named like it point
# (the launcher's find_rap looks in the same places); this release's file by name only.
if (-not $rap) {
    $rpcs3Dirs = @('C:\Emulator\PS3', (Join-Path $env:ProgramFiles 'RPCS3'),
                   (Join-Path $env:USERPROFILE 'scoop\apps\rpcs3\current'))
    $shell = New-Object -ComObject WScript.Shell
    # shortcut: a shortcut renamed to something without "rpcs3" is not followed.
    foreach ($place in 'Desktop', 'CommonDesktopDirectory', 'Programs', 'CommonPrograms') {
        $top = [Environment]::GetFolderPath($place)
        if (-not $top) { continue }
        Get-ChildItem -LiteralPath $top -Recurse -Depth 2 -Filter '*rpcs3*.lnk' -ErrorAction SilentlyContinue |
            ForEach-Object { $target = $shell.CreateShortcut($_.FullName).TargetPath
                             if ($target -like '*\rpcs3.exe') { $rpcs3Dirs += Split-Path $target } }
    }
    $rap = $rpcs3Dirs | Select-Object -Unique |
        Where-Object { Test-Path -LiteralPath (Join-Path $_ 'dev_hdd0\home') } |
        ForEach-Object { Get-ChildItem -LiteralPath (Join-Path $_ 'dev_hdd0\home') -Directory -ErrorAction SilentlyContinue } |
        ForEach-Object { Join-Path $_.FullName "exdata\$($release.Rap)" } |
        Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1 | ForEach-Object { Get-Item -LiteralPath $_ }
}
if (-not $rap) {
    Fail-Input ("the license is missing: put $($release.Rap) in $Root or in the game folder " +
                "(RPCS3 keeps it in its dev_hdd0\home\00000001\exdata folder)") 'rap'
}
Write-Host "    game: $($game.Name) ($($release.Id))   license: $($rap.FullName)"

# --- 1. Tools ---------------------------------------------------------------------
if ($Bundled) {
Say 'Checking the tools that came with the game (zig, Python, CMake, Ninja)' 0.03
$py = Join-Path $Tools 'python\python.exe'      # its Lib\site-packages has requirements.txt
$cmake = Join-Path $Tools 'cmake\bin\cmake.exe'
$ninja = Join-Path $Tools 'ninja.exe'
$zig = Join-Path $Tools 'zig\zig.exe'
foreach ($t in @($py, $cmake, $ninja, $zig)) {
    if (-not (Test-Path -LiteralPath $t)) { Fail "$t is missing: unzip the release again" }
}
$env:PYTHONNOUSERSITE = '1'   # the bundled packages, not the player's own
# CMake wants one program per tool: small wrappers that find zig from where they are, so
# any characters in the folder's path are fine.
$ZigBin = Join-Path $Work 'zig-bin'
New-Item -ItemType Directory -Force -Path $ZigBin | Out-Null
foreach ($w in @(@('zig-cc', 'cc -target x86_64-windows-gnu'), @('zig-c++', 'c++ -target x86_64-windows-gnu'),
                 @('zig-ar', 'ar'), @('zig-ranlib', 'ranlib'))) {
    "@`"%~dp0..\..\tools\zig\zig.exe`" $($w[1]) %*" | Set-Content -LiteralPath (Join-Path $ZigBin "$($w[0]).cmd") -Encoding ASCII
}
$env:ZIG_GLOBAL_CACHE_DIR = Join-Path $Work 'zig-cache'
$env:ZIG_LOCAL_CACHE_DIR = $env:ZIG_GLOBAL_CACHE_DIR
$env:PATH = "$(Split-Path $ninja);$(Split-Path $cmake);$ZigBin;$env:PATH"
# FFmpeg plays the movies: the zip's when it has one, else the one installed, else winget.
$ffmpeg = Join-Path $Tools 'ffmpeg.exe'
if (-not (Test-Path -LiteralPath $ffmpeg)) {
    Refresh-Path
    $ffmpeg = (Get-Command ffmpeg.exe -ErrorAction SilentlyContinue | Select-Object -First 1).Source
    if (-not $ffmpeg) { $ffmpeg = Find-WingetExe 'Gyan.FFmpeg*' 'ffmpeg.exe' }
    if (-not $ffmpeg) { Winget-Install 'Gyan.FFmpeg' @(); $ffmpeg = Find-WingetExe 'Gyan.FFmpeg*' 'ffmpeg.exe' }
    if (-not $ffmpeg) { Fail 'missing tool: FFmpeg' }
}
} else {
Say 'Checking tools (Python, CMake, Ninja, LLVM, Visual Studio Build Tools, FFmpeg)' 0.03
Refresh-Path
# The first of $paths that exists, else the first $exe on PATH.
function Find-Tool($exe, $paths) {
    foreach ($p in @($paths)) { if ($p -and (Test-Path -LiteralPath $p)) { return $p } }
    $cmd = Get-Command $exe -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($cmd) { return $cmd.Source }
    return $null
}
# Any Python 3.10 or newer: the py launcher's default, the usual install folders, then PATH.
# The Microsoft Store's python.exe alias fails the version check and is skipped.
function Find-Python {
    $cands = @()
    $launcher = Get-Command py.exe -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($launcher) { $cands += & $launcher.Source -3 -c 'import sys; print(sys.executable)' 2>$null }
    $cands += Get-ChildItem "$env:LOCALAPPDATA\Programs\Python\Python3*\python.exe",
                            "$env:ProgramFiles\Python3*\python.exe" -ErrorAction SilentlyContinue |
              Sort-Object FullName -Descending | ForEach-Object FullName
    $cands += Get-Command python.exe -All -ErrorAction SilentlyContinue | ForEach-Object Source
    foreach ($c in $cands) {
        if ($c -and (Test-Path -LiteralPath $c) -and
            "$(& $c -c 'import sys; print(sys.version_info >= (3, 10))' 2>$null)" -eq 'True') { return $c }
    }
    return $null
}
$basePy = Find-Python
if (-not $basePy) {
    Winget-Install 'Python.Python.3.12' @()
    $basePy = Find-Python
    if (-not $basePy) { Fail 'Python 3.10 or newer is missing and could not be installed' }
}
Write-Host "    python: $basePy"
# The build's own Python environment: pip needs no admin rights and leaves the system Python alone.
$venv = Join-Path $Work 'venv'
$py = Join-Path $venv 'Scripts\python.exe'
if (-not (Test-Path $py) -or "$(& $py -c 'print(1)' 2>$null)" -ne '1') {
    if (Test-Path $venv) { Remove-Item -Recurse -Force $venv }
    Run 'python -m venv' { & $basePy -m venv $venv }
}
$cmake = Find-Tool cmake.exe "$env:ProgramFiles\CMake\bin\cmake.exe"
if (-not $cmake) { Winget-Install 'Kitware.CMake' @(); $cmake = Find-Tool cmake.exe "$env:ProgramFiles\CMake\bin\cmake.exe" }
$clang = Find-Tool clang-cl.exe "$env:ProgramFiles\LLVM\bin\clang-cl.exe"
if (-not $clang) { Winget-Install 'LLVM.LLVM' @(); $clang = Find-Tool clang-cl.exe "$env:ProgramFiles\LLVM\bin\clang-cl.exe" }
$ninja = Find-Tool ninja.exe (Find-WingetExe 'Ninja-build.Ninja*' 'ninja.exe')
if (-not $ninja) { Winget-Install 'Ninja-build.Ninja' @(); $ninja = Find-Tool ninja.exe (Find-WingetExe 'Ninja-build.Ninja*' 'ninja.exe') }
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = $null
if (Test-Path $vswhere) {
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
}
if (-not $vs) {
    Write-Host '    Visual Studio Build Tools: the installer may ask for administrator permission.'
    Winget-Install 'Microsoft.VisualStudio.2022.BuildTools' @('--override',
        '--quiet --wait --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended')
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vs) { Fail 'Visual Studio Build Tools (C++) could not be installed' }
}
$ffmpeg = Find-Tool ffmpeg.exe (Find-WingetExe 'Gyan.FFmpeg*' 'ffmpeg.exe')
if (-not $ffmpeg) { Winget-Install 'Gyan.FFmpeg' @(); $ffmpeg = Find-Tool ffmpeg.exe (Find-WingetExe 'Gyan.FFmpeg*' 'ffmpeg.exe') }
foreach ($t in @(@('CMake', $cmake), @('LLVM (clang-cl)', $clang), @('Ninja', $ninja), @('FFmpeg', $ffmpeg))) {
    if (-not $t[1]) { Fail "missing tool: $($t[0])" }
}
$env:PATH = "$(Split-Path $ninja);$(Split-Path $cmake);$(Split-Path $clang);" +
            "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer;$env:PATH"
# MSVC headers/libs for clang-cl
cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && set" | ForEach-Object {
    if ($_ -match '^(.*?)=(.*)$') { Set-Item "env:$($matches[1])" $matches[2] }
}
Run 'pip install' { & $py -m pip install -q --disable-pip-version-check -r (Join-Path $Repo 'requirements.txt') }
}

# --- 2. ps3recomp + patches --------------------------------------------------------
# Stamps record what a build came from, so building again after
# a new version re-patches and recompiles instead of keeping the old game.
# Builds made before the stamps existed have none and are redone once.
function Read-Stamp($path) {
    if (-not (Test-Path -LiteralPath $path)) { return '' }
    $text = Get-Content -LiteralPath $path -Raw
    if (-not $text) { return '' }     # old builds left an empty .tj-patched
    return $text.Trim()
}
$Patches = @('ps3recomp-tokyojungle-2026-10-17.patch', 'tj-build-fixes.patch', 'tj-region.patch',
             'tj-render-4k.patch', 'tj-fps-osd.patch', 'tj-savedata-atomic.patch', 'tj-zig.patch',
             'tj-options.patch', 'tj-smaa.patch', 'tj-quit.patch', 'tj-edat-file.patch',
             'tj-pad-sony.patch', 'tj-xbox-prompts.patch', 'tj-skip-intro.patch',
             'tj-extras.patch')
$PatchStamp = ($Patches | ForEach-Object {
    (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $Repo "patches\ps3recomp\$_")).Hash
}) -join ' '
$Recomp = Join-Path (Split-Path $Repo) 'ps3recomp'
$PatchedMark = Join-Path $Recomp '.tj-patched'
if ((Read-Stamp $PatchedMark) -ne $PatchStamp) {
    # The release zip ships ps3recomp already patched (scripts\make_release.ps1).
    if ($Bundled) { Fail "$Recomp does not match the patches: unzip the release again" }
    if (Test-Path (Join-Path $Recomp '.git')) {
        Say 'Updating ps3recomp with the new patches' 0.1
        Run 'git checkout' { git -C $Recomp checkout -q -f $PinnedRecomp }
        Run 'git clean' { git -C $Recomp clean -q -fdx }
    } else {
        Say 'Downloading ps3recomp and applying the patches' 0.1
        if (Test-Path $Recomp) { Remove-Item -Recurse -Force $Recomp }
        Run 'git clone ps3recomp' { git clone -q https://github.com/sp00nznet/ps3recomp.git $Recomp }
        Run 'git checkout' { git -C $Recomp checkout -q $PinnedRecomp }
    }
    foreach ($p in $Patches) {
        Run "git apply $p" { git -C $Recomp apply --whitespace=nowarn (Join-Path $Repo "patches\ps3recomp\$p") }
    }
    Set-Content -LiteralPath $PatchedMark -Value $PatchStamp -Encoding ASCII
}

# --- 3. Decrypt (RPCS3) -------------------------------------------------------------
$InDir = Join-Path $Repo 'input'
$Dec = Join-Path $Work 'decrypt'
New-Item -ItemType Directory -Force -Path $InDir, $Dec | Out-Null
$edat = Join-Path $game.FullName 'USRDIR\data\tj.edat'
$edatBackup = "$edat.original"
$inElf = Join-Path $InDir 'EBOOT.ELF'
# Decrypt again when input\ holds the other release's EBOOT (or none).
$needElf = -not (Test-Path $inElf) -or (Get-FileHash $inElf -Algorithm SHA256).Hash -ne $release.ElfSha
# Under RecompLauncher the decrypted tj.edat is engine\tj.edat; the player's own is left as it is.
$engineEdat = Join-Path $Root 'engine\tj.edat'
$needEdat = if ($Launcher) { $needElf -or -not (Test-Path -LiteralPath $engineEdat) }
            else { (Get-Item -LiteralPath $edat).Length -ne 22 }   # the decrypted tj.edat is 22 bytes
# Decrypts EBOOT.BIN and tj.edat into $Dec with $exe; true when both came out.
function Invoke-Decrypt($exe) {
    $exdata = Get-Rpcs3Exdata $exe
    # Not when the license came from this same RPCS3's exdata (a file cannot be copied over itself).
    # A license picked with -Rap goes in under the name RPCS3 looks for, whatever its own name.
    $rapName = if ($RapFile) { $release.Rap } else { $rap.Name }
    if ($rap.FullName -ne (Join-Path $exdata $rapName)) { Copy-Item -LiteralPath $rap.FullName -Destination (Join-Path $exdata $rapName) -Force }
    Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $Dec '*')
    Copy-Item -LiteralPath (Join-Path $game.FullName 'USRDIR\EBOOT.BIN') -Destination $Dec
    if (Test-Path -LiteralPath $edatBackup) { Copy-Item -LiteralPath $edatBackup (Join-Path $Dec 'tj.edat') } else { Copy-Item -LiteralPath $edat $Dec }
    # One file per call: RPCS3 decrypts only the first path it is given.
    foreach ($f in @('EBOOT.BIN', 'tj.edat')) {
        Invoke-Rpcs3Decrypt $exe "$Dec\$f"
    }
    return (Test-Path (Join-Path $Dec 'EBOOT.elf')) -and (Test-Path (Join-Path $Dec 'tj.edat.unedat'))
}
if ($needElf -or $needEdat) {
    Say 'Decrypting the game with your license (RPCS3)' 0.15
    $fresh = $false
    if (-not $Rpcs3) { $Rpcs3 = Find-Rpcs3 }
    if (-not $Rpcs3) { $Rpcs3 = Get-Rpcs3; $fresh = $true }
    # An RPCS3 already on the PC (the player's, or one an older build downloaded) may be too old.
    if (-not (Invoke-Decrypt $Rpcs3) -and -not $fresh) {
        Say 'RPCS3 could not decrypt the game: trying again with the latest RPCS3'
        $Rpcs3 = Get-Rpcs3
        Invoke-Decrypt $Rpcs3 | Out-Null
    }
    $elf = Join-Path $Dec 'EBOOT.elf'
    if (-not (Test-Path $elf)) {
        Fail-Input 'RPCS3 did not decrypt the EBOOT (is the .rap this game''s license?)' $(if ($RapFile) { 'rap' } else { 'game' })
    }
    if ((Get-FileHash $elf -Algorithm SHA256).Hash -ne $release.ElfSha) {
        Fail-Input "the decrypted EBOOT is not the supported one: only $($release.Id) v1.00 without updates works"
    }
    Copy-Item $elf (Join-Path $InDir 'EBOOT.ELF') -Force
    $plain = Join-Path $Dec 'tj.edat.unedat'
    if (-not (Test-Path $plain)) { Fail-Input 'RPCS3 did not decrypt tj.edat' }
    if ($Launcher) {
        New-Item -ItemType Directory -Force -Path (Split-Path $engineEdat) | Out-Null
        Copy-Item $plain -Destination $engineEdat -Force   # read through TJ_EDAT_FILE (tj-edat-file.patch)
    } else {
        if (-not (Test-Path -LiteralPath $edatBackup)) { Copy-Item -LiteralPath $edat $edatBackup }
        Copy-Item $plain -Destination $edat -Force   # the runtime reads a plain tj.edat directly
    }
}
Copy-Item -LiteralPath (Join-Path $game.FullName 'PARAM.SFO') (Join-Path $InDir 'PARAM.SFO') -Force

# --- 4. Generate code and compile --------------------------------------------------------
$Exe = Join-Path $Repo "$BuildDir\tokyojungle.exe"
$BuiltMark = Join-Path $Repo "$BuildDir\.tj-built"
# The commit this code is: Git's, or the COMMIT file the release zip's source\ carries.
$Head = if (Test-Path (Join-Path $Repo '.git')) { [string](git -C $Repo rev-parse HEAD 2>$null) }
        else { [string](Get-Content -LiteralPath (Join-Path $Repo 'COMMIT') -ErrorAction SilentlyContinue) }
$BuildStamp = "$($Head.Trim()) $PatchStamp $region"
$stale = (Read-Stamp $BuiltMark) -ne $BuildStamp
Push-Location $Repo
if ($Rebuild -or $stale -or -not (Test-Path $Exe)) {
    if ($stale -and (Test-Path $Exe)) { Say 'New code downloaded: the game will be recompiled' }
    # A failed build must not leave the old exe to be copied as if it were new.
    if (Test-Path $BuiltMark) { Remove-Item -Force $BuiltMark }
    if (Test-Path $Exe) { Remove-Item -Force $Exe }
    Say 'Converting the PS3 code (PPU) -- a few minutes' 0.25
    if (Test-Path 'generated') { Remove-Item -Recurse -Force 'generated' }
    Run 'analyze.py' { & $py scripts\analyze.py }
    Run 'fix_import_slots.py' { & $py scripts\fix_import_slots.py }
    Run 'tj_split_fixups.py' { & $py scripts\tj_split_fixups.py }
    Say 'Converting the 18 SPU programs' 0.35
    Run 'tj_extract_spu_images.py' { & $py scripts\tj_extract_spu_images.py }
    Run 'tj_lift_spu.py' { & $py scripts\tj_lift_spu.py }
    Run 'fuse_spu_loops.py' { & $py -I scripts\fuse_spu_loops.py --apply }
    Say 'Compiling the game -- 5 to 30 minutes' 0.4
    # CMake refuses a build folder made at another path: the player moved or renamed the folder.
    $cache = Join-Path $Repo "$BuildDir\CMakeCache.txt"
    $madeHere = "^CMAKE_HOME_DIRECTORY:INTERNAL=$([regex]::Escape($Repo.Replace('\', '/')))$"
    if ((Test-Path -LiteralPath $cache) -and -not (Select-String -LiteralPath $cache -Pattern $madeHere -Encoding UTF8 -Quiet)) {
        Remove-Item -LiteralPath (Split-Path $cache) -Recurse -Force
    }
    $jobs = @()
    if ($Bundled) {
        Run 'cmake configure' { cmake -B $BuildDir -G Ninja -DCMAKE_BUILD_TYPE=Release `
            "-DCMAKE_C_COMPILER=$ZigBin/zig-cc.cmd" "-DCMAKE_CXX_COMPILER=$ZigBin/zig-c++.cmd" `
            "-DCMAKE_AR=$ZigBin/zig-ar.cmd" "-DCMAKE_RANLIB=$ZigBin/zig-ranlib.cmd" `
            '-DCMAKE_C_FLAGS_RELEASE=-O2 -DNDEBUG' '-DCMAKE_CXX_FLAGS_RELEASE=-O2 -DNDEBUG' "-DTJ_REGION=$region" }
        # The two big generated files take several GB each at -O2: about 3 GB of RAM per job.
        $ramGB = [int]((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB)
        $jobs = @('-j', [Math]::Max(2, [Math]::Min([Environment]::ProcessorCount, [int]($ramGB / 3))))
    } else {
        Run 'cmake configure' { cmake -B build-clang -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl "-DTJ_REGION=$region" }
    }
    if ($Progress) {
        # Ninja's "[n/total]" lines become progress from 0.4 to 0.95.
        & cmake --build $BuildDir @jobs *>&1 | ForEach-Object {
            $line = "$_"
            if ($line -match '^\[(\d+)/(\d+)\]') {
                $p = [Math]::Round(0.4 + 0.55 * [int]$matches[1] / [int]$matches[2], 2)
                if ($p -gt $script:At) { Say-Progress $p "Compiling the game ($($matches[1])/$($matches[2]))" }
            }
            $line
        } | Add-Content -LiteralPath $Log
        if ($LASTEXITCODE) { Fail "cmake build (exit code $LASTEXITCODE)" }
    } else {
        Run 'cmake build' { cmake --build $BuildDir @jobs }
    }
}
if (-not (Test-Path $Exe)) { Fail 'the compile did not produce tokyojungle.exe' }
Set-Content -LiteralPath $BuiltMark -Value $BuildStamp -Encoding ASCII

# Under RecompLauncher, TokyoJungle.exe is the release's own launcher, built from this same
# commit: it is kept as it is, so the build never replaces the program players start.
$launcherDest = Join-Path $Root 'TokyoJungle.exe'
$keepLauncher = $env:RECOMPLAUNCHER -eq '1' -and (Test-Path -LiteralPath $launcherDest)
if (-not $keepLauncher) {
Say 'Compiling the launcher' 0.96
$launcherSrc = Join-Path $Repo 'tools\launcher\launcher.c'
$launcherExe = Join-Path $Work 'TokyoJungle.exe'
if ($Bundled) {
    # zig compiles the .rc (the icon) itself; -municode for wWinMain, no console window.
    Run 'launcher' { & $zig cc -target x86_64-windows-gnu -O2 -municode '-Wl,--subsystem,windows' `
        "-DTJ_COMMIT=$($Head.Trim())" $launcherSrc (Join-Path $Repo 'tools\launcher\launcher.rc') `
        -luser32 -lgdi32 -lcomctl32 -ldwmapi -lshell32 -lole32 -lwindowscodecs -luuid -o $launcherExe }
} else {
    Run 'launcher icon' { llvm-rc /no-preprocess "/FO$Work\launcher.res" (Join-Path $Repo 'tools\launcher\launcher.rc') }
    Run 'launcher' { clang-cl /O2 /nologo /MT /utf-8 -D_CRT_SECURE_NO_WARNINGS "-DTJ_COMMIT=$($Head.Trim())" $launcherSrc "/Fe:$launcherExe" "/Fo:$Work\launcher.obj" /link "$Work\launcher.res" /SUBSYSTEM:WINDOWS user32.lib gdi32.lib comctl32.lib dwmapi.lib shell32.lib ole32.lib windowscodecs.lib uuid.lib }
}
}
Pop-Location

# --- 5. Assemble ---------------------------------------------------------------------------
Say 'Assembling the game folder' 0.98
$Engine = Join-Path $Root 'engine'
New-Item -ItemType Directory -Force -Path (Join-Path $Engine 'input') | Out-Null
Copy-Item $Exe $Engine -Force
Copy-Item $ffmpeg $Engine -Force
Copy-Item (Join-Path $InDir 'EBOOT.ELF'), (Join-Path $InDir 'PARAM.SFO') (Join-Path $Engine 'input') -Force
if (-not (Test-Path (Join-Path $Engine 'controls.ini'))) { Copy-Item (Join-Path $Repo 'controls.ini') $Engine }
Set-Content -LiteralPath (Join-Path $Engine 'version.txt') -Value $Head.Trim() -Encoding ASCII
if (-not $keepLauncher) {
    try { Copy-Item $launcherExe $launcherDest -Force -ErrorAction Stop }
    catch {
        # TokyoJungle.exe --prepare is running this build: a running exe can be renamed, not replaced.
        Move-Item -LiteralPath $launcherDest "$launcherDest.old" -Force
        Copy-Item $launcherExe $launcherDest -Force
    }
}
$ini = Join-Path $Root 'launcher.ini'
if ($GameFolder) {
    # A folder picked anywhere: the launcher reads a full path in game=.
    if (-not (Test-Path $ini)) { "[paths]`r`ngame=$($game.FullName)`r`n" | Set-Content -LiteralPath $ini -Encoding Default }
    else {
        $text = Get-Content -LiteralPath $ini -Raw
        if ($text -notmatch '(?m)^game=') { Add-Content -LiteralPath $ini -Value "`r`n[paths]`r`ngame=$($game.FullName)" -Encoding Default }
        else {
            $text = $text -replace '(?m)^game=[^\r\n]*', ('game=' + $game.FullName.Replace('$', '$$'))
            Set-Content -LiteralPath $ini -Value $text -NoNewline -Encoding Default
        }
    }
} elseif (-not (Test-Path $ini)) { "[paths]`r`ngame=$($game.Name)`r`n" | Set-Content -LiteralPath $ini -Encoding ASCII }
else {
    $text = Get-Content -LiteralPath $ini -Raw
    if ($text -notmatch '(?m)^game=') { Add-Content -LiteralPath $ini -Value "`r`n[paths]`r`ngame=$($game.Name)" }
}

Write-Host ''
Write-Host 'DONE! Open TokyoJungle.exe to play.' -ForegroundColor Green
Write-Host "The folder $Work can be deleted (it takes space and is only needed to rebuild)."
Say-Progress 1 'Done'
exit 0
