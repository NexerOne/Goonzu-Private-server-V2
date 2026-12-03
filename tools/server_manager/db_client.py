"""SQL Server Express health check and account/character administration client."""

from __future__ import annotations

import hashlib
import hmac
import json
from pathlib import Path
import secrets
import subprocess
import time
from typing import Any

from .config import REPO_ROOT, RUNTIME_DIR, load_manager_config, load_unified_config, parse_serverinfo
from .content_manager import _load_village_names


PBKDF2_PREFIX = "$pbkdf2-sha256$"
PBKDF2_DEFAULT_ITERATIONS = 100_000


def hash_password_pbkdf2(password: str, iterations: int = PBKDF2_DEFAULT_ITERATIONS) -> str:
    """Hash a password using PBKDF2-HMAC-SHA256 in the format shared with Unified::PasswordHash."""
    if not password:
        raise ValueError("Password must not be empty")
    salt = secrets.token_bytes(16)
    dk = hashlib.pbkdf2_hmac("sha256", password.encode("utf-8"), salt, int(iterations))
    return f"{PBKDF2_PREFIX}{int(iterations)}${salt.hex()}${dk.hex()}"


def verify_password_pbkdf2(password: str, stored: str) -> bool:
    """Verify a plaintext password against a stored PBKDF2-HMAC-SHA256 hash or legacy plaintext."""
    if not password or not stored:
        return False
    if not stored.startswith(PBKDF2_PREFIX):
        return hmac.compare_digest(password, stored)
    parts = stored.split("$")
    if len(parts) != 5 or parts[1] != "pbkdf2-sha256":
        return False
    try:
        iterations = int(parts[2])
        if iterations < 1000 or iterations > 2_000_000:
            return False
        salt = bytes.fromhex(parts[3])
        expected = bytes.fromhex(parts[4])
    except ValueError:
        return False
    if len(salt) != 16 or len(expected) != 32:
        return False
    actual = hashlib.pbkdf2_hmac("sha256", password.encode("utf-8"), salt, iterations)
    return hmac.compare_digest(actual, expected)


CREATE_NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0x08000000)

TOWN_RANK_NAMES: dict[int, str] = {
    1: "Town Chief (CityHall)",
    2: "Bank Manager",
    3: "Stock Broker Chief",
    4: "Market Chief",
    5: "Housing Chief",
    6: "Hunting Ground Chief",
    7: "Post Office Chief",
    9: "Horse Market Chief",
    10: "Real Estate Chief",
    11: "Summon Market Chief",
    13: "Farm / Land Chief",
    14: "Feast Hall Chief",
    15: "Summon Hero Market Chief",
    16: "Mine Chief",
    17: "Guild Chief",
    18: "New Market Chief",
}


class DbClient:
    """Queries SQL Server Express cleanly with graceful fallback when DBs are not provisioned."""

    def __init__(self) -> None:
        self._cached_health: dict[str, Any] | None = None
        self._cached_health_at = 0.0
        self._cached_village_names: dict[int, str] | None = None

    def _village_name_map(self) -> dict[int, str]:
        """Load and cache VillageUnique -> English TownName mapping from Data/villageinfoE.txt."""
        if self._cached_village_names is None:
            cfg = load_manager_config()
            client_dir = Path(cfg.get("client_dir") or (REPO_ROOT.parent / "Luminary_Client"))
            self._cached_village_names = _load_village_names(RUNTIME_DIR / "GameServer", client_dir)
        return self._cached_village_names

    @staticmethod
    def _resolve_town_name(village_unique: int, db_name: str, name_map: dict[int, str]) -> str:
        """Replace empty or '?'–corrupted DB TownName values with English names from villageinfoE.txt."""
        cleaned = (db_name or "").strip()
        if village_unique in name_map and (not cleaned or "?" in cleaned):
            return name_map[village_unique]
        if cleaned:
            return cleaned
        return name_map.get(village_unique, f"Town #{village_unique}")

    def _connection_settings(self) -> dict[str, str]:
        cfg = load_manager_config()
        ucfg = load_unified_config()
        if isinstance(ucfg.get("account_db"), dict):
            u_acc = ucfg["account_db"]
            u_game = ucfg.get("game_db") if isinstance(ucfg.get("game_db"), dict) else {}
            u_log = ucfg.get("log_db") if isinstance(ucfg.get("log_db"), dict) else {}
            return {
                "server": str(u_acc.get("server") or cfg.get("db_server", r".\SQLEXPRESS")),
                "user": str(u_acc.get("user") or cfg.get("db_user", "GZServer")),
                "password": str(u_acc.get("password") or cfg.get("db_password", "um7aZd/")),
                "account_db": str(u_acc.get("database") or cfg.get("account_db", "GZAccountDB")),
                "game_db": str(u_game.get("database") or cfg.get("game_db", "GoonzuSpecial01")),
                "log_db": str(u_log.get("database") or cfg.get("log_db", "GameLog")),
            }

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
        res = self._run_ps_sql(conn["account_db"], sql, {"id": uid, "pw": hash_password_pbkdf2(pw), "gm": int(gm_level)})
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
            params["pw"] = hash_password_pbkdf2(pw)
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

    def migrate_plaintext_passwords(self) -> dict[str, Any]:
        """Hash any remaining non-PBKDF2 passwords in tbl_Account with PBKDF2-HMAC-SHA256."""
        ok, table, reason = self._find_account_table()
        if not ok or not table:
            return {"ok": False, "migrated": 0, "error": reason}
        conn = self._connection_settings()
        select_sql = (
            f"SELECT IDNum, ID, UserPW FROM dbo.[{table}] "
            "WHERE UserPW IS NOT NULL AND UserPW NOT LIKE '$pbkdf2-sha256$%';"
        )
        res = self._run_ps_sql(conn["account_db"], select_sql, {})
        if not res.get("ok"):
            return {"ok": False, "migrated": 0, "error": res.get("error", "Query failed")}

        migrated = 0
        for row in res.get("tables", [[]])[0]:
            plain = str(row.get("UserPW") or "")
            if not plain or plain.startswith("$pbkdf2-sha256$"):
                continue
            hashed = hash_password_pbkdf2(plain)
            upd = self._run_ps_sql(
                conn["account_db"],
                f"UPDATE dbo.[{table}] SET UserPW = @pw WHERE IDNum = @idnum; SELECT @@ROWCOUNT AS affected;",
                {"idnum": int(row["IDNum"]), "pw": hashed},
            )
            if not upd.get("ok"):
                return {"ok": False, "migrated": migrated, "error": upd.get("error", "Update failed")}
            migrated += 1
        return {"ok": True, "migrated": migrated}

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

    def restore_character_organs(self, char_name: str) -> dict[str, Any]:
        """Restore a character's organs to max(level), clear diseases, and reset hunger/satiety to 0."""
        cname = char_name.strip()
        if not cname:
            return {"ok": False, "error": "Character name is required"}
        game_db, err = self._require_db("game")
        if err or not game_db:
            return {"ok": False, "error": err or "Game database is unavailable"}

        sql = """
DECLARE @pid INT, @actual NVARCHAR(64), @lvl INT;
SELECT TOP 1 @pid = p.PersonID, @actual = p.Name, @lvl = ISNULL(i.[Level], 1)
FROM dbo.tbl_Person p
LEFT JOIN dbo.tbl_IP i ON i.PersonID = p.PersonID
WHERE p.Name = @cname;

IF @pid IS NULL
    SELECT -1 AS status_code, '' AS name, 0 AS lvl, 0 AS max_org;
ELSE
BEGIN
    DECLARE @maxOrg INT = CASE WHEN 25 + (@lvl / 2) > 100 THEN 100 ELSE 25 + (@lvl / 2) END;
    UPDATE dbo.tbl_Health
    SET Hungry = 0,
        InnerOrg1 = @maxOrg,
        InnerOrg2 = @maxOrg,
        innerOrg3 = @maxOrg,
        innerOrg4 = @maxOrg,
        Org1Disease = 0,
        Org2Disease = 0,
        Org3Disease = 0,
        Org4Disease = 0,
        HealthPoint = 100
    WHERE Personid = @pid;

    IF @@ROWCOUNT = 0
    BEGIN
        INSERT INTO dbo.tbl_Health
            (Personid, Hungry, InnerOrg1, InnerOrg2, innerOrg3, innerOrg4,
             Org1Disease, Org2Disease, Org3Disease, Org4Disease, HealthPoint)
        VALUES
            (@pid, 0, @maxOrg, @maxOrg, @maxOrg, @maxOrg, 0, 0, 0, 0, 100);
    END

    SELECT 1 AS status_code, @actual AS name, @lvl AS lvl, @maxOrg AS max_org;
END
"""
        res = self._run_ps_sql(game_db, sql, {"cname": cname})
        if not res.get("ok"):
            return {"ok": False, "error": res.get("error", "Failed to restore character organs")}
        rows = res.get("tables", [[]])[0]
        if not rows or rows[0]["status_code"] == -1:
            return {"ok": False, "error": f"Character '{cname}' not found in GameDB"}
        row = rows[0]
        return {
            "ok": True,
            "player": str(row.get("name") or cname),
            "level": int(row.get("lvl") or 1),
            "max_organ": int(row.get("max_org") or 25),
            "hungry": 0,
        }

    def _require_db(self, role: str) -> tuple[str | None, str | None]:
        """Return (database_name, None) if reachable and provisioned, else (None, error)."""
        health = self.get_health()
        conn = self._connection_settings()
        db_key = f"{role}_db"
        db_entry = next((d for d in health["databases"] if d["role"] == role), None)
        if not health["reachable"] or not db_entry or not db_entry["exists"]:
            return None, f"{role.title()} database '{conn.get(db_key, role)}' is unavailable"
        return conn[db_key], None

    def list_towns(self) -> dict[str, Any]:
        """Return all 42 towns with residents, treasury, stock supply, General Meeting status, and Chief."""
        db_name, err = self._require_db("game")
        if err or not db_name:
            return {"ok": False, "error": err or "Game DB unavailable", "towns": [], "rank_types": []}

        sql = """
IF OBJECT_ID('dbo.tbl_Village', 'U') IS NULL
    SELECT CAST(NULL AS INT) AS village_unique WHERE 1 = 0;
ELSE
    SELECT
        v.VillageUnique AS village_unique,
        ISNULL(v.TownName, '') AS name,
        ISNULL(v.Province, 0) AS province,
        ISNULL(gm.OnOff, 0) AS general_meeting_on,
        ISNULL(c.ResidentNum, 0) AS resident_num,
        ISNULL(CAST(c.Money AS BIGINT), 0) AS money,
        ISNULL(CAST(c.ProfitMoney AS BIGINT), 0) AS profit_money,
        ISNULL(c.TotalStockAmount, 0) AS total_stock,
        ISNULL(CAST(c.StockPrice AS BIGINT), 0) AS stock_price,
        ISNULL(CAST(c.BeginningPrice AS BIGINT), 0) AS beginning_price,
        ISNULL(c.CurStatus, 0) AS cur_status,
        ISNULL(so.Status, 0) AS offering_status,
        ISNULL(so.TotalOffering, 0) AS offering_total,
        ISNULL(so.StockAmount, 0) AS offering_per_person,
        ISNULL(CAST(so.Price AS BIGINT), 0) AS offering_price,
        ISNULL(r.PersonID, 0) AS chief_person_id,
        ISNULL(p.Name, '') AS chief_name,
        (SELECT COUNT(*) FROM dbo.tbl_Rank r2 WHERE r2.VillageUnique = v.VillageUnique AND r2.PersonID > 0) AS rank_count,
        (SELECT COUNT(DISTINCT si.PersonID) FROM dbo.tbl_StockItem si WHERE si.VillageUnique = v.VillageUnique AND si.Amount > 0) AS shareholder_count
    FROM dbo.tbl_Village v
    LEFT JOIN dbo.tbl_CityHall c ON c.VillageUnique = v.VillageUnique
    LEFT JOIN dbo.tbl_GeneralMeeting gm ON gm.VillageUnique = v.VillageUnique
    LEFT JOIN dbo.tbl_StockOffering so ON so.VillageUnique = v.VillageUnique
    LEFT JOIN dbo.tbl_Rank r ON r.VillageUnique = v.VillageUnique AND r.Type = 1
    LEFT JOIN dbo.tbl_Person p ON p.PersonID = r.PersonID
    WHERE v.VillageUnique BETWEEN 1 AND 42
    ORDER BY v.VillageUnique ASC;
"""
        res = self._run_ps_sql(db_name, sql)
        if not res.get("ok"):
            return {"ok": False, "error": res.get("error", "Town query failed"), "towns": [], "rank_types": []}
        towns = res.get("tables", [[]])[0]
        vnames = self._village_name_map()
        for row in towns:
            vu = int(row.get("village_unique") or 0)
            row["name"] = self._resolve_town_name(vu, str(row.get("name") or ""), vnames)
        ranks = [{"type": k, "name": v} for k, v in TOWN_RANK_NAMES.items()]
        return {"ok": True, "towns": towns, "rank_types": ranks}

    def get_town_detail(self, village_unique: int) -> dict[str, Any]:
        """Return detailed holders, shareholders, and residents for a single town."""
        if not (1 <= village_unique <= 42):
            return {"ok": False, "error": "village_unique must be 1..42"}
        db_name, err = self._require_db("game")
        if err or not db_name:
            return {"ok": False, "error": err or "Game DB unavailable"}

        sql = """
SELECT
    v.VillageUnique AS village_unique,
    ISNULL(v.TownName, '') AS name,
    ISNULL(gm.OnOff, 0) AS general_meeting_on,
    ISNULL(c.ResidentNum, 0) AS resident_num,
    ISNULL(CAST(c.Money AS BIGINT), 0) AS money,
    ISNULL(CAST(c.ProfitMoney AS BIGINT), 0) AS profit_money,
    ISNULL(c.TotalStockAmount, 0) AS total_stock,
    ISNULL(CAST(c.StockPrice AS BIGINT), 0) AS stock_price,
    ISNULL(so.Status, 0) AS offering_status,
    ISNULL(so.TotalOffering, 0) AS offering_total,
    ISNULL(so.StockAmount, 0) AS offering_per_person,
    ISNULL(CAST(so.Price AS BIGINT), 0) AS offering_price
FROM dbo.tbl_Village v
LEFT JOIN dbo.tbl_CityHall c ON c.VillageUnique = v.VillageUnique
LEFT JOIN dbo.tbl_GeneralMeeting gm ON gm.VillageUnique = v.VillageUnique
LEFT JOIN dbo.tbl_StockOffering so ON so.VillageUnique = v.VillageUnique
WHERE v.VillageUnique = @vu;

SELECT r.Type AS rank_type, r.PersonID AS person_id, ISNULL(p.Name, '') AS name
FROM dbo.tbl_Rank r
LEFT JOIN dbo.tbl_Person p ON p.PersonID = r.PersonID
WHERE r.VillageUnique = @vu AND r.PersonID > 0
ORDER BY r.Type ASC;

SELECT TOP 50 si.PersonID AS person_id, ISNULL(p.Name, '') AS name, si.Amount AS amount
FROM dbo.tbl_StockItem si
LEFT JOIN dbo.tbl_Person p ON p.PersonID = si.PersonID
WHERE si.VillageUnique = @vu AND si.Amount > 0
ORDER BY si.Amount DESC, si.PersonID ASC;

SELECT TOP 40 res.PersonID AS person_id, ISNULL(p.Name, '') AS name, ISNULL(res.Grade, 0) AS grade
FROM dbo.tbl_Resident res
LEFT JOIN dbo.tbl_Person p ON p.PersonID = res.PersonID
WHERE res.VillageUnique = @vu
ORDER BY res.Grade DESC, res.PersonID ASC;
"""
        res = self._run_ps_sql(db_name, sql, {"vu": village_unique})
        if not res.get("ok"):
            return {"ok": False, "error": res.get("error", "Town detail query failed")}
        tables = res.get("tables", [])
        town_rows = tables[0] if len(tables) > 0 else []
        if not town_rows:
            return {"ok": False, "error": f"Town #{village_unique} not found"}
        vnames = self._village_name_map()
        town_rows[0]["name"] = self._resolve_town_name(
            int(town_rows[0].get("village_unique") or village_unique),
            str(town_rows[0].get("name") or ""),
            vnames,
        )
        ranks = tables[1] if len(tables) > 1 else []
        for row in ranks:
            row["rank_name"] = TOWN_RANK_NAMES.get(int(row["rank_type"]), f"Rank {row['rank_type']}")
        return {
            "ok": True,
            "town": town_rows[0],
            "ranks": ranks,
            "shareholders": tables[2] if len(tables) > 2 else [],
            "residents": tables[3] if len(tables) > 3 else [],
        }

    def set_town_general_meeting(self, village_unique: int, enabled: bool) -> dict[str, Any]:
        """Enable or disable General Meeting (election / opening) for one town or all towns (0)."""
        if not (0 <= village_unique <= 42):
            return {"ok": False, "error": "village_unique must be 0 (all) or 1..42"}
        db_name, err = self._require_db("game")
        if err or not db_name:
            return {"ok": False, "error": err or "Game DB unavailable"}
        sql = """
IF @vu = 0
    UPDATE dbo.tbl_GeneralMeeting SET OnOff = @on WHERE VillageUnique BETWEEN 2 AND 42;
ELSE
    UPDATE dbo.tbl_GeneralMeeting SET OnOff = @on WHERE VillageUnique = @vu;
SELECT @@ROWCOUNT AS affected;
"""
        res = self._run_ps_sql(db_name, sql, {"vu": village_unique, "on": 1 if enabled else 0})
        if not res.get("ok"):
            return {"ok": False, "error": res.get("error", "Update failed")}
        affected = int((res.get("tables", [[{}]])[0] or [{}])[0].get("affected", 0))
        return {"ok": True, "village_unique": village_unique, "enabled": enabled, "affected": affected}

    def give_town_stock(self, char_name: str, village_unique: int, amount: int) -> dict[str, Any]:
        """Grant (or remove when negative) town shares for a character and sync CityHall total."""
        cname = char_name.strip()
        if not cname:
            return {"ok": False, "error": "Character name is required"}
        if not (1 <= village_unique <= 42):
            return {"ok": False, "error": "village_unique must be 1..42"}
        if amount == 0:
            return {"ok": False, "error": "Share amount must be non-zero"}
        db_name, err = self._require_db("game")
        if err or not db_name:
            return {"ok": False, "error": err or "Game DB unavailable"}

        sql = """
SET NOCOUNT ON;
DECLARE @pid INT = NULL, @actual NVARCHAR(40) = N'';
SELECT TOP 1 @pid = PersonID, @actual = Name FROM dbo.tbl_Person WHERE Name = @cname;
IF @pid IS NULL
BEGIN
    SELECT -1 AS status_code, 0 AS person_id, N'' AS player, 0 AS new_amount, 0 AS total_stock;
    RETURN;
END

BEGIN TRAN;
DECLARE @cur INT = NULL;
SELECT TOP 1 @cur = Amount FROM dbo.tbl_StockItem WHERE PersonID = @pid AND VillageUnique = @vu;

IF @amt > 0
BEGIN
    IF @cur IS NOT NULL
    BEGIN
        UPDATE dbo.tbl_StockItem SET Amount = Amount + @amt WHERE PersonID = @pid AND VillageUnique = @vu;
    END
    ELSE
    BEGIN
        DECLARE @slot INT = NULL;
        SELECT TOP 1 @slot = StockIndex FROM dbo.tbl_StockItem WHERE PersonID = @pid AND VillageUnique = 0 ORDER BY StockIndex ASC;
        IF @slot IS NOT NULL
        BEGIN
            UPDATE dbo.tbl_StockItem SET VillageUnique = @vu, Amount = @amt WHERE PersonID = @pid AND StockIndex = @slot;
        END
        ELSE
        BEGIN
            DECLARE @i INT = 0, @freeIdx INT = NULL;
            WHILE @i < 10 AND @freeIdx IS NULL
            BEGIN
                IF NOT EXISTS (SELECT 1 FROM dbo.tbl_StockItem WHERE PersonID = @pid AND StockIndex = @i)
                    SET @freeIdx = @i;
                SET @i = @i + 1;
            END
            IF @freeIdx IS NULL
            BEGIN
                ROLLBACK TRAN;
                SELECT -2 AS status_code, @pid AS person_id, @actual AS player, 0 AS new_amount, 0 AS total_stock;
                RETURN;
            END
            INSERT INTO dbo.tbl_StockItem (PersonID, StockIndex, VillageUnique, Amount, LossSwitch)
            VALUES (@pid, @freeIdx, @vu, @amt, 0);
        END
    END
    UPDATE dbo.tbl_CityHall SET TotalStockAmount = ISNULL(TotalStockAmount, 0) + @amt WHERE VillageUnique = @vu;
END
ELSE
BEGIN
    IF @cur IS NULL OR @cur <= 0
    BEGIN
        ROLLBACK TRAN;
        SELECT -3 AS status_code, @pid AS person_id, @actual AS player, 0 AS new_amount, 0 AS total_stock;
        RETURN;
    END
    DECLARE @removeAmt INT = -@amt;
    IF @removeAmt > @cur SET @removeAmt = @cur;
    IF @cur - @removeAmt <= 0
        UPDATE dbo.tbl_StockItem SET VillageUnique = 0, Amount = 0 WHERE PersonID = @pid AND VillageUnique = @vu;
    ELSE
        UPDATE dbo.tbl_StockItem SET Amount = @cur - @removeAmt WHERE PersonID = @pid AND VillageUnique = @vu;

    UPDATE dbo.tbl_CityHall
    SET TotalStockAmount = CASE WHEN ISNULL(TotalStockAmount, 0) >= @removeAmt THEN TotalStockAmount - @removeAmt ELSE 0 END
    WHERE VillageUnique = @vu;
END
COMMIT TRAN;

DECLARE @newAmt INT = ISNULL((SELECT TOP 1 Amount FROM dbo.tbl_StockItem WHERE PersonID = @pid AND VillageUnique = @vu), 0);
DECLARE @tot INT = ISNULL((SELECT TOP 1 TotalStockAmount FROM dbo.tbl_CityHall WHERE VillageUnique = @vu), 0);
SELECT 1 AS status_code, @pid AS person_id, @actual AS player, @newAmt AS new_amount, @tot AS total_stock;
"""
        res = self._run_ps_sql(db_name, sql, {"cname": cname, "vu": village_unique, "amt": amount})
        if not res.get("ok"):
            return {"ok": False, "error": res.get("error", "Stock grant failed")}
        row = (res.get("tables", [[]])[0] or [{}])[0]
        code = int(row.get("status_code", -9))
        if code == -1:
            return {"ok": False, "error": f"Character '{cname}' not found in GameDB"}
        if code == -2:
            return {"ok": False, "error": f"'{cname}' already holds stocks in the maximum 10 towns"}
        if code == -3:
            return {"ok": False, "error": f"'{cname}' holds no shares in town #{village_unique}"}
        if code != 1:
            return {"ok": False, "error": "Unexpected stock update result"}
        return {
            "ok": True,
            "person_id": int(row["person_id"]),
            "player": str(row["player"]),
            "village_unique": village_unique,
            "new_amount": int(row["new_amount"]),
            "total_stock": int(row["total_stock"]),
        }

    def set_town_rank(self, village_unique: int, rank_type: int, char_name: str | None) -> dict[str, Any]:
        """Assign or vacate a town head position (RANKTYPE_*) in GameDB and return IDs for live sync."""
        if not (1 <= village_unique <= 42):
            return {"ok": False, "error": "village_unique must be 1..42"}
        if rank_type not in TOWN_RANK_NAMES:
            return {"ok": False, "error": f"Unsupported rank_type {rank_type}"}
        db_name, err = self._require_db("game")
        if err or not db_name:
            return {"ok": False, "error": err or "Game DB unavailable"}

        cname = (char_name or "").strip()
        sql = """
SET NOCOUNT ON;
DECLARE @oldPid INT = ISNULL((SELECT TOP 1 PersonID FROM dbo.tbl_Rank WHERE VillageUnique = @vu AND [Type] = @rt), 0);
DECLARE @newPid INT = 0, @actual NVARCHAR(40) = N'';

IF @cname <> N''
BEGIN
    SELECT TOP 1 @newPid = PersonID, @actual = Name FROM dbo.tbl_Person WHERE Name = @cname;
    IF @newPid = 0
    BEGIN
        SELECT -1 AS status_code, 0 AS new_person_id, @oldPid AS old_person_id, N'' AS player;
        RETURN;
    END
END

BEGIN TRAN;
DELETE FROM dbo.tbl_Rank WHERE VillageUnique = @vu AND [Type] = @rt;
IF @oldPid > 0 AND OBJECT_ID('dbo.rasp_RankChangeLogSet', 'P') IS NOT NULL AND @oldPid <> @newPid
    EXEC dbo.rasp_RankChangeLogSet @vu, @rt, @oldPid, 0;

IF @newPid > 0
BEGIN
    DELETE FROM dbo.tbl_Rank WHERE PersonID = @newPid;
    INSERT INTO dbo.tbl_Rank (PersonID, [Type], VillageUnique) VALUES (@newPid, @rt, @vu);
    IF OBJECT_ID('dbo.rasp_RankChangeLogSet', 'P') IS NOT NULL
        EXEC dbo.rasp_RankChangeLogSet @vu, @rt, @newPid, 1;
END
COMMIT TRAN;

SELECT 1 AS status_code, @newPid AS new_person_id, @oldPid AS old_person_id, @actual AS player;
"""
        res = self._run_ps_sql(db_name, sql, {"vu": village_unique, "rt": rank_type, "cname": cname})
        if not res.get("ok"):
            return {"ok": False, "error": res.get("error", "Rank update failed")}
        row = (res.get("tables", [[]])[0] or [{}])[0]
        if int(row.get("status_code", 0)) == -1:
            return {"ok": False, "error": f"Character '{cname}' not found in GameDB"}
        return {
            "ok": True,
            "village_unique": village_unique,
            "rank_type": rank_type,
            "rank_name": TOWN_RANK_NAMES[rank_type],
            "new_person_id": int(row.get("new_person_id", 0) or 0),
            "old_person_id": int(row.get("old_person_id", 0) or 0),
            "player": str(row.get("player") or ""),
        }

    def get_dormancy_config(self) -> dict[str, Any]:
        """Read global Dormancy Event config and account counters from GZAccountDB."""
        db_name, err = self._require_db("account")
        if err or not db_name:
            return {"ok": False, "error": err or "Account DB unavailable"}

        sql = """
IF OBJECT_ID('dbo.tbl_DormancyConfig', 'U') IS NULL
    SELECT 0 AS exists_cfg, 0 AS Enabled, '2026-01-01' AS StartDate, '2099-12-31' AS EndDate, 30 AS OfflineDays, 30 AS DurationDays, '' AS UpdatedAt;
ELSE
    SELECT 1 AS exists_cfg, Enabled,
           CONVERT(VARCHAR(10), StartDate, 23) AS StartDate,
           CONVERT(VARCHAR(10), EndDate, 23) AS EndDate,
           OfflineDays, DurationDays,
           CONVERT(VARCHAR(19), UpdatedAt, 120) AS UpdatedAt
    FROM dbo.tbl_DormancyConfig WHERE ConfigID = 1;

SELECT
    (SELECT COUNT(*) FROM dbo.tbl_Account WHERE DormancyState = 1) AS dormant_accounts,
    CASE WHEN OBJECT_ID('dbo.tbl_DormancyAccount', 'U') IS NULL THEN 0
         ELSE (SELECT COUNT(*) FROM dbo.tbl_DormancyAccount) END AS tracked_rows,
    CASE WHEN OBJECT_ID('dbo.tbl_DormancyAccount', 'U') IS NULL THEN 0
         ELSE (SELECT ISNULL(SUM(DormancyPoint), 0) FROM dbo.tbl_DormancyAccount) END AS total_points;
"""
        res = self._run_ps_sql(db_name, sql)
        if not res.get("ok"):
            return {"ok": False, "error": res.get("error", "Dormancy query failed")}
        tables = res.get("tables", [])
        cfg_row = (tables[0] if len(tables) > 0 else [{}])[0] if (len(tables) > 0 and tables[0]) else {}
        stat_row = (tables[1] if len(tables) > 1 else [{}])[0] if (len(tables) > 1 and tables[1]) else {}
        return {
            "ok": True,
            "config": {
                "enabled": bool(cfg_row.get("Enabled", 0)),
                "start_date": str(cfg_row.get("StartDate") or "2026-01-01")[:10],
                "end_date": str(cfg_row.get("EndDate") or "2099-12-31")[:10],
                "offline_days": int(cfg_row.get("OfflineDays", 30) or 30),
                "duration_days": int(cfg_row.get("DurationDays", 30) or 30),
                "updated_at": str(cfg_row.get("UpdatedAt") or ""),
            },
            "stats": {
                "dormant_accounts": int(stat_row.get("dormant_accounts", 0) or 0),
                "tracked_rows": int(stat_row.get("tracked_rows", 0) or 0),
                "total_points": int(stat_row.get("total_points", 0) or 0),
            },
        }

    def save_dormancy_config(
        self,
        enabled: bool,
        start_date: str,
        end_date: str,
        offline_days: int = 30,
        duration_days: int = 30,
    ) -> dict[str, Any]:
        """Persist global Dormancy Event settings into GZAccountDB.dbo.tbl_DormancyConfig."""
        db_name, err = self._require_db("account")
        if err or not db_name:
            return {"ok": False, "error": err or "Account DB unavailable"}
        sql = """
IF OBJECT_ID('dbo.tbl_DormancyConfig', 'U') IS NULL
    THROW 50001, 'tbl_DormancyConfig table missing; run AccountDB schema migration.', 1;

UPDATE dbo.tbl_DormancyConfig
SET Enabled = @en,
    StartDate = CAST(@sdate AS DATETIME),
    EndDate = CAST(@edate AS DATETIME),
    OfflineDays = @off,
    DurationDays = @dur,
    UpdatedAt = GETDATE()
WHERE ConfigID = 1;
IF @@ROWCOUNT = 0
    INSERT INTO dbo.tbl_DormancyConfig (ConfigID, Enabled, StartDate, EndDate, OfflineDays, DurationDays, UpdatedAt)
    VALUES (1, @en, CAST(@sdate AS DATETIME), CAST(@edate AS DATETIME), @off, @dur, GETDATE());
SELECT 1 AS ok_flag;
"""
        res = self._run_ps_sql(
            db_name,
            sql,
            {
                "en": 1 if enabled else 0,
                "sdate": start_date,
                "edate": end_date,
                "off": max(1, min(int(offline_days), 3650)),
                "dur": max(1, min(int(duration_days), 365)),
            },
        )
        if not res.get("ok"):
            return {"ok": False, "error": res.get("error", "Failed saving Dormancy config")}
        return self.get_dormancy_config()

    def set_account_dormancy(
        self,
        account_id: str,
        dormancy_state: bool | None = None,
        points_delta: int = 0,
    ) -> dict[str, Any]:
        """Grant/revoke dormant flag or adjust DormancyPoint for an account in GZAccountDB."""
        aid = account_id.strip()
        if not aid:
            return {"ok": False, "error": "Account ID is required"}
        db_name, err = self._require_db("account")
        if err or not db_name:
            return {"ok": False, "error": err or "Account DB unavailable"}

        sql = """
SET NOCOUNT ON;
DECLARE @idnum INT = (SELECT TOP 1 IDNum FROM dbo.tbl_Account WHERE ID = @aid);
IF @idnum IS NULL
BEGIN
    SELECT -1 AS status_code, 0 AS idnum, 0 AS state, 0 AS points;
    RETURN;
END

IF @setState >= 0
BEGIN
    UPDATE dbo.tbl_Account SET DormancyState = @setState WHERE IDNum = @idnum;
END

IF OBJECT_ID('dbo.tbl_DormancyAccount', 'U') IS NOT NULL
BEGIN
    DECLARE @srv INT = ISNULL((SELECT TOP 1 ServerNum FROM dbo.tbl_DormancyAccount WHERE IDNum = @idnum ORDER BY ServerNum ASC), 100);
    IF NOT EXISTS (SELECT 1 FROM dbo.tbl_DormancyAccount WHERE IDNum = @idnum)
        INSERT INTO dbo.tbl_DormancyAccount (IDNum, ServerNum, DormancyPoint, DormancyTime, DormancyGetItem, DormancyDate)
        VALUES (@idnum, @srv, 0, 0, 0, CASE WHEN @setState = 1 THEN GETDATE() ELSE NULL END);
    ELSE IF @setState = 1
        UPDATE dbo.tbl_DormancyAccount SET DormancyDate = COALESCE(DormancyDate, GETDATE()) WHERE IDNum = @idnum;

    IF @ptsDelta <> 0
        UPDATE dbo.tbl_DormancyAccount
        SET DormancyPoint = CASE WHEN DormancyPoint + @ptsDelta < 0 THEN 0 ELSE DormancyPoint + @ptsDelta END
        WHERE IDNum = @idnum;
END

SELECT 1 AS status_code, @idnum AS idnum,
       ISNULL((SELECT DormancyState FROM dbo.tbl_Account WHERE IDNum = @idnum), 0) AS state,
       ISNULL((SELECT TOP 1 DormancyPoint FROM dbo.tbl_DormancyAccount WHERE IDNum = @idnum), 0) AS points;
"""
        set_state = -1 if dormancy_state is None else (1 if dormancy_state else 0)
        res = self._run_ps_sql(db_name, sql, {"aid": aid, "setState": set_state, "ptsDelta": int(points_delta)})
        if not res.get("ok"):
            return {"ok": False, "error": res.get("error", "Account Dormancy update failed")}
        row = (res.get("tables", [[]])[0] or [{}])[0]
        if int(row.get("status_code", 0)) == -1:
            return {"ok": False, "error": f"Account '{aid}' not found"}
        return {
            "ok": True,
            "account_id": aid,
            "idnum": int(row["idnum"]),
            "dormancy_state": bool(row["state"]),
            "dormancy_points": int(row["points"]),
        }

    def get_character_skills(self, char_name: str) -> dict[str, Any]:
        """Return a character's tbl_Skill rows (SkillUnique, SkillLevel, SkillExp) from GameDB."""
        cname = char_name.strip()
        if not cname:
            return {"ok": False, "error": "Character name is required"}
        game_db, err = self._require_db("game")
        if err or not game_db:
            return {"ok": False, "error": err or "Game database is unavailable"}

        sql = """
SET NOCOUNT ON;
DECLARE @pid INT = (SELECT TOP 1 PersonID FROM dbo.tbl_Person WHERE Name = @cname);
IF @pid IS NULL
    SELECT -1 AS status_code, 0 AS pid;
ELSE
    SELECT 1 AS status_code, @pid AS pid;

IF @pid IS NOT NULL
    SELECT SkillUnique, SkillLevel, SkillExp
    FROM dbo.tbl_Skill
    WHERE PersonID = @pid
    ORDER BY SkillUnique ASC;
"""
        res = self._run_ps_sql(game_db, sql, {"cname": cname})
        if not res.get("ok"):
            return {"ok": False, "error": res.get("error", "Failed loading character skills")}
        tables = res.get("tables", [])
        head = (tables[0] or [{}])[0] if tables else {}
        if int(head.get("status_code", -1)) == -1:
            return {"ok": False, "error": f"Character '{cname}' not found in GameDB"}
        skill_rows = tables[1] if len(tables) > 1 else []
        return {
            "ok": True,
            "player": cname,
            "person_id": int(head.get("pid", 0)),
            "skills": [
                {
                    "skill_unique": int(r.get("SkillUnique", 0)),
                    "skill_level": int(r.get("SkillLevel", 0)),
                    "skill_exp": int(r.get("SkillExp", 0)),
                }
                for r in skill_rows
            ],
        }

    def add_character_skill_exp(self, char_name: str, skill_unique: int, amount: int) -> dict[str, Any]:
        """Atomically increment (or insert) tbl_Skill.SkillExp for an offline character."""
        cname = char_name.strip()
        if not cname:
            return {"ok": False, "error": "Character name is required"}
        if skill_unique < 1 or skill_unique > 255:
            return {"ok": False, "error": "skill_unique must be between 1 and 255"}
        if amount <= 0:
            return {"ok": False, "error": "amount must be a positive integer"}
        game_db, err = self._require_db("game")
        if err or not game_db:
            return {"ok": False, "error": err or "Game database is unavailable"}

        sql = """
SET NOCOUNT ON;
DECLARE @pid INT = (SELECT TOP 1 PersonID FROM dbo.tbl_Person WHERE Name = @cname);
IF @pid IS NULL
BEGIN
    SELECT -1 AS status_code, 0 AS old_exp, 0 AS new_exp, 0 AS skill_level;
    RETURN;
END

DECLARE @oldExp INT = 0, @newExp INT = 0, @lvl INT = 0;
BEGIN TRAN;
IF EXISTS (SELECT 1 FROM dbo.tbl_Skill WITH (UPDLOCK, HOLDLOCK) WHERE PersonID = @pid AND SkillUnique = @su)
BEGIN
    SELECT @oldExp = SkillExp, @lvl = SkillLevel FROM dbo.tbl_Skill WHERE PersonID = @pid AND SkillUnique = @su;
    SET @newExp = @oldExp + @amt;
    UPDATE dbo.tbl_Skill SET SkillExp = @newExp WHERE PersonID = @pid AND SkillUnique = @su;
END
ELSE
BEGIN
    SET @newExp = @amt;
    INSERT INTO dbo.tbl_Skill (PersonID, SkillUnique, SkillLevel, SkillExp) VALUES (@pid, @su, 0, @amt);
END
COMMIT TRAN;

SELECT 1 AS status_code, @oldExp AS old_exp, @newExp AS new_exp, @lvl AS skill_level;
"""
        res = self._run_ps_sql(game_db, sql, {"cname": cname, "su": int(skill_unique), "amt": int(amount)})
        if not res.get("ok"):
            return {"ok": False, "error": res.get("error", "Failed updating character skill EXP")}
        row = (res.get("tables", [[]])[0] or [{}])[0]
        if int(row.get("status_code", -1)) == -1:
            return {"ok": False, "error": f"Character '{cname}' not found in GameDB"}
        return {
            "ok": True,
            "player": cname,
            "skill_unique": int(skill_unique),
            "added": int(amount),
            "old_exp": int(row.get("old_exp", 0)),
            "new_exp": int(row.get("new_exp", 0)),
            "skill_level": int(row.get("skill_level", 0)),
        }
