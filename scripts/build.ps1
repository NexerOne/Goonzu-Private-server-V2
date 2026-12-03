param(
    [ValidateSet("Release", "Debug")]
    [string]$Configuration = "Release",
    [string]$Target = "",
    [ValidateSet("All", "Server", "GameServer", "GameDBCore", "Client", "Launcher", "GameDB", "Front", "Auth", "Master")]
    [string]$Only = "All",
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
    param([string]$ConfigName)
    $nkSubdir = if ($ConfigName -eq "Debug") { "debug" } else { "release" }
    $expectedLibs = @(
        (Join-Path $repoRoot "src\NLib\NTech\sdk\nkcore\lib\$nkSubdir\NkCommon.lib"),
        (Join-Path $repoRoot "build\NStatistics\$ConfigName\NStatistics.lib"),
        (Join-Path $repoRoot "build\lua513\$ConfigName\lua513.lib"),
        (Join-Path $repoRoot "build\NLib\$ConfigName\NLib.lib"),
        (Join-Path $repoRoot "build\ITZNetLib\$ConfigName\ITZNetLib.lib"),
        (Join-Path $repoRoot "build\NGameDataManager\$ConfigName\NGameDataManager.lib")
    )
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
        [bool]$SkipProjectRefs = $false,
        [bool]$AllowTargetOverride = $true
    )
    if (-not (Test-Path -LiteralPath $ProjectFile)) {
        throw "Project file not found at $ProjectFile"
    }

    $argsList = @(
        $ProjectFile,
        "/p:Configuration=$Configuration",
        "/p:Platform=Win32",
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
    Write-Host "Building $DisplayLabel [$Configuration|Win32] ..." -ForegroundColor Cyan
    & $msbuild @argsList
    if ($LASTEXITCODE -ne 0) {
        throw "MSBuild failed on $DisplayLabel with exit code $LASTEXITCODE"
    }
    Write-Host ("Build succeeded [$DisplayLabel $Configuration|Win32] in {0:N1}s." -f $stepSw.Elapsed.TotalSeconds) -ForegroundColor Green
}

$libsReady = (Test-StaticLibsExist -ConfigName $Configuration) -and (-not $Rebuild)
$clientProj = Join-Path $repoRoot "src\GoonZuWorld\GoonZuWorld_Client.vcxproj"
$serverProj = Join-Path $repoRoot "src\GoonZuWorld\GoonZuWorld_Server.vcxproj"
$gameDbCoreProj = Join-Path $repoRoot "src\DBManager\GameDBManager_World\GameDBCore.vcxproj"
$launcherProj = Join-Path $repoRoot "src\Tools\LuminaryLauncher\LuminaryLauncher.vcxproj"

switch ($Only) {
    "All" {
        Invoke-MsBuildStep -ProjectFile $gameDbCoreProj -DisplayLabel "GameDBCore" -SkipProjectRefs:$libsReady -AllowTargetOverride:$true
        Invoke-MsBuildStep -ProjectFile $slnPath -DisplayLabel "GoonZuServer.sln" -SkipProjectRefs:$false -AllowTargetOverride:$true
        if ($Target -eq "") {
            Invoke-MsBuildStep -ProjectFile $clientProj -DisplayLabel "GoonZuWorld_Client" -SkipProjectRefs:$true -AllowTargetOverride:$false
            Invoke-MsBuildStep -ProjectFile $launcherProj -DisplayLabel "LuminaryLauncher" -SkipProjectRefs:$false -AllowTargetOverride:$false
        }
    }
    "Server" {
        Invoke-MsBuildStep -ProjectFile $gameDbCoreProj -DisplayLabel "GameDBCore" -SkipProjectRefs:$libsReady -AllowTargetOverride:$true
        Invoke-MsBuildStep -ProjectFile $slnPath -DisplayLabel "GoonZuServer.sln" -SkipProjectRefs:$false -AllowTargetOverride:$true
    }
    "GameDBCore" {
        Invoke-MsBuildStep -ProjectFile $gameDbCoreProj -DisplayLabel "GameDBCore" -SkipProjectRefs:$libsReady -AllowTargetOverride:$true
    }
    "GameServer" {
        Invoke-MsBuildStep -ProjectFile $gameDbCoreProj -DisplayLabel "GameDBCore" -SkipProjectRefs:$libsReady -AllowTargetOverride:$true
        Invoke-MsBuildStep -ProjectFile $serverProj -DisplayLabel "GoonZuWorld_Server" -SkipProjectRefs:$libsReady -AllowTargetOverride:$true
    }
    "Client" {
        Invoke-MsBuildStep -ProjectFile $clientProj -DisplayLabel "GoonZuWorld_Client" -SkipProjectRefs:$libsReady -AllowTargetOverride:$true
    }
    "Launcher" {
        Invoke-MsBuildStep -ProjectFile $launcherProj -DisplayLabel "LuminaryLauncher" -SkipProjectRefs:$false -AllowTargetOverride:$true
    }
    "GameDB" {
        $p = Join-Path $repoRoot "src\DBManager\GameDBManager_World\GameDBManager.vcxproj"
        Invoke-MsBuildStep -ProjectFile $p -DisplayLabel "GameDBManager" -SkipProjectRefs:$libsReady -AllowTargetOverride:$true
    }
    "Front" {
        $p = Join-Path $repoRoot "src\Server\FrontServer\FrontServer.vcxproj"
        Invoke-MsBuildStep -ProjectFile $p -DisplayLabel "FrontServer" -SkipProjectRefs:$libsReady -AllowTargetOverride:$true
    }
    "Auth" {
        $p = Join-Path $repoRoot "src\Server\AuthServer\AuthServer.vcxproj"
        Invoke-MsBuildStep -ProjectFile $p -DisplayLabel "AuthServer" -SkipProjectRefs:$libsReady -AllowTargetOverride:$true
    }
    "Master" {
        $p = Join-Path $repoRoot "src\AdminSystem\MasterServer\MasterServer.vcxproj"
        Invoke-MsBuildStep -ProjectFile $p -DisplayLabel "MasterServer" -SkipProjectRefs:$libsReady -AllowTargetOverride:$true
    }
}

Write-Host ("Total build elapsed: {0:N1}s ({1:N2} min)." -f $totalStopwatch.Elapsed.TotalSeconds, $totalStopwatch.Elapsed.TotalMinutes) -ForegroundColor Yellow
