param(
    [ValidateSet("Release", "Debug")]
    [string]$Configuration = "Release",
    [string]$Target = ""
)

$ErrorActionPreference = "Stop"

$msbuild = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
if (-not (Test-Path -LiteralPath $msbuild)) {
    throw "MSBuild.exe not found at $msbuild"
}

$repoRoot = Split-Path -Parent $PSScriptRoot
$slnPath = Join-Path $repoRoot "src\GoonZuServer.sln"
if (-not (Test-Path -LiteralPath $slnPath)) {
    throw "Solution not found at $slnPath"
}

$argsList = @(
    $slnPath,
    "/p:Configuration=$Configuration",
    "/p:Platform=Win32",
    "/m:1",
    "/nr:false",
    "/v:minimal"
)

if ($Target -ne "") {
    $argsList += "/t:$Target"
}

Write-Host "Building $slnPath [$Configuration|Win32] ..." -ForegroundColor Cyan
& $msbuild @argsList
if ($LASTEXITCODE -ne 0) {
    throw "MSBuild failed with exit code $LASTEXITCODE"
}
Write-Host "Build succeeded [$Configuration|Win32]." -ForegroundColor Green

if ($Target -eq "") {
    $clientProj = Join-Path $repoRoot "src\GoonZuWorld\GoonZuWorld_Client.vcxproj"
    if (Test-Path -LiteralPath $clientProj) {
        $clientArgs = @(
            $clientProj,
            "/p:Configuration=$Configuration",
            "/p:Platform=Win32",
            "/m:1",
            "/nr:false",
            "/v:minimal"
        )
        Write-Host "Building $clientProj [$Configuration|Win32] ..." -ForegroundColor Cyan
        & $msbuild @clientArgs
        if ($LASTEXITCODE -ne 0) {
            throw "MSBuild failed on GoonZuWorld_Client with exit code $LASTEXITCODE"
        }
        Write-Host "Build succeeded [GoonZuWorld_Client $Configuration|Win32]." -ForegroundColor Green
    }

    $launcherProj = Join-Path $repoRoot "src\Tools\LuminaryLauncher\LuminaryLauncher.vcxproj"
    if (Test-Path -LiteralPath $launcherProj) {
        $launcherArgs = @(
            $launcherProj,
            "/p:Configuration=$Configuration",
            "/p:Platform=Win32",
            "/m:1",
            "/nr:false",
            "/v:minimal"
        )
        Write-Host "Building $launcherProj [$Configuration|Win32] ..." -ForegroundColor Cyan
        & $msbuild @launcherArgs
        if ($LASTEXITCODE -ne 0) {
            throw "MSBuild failed on LuminaryLauncher with exit code $LASTEXITCODE"
        }
        Write-Host "Build succeeded [LuminaryLauncher $Configuration|Win32]." -ForegroundColor Green
    }
}
