<#
.SYNOPSIS
    Links vanilla Luminary client data folders into runtime\GameServer for local server execution.
.DESCRIPTION
    Creates NTFS directory junctions for read-only client game data directories, copies writable
    Config/ and required root .dat/.dll files, preserves gamemode_server.dat as GameMode.dat,
    and ensures ServerData/ and Statistics/ directories exist. Synced assets remain git-ignored.
#>
param(
    [string]$ClientDir = "C:\Users\abovevm\Documents\Source\Luminary"
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$gameServerDir = Join-Path $repoRoot "runtime\GameServer"

if (-not (Test-Path -LiteralPath $ClientDir)) {
    throw "Client source directory not found: $ClientDir"
}
if (-not (Test-Path -LiteralPath $gameServerDir)) {
    throw "GameServer runtime directory not found: $gameServerDir"
}

$junctionDirs = @(
    "Activity", "agriculture", "Bullet", "CCD", "char", "CharInfo", "Cursor", "Data",
    "Eft", "FeastEffect", "FieldObject", "fishkind", "gimg", "hintdlg", "HuntMapInfo",
    "Interface", "Item", "ItemMall", "loading", "Logo", "magic", "Map", "MapEdit",
    "MiniGame", "music", "NInterface", "NPCGroup", "pal", "patchinfo", "quest",
    "Smoke", "StatusHint", "TextMgr", "Tile", "Vote"
)

$linkedCount = 0
foreach ($dirName in $junctionDirs) {
    $srcPath = Join-Path $ClientDir $dirName
    $dstPath = Join-Path $gameServerDir $dirName
    if (-not (Test-Path -LiteralPath $srcPath)) {
        Write-Warning "Skipping missing client directory: $srcPath"
        continue
    }
    if (-not (Test-Path -LiteralPath $dstPath)) {
        $null = cmd /c mklink /J "`"$dstPath`"" "`"$srcPath`""
        if ($LASTEXITCODE -ne 0) {
            throw "Failed to create directory junction: $dstPath -> $srcPath"
        }
        $linkedCount++
    }
}

# Copy Config\ as a real writable directory so LiveTelemetry.json and server configs stay isolated
$srcConfig = Join-Path $ClientDir "Config"
$dstConfig = Join-Path $gameServerDir "Config"
if (Test-Path -LiteralPath $srcConfig) {
    if (-not (Test-Path -LiteralPath $dstConfig)) {
        New-Item -ItemType Directory -Path $dstConfig -Force | Out-Null
    }
    Get-ChildItem -LiteralPath $srcConfig -Force | ForEach-Object {
        $target = Join-Path $dstConfig $_.Name
        if (-not (Test-Path -LiteralPath $target)) {
            Copy-Item -LiteralPath $_.FullName -Destination $target -Recurse -Force
        }
    }
}

$rootFiles = @(
    "Config.Dat",
    "LevelUpExp.dat",
    "LevelUpFame.dat",
    "servicearea.txt",
    "SkillLevelUpExp.dat",
    "Version.dat",
    "ijl15.dll",
    "ogg.dll",
    "OpenAL32.dll",
    "vorbis.dll",
    "vorbisfile.dll"
)

$copiedFiles = 0
foreach ($fileName in $rootFiles) {
    $srcFile = Join-Path $ClientDir $fileName
    $dstFile = Join-Path $gameServerDir $fileName
    if (Test-Path -LiteralPath $srcFile) {
        Copy-Item -LiteralPath $srcFile -Destination $dstFile -Force
        $copiedFiles++
    }
}

# Preserve server GameMode.dat from tracked gamemode_server.dat (never client's gamemode.dat)
$serverModeSrc = Join-Path $gameServerDir "gamemode_server.dat"
$serverModeDst = Join-Path $gameServerDir "GameMode.dat"
if (Test-Path -LiteralPath $serverModeSrc) {
    Copy-Item -LiteralPath $serverModeSrc -Destination $serverModeDst -Force
}

foreach ($runtimeSubDir in @("ServerData", "ServerData\KingGuri", "ServerData\War", "Statistics")) {
    $subPath = Join-Path $gameServerDir $runtimeSubDir
    if (-not (Test-Path -LiteralPath $subPath)) {
        New-Item -ItemType Directory -Path $subPath -Force | Out-Null
    }
}

$kingGuriSrc = Join-Path $ClientDir "Data\KingGuriInfo.txt"
$kingGuriDst = Join-Path $gameServerDir "ServerData\KingGuri\KingGuriInfo.txt"
if ((Test-Path -LiteralPath $kingGuriSrc) -and -not (Test-Path -LiteralPath $kingGuriDst)) {
    Copy-Item -LiteralPath $kingGuriSrc -Destination $kingGuriDst -Force
}

$blackWarDst = Join-Path $gameServerDir "ServerData\War\BlackWarInfo.txt"
if (-not (Test-Path -LiteralPath $blackWarDst)) {
    @"
BlackWar
2007-04-18
v0.1
default
Kind`tNum`tRate`tBasicLevel`tRandomLevel`tMode
KIND_NEWCATAR`t120`t50`t1`t5`t0
KIND_NEWRIFLE`t120`t50`t1`t5`t0
KIND_NEWDAEGUM`t80`t30`t1`t5`t0
"@ | Set-Content -LiteralPath $blackWarDst -Encoding Ascii
}

Write-Host "GameServer asset sync complete: $linkedCount new junctions, $copiedFiles root files copied." -ForegroundColor Green
