"""SQL Server Express health check and account/character administration client."""

from __future__ import annotations

import json
import subprocess
import time
from typing import Any

from .config import load_manager_config, parse_serverinfo


CREATE_NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0x08000000)


class DbClient:
    """Queries SQL Server Express cleanly with graceful fallback when DBs are not provisioned."""

    def __init__(self) -> None:
        self._cached_health: dict[str, Any] | None = None
        self._cached_health_at = 0.0

    def _connection_settings(self) -> dict[str, str]:
        cfg = load_manager_config()
        si = parse_serverinfo()
        sec = si.get("sections", {})
        worlds = si.get("worlds", [])

        accdb_sec = sec.get("accountdb", {})
        gamedb_sec = worlds[0].get("gamedb", {}) if worlds else {}
        logdb_sec = worlds[0].get("logdb", {}) if worlds else {}

        raw_ip = accdb_sec.get("PublicIP") or accdb_sec.get("PrivateIP") or "127.0.0.1"
        server = cfg.get("db_server", r".\SQLEXPRESS")
        if raw_ip not in ("127.0.0.1", "localhost", "") and server == r".\SQLEXPRESS":
            server = raw_ip

        return {
            "server": server,
            "user": accdb_sec.get("UserID") or cfg.get("db_user", "GZServer"),
            "password": accdb_sec.get("UserPW") or cfg.get("db_password", "um7aZd/"),
            "account_db": accdb_sec.get("Database") or cfg.get("account_db", "GZAccountDB"),
            "game_db": gamedb_sec.get("Database") or cfg.get("game_db", "GoonzuSpecial01"),
            "log_db": logdb_sec.get("Database") or cfg.get("log_db", "GameLog"),
        }

    def _run_ps_sql(self, database: str, sql: str, params: dict[str, Any] | None = None) -> dict[str, Any]:
        """Execute parameterized T-SQL using .NET SqlClient and return parsed JSON."""
        conn = self._connection_settings()
        payload = json.dumps({"conn": conn, "database": database, "sql": sql, "params": params or {}})

        ps_script = r"""
$ErrorActionPreference = 'Stop'
$inputJson = [Console]::In.ReadToEnd() | ConvertFrom-Json
$c = $inputJson.conn
$db = $inputJson.database
$sw = [System.Diagnostics.Stopwatch]::StartNew()

function Try-Connect($serverName, $useTrusted) {
    $builder = New-Object System.Data.SqlClient.SqlConnectionStringBuilder
    $builder["Data Source"] = $serverName
    $builder["Initial Catalog"] = $db
    $builder["Connect Timeout"] = 3
    $builder["Encrypt"] = $false
    if ($useTrusted) {
        $builder["Integrated Security"] = $true
    } else {
        $builder["User ID"] = $c.user
        $builder["Password"] = $c.password
    }
    $sc = New-Object System.Data.SqlClient.SqlConnection($builder.ConnectionString)
    $sc.Open()
    return $sc
}

$sqlConn = $null
$authMode = 'sql'
try {
    $sqlConn = Try-Connect $c.server $false
} catch {
    try {
        $sqlConn = Try-Connect $c.server $true
        $authMode = 'trusted'
    } catch {
        [PSCustomObject]@{
            ok = $false
            error = $_.Exception.Message
            latency_ms = [math]::Round($sw.Elapsed.TotalMilliseconds, 1)
        } | ConvertTo-Json -Compress -Depth 6
        exit 0
    }
}

try {
    $cmd = $sqlConn.CreateCommand()
    $cmd.CommandTimeout = 5
    $cmd.CommandText = $inputJson.sql
    if ($inputJson.params) {
        foreach ($prop in $inputJson.params.PSObject.Properties) {
            $p = $cmd.Parameters.AddWithValue("@" + $prop.Name, $(if ($null -eq $prop.Value) { [DBNull]::Value } else { $prop.Value }))
        }
    }
    $da = New-Object System.Data.SqlClient.SqlDataAdapter($cmd)
    $ds = New-Object System.Data.DataSet
    [void]$da.Fill($ds)
    $sw.Stop()

    $tables = @()
    foreach ($t in $ds.Tables) {
        $rows = @()
        foreach ($r in $t.Rows) {
            $obj = [ordered]@{}
            foreach ($col in $t.Columns) {
                $val = $r[$col.ColumnName]
                if ($val -is [DBNull]) { $val = $null }
                elseif ($val -is [DateTime]) { $val = $val.ToString("yyyy-MM-dd HH:mm:ss") }
                $obj[$col.ColumnName] = $val
            }
            $rows += $obj
        }
        $tables += ,@($rows)
    }

    [PSCustomObject]@{
        ok = $true
        auth_mode = $authMode
        latency_ms = [math]::Round($sw.Elapsed.TotalMilliseconds, 1)
        tables = $tables
    } | ConvertTo-Json -Compress -Depth 8
} finally {
    $sqlConn.Close()
}
"""
        t0 = time.monotonic()
        try:
            proc = subprocess.run(
                ["powershell", "-NoProfile", "-NonInteractive", "-Command", ps_script],
                input=payload,
                text=True,
                capture_output=True,
                timeout=8,
                creationflags=CREATE_NO_WINDOW,
            )
            out = (proc.stdout or "").strip()
            if not out:
                return {"ok": False, "error": proc.stderr.strip() or "Empty SQL helper response"}
            return json.loads(out)
        except Exception as exc:
            return {"ok": False, "error": str(exc), "latency_ms": round((time.monotonic() - t0) * 1000, 1)}

    def get_health(self, force: bool = False) -> dict[str, Any]:
        """Return SQL Server connectivity, version, latency, and database provisioning status."""
        now = time.monotonic()
        if not force and self._cached_health is not None and (now - self._cached_health_at) < 4.0:
            return self._cached_health

        conn = self._connection_settings()
        target_dbs = [
            ("account", conn["account_db"]),
            ("game", conn["game_db"]),
            ("log", conn["log_db"]),
        ]
        sql = """
SELECT @@SERVERNAME AS server_name, CAST(SERVERPROPERTY('ProductVersion') AS NVARCHAR(64)) AS product_version,
       CAST(SERVERPROPERTY('Edition') AS NVARCHAR(128)) AS edition;
SELECT d.name, d.state_desc,
       CAST(ISNULL(SUM(mf.size) * 8.0 / 1024.0, 0) AS DECIMAL(10, 2)) AS size_mb,
       (SELECT COUNT(*) FROM sys.dm_exec_sessions s WHERE s.database_id = d.database_id) AS active_sessions
FROM sys.databases d
LEFT JOIN sys.master_files mf ON mf.database_id = d.database_id
WHERE d.name IN (@db0, @db1, @db2)
GROUP BY d.name, d.state_desc, d.database_id;
"""
        res = self._run_ps_sql("master", sql, {"db0": conn["account_db"], "db1": conn["game_db"], "db2": conn["log_db"]})
        if not res.get("ok"):
            health = {
                "reachable": False,
                "server": conn["server"],
                "auth_mode": None,
                "latency_ms": res.get("latency_ms", 0),
                "version": "",
                "edition": "",
                "all_provisioned": False,
                "error": res.get("error", "SQL Server unreachable"),
                "databases": [
                    {"role": role, "name": db_name, "exists": False, "state": "UNAVAILABLE", "size_mb": 0, "sessions": 0}
                    for role, db_name in target_dbs
                ],
            }
        else:
            tables = res.get("tables", [[], []])
            meta = tables[0][0] if tables and tables[0] else {}
            found_map = {row["name"].lower(): row for row in (tables[1] if len(tables) > 1 else [])}
            dbs_out: list[dict[str, Any]] = []
            for role, db_name in target_dbs:
                row = found_map.get(db_name.lower())
                if row:
                    dbs_out.append(
                        {
                            "role": role,
                            "name": row["name"],
                            "exists": True,
                            "state": row["state_desc"],
                            "size_mb": float(row["size_mb"] or 0),
                            "sessions": int(row["active_sessions"] or 0),
                        }
                    )
                else:
                    dbs_out.append(
                        {
                            "role": role,
                            "name": db_name,
                            "exists": False,
                            "state": "NOT CREATED",
                            "size_mb": 0.0,
                            "sessions": 0,
                        }
                    )

            health = {
                "reachable": True,
                "server": meta.get("server_name") or conn["server"],
                "auth_mode": res.get("auth_mode", "sql"),
                "latency_ms": res.get("latency_ms", 0),
                "version": meta.get("product_version", ""),
                "edition": meta.get("edition", ""),
                "all_provisioned": all(d["exists"] and d["state"] == "ONLINE" for d in dbs_out),
                "error": None,
                "databases": dbs_out,
            }

        self._cached_health = health
        self._cached_health_at = now
        return health

    def _find_account_table(self) -> tuple[bool, str | None, str]:
        conn = self._connection_settings()
        health = self.get_health()
        acc_db = next((d for d in health["databases"] if d["role"] == "account"), None)
        if not health["reachable"] or not acc_db or not acc_db["exists"]:
            return False, None, f"Account database '{conn['account_db']}' is not provisioned yet"
        probe = self._run_ps_sql(
            conn["account_db"],
            "SELECT TOP 1 TABLE_NAME FROM INFORMATION_SCHEMA.TABLES WHERE TABLE_NAME IN ('tbl_Account', 't_Account', 'Account')",
        )
        rows = probe.get("tables", [[]])[0] if probe.get("ok") else []
        if not rows:
            return False, None, f"No recognized account table found in '{conn['account_db']}'"
        return True, rows[0]["TABLE_NAME"], ""

    def list_accounts(self, query: str = "", limit: int = 100) -> dict[str, Any]:
        ok, table, reason = self._find_account_table()
        if not ok or not table:
            return {"available": False, "reason": reason, "accounts": []}

        conn = self._connection_settings()
        q = query.strip()
        sql = f"""
SELECT TOP (@lim)
       IDNum AS id_num,
       ID AS account_id,
       GameMasterLevel AS gm_level,
       ISNULL(AccountStatus, 0) AS status,
       ISNULL(BlockMode, 0) AS block_mode,
       ISNULL(BlockReason, '') AS block_reason
FROM dbo.[{table}]
WHERE (@q = '' OR ID LIKE '%' + @q + '%')
ORDER BY IDNum DESC;
"""
        res = self._run_ps_sql(conn["account_db"], sql, {"lim": max(1, min(limit, 500)), "q": q})
        if not res.get("ok"):
            return {"available": False, "reason": res.get("error", "Query failed"), "accounts": []}
        return {"available": True, "table": table, "accounts": res.get("tables", [[]])[0]}

    def create_account(self, account_id: str, password: str, gm_level: int = 0) -> dict[str, Any]:
        ok, table, reason = self._find_account_table()
        if not ok or not table:
            return {"ok": False, "error": reason}
        uid = account_id.strip()
        pw = password.strip()
        if not uid or not pw:
            return {"ok": False, "error": "Account ID and password are required"}

        conn = self._connection_settings()
        sql = f"""
IF EXISTS (SELECT 1 FROM dbo.[{table}] WHERE ID = @id)
    SELECT -1 AS code;
ELSE
BEGIN
    INSERT INTO dbo.[{table}] (ID, UserPW, GameMasterLevel, AccountStatus)
    VALUES (@id, @pw, @gm, 0);
    SELECT 1 AS code;
END
"""
        res = self._run_ps_sql(conn["account_db"], sql, {"id": uid, "pw": pw, "gm": int(gm_level)})
        if not res.get("ok"):
            return {"ok": False, "error": res.get("error", "Insert failed")}
        rows = res.get("tables", [[]])[0]
        if rows and rows[0]["code"] == -1:
            return {"ok": False, "error": f"Account '{uid}' already exists"}
        return {"ok": True, "account_id": uid}

    def reset_password(self, account_id: str, new_password: str) -> dict[str, Any]:
        """Reset an account's password in GZAccountDB using a parameterized query."""
        return self.update_account(account_id=account_id, password=new_password)

    def update_account(
        self,
        account_id: str,
        gm_level: int | None = None,
        banned: bool | None = None,
        password: str | None = None,
    ) -> dict[str, Any]:
        ok, table, reason = self._find_account_table()
        if not ok or not table:
            return {"ok": False, "error": reason}
        uid = account_id.strip()
        if not uid:
            return {"ok": False, "error": "Account ID is required"}
        sets: list[str] = []
        params: dict[str, Any] = {"id": uid}
        if gm_level is not None:
            sets.append("GameMasterLevel = @gm")
            params["gm"] = int(gm_level)
        if banned is not None:
            sets.append("AccountStatus = @st")
            params["st"] = 1 if banned else 0
        if password is not None:
            pw = password.strip()
            if not (2 <= len(pw) <= 20) or any(ch.isspace() or ord(ch) < 32 for ch in password):
                return {"ok": False, "error": "Password must be 2-20 characters without spaces"}
            sets.append("UserPW = @pw")
            params["pw"] = pw
        if not sets:
            return {"ok": False, "error": "No fields to update"}
        conn = self._connection_settings()
        sql = f"UPDATE dbo.[{table}] SET {', '.join(sets)} WHERE ID = @id; SELECT @@ROWCOUNT AS affected;"
        res = self._run_ps_sql(conn["account_db"], sql, params)
        if not res.get("ok"):
            return {"ok": False, "error": res.get("error", "Update failed")}
        rows = res.get("tables", [[]])[0]
        if not rows or int(rows[0]["affected"]) == 0:
            return {"ok": False, "error": f"Account '{uid}' not found"}
        return {"ok": True}

    def list_characters(self, query: str = "", limit: int = 100) -> dict[str, Any]:
        conn = self._connection_settings()
        health = self.get_health()
        game_db = next((d for d in health["databases"] if d["role"] == "game"), None)
        if not health["reachable"] or not game_db or not game_db["exists"]:
            return {"available": False, "reason": f"Game database '{conn['game_db']}' is not provisioned yet", "characters": []}

        q = query.strip()
        sql = """
IF OBJECT_ID('dbo.tbl_Person', 'U') IS NULL
    SELECT CAST(NULL AS INT) AS person_id WHERE 1 = 0;
ELSE
    SELECT TOP (@lim)
           p.PersonID AS person_id,
           p.Name AS name,
           ISNULL(i.[Level], 1) AS level,
           ISNULL(i.[Money], 0) AS money,
           ISNULL(p.MapIndex, 0) AS map_index
    FROM dbo.tbl_Person p
    LEFT JOIN dbo.tbl_IP i ON p.PersonID = i.PersonID
    WHERE (@q = '' OR p.Name LIKE '%' + @q + '%')
    ORDER BY ISNULL(i.[Level], 1) DESC, p.PersonID ASC;
"""
        res = self._run_ps_sql(conn["game_db"], sql, {"lim": max(1, min(limit, 500)), "q": q})
        if not res.get("ok"):
            return {"available": False, "reason": res.get("error", "Query failed"), "characters": []}
        return {"available": True, "characters": res.get("tables", [[]])[0]}

    def wipe_character_inventory(self, char_name: str, scope: str = "inv") -> dict[str, Any]:
        """Wipe an offline character's inventory slots directly in GoonzuSpecial01."""
        cname = char_name.strip()
        if not cname:
            return {"ok": False, "error": "Character name is required"}
        health = self.get_health()
        conn = self._connection_settings()
        game_db = next((d for d in health["databases"] if d["role"] == "game"), None)
        if not health["reachable"] or not game_db or not game_db["exists"]:
            return {"ok": False, "error": f"Game database '{conn['game_db']}' is unavailable"}

        min_pos = 0 if scope == "all" else 15  # PERSONITEM_INV0 = 15
        sql = """
DECLARE @pid INT = (SELECT TOP 1 PersonID FROM dbo.tbl_Person WHERE Name = @cname);
IF @pid IS NULL
    SELECT -1 AS status_code, 0 AS cleared;
ELSE
BEGIN
    UPDATE dbo.tbl_PersonItem
    SET [unique] = 0, ItemNum = 0, ItemData = 0x00,
        DateYear = 0, DateMonth = 0, DateDay = 0, DateUseDay = 0,
        MakerPersonID = 0, ElementType = 0, ElementPower = 0, SID = 0, Palette = 0, UseCrystalNum = 0,
        Crystal1_Type = 0, Crystal1_Dur = 0, Crystal1_MaxDur = 0, Crystal1_Ability = 0, Crystal1_AbilityNum = 0,
        Crystal2_Type = 0, Crystal2_Dur = 0, Crystal2_MaxDur = 0, Crystal2_Ability = 0, Crystal2_AbilityNum = 0,
        Crystal3_Type = 0, Crystal3_Dur = 0, Crystal3_MaxDur = 0, Crystal3_Ability = 0, Crystal3_AbilityNum = 0,
        Crystal4_Type = 0, Crystal4_Dur = 0, Crystal4_MaxDur = 0, Crystal4_Ability = 0, Crystal4_AbilityNum = 0,
        Crystal5_Type = 0, Crystal5_Dur = 0, Crystal5_MaxDur = 0, Crystal5_Ability = 0, Crystal5_AbilityNum = 0
    WHERE PersonID = @pid AND pos >= @min_pos AND [unique] <> 0;
    SELECT 1 AS status_code, @@ROWCOUNT AS cleared;
END
"""
        res = self._run_ps_sql(conn["game_db"], sql, {"cname": cname, "min_pos": min_pos})
        if not res.get("ok"):
            return {"ok": False, "error": res.get("error", "Inventory wipe query failed")}
        rows = res.get("tables", [[]])[0]
        if not rows or rows[0]["status_code"] == -1:
            return {"ok": False, "error": f"Character '{cname}' not found in GameDB"}
        return {"ok": True, "player": cname, "scope": scope, "cleared_slots": int(rows[0]["cleared"] or 0)}
