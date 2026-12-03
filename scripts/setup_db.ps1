param(
    [string]$ServerInstance = ".\SQLEXPRESS"
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot
$SetupDir = Join-Path $RepoRoot "db\setup"

$Scripts = @(
    "01_create_login_and_dbs.sql",
    "02_accountdb_schema.sql",
    "03_gamedb_schema.sql",
    "04_gamedb_seed.sql",
    "05_logdb_schema.sql"
)

foreach ($s in $Scripts) {
    $path = Join-Path $SetupDir $s
    if (-not (Test-Path $path)) {
        throw "Missing setup script: $path"
    }
    Write-Host "Running $s against $ServerInstance ..."
    $log = Join-Path $env:TEMP ("gz_sql_" + $s + ".log")
    & sqlcmd -S $ServerInstance -E -f 65001 -i $path -o $log
    if ($LASTEXITCODE -ne 0) {
        Write-Warning "$s exited with code $LASTEXITCODE (see $log)"
        Get-Content $log -First 30 | ForEach-Object { Write-Host $_ }
        exit $LASTEXITCODE
    }
}

$migrateSql = Join-Path $PSScriptRoot "migrate_password_hashing.sql"
if (-not (Test-Path $migrateSql)) {
    throw "Missing migration script: $migrateSql"
}
Write-Host "Running migrate_password_hashing.sql against GZAccountDB on $ServerInstance ..."
$migLog = Join-Path $env:TEMP "gz_sql_migrate_password_hashing.log"
& sqlcmd -S $ServerInstance -E -d "GZAccountDB" -f 65001 -i $migrateSql -o $migLog
if ($LASTEXITCODE -ne 0) {
    Write-Warning "migrate_password_hashing.sql exited with code $LASTEXITCODE (see $migLog)"
    Get-Content $migLog -First 30 | ForEach-Object { Write-Host $_ }
    exit $LASTEXITCODE
}

Write-Host ""
Write-Host "=== Database Object Summary ==="
$summarySql = @"
SET NOCOUNT ON;
SELECT 'GZAccountDB' AS DbName,
    (SELECT COUNT(*) FROM GZAccountDB.sys.tables WHERE is_ms_shipped = 0) AS Tables,
    (SELECT COUNT(*) FROM GZAccountDB.sys.procedures WHERE is_ms_shipped = 0) AS Procs
UNION ALL
SELECT 'GoonzuSpecial01',
    (SELECT COUNT(*) FROM GoonzuSpecial01.sys.tables WHERE is_ms_shipped = 0),
    (SELECT COUNT(*) FROM GoonzuSpecial01.sys.procedures WHERE is_ms_shipped = 0)
UNION ALL
SELECT 'GameLog',
    (SELECT COUNT(*) FROM GameLog.sys.tables WHERE is_ms_shipped = 0),
    (SELECT COUNT(*) FROM GameLog.sys.procedures WHERE is_ms_shipped = 0);
"@
& sqlcmd -S $ServerInstance -E -Q $summarySql

Write-Host "=== Verifying GZServer SQL Login on all 3 databases ==="
foreach ($dbName in @("GZAccountDB", "GoonzuSpecial01", "GameLog")) {
    $chk = & sqlcmd -S $ServerInstance -U "GZServer" -P "um7aZd/" -d $dbName -h -1 -W -Q "SET NOCOUNT ON; SELECT DB_NAME(), SYSTEM_USER;"
    if ($LASTEXITCODE -ne 0) {
        throw "GZServer login check failed for $dbName"
    }
    Write-Host ("  OK: " + ($chk | Out-String).Trim())
}
