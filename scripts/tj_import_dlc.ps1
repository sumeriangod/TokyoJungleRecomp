# Adds the player's own Tokyo Jungle DLC to the built game (the launcher's DLC button).
# Dot-sourced by tj_build_all.ps1 -Dlc "<a.pkg>|<b.pkg>", whose functions it uses.
#
# A DLC package holds one small encrypted file, USRDIR\data\dlc\dlcNNNN.edat: a key to an animal
# or item that is already in the game's data. RPCS3 decrypts it with that DLC's own license, the
# .rap next to the .pkg; the result goes in engine\dlc, where the game reads it (TJ_DLC_DIR).
# The player's game folder isn't touched. North American and European DLC are the same files.

# What each file starts with once decrypted (the game checks it) and what it adds.
$DlcFiles = @{
    'dlc0000' = 'TERRIER', 'Silky Terrier';       'dlc0001' = 'BOSS CAT', 'Fat Cat'
    'dlc0002' = 'KANGAROO', 'Kangaroo';           'dlc0003' = 'GIRAFFE', 'Giraffe'
    'dlc0004' = 'PANDA', 'Panda';                 'dlc0005' = 'CROCODILE', 'Crocodile'
    'dlc0006' = 'SABERTIGER', 'Saber-toothed Tiger'; 'dlc0007' = 'ERC-X', 'ERC-X'
    'dlc0008' = 'BEIJING', 'Homo Erectus';        'dlc0009' = 'WORKER', 'Businessman'
    'dlc000A' = 'POME_BLACK', 'Black Pomeranian'; 'dlc000B' = 'POME_WHITE', 'White Pomeranian'
    'dlc1000' = 'famitu_t_shirt', 'Famitsu Swag'; 'dlc1001' = 'dengeki_mawashi', 'Mawashi (Dengeki)'
    'dlc1002' = 'toro_doll', 'Toro Plush';        'dlc1003' = 'kuro_doll', 'Kuro Plush'
    'dlc1004' = 'pipozaru_doll', 'Pipo Helmet';   'dlc1005' = 'maohu_doll', 'Demon Lord Plush'
    'dlc1006' = 'locoloco_doll', 'Kulche Plush';  'dlc1007' = 'patapon_doll', 'Patapon Plush'
    'dlc1008' = 'cast_doll', 'Mannequin Plush'
}

function Get-BE($bytes, $at, $size) {
    $v = [uint64]0
    for ($i = 0; $i -lt $size; $i++) { $v = $v * 256 + $bytes[$at + $i] }
    return $v
}

# The DLC file inside a retail PS3 package: @{ Name = 'dlc0008'; Bytes = ... }, $null if the package
# isn't one (another game, an update, a debug package, a damaged file).
function Read-DlcPackage($path) {
    $fs = [IO.File]::OpenRead($path)
    $aes = [Security.Cryptography.Aes]::Create()
    try {
        $head = New-Object byte[] 0x80
        if ($fs.Read($head, 0, 0x80) -ne 0x80 -or (Get-BE $head 0 4) -ne 0x7F504B47 -or
            (Get-BE $head 4 2) -ne 0x8000) { return $null }
        $items = Get-BE $head 0x14 4
        $data = Get-BE $head 0x20 8
        if ($items -gt 1000 -or $data -gt $fs.Length) { return $null }
        # AES-CTR with the PS3's public package key; the counter starts at the header's riv.
        $aes.Mode = 'ECB'; $aes.Padding = 'None'
        $aes.Key = [byte[]](0x2E,0x7B,0x71,0xD7,0xC9,0xC9,0xA1,0x4E,0xA3,0x22,0x1F,0x18,0x88,0x28,0xB8,0xF8)
        $enc = $aes.CreateEncryptor()
        $read = {
            param([uint64]$at, [int]$size)
            $skip = [int]($at % 16)
            $buf = New-Object byte[] ($skip + $size)
            $fs.Position = $data + $at - $skip
            if ($fs.Read($buf, 0, $buf.Length) -ne $buf.Length) { throw 'the package is cut short' }
            for ($b = 0; $b -lt $buf.Length; $b += 16) {
                $ctr = [byte[]]$head[0x70..0x7F]
                $carry = [uint64](($at - $skip + $b) / 16)
                for ($i = 15; $i -ge 0 -and $carry; $i--) {
                    $carry += $ctr[$i]; $ctr[$i] = $carry -band 0xFF; $carry = $carry -shr 8
                }
                $key = $enc.TransformFinalBlock($ctr, 0, 16)
                for ($i = 0; $i -lt 16 -and $b + $i -lt $buf.Length; $i++) { $buf[$b + $i] = $buf[$b + $i] -bxor $key[$i] }
            }
            , [byte[]]$buf[$skip..($buf.Length - 1)]
        }
        $table = & $read 0 ($items * 32)
        for ($n = 0; $n -lt $items * 32; $n += 32) {
            $nameSize = Get-BE $table ($n + 4) 4
            $size = Get-BE $table ($n + 16) 8
            if ($nameSize -lt 1 -or $nameSize -gt 256) { return $null }
            $name = [Text.Encoding]::ASCII.GetString((& $read (Get-BE $table $n 4) $nameSize)).TrimEnd([char]0)
            if ($name -match '^USRDIR/data/dlc/(dlc[01]00[0-9A-F])\.edat$' -and $DlcFiles[$matches[1]] -and
                $size -ge 0x100 -and $size -le 65536) {
                return @{ Name = $matches[1]; Bytes = (& $read (Get-BE $table ($n + 8) 8) $size) }
            }
        }
        return $null
    } catch { return $null }
    finally { $aes.Dispose(); $fs.Dispose() }
}

# Decrypts one package's DLC into engine\dlc. Returns an error text, or $null when it is there.
function Import-Dlc($pkg) {
    $file = Split-Path $pkg -Leaf
    if (-not (Test-Path -LiteralPath $pkg -PathType Leaf)) { return "$file was not found" }
    $found = Read-DlcPackage $pkg
    if (-not $found) { return "$file is not a Tokyo Jungle DLC" }
    $header, $title = $DlcFiles[$found.Name]
    # The license RPCS3 looks for is named after the content id in the file itself.
    $rapName = [Text.Encoding]::ASCII.GetString($found.Bytes, 0x10, 0x30).TrimEnd([char]0) + '.rap'
    if ($rapName -notmatch '^[A-Z0-9]{6}-[A-Z0-9]{9}_00-[A-Z0-9]{16}\.rap$') { return "$file is damaged" }
    $rap = Join-Path (Split-Path $pkg) $rapName
    $dir = Join-Path $Work 'dlc'
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    $edat = Join-Path $dir "$($found.Name).edat"
    $plain = "$edat.unedat"
    $tries = 0
    do {
        if ($tries -or -not $script:Rpcs3) {
            if ($tries -or -not ($script:Rpcs3 = Find-Rpcs3)) { $script:Rpcs3 = Get-Rpcs3; $script:Rpcs3IsNew = $true }
        }
        Say "Adding $title"
        Remove-Item -LiteralPath $edat, $plain -Force -ErrorAction SilentlyContinue
        [IO.File]::WriteAllBytes($edat, $found.Bytes)
        $exdata = Get-Rpcs3Exdata $script:Rpcs3
        if (Test-Path -LiteralPath $rap) { Copy-Item -LiteralPath $rap -Destination $exdata -Force }
        # RPCS3 may have the license already, or the DLC may need none: only its answer tells.
        Invoke-Rpcs3Decrypt $script:Rpcs3 $edat
        $ok = Test-Path -LiteralPath $plain
        $tries++
        # An RPCS3 already on the PC may be too old: once more with the latest, if there is a license.
    } while (-not $ok -and $tries -lt 2 -and -not $script:Rpcs3IsNew -and (Test-Path -LiteralPath $rap))
    if (-not $ok) {
        if (-not (Test-Path -LiteralPath $rap)) { return "$title needs its license: put $rapName next to $file" }
        return "$rapName is not the right license for $file"
    }
    $bytes = [IO.File]::ReadAllBytes($plain)
    if ($bytes.Length -lt 16 -or [Text.Encoding]::ASCII.GetString($bytes, 0, 16).TrimEnd([char]0) -cne $header) {
        return "$file holds something the game doesn't know"
    }
    $dest = Join-Path $Root 'engine\dlc'
    New-Item -ItemType Directory -Force -Path $dest | Out-Null
    Copy-Item -LiteralPath $plain -Destination (Join-Path $dest "$($found.Name).edat") -Force
    $script:DlcAdded += $title
    return $null
}

$script:DlcAdded = @()
$script:Rpcs3 = $Rpcs3
$script:Rpcs3IsNew = $false
$problems = @($Dlc -split '\|' | Where-Object { $_ } | ForEach-Object { Import-Dlc $_ } | Where-Object { $_ })
$added = if ($script:DlcAdded) { "Added: $($script:DlcAdded -join ', ')." } else { '' }
if ($problems) { Fail ("$added Not added: $($problems -join '; ').").Trim() }
Say $added 1
exit 0
