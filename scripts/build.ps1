param(
    [ValidateSet("Release", "Debug")]
    [string]$Configuration = "Release",
    [string]$Target = "",
    [ValidateSet("All", "Server", "GameServer", "GameDBCore", "Client", "Launcher", "GameDB", "Front", "Auth", "Master")]
    [string]$Only = "All",
    [ValidateSet("", "x64", "Win32")]
    [string]$Platform = "",
    [switch]$Fast,
    [switch]$NoUnity,
    [switch]$Rebuild
)

$ErrorActionPreference = "Stop"
$totalStopwatch = [Diagnostics.Stopwatch]::StartNew()

$msbuild = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
if (-not (Test-Path -LiteralPath $msbuild)) {
    throw "MSBuild.exe not found at $msbuild"
}

$repoRoot = Split-Path -Parent $PSScriptRoot
$slnDir = (Join-Path $repoRoot "src") + "\\"
$slnPath = Join-Path $repoRoot "src\GoonZuServer.sln"
if (-not (Test-Path -LiteralPath $slnPath)) {
    throw "Solution not found at $slnPath"
}

function Test-StaticLibsExist {
    param(
        [string]$ConfigName,
        [string]$PlatName = "x64"
    )
    $nkSubdir = if ($ConfigName -eq "Debug") { "debug" } else { "release" }
    if ($PlatName -eq "x64") {
        $expectedLibs = @(
            (Join-Path $repoRoot "src\NLib\NTech\sdk\nkcore\lib\x64\$nkSubdir\NkCommon.lib"),
            (Join-Path $repoRoot "build\NStatistics\x64\$ConfigName\NStatistics.lib"),
            (Join-Path $repoRoot "build\lua513\x64\$ConfigName\lua513.lib")
        )
    } else {
        $expectedLibs = @(
            (Join-Path $repoRoot "src\NLib\NTech\sdk\nkcore\lib\$nkSubdir\NkCommon.lib"),
            (Join-Path $repoRoot "build\NStatistics\$ConfigName\NStatistics.lib"),
            (Join-Path $repoRoot "build\lua513\$ConfigName\lua513.lib"),
            (Join-Path $repoRoot "build\NLib\$ConfigName\NLib.lib"),
            (Join-Path $repoRoot "build\ITZNetLib\$ConfigName\ITZNetLib.lib"),
            (Join-Path $repoRoot "build\NGameDataManager\$ConfigName\NGameDataManager.lib")
        )
    }
    foreach ($libPath in $expectedLibs) {
        if (-not (Test-Path -LiteralPath $libPath)) {
            return $false
        }
    }
    return $true
}

function Invoke-MsBuildStep {
    param(
        [string]$ProjectFile,
        [string]$DisplayLabel,
        [string]$BuildPlatform = "Win32",
        [bool]$SkipProjectRefs = $false,
        [bool]$AllowTargetOverride = $true
    )
    if (-not (Test-Path -LiteralPath $ProjectFile)) {
        throw "Project file not found at $ProjectFile"
    }

    $argsList = @(
        $ProjectFile,
        "/p:Configuration=$Configuration",
        "/p:Platform=$BuildPlatform",
        "/p:PreferredToolArchitecture=x64",
        "/p:SolutionDir=$slnDir",
        "/m",
        "/nr:false",
        "/v:minimal"
    )

    if ($AllowTargetOverride -and $Target -ne "") {
        $argsList += "/t:$Target"
    } elseif ($Rebuild) {
        $argsList += "/t:Rebuild"
    }

    if ($Fast) {
        $argsList += "/p:GenerateDebugInformation=DebugFastLink"
        $argsList += "/p:LinkIncremental=true"
    }

    if ($NoUnity) {
        $argsList += "/p:EnableUnitySupport=false"
    }

    if ($SkipProjectRefs) {
        $argsList += "/p:BuildProjectReferences=false"
    }

    $stepSw = [Diagnostics.Stopwatch]::StartNew()
    Write-Host "Building $DisplayLabel [$Configuration|$BuildPlatform] ..." -ForegroundColor Cyan
    & $msbuild @argsList
    if ($LASTEXITCODE -ne 0) {
        throw "MSBuild failed on $DisplayLabel with exit code $LASTEXITCODE"
    }
    Write-Host ("Build succeeded [$DisplayLabel $Configuration|$BuildPlatform] in {0:N1}s." -f $stepSw.Elapsed.TotalSeconds) -ForegroundColor Green
}

$serverPlat = if ($Platform -ne "") { $Platform } else { "x64" }
$clientPlat = "Win32"
$legacyPlat = if ($Platform -ne "") { $Platform } else { "Win32" }

$serverLibsReady = (Test-StaticLibsExist -ConfigName $Configuration -PlatName $serverPlat) -and (-not $Rebuild)
$clientLibsReady = (Test-StaticLibsExist -ConfigName $Configuration -PlatName $clientPlat) -and (-not $Rebuild)
$legacyLibsReady = (Test-StaticLibsExist -ConfigName $Configuration -PlatName $legacyPlat) -and (-not $Rebuild)

$clientProj = Join-Path $repoRoot "src\GoonZuWorld\GoonZuWorld_Client.vcxproj"
$serverProj = Join-Path $repoRoot "src\GoonZuWorld\GoonZuWorld_Server.vcxproj"
$gameDbCoreProj = Join-Path $repoRoot "src\DBManager\GameDBManager_World\GameDBCore.vcxproj"
$launcherProj = Join-Path $repoRoot "src\Tools\LuminaryLauncher\LuminaryLauncher.vcxproj"

switch ($Only) {
    "All" {
        Invoke-MsBuildStep -ProjectFile $gameDbCoreProj -DisplayLabel "GameDBCore" -BuildPlatform $serverPlat -SkipProjectRefs:$serverLibsReady -AllowTargetOverride:$true
        Invoke-MsBuildStep -ProjectFile $serverProj -DisplayLabel "GoonZuWorld_Server" -BuildPlatform $serverPlat -SkipProjectRefs:$serverLibsReady -AllowTargetOverride:$true
        if ($Target -eq "") {
            Invoke-MsBuildStep -ProjectFile $clientProj -DisplayLabel "GoonZuWorld_Client" -BuildPlatform $clientPlat -SkipProjectRefs:$clientLibsReady -AllowTargetOverride:$false
            Invoke-MsBuildStep -ProjectFile $launcherProj -DisplayLabel "LuminaryLauncher" -BuildPlatform $clientPlat -SkipProjectRefs:$false -AllowTargetOverride:$false
        }
    }
    "Server" {
        Invoke-MsBuildStep -ProjectFile $gameDbCoreProj -DisplayLabel "GameDBCore" -BuildPlatform $serverPlat -SkipProjectRefs:$serverLibsReady -AllowTargetOverride:$true
        Invoke-MsBuildStep -ProjectFile $serverProj -DisplayLabel "GoonZuWorld_Server" -BuildPlatform $serverPlat -SkipProjectRefs:$serverLibsReady -AllowTargetOverride:$true
    }
    "GameDBCore" {
        Invoke-MsBuildStep -ProjectFile $gameDbCoreProj -DisplayLabel "GameDBCore" -BuildPlatform $serverPlat -SkipProjectRefs:$serverLibsReady -AllowTargetOverride:$true
    }
    "GameServer" {
        Invoke-MsBuildStep -ProjectFile $gameDbCoreProj -DisplayLabel "GameDBCore" -BuildPlatform $serverPlat -SkipProjectRefs:$serverLibsReady -AllowTargetOverride:$true
        Invoke-MsBuildStep -ProjectFile $serverProj -DisplayLabel "GoonZuWorld_Server" -BuildPlatform $serverPlat -SkipProjectRefs:$serverLibsReady -AllowTargetOverride:$true
    }
    "Client" {
        Invoke-MsBuildStep -ProjectFile $clientProj -DisplayLabel "GoonZuWorld_Client" -BuildPlatform $clientPlat -SkipProjectRefs:$clientLibsReady -AllowTargetOverride:$true
    }
    "Launcher" {
        Invoke-MsBuildStep -ProjectFile $launcherProj -DisplayLabel "LuminaryLauncher" -BuildPlatform $clientPlat -SkipProjectRefs:$false -AllowTargetOverride:$true
    }
    "GameDB" {
        $p = Join-Path $repoRoot "src\DBManager\GameDBManager_World\GameDBManager.vcxproj"
        Invoke-MsBuildStep -ProjectFile $p -DisplayLabel "GameDBManager" -BuildPlatform $legacyPlat -SkipProjectRefs:$legacyLibsReady -AllowTargetOverride:$true
    }
    "Front" {
        $p = Join-Path $repoRoot "src\Server\FrontServer\FrontServer.vcxproj"
        Invoke-MsBuildStep -ProjectFile $p -DisplayLabel "FrontServer" -BuildPlatform $legacyPlat -SkipProjectRefs:$legacyLibsReady -AllowTargetOverride:$true
    }
    "Auth" {
        $p = Join-Path $repoRoot "src\Server\AuthServer\AuthServer.vcxproj"
        Invoke-MsBuildStep -ProjectFile $p -DisplayLabel "AuthServer" -BuildPlatform $legacyPlat -SkipProjectRefs:$legacyLibsReady -AllowTargetOverride:$true
    }
    "Master" {
        $p = Join-Path $repoRoot "src\AdminSystem\MasterServer\MasterServer.vcxproj"
        Invoke-MsBuildStep -ProjectFile $p -DisplayLabel "MasterServer" -BuildPlatform $legacyPlat -SkipProjectRefs:$legacyLibsReady -AllowTargetOverride:$true
    }
}

Write-Host ("Total build elapsed: {0:N1}s ({1:N2} min)." -f $totalStopwatch.Elapsed.TotalSeconds, $totalStopwatch.Elapsed.TotalMinutes) -ForegroundColor Yellow
