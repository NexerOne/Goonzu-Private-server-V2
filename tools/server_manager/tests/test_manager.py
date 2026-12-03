"""Unit and HTTP API smoke tests for the Luminary V2 Unified Server Manager."""

from __future__ import annotations

from http.client import HTTPConnection
import json
import os
from pathlib import Path
import struct
import tempfile
import threading
import unittest

from tools.server_manager.admin_client import AdminApiClient
from tools.server_manager.db_client import hash_password_pbkdf2, verify_password_pbkdf2
from tools.server_manager.config import (
    CONFIG_FILES,
    REPO_ROOT,
    SERVICE_SPECS,
    ensure_unified_config,
    parse_latest_version,
    parse_serverinfo,
    parse_setting_ini,
)
from tools.server_manager.log_aggregator import LogAggregator
from tools.server_manager.game_data import (
    ItemCatalog,
    NpcShopManager,
    decode_luminary_text,
    encode_luminary_ncr_text,
    ncr_decrypt,
    ncr_encrypt,
)
from tools.server_manager.master_client import (
    EXPECTED_REFRESH_TOTAL_SIZE,
    FRONT_REFRESH_STRUCT,
    GAME_REFRESH_STRUCT,
    GOONZUMC_REQUEST_GMORDER,
    HEADER_STRUCT,
    MASTERMSG_REPORT_SERVERREFRESHINFO,
    encode_gm_order,
    parse_refresh_packet,
)
from tools.server_manager.gm_catalog import GM_COMMANDS
import tools.server_manager.server as mgr_server
from tools.server_manager.server import DORMANCY_CATALOG, _write_dormancy_config_ini, create_server
from tools.server_manager.win32_proc import ProcessSampler, get_listening_ports_by_pid


class MasterProtocolTests(unittest.TestCase):
    def test_expected_refresh_size(self) -> None:
        self.assertEqual(EXPECTED_REFRESH_TOTAL_SIZE, 2039)

    def test_parse_refresh_packet_roundtrip(self) -> None:
        buf = bytearray(EXPECTED_REFRESH_TOTAL_SIZE)
        HEADER_STRUCT.pack_into(buf, 0, EXPECTED_REFRESH_TOTAL_SIZE, 0, MASTERMSG_REPORT_SERVERREFRESHINFO)
        off = HEADER_STRUCT.size
        struct.pack_into("<i", buf, off, 250)
        off += 4
        FRONT_REFRESH_STRUCT.pack_into(buf, off, 0, 1234, 12, 1, 1, 573)
        off += FRONT_REFRESH_STRUCT.size
        struct.pack_into("<H", buf, off, 0)  # auth
        off += 2
        struct.pack_into("<H", buf, off, 0)  # accountdb
        off += 2
        struct.pack_into("<H", buf, off, 1)  # usCount = 1 world
        off += 2

        # gameRefresh[0]
        GAME_REFRESH_STRUCT.pack_into(
            buf,
            off,
            0,      # usStatus
            7,      # usCurrentUserNum
            0, 0, 0, 0, 0,
            19,     # usMaxUserNum
            420,    # usCurrentNPCNum
            4,      # usDBLatency
            20,     # usFPS
            1, 1, 1,
            2,      # uiTradeServerSession
            98765,  # uiFrame
            3,      # uiNewCharNum
            1,      # uiDelCharNum
            7, 0,
        )
        # gameDBManagerRefresh[0]
        struct.pack_into("<H", buf, off + 40 * GAME_REFRESH_STRUCT.size, 0)

        parsed = parse_refresh_packet(bytes(buf))
        self.assertEqual(parsed["max_user_num"], 250)
        self.assertEqual(parsed["front"]["game_version"], 573)
        self.assertEqual(parsed["front"]["user_num"], 12)
        self.assertEqual(len(parsed["worlds"]), 1)
        w0 = parsed["worlds"][0]
        self.assertEqual(w0["user_num"], 7)
        self.assertEqual(w0["fps"], 20)
        self.assertEqual(w0["db_latency"], 4)
        self.assertEqual(w0["frame"], 98765)
        self.assertTrue(w0["front_connected"])
        self.assertEqual(w0["gamedb_status"], 0)

    def test_encode_gm_order(self) -> None:
        pkt = encode_gm_order("/nt Hello Luminary", world_id=1)
        self.assertEqual(len(pkt), 265)
        size, _chk, cmd = HEADER_STRUCT.unpack_from(pkt, 0)
        self.assertEqual(size, 265)
        self.assertEqual(cmd, GOONZUMC_REQUEST_GMORDER)
        world_id = struct.unpack_from("<i", pkt, 5 + 256)[0]
        self.assertEqual(world_id, 1)


class Win32ProcTests(unittest.TestCase):
    def test_self_metrics(self) -> None:
        sampler = ProcessSampler()
        info = sampler.sample(os.getpid())
        self.assertTrue(info["alive"])
        self.assertGreater(info["ram_mb"], 0.0)

    def test_tcp_table(self) -> None:
        ports = get_listening_ports_by_pid()
        self.assertIsInstance(ports, dict)


class ConfigParserTests(unittest.TestCase):
    def test_runtime_configs_parsed(self) -> None:
        self.assertEqual(len(SERVICE_SPECS), 1)
        self.assertEqual([s.name for s in SERVICE_SPECS], ["GameServer"])
        self.assertEqual(list(CONFIG_FILES.keys()), ["unified_config"])
        ucfg = ensure_unified_config()
        self.assertTrue(ucfg["enabled"])
        self.assertEqual(ucfg["front_port"], 5700)
        self.assertEqual(ucfg["game_port"], 4010)
        self.assertEqual(ucfg["admin_port"], 9095)
        self.assertTrue(ucfg["in_process_gamedb"])
        self.assertEqual(ucfg["account_db"]["database"], "GZAccountDB")


class HttpServerSmokeTests(unittest.TestCase):
    def test_api_endpoints(self) -> None:
        httpd, ctx = create_server("127.0.0.1", 0)
        port = httpd.server_address[1]
        t = threading.Thread(target=httpd.serve_forever, daemon=True)
        t.start()
        try:
            conn = HTTPConnection("127.0.0.1", port, timeout=15)
            for path in ("/api/status", "/api/logs", "/api/db/health", "/api/config", "/", "/styles.css", "/app.js"):
                conn.request("GET", path)
                resp = conn.getresponse()
                body = resp.read()
                self.assertEqual(resp.status, 200, f"{path} failed: {body!r}")
                if path.startswith("/api/"):
                    data = json.loads(body.decode("utf-8"))
                    self.assertIsInstance(data, dict)
                else:
                    self.assertGreater(len(body), 100)

            # Invalid GM command validation
            conn.request(
                "POST",
                "/api/admin/gm-command",
                body=json.dumps({"command": "missing_slash"}),
                headers={"Content-Type": "application/json"},
            )
            resp = conn.getresponse()
            resp.read()
            self.assertEqual(resp.status, 400)

            # Patch server endpoints & traversal guard
            conn.request("GET", "/api/patch/status")
            resp = conn.getresponse()
            pdata = json.loads(resp.read().decode("utf-8"))
            self.assertEqual(resp.status, 200)
            self.assertTrue(pdata.get("ok"))

            conn.request("POST", "/api/patch/rebuild", body=b"{}", headers={"Content-Type": "application/json"})
            resp = conn.getresponse()
            rdata = json.loads(resp.read().decode("utf-8"))
            self.assertEqual(resp.status, 200)
            self.assertTrue(rdata.get("ok"))

            conn.request("GET", "/patch/manifest.json")
            resp = conn.getresponse()
            mdata = json.loads(resp.read().decode("utf-8"))
            self.assertEqual(resp.status, 200)
            self.assertIn("files", mdata)
            self.assertIn("delete_files", mdata)
            self.assertIn("Goonzu.exe", mdata["delete_files"])

            # Verified GM catalog endpoint (must exclude removed Koinobory commands)
            conn.request("GET", "/api/gm/catalog")
            resp = conn.getresponse()
            cdata = json.loads(resp.read().decode("utf-8"))
            self.assertEqual(resp.status, 200)
            cmds = [c["command"] for c in cdata.get("commands", [])]
            self.assertGreaterEqual(len(cmds), 25)
            self.assertIn("/blackwar", cmds)
            self.assertIn("/money", cmds)
            self.assertNotIn("/skoinobory", cmds)

            # Removed koinobory bonus route should reject cleanly
            conn.request(
                "POST",
                "/api/admin/bonus",
                body=json.dumps({"type": "koinobory", "enabled": True}),
                headers={"Content-Type": "application/json"},
            )
            resp = conn.getresponse()
            resp.read()
            self.assertEqual(resp.status, 400)

            # Event schedule GET + validation check
            conn.request("GET", "/api/events/schedule")
            resp = conn.getresponse()
            edata = json.loads(resp.read().decode("utf-8"))
            self.assertEqual(resp.status, 200)
            self.assertIn("dark_army", edata.get("events", {}))
            self.assertIn("hunt_exp", edata.get("events", {}))
            self.assertIn("manu_exp", edata.get("events", {}))

            conn.request(
                "POST",
                "/api/events/schedule",
                body=json.dumps({"dark_army": {"enabled": True, "times": ["99:99", "18:00", "22:00"], "duration_min": 30}}),
                headers={"Content-Type": "application/json"},
            )
            resp = conn.getresponse()
            resp.read()
            self.assertEqual(resp.status, 400)

            # Reset password validation check (reject spaces / short password before DB)
            conn.request(
                "POST",
                "/api/db/accounts/reset-password",
                body=json.dumps({"account_id": "player1", "password": "x"}),
                headers={"Content-Type": "application/json"},
            )
            resp = conn.getresponse()
            resp.read()
            self.assertEqual(resp.status, 400)

            conn.request("GET", "/patch/files/../tools/server_manager/config.py")
            resp = conn.getresponse()
            resp.read()
            self.assertEqual(resp.status, 404)

            # Game items catalog search & NPC shops GET + validation
            conn.request("GET", "/api/game/items?q=sword&limit=10")
            resp = conn.getresponse()
            idata = json.loads(resp.read().decode("utf-8"))
            self.assertEqual(resp.status, 200)
            self.assertTrue(idata.get("ok"))
            self.assertGreater(len(idata.get("items", [])), 0)

            conn.request("GET", "/api/npc-shops")
            resp = conn.getresponse()
            sdata = json.loads(resp.read().decode("utf-8"))
            self.assertEqual(resp.status, 200)
            self.assertTrue(sdata.get("ok"))
            kinds = {v["kind"]: v for v in sdata.get("vendors", [])}
            self.assertIn("KIND_WAITINGWOMAN", kinds)
            self.assertIn("KIND_INVESTMENT", kinds)

            # Skills, Boxes, and Item Editor endpoints
            conn.request("GET", "/api/skills")
            resp = conn.getresponse()
            sk = json.loads(resp.read().decode("utf-8"))
            self.assertEqual(resp.status, 200)
            self.assertTrue(sk.get("ok"))
            self.assertGreaterEqual(len(sk.get("skills", [])), 31)

            conn.request("GET", "/api/boxes?q=13496")
            resp = conn.getresponse()
            bx = json.loads(resp.read().decode("utf-8"))
            self.assertEqual(resp.status, 200)
            self.assertTrue(any(b["unique"] == 13496 for b in bx.get("boxes", [])))

            conn.request("GET", "/api/boxes/detail?box_unique=13496")
            resp = conn.getresponse()
            bd = json.loads(resp.read().decode("utf-8"))
            self.assertEqual(resp.status, 200)
            self.assertEqual(bd["box"]["entries"][0]["item_unique"], 5761)

            conn.request("GET", "/api/item-editor/files")
            resp = conn.getresponse()
            ief = json.loads(resp.read().decode("utf-8"))
            self.assertEqual(resp.status, 200)
            self.assertGreater(len(ief.get("files", [])), 10)

            conn.request("GET", "/api/item-editor/items?premium_only=1&limit=10")
            resp = conn.getresponse()
            iei = json.loads(resp.read().decode("utf-8"))
            self.assertEqual(resp.status, 200)
            self.assertGreater(len(iei.get("items", [])), 0)

            conn.request(
                "POST",
                "/api/admin/add-skill-exp",
                body=json.dumps({"char_name": "", "skill_unique": 23, "amount": 100}),
                headers={"Content-Type": "application/json"},
            )
            resp = conn.getresponse()
            resp.read()
            self.assertEqual(resp.status, 400)

            conn.request(
                "POST",
                "/api/admin/give-item",
                body=json.dumps({"target": "player", "player": "", "item_unique": 24000, "qty": 1}),
                headers={"Content-Type": "application/json"},
            )
            resp = conn.getresponse()
            resp.read()
            self.assertEqual(resp.status, 400)

            conn.request(
                "POST",
                "/api/admin/give-item",
                body=json.dumps({"target": "player", "player": "Tester", "item_unique": 1, "qty": 1, "grade": "mythic"}),
                headers={"Content-Type": "application/json"},
            )
            resp = conn.getresponse()
            resp.read()
            self.assertEqual(resp.status, 400)

            conn.request(
                "POST",
                "/api/admin/wipe-inventory",
                body=json.dumps({"player": "", "scope": "inv"}),
                headers={"Content-Type": "application/json"},
            )
            resp = conn.getresponse()
            resp.read()
            self.assertEqual(resp.status, 400)

            conn.request(
                "POST",
                "/api/admin/wipe-inventory",
                body=json.dumps({"player": "Tester", "scope": "invalid"}),
                headers={"Content-Type": "application/json"},
            )
            resp = conn.getresponse()
            resp.read()
            self.assertEqual(resp.status, 400)

            conn.request(
                "POST",
                "/api/admin/quest/complete-step",
                body=json.dumps({"player": "", "quest_type": -1}),
                headers={"Content-Type": "application/json"},
            )
            resp = conn.getresponse()
            resp.read()
            self.assertEqual(resp.status, 400)

            conn.request(
                "POST",
                "/api/admin/quest/complete-step",
                body=json.dumps({"player": "Tester", "quest_type": "abc"}),
                headers={"Content-Type": "application/json"},
            )
            resp = conn.getresponse()
            resp.read()
            self.assertEqual(resp.status, 400)

            conn.request("GET", "/api/game/items?q=21401&limit=5")
            resp = conn.getresponse()
            templar = json.loads(resp.read().decode("utf-8"))
            self.assertEqual(resp.status, 200)
            templar_rows = [it for it in templar.get("items", []) if it["unique"] == 21401]
            self.assertEqual(len(templar_rows), 1)
            self.assertTrue(templar_rows[0]["supports_rarity"])
            self.assertEqual(templar_rows[0]["element_slot"], "weapon")

            for name_q, exp_uid, exp_elem in [
                ("Abel+Ring", 7668, "armor"),
                ("Dark+Knight+Ring", 7670, "armor"),
                ("Abel+Necklace", 1327, "armor"),
                ("Chocolate+Egg", 2852, "none"),
            ]:
                conn.request("GET", f"/api/game/items?q={name_q}&limit=5")
                resp = conn.getresponse()
                rows = json.loads(resp.read().decode("utf-8")).get("items", [])
                self.assertEqual(resp.status, 200)
                match = [r for r in rows if r["unique"] == exp_uid]
                self.assertEqual(len(match), 1, f"Expected {exp_uid} for {name_q}, got {rows}")
                self.assertEqual(match[0]["element_slot"], exp_elem)

            for bad_body in [
                {"target": "player", "player": "Tester", "item_unique": 21401, "qty": 1, "element": "plasma", "element_level": 5},
                {"target": "player", "player": "Tester", "item_unique": 21401, "qty": 1, "element": "fire", "element_level": 15},
            ]:
                conn.request(
                    "POST",
                    "/api/admin/give-item",
                    body=json.dumps(bad_body),
                    headers={"Content-Type": "application/json"},
                )
                resp = conn.getresponse()
                resp.read()
                self.assertEqual(resp.status, 400)

            conn.request(
                "POST",
                "/api/npc-shops/update",
                body=json.dumps({"npc_kind": "INVALID_NPC", "items": []}),
                headers={"Content-Type": "application/json"},
            )
            resp = conn.getresponse()
            resp.read()
            self.assertEqual(resp.status, 400)

            # Towns GET + validation checks
            conn.request("GET", "/api/towns")
            resp = conn.getresponse()
            tdata = json.loads(resp.read().decode("utf-8"))
            self.assertEqual(resp.status, 200)
            self.assertTrue(tdata.get("ok"), tdata)
            self.assertEqual(len(tdata.get("towns", [])), 42)
            self.assertEqual(len(tdata.get("rank_types", [])), 16)
            for t in tdata.get("towns", []):
                tname = str(t.get("name") or "")
                self.assertTrue(tname and "?" not in tname, f"Corrupted town name: {t}")
            self.assertEqual(tdata["towns"][0]["name"], "Ankaran")
            self.assertEqual(tdata["towns"][1]["name"], "Trania")

            conn.request("GET", "/api/towns/detail?village_unique=2")
            resp = conn.getresponse()
            tdet = json.loads(resp.read().decode("utf-8"))
            self.assertEqual(resp.status, 200)
            self.assertTrue(tdet.get("ok"), tdet)
            self.assertEqual(tdet["town"]["village_unique"], 2)
            self.assertEqual(tdet["town"]["name"], "Trania")

            conn.request("GET", "/api/towns/detail?village_unique=999")
            resp = conn.getresponse()
            resp.read()
            self.assertEqual(resp.status, 400)

            for ep, payload in [
                ("/api/towns/open", {"village_unique": 99, "enabled": True}),
                ("/api/towns/funds", {"village_unique": 2, "amount": 0}),
                ("/api/towns/stock-offer", {"village_unique": 2, "action": "bad"}),
                ("/api/towns/give-stock", {"player": "", "village_unique": 2, "amount": 100}),
                ("/api/towns/give-stock", {"player": "Tester", "village_unique": 2, "amount": 0}),
                ("/api/towns/set-rank", {"village_unique": 2, "rank_type": 999, "player": "Tester"}),
                ("/api/admin/gm-mode", {"player": "", "enabled": True}),
                ("/api/admin/restore-organs", {"player": ""}),
                ("/api/events/dormancy", {"enabled": True, "start_date": "bad-date", "end_date": "2099-12-31"}),
                ("/api/events/dormancy", {"enabled": True, "start_date": "2026-12-31", "end_date": "2026-01-01"}),
                ("/api/events/dormancy/account", {"account_id": "", "dormancy_state": True}),
                ("/api/events/dormancy/account", {"account_id": "test", "points_delta": "abc"}),
                ("/api/visibility/items/toggle", {"item_unique": 0, "hidden": True}),
                ("/api/visibility/mobs/toggle", {"kind_type": "", "hidden": True}),
                ("/api/visibility/hunting-grounds/toggle", {"map_index": 0, "hidden": True}),
                ("/api/map-editor/launch", {"map_file": "../../secret.map"}),
                ("/api/map-editor/gates/delete", {"unique": 0}),
            ]:
                conn.request(
                    "POST",
                    ep,
                    body=json.dumps(payload),
                    headers={"Content-Type": "application/json"},
                )
                resp = conn.getresponse()
                resp.read()
                self.assertEqual(resp.status, 400, f"Expected 400 for {ep} {payload}")

            # Dormancy GET + item catalog check
            conn.request("GET", "/api/events/dormancy")
            resp = conn.getresponse()
            ddata = json.loads(resp.read().decode("utf-8"))
            self.assertEqual(resp.status, 200)
            self.assertTrue(ddata.get("ok"), ddata)
            self.assertEqual(len(ddata.get("items", [])), 22)
            self.assertIn("enabled", ddata.get("config", {}))

            for gp in ("/api/visibility/summary", "/api/map-editor/status", "/api/map-editor/maps", "/api/map-editor/gates"):
                conn.request("GET", gp)
                r2 = conn.getresponse()
                gdata = json.loads(r2.read().decode("utf-8"))
                self.assertEqual(r2.status, 200, f"GET {gp} failed: {gdata}")
                self.assertTrue(gdata.get("ok"), f"GET {gp} not ok: {gdata}")

            conn.close()
        finally:
            httpd.shutdown()
            ctx.close()
            httpd.server_close()

    def test_dormancy_ini_and_gm_catalog_entries(self) -> None:
        self.assertEqual(len(DORMANCY_CATALOG), 22)
        cmds = {c["command"] for c in GM_COMMANDS}
        # Only commands that exist as real GM orders on the server and act on a target.
        # /townopen, /dormancy, /syncrank, /syncstock, /collection, /title,
        # /reloadboxes and /addskillexp were never implemented server-side.
        for req in ("/cityhallon", "/cityhalloff", "/gm", "/gmmode",
                    "/restoreorgans", "/organs", "/refreshstock", "/refreshinvest",
                    "/setStockoffer", "/endStockoffer", "/lotterystock",
                    "/clearinv", "/questclear", "/incskillexp", "/addvillagescore"):
            self.assertIn(req, cmds)
        for gone in ("/townopen", "/dormancy", "/syncrank", "/syncstock",
                     "/collection", "/title", "/reloadboxes", "/addskillexp",
                     "/wipeinv", "/questskip", "/townfunds", "/setlevel",
                     "/heal", "/warp", "/giveitemall"):
            self.assertNotIn(gone, cmds)
        self.assertEqual(mgr_server.MANAGER_BUILD, "2026-12-03-v13")

        orig_runtime = mgr_server.RUNTIME_DIR
        with tempfile.TemporaryDirectory() as td:
            mgr_server.RUNTIME_DIR = Path(td)
            try:
                p = _write_dormancy_config_ini(
                    {"enabled": True, "start_date": "2026-05-01", "end_date": "2026-06-01", "duration_days": 45}
                )
                self.assertTrue(p.is_file())
                txt = p.read_text(encoding="ascii")
                self.assertIn("Enabled=1\n", txt)
                self.assertIn("Start=2026-05-01\n", txt)
                self.assertIn("End=2026-06-01\n", txt)
                self.assertIn("DurationDays=45\n", txt)
            finally:
                mgr_server.RUNTIME_DIR = orig_runtime

    def test_ncr_and_npc_shop_roundtrip(self) -> None:
        sample = b"Hello\tWorld\r\n12345\r\n"
        enc = ncr_encrypt(sample, key=ord("M"))
        self.assertEqual(enc[:3], b"NCR")
        self.assertEqual(ncr_decrypt(enc), sample)

        cat = ItemCatalog()
        cat.ensure_loaded()
        self.assertLessEqual(len(cat._items), 2900)
        for it in cat._items:
            self.assertFalse(
                any(
                    ("\uac00" <= ch <= "\ud7a3") or ("\u3040" <= ch <= "\u30ff") or ("\u4e00" <= ch <= "\u9fff")
                    for ch in it.name
                ),
                f"Non-English chars found in {it.unique}: {it.name!r}",
            )
        hits = cat.search("Bamboo Sword", limit=5)
        self.assertTrue(any(h["unique"] == 1 and h["supports_rarity"] and h["element_slot"] == "weapon" for h in hits))
        wukong = cat.search("20302", limit=5)
        self.assertTrue(any(h["unique"] == 20302 and not h["supports_rarity"] for h in wukong))
        warranty_items = [it for it in cat._items if it.default_warranty_days > 0]
        self.assertGreater(len(warranty_items), 100)

        with tempfile.TemporaryDirectory() as td:
            src_sell = REPO_ROOT.parent / "Luminary_Client" / "Data" / "NPCSellList.txt"
            srv_copy = Path(td) / "server_NPCSellList.txt"
            cli_copy = Path(td) / "client_NPCSellList.txt"
            srv_copy.write_bytes(src_sell.read_bytes())

            mgr = NpcShopManager(cat, server_sell_path=srv_copy, client_sell_path=cli_copy)
            shops = {v["kind"]: v for v in mgr.get_shops()["vendors"]}
            angelet_items = shops["KIND_WAITINGWOMAN"]["items"]
            self.assertGreater(len(angelet_items), 0)

            updated = [{"item_unique": 1, "price": 777}] + [
                {"item_unique": x["item_unique"], "price": x["price"]} for x in angelet_items
            ]
            res = mgr.update_shop("KIND_WAITINGWOMAN", updated)
            self.assertTrue(res["ok"])
            self.assertTrue(res["client_synced"])
            self.assertEqual(cli_copy.read_bytes(), srv_copy.read_bytes())

            reloaded = {v["kind"]: v for v in mgr.get_shops()["vendors"]}
            self.assertEqual(reloaded["KIND_WAITINGWOMAN"]["items"][0]["item_unique"], 1)
            self.assertEqual(reloaded["KIND_WAITINGWOMAN"]["items"][0]["price"], 777)
            decoded = decode_luminary_text(srv_copy.read_bytes())
            self.assertIn("KIND_QIUXIMM", decoded)
            _ = encode_luminary_ncr_text(decoded)

    def test_dedicated_lan_patch_http_server(self) -> None:
        from tools.server_manager.patch_server import create_patch_http_server

        patch_srv = create_patch_http_server("127.0.0.1", 0)
        port = patch_srv.server_address[1]
        t = threading.Thread(target=patch_srv.serve_forever, daemon=True)
        t.start()
        try:
            conn = HTTPConnection("127.0.0.1", port, timeout=15)
            for mpath in ("/manifest.json", "/patch/manifest.json"):
                conn.request("GET", mpath)
                resp = conn.getresponse()
                data = json.loads(resp.read().decode("utf-8"))
                self.assertEqual(resp.status, 200)
                self.assertIn("files", data)

            conn.request("GET", "/patch/files/../tools/server_manager/config.py")
            resp = conn.getresponse()
            resp.read()
            self.assertEqual(resp.status, 404)
            conn.close()
        finally:
            patch_srv.shutdown()
            patch_srv.server_close()

    def test_content_visibility_and_map_editor_isolated(self) -> None:
        import shutil
        from tools.server_manager.content_manager import (
            ContentVisibilityManager,
            MapEditorManager,
            read_map_header,
        )

        # Verify cltMapHeader binary layout on real MainMap.map if present
        main_map = REPO_ROOT.parent / "Luminary_Client" / "Map" / "MainMap" / "MainMap.map"
        if main_map.is_file():
            hdr = read_map_header(main_map)
            self.assertIsNotNone(hdr)
            assert hdr is not None
            self.assertEqual(hdr["width"], 800)
            self.assertEqual(hdr["height"], 800)
            self.assertEqual(hdr["tileset2"], 90)

        src_gs = REPO_ROOT / "runtime" / "GameServer"
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            srv_d = root / "srv"
            cli_d = root / "cli"
            pat_d = root / "patch"
            st_p = root / "visibility_state.json"

            (srv_d / "Item" / "Data").mkdir(parents=True)
            (srv_d / "Data").mkdir(parents=True)
            (srv_d / "TextMgr").mkdir(parents=True)
            shutil.copy2(src_gs / "Item/Data/ItemTypeSwordE.txt", srv_d / "Item/Data/ItemTypeSwordE.txt")
            for f in ("KindInfo_Create.txt", "mapinfoE.txt", "HuntMapInfo.txt", "GateInfoE.txt", "MapTypeInfo.txt"):
                shutil.copy2(src_gs / "Data" / f, srv_d / "Data" / f)
            for tf in ("TextMgr_Item_ENG.ntx", "TextMgr_Text_ENG.ntx"):
                shutil.copy2(src_gs / "TextMgr" / tf, srv_d / "TextMgr" / tf)
            (srv_d / "Map" / "ShuriPalace1").mkdir(parents=True)
            shutil.copy2(src_gs / "Map/ShuriPalace1/ShuriPalace1.map", srv_d / "Map/ShuriPalace1/ShuriPalace1.map")

            vis = ContentVisibilityManager(server_dir=srv_d, client_dir=cli_d, patch_dir=pat_d, state_path=st_p)

            # 1. Item Hide & Unhide round-trip
            r_hide_item = vis.set_item_hidden(1, True)
            self.assertTrue(r_hide_item["ok"])
            listed_hidden = vis.list_items(query="Bamboo", hidden_only=True)
            self.assertTrue(any(it["unique"] == 1 and it["hidden"] for it in listed_hidden["items"]))
            self.assertTrue((pat_d / "Item/Data/ItemTypeSwordE.txt").is_file())
            r_unhide_item = vis.set_item_hidden(1, False)
            self.assertTrue(r_unhide_item["ok"])
            self.assertFalse(any(it["unique"] == 1 for it in vis.list_items(query="Bamboo", hidden_only=True)["items"]))

            # 2. Mob Hide & Unhide round-trip
            r_hide_mob = vis.set_mob_hidden("KIND_RACCOON", True)
            self.assertTrue(r_hide_mob["ok"])
            self.assertTrue(any(m["kind_type"] == "KIND_RACCOON" and m["hidden"] for m in vis.list_mobs(query="KIND_RACCOON")["mobs"]))
            r_unhide_mob = vis.set_mob_hidden("KIND_RACCOON", False)
            self.assertTrue(r_unhide_mob["ok"])
            self.assertTrue(any(m["kind_type"] == "KIND_RACCOON" and not m["hidden"] for m in vis.list_mobs(query="KIND_RACCOON")["mobs"]))

            # 3. Hunting Ground Hide & Unhide round-trip
            before_hg = next(h for h in vis.list_hunting_grounds()["hunting_grounds"] if h["map_index"] == 158)
            self.assertTrue(before_hg["in_hunt_list"])
            self.assertGreater(before_hg["incoming_gates"], 0)
            self.assertTrue(vis.set_hunting_ground_hidden(158, True)["ok"])
            hidden_hg = next(h for h in vis.list_hunting_grounds(hidden_only=True)["hunting_grounds"] if h["map_index"] == 158)
            self.assertFalse(hidden_hg["in_hunt_list"])
            self.assertEqual(hidden_hg["incoming_gates"], 0)
            self.assertTrue(vis.set_hunting_ground_hidden(158, False)["ok"])
            restored_hg = next(h for h in vis.list_hunting_grounds()["hunting_grounds"] if h["map_index"] == 158)
            self.assertTrue(restored_hg["in_hunt_list"])
            self.assertEqual(restored_hg["incoming_gates"], before_hg["incoming_gates"])

            # 4. Map Editor CRUD + Clone
            me = MapEditorManager(server_dir=srv_d, client_dir=cli_d, patch_dir=pat_d)
            res_clone = me.clone_map(158, 470, "TestDungeon", "TestDungeon1", min_level=50, max_level=120)
            self.assertTrue(res_clone["ok"], res_clone)
            self.assertTrue((pat_d / "Map/TestDungeon1/TestDungeon1.map").is_file())
            self.assertTrue(me.update_map_info(470, {"min_level": 60, "block_warp": 0})["ok"])
            saved_gate = me.save_gate({"src_map": 0, "src_x": 100, "src_y": 100, "dst_map": 470, "dst_x": 20, "dst_y": 20, "desc": "Test"})
            self.assertTrue(saved_gate["ok"])
            self.assertTrue(any(g["dst_map"] == 470 for g in me.list_gates(map_index=470)["gates"]))
            self.assertTrue(me.delete_gate(saved_gate["unique"])["ok"])
            self.assertFalse(any(g["dst_map"] == 470 for g in me.list_gates(map_index=470)["gates"]))

        # Verify live repo map names contain zero NoName and zero Hangul
        real_me = MapEditorManager()
        real_maps = real_me.list_maps()
        self.assertTrue(real_maps["ok"])
        for m in real_maps["maps"]:
            mname = str(m["map_name"])
            self.assertNotEqual(mname.lower(), "noname", f"Unresolved NoName on {m['map_index']}")
            self.assertFalse(any("\uac00" <= ch <= "\ud7a3" for ch in mname), f"Hangul map name: {mname}")

    def test_town_name_resolution_replaces_question_marks(self) -> None:
        from tools.server_manager.db_client import DbClient

        name_map = {1: "Ankaran", 2: "Trania"}
        self.assertEqual(DbClient._resolve_town_name(1, "???", name_map), "Ankaran")
        self.assertEqual(DbClient._resolve_town_name(2, "????", name_map), "Trania")
        self.assertEqual(DbClient._resolve_town_name(1, "", name_map), "Ankaran")
        self.assertEqual(DbClient._resolve_town_name(1, "Custom Town", name_map), "Custom Town")
        self.assertEqual(DbClient._resolve_town_name(99, "", name_map), "Town #99")

    def test_skill_catalog_loads_all_skills(self) -> None:
        from tools.server_manager.game_data import SkillCatalog

        cat = SkillCatalog()
        skills = cat.list_skills()
        self.assertGreaterEqual(len(skills), 31)
        fish = cat.get(23)
        self.assertIsNotNone(fish)
        self.assertEqual(fish["code"], "FISH")
        self.assertTrue(fish["name"])

    def test_box_manager_and_item_editor_roundtrip(self) -> None:
        import shutil
        from tools.server_manager.box_manager import BoxDropManager
        from tools.server_manager.item_editor import ItemStatEditor

        src_gs = REPO_ROOT / "runtime" / "GameServer"
        with tempfile.TemporaryDirectory() as tmp:
            troot = Path(tmp)
            srv_d = troot / "GameServer"
            cli_d = troot / "Luminary_Client"
            pat_d = troot / "patch_files"
            for sub in ("Data", "Item/Data", "TextMgr", "ServerData/Box"):
                (srv_d / sub).mkdir(parents=True, exist_ok=True)
            (cli_d / "Data").mkdir(parents=True, exist_ok=True)
            (cli_d / "Item/Data").mkdir(parents=True, exist_ok=True)

            for df in ("BoxInfo.txt", "BoxUnique.txt", "GachaBox.txt"):
                shutil.copy2(src_gs / "Data" / df, srv_d / "Data" / df)
            for tf in ("TextMgr_Item_ENG.ntx", "TextMgr_Text_ENG.ntx"):
                shutil.copy2(src_gs / "TextMgr" / tf, srv_d / "TextMgr" / tf)
            for itf in ("ItemTypeBoxE.txt", "ItemTypeItemBoxE.txt", "ItemTypeAnimalE.txt", "ItemTypeAvatarRingE.txt", "ItemTypeDressE.txt"):
                shutil.copy2(src_gs / "Item/Data" / itf, srv_d / "Item/Data" / itf)

            catalog = ItemCatalog([srv_d / "Item/Data"])
            bm = BoxDropManager(server_dir=srv_d, client_dir=cli_d, patch_dir=pat_d, item_catalog=catalog)

            # Reject bad probability sum
            bad = bm.save_box_table(13496, [{"item_unique": 5761, "min_num": 1, "max_num": 1, "use_date": 0, "probability": 500, "can_notice": 0}])
            self.assertFalse(bad["ok"])

            # Save valid Knucker Dragon Box drop table
            good = bm.save_box_table(13496, [{"item_unique": 5761, "min_num": 1, "max_num": 1, "use_date": 0, "probability": 10000, "can_notice": 1}], box_type=1)
            self.assertTrue(good["ok"], good)
            detail = bm.get_box_detail(13496)
            self.assertTrue(detail["ok"])
            self.assertEqual(detail["box"]["source"], "custom")
            self.assertEqual(detail["box"]["entries"][0]["item_unique"], 5761)
            self.assertEqual(detail["box"]["entries"][0]["probability"], 10000)

            # ItemStatEditor handles duplicate AddLuk header in ItemTypeAvatarRingE.txt cleanly
            ie = ItemStatEditor(server_dir=srv_d, client_dir=cli_d, patch_dir=pat_d, item_catalog=catalog)
            ring_items = ie.list_items(file_name="ItemTypeAvatarRingE.txt", limit=5)["items"]
            self.assertGreater(len(ring_items), 0)
            uid = ring_items[0]["unique"]
            ring_detail = ie.get_item(uid, file_name="ItemTypeAvatarRingE.txt")
            self.assertTrue(ring_detail["ok"])
            cols = ring_detail["item"]["columns"]
            # Find disambiguated second AddLuk column (AddHnd)
            hnd_col = next(c for c in cols if "AddHnd" in c["label"])
            self.assertEqual(hnd_col["header"], "AddLuk")
            save_res = ie.save_item(uid, "ItemTypeAvatarRingE.txt", [{"col_index": hnd_col["col_index"], "value": "99"}])
            self.assertTrue(save_res["ok"], save_res)
            self.assertTrue((pat_d / "Item/Data/ItemTypeAvatarRingE.txt").is_file())
            reloaded = ie.get_item(uid, file_name="ItemTypeAvatarRingE.txt")["item"]["columns"]
            self.assertEqual(next(c for c in reloaded if c["col_index"] == hnd_col["col_index"])["value"], "99")


class UnifiedAdminApiTests(unittest.TestCase):
    def test_ensure_unified_config_and_bearer_auth(self) -> None:
        from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

        with tempfile.TemporaryDirectory() as tmp:
            cfg_path = Path(tmp) / "UnifiedServer.json"
            ucfg = ensure_unified_config(cfg_path)
            self.assertTrue(cfg_path.is_file())
            self.assertTrue(ucfg["enabled"])
            self.assertTrue(ucfg["in_process_gamedb"])
            self.assertGreaterEqual(len(ucfg["admin_token"]), 64)
            token = ucfg["admin_token"]
            seen_orders: list[str] = []

            class MockAdminHandler(BaseHTTPRequestHandler):
                def log_message(self, format: str, *args) -> None:
                    return

                def _authorized(self) -> bool:
                    return self.headers.get("Authorization") == f"Bearer {token}"

                def _json(self, code: int, payload: dict) -> None:
                    raw = json.dumps(payload).encode("utf-8")
                    self.send_response(code)
                    self.send_header("Content-Type", "application/json")
                    self.send_header("Content-Length", str(len(raw)))
                    self.end_headers()
                    self.wfile.write(raw)

                def do_GET(self) -> None:
                    if not self._authorized():
                        self._json(401, {"ok": False, "error": "Unauthorized"})
                        return
                    if self.path == "/v1/health":
                        self._json(200, {
                            "ok": True,
                            "world_id": 1,
                            "fps": 20,
                            "user_num": 3,
                            "max_user_num": 500,
                            "npc_num": 410,
                            "db_latency": 2,
                            "frame": 1234,
                            "front_gateway_ok": True,
                            "auth_db_ok": True,
                            "game_db_ok": True,
                            "front_sessions": 1,
                            "pending_auth_tickets": 2,
                        })
                    else:
                        self._json(404, {"ok": False})

                def do_POST(self) -> None:
                    length = int(self.headers.get("Content-Length", "0") or 0)
                    raw_body = self.rfile.read(length) if length else b""
                    if not self._authorized():
                        self._json(401, {"ok": False, "error": "Unauthorized"})
                        return
                    body = json.loads(raw_body.decode("utf-8")) if raw_body else {}
                    if self.path == "/v1/gm-order":
                        seen_orders.append(body.get("order", ""))
                        self._json(200, {"ok": True, "executed": True, "result": True, "order": body.get("order", "")})
                    elif self.path == "/v1/reload-config":
                        self._json(200, {"ok": True, "message": "reloaded"})
                    else:
                        self._json(404, {"ok": False})

            srv = ThreadingHTTPServer(("127.0.0.1", 0), MockAdminHandler)
            port = srv.server_address[1]
            t = threading.Thread(target=srv.serve_forever, daemon=True)
            t.start()
            logs = LogAggregator(Path(tmp) / "logs", Path(tmp))
            try:
                # Reject missing / wrong bearer token
                bad_client = AdminApiClient("127.0.0.1", port, lambda: "wrong-token", logs, poll_interval=10.0)
                try:
                    ok_bad, msg_bad = bad_client.send_gm_order("/nt fail")
                    self.assertFalse(ok_bad)
                    self.assertIn("Unauthorized", msg_bad)
                    st_bad, _ = bad_client._request("GET", "/v1/health")
                    self.assertEqual(st_bad, 401)
                finally:
                    bad_client.stop()

                # Valid bearer token succeeds & populates get_snapshot()
                client = AdminApiClient("127.0.0.1", port, lambda: token, logs, poll_interval=0.1)
                try:
                    for _ in range(25):
                        snap = client.get_snapshot()
                        if snap.get("connected"):
                            break
                        threading.Event().wait(0.05)
                    snap = client.get_snapshot()
                    self.assertTrue(snap["connected"])
                    self.assertEqual(snap["mode"], "unified_http")
                    self.assertEqual(snap["refresh"]["worlds"][0]["fps"], 20)
                    self.assertEqual(snap["refresh"]["worlds"][0]["user_num"], 3)

                    ok, _msg = client.send_gm_order("/nt Hello Unified")
                    self.assertTrue(ok)
                    self.assertEqual(seen_orders, ["/nt Hello Unified"])

                    ok_r, _msg_r = client.reload_config()
                    self.assertTrue(ok_r)
                finally:
                    client.stop()
            finally:
                logs.stop()
                srv.shutdown()
                srv.server_close()


class PasswordHashTests(unittest.TestCase):
    def test_pbkdf2_hashing_and_legacy_verification(self) -> None:
        h1 = hash_password_pbkdf2("MySecret99!")
        h2 = hash_password_pbkdf2("MySecret99!")
        self.assertTrue(h1.startswith("$pbkdf2-sha256$100000$"))
        self.assertNotEqual(h1, h2)
        self.assertTrue(verify_password_pbkdf2("MySecret99!", h1))
        self.assertTrue(verify_password_pbkdf2("MySecret99!", h2))
        self.assertFalse(verify_password_pbkdf2("WrongPass", h1))
        self.assertTrue(verify_password_pbkdf2("legacyPw", "legacyPw"))
        self.assertFalse(verify_password_pbkdf2("legacyPw", "other"))

    def test_migrate_plaintext_passwords(self) -> None:
        from unittest.mock import patch
        from tools.server_manager.db_client import DbClient

        client = DbClient()
        hashed_existing = hash_password_pbkdf2("alreadyHashed1")
        updates: list[dict[str, object]] = []

        def fake_sql(db_name: str, sql: str, params=None):
            if sql.strip().upper().startswith("SELECT"):
                return {"ok": True, "tables": [[{"IDNum": 2, "ID": "player1", "UserPW": "123"}, {"IDNum": 3, "ID": "empty", "UserPW": ""}]]}
            updates.append(dict(params or {}))
            return {"ok": True, "tables": [[{"affected": 1}]]}

        with patch.object(client, "_find_account_table", return_value=(True, "tbl_Account", "")), \
             patch.object(client, "_run_ps_sql", side_effect=fake_sql):
            res = client.migrate_plaintext_passwords()

        self.assertTrue(res["ok"])
        self.assertEqual(res["migrated"], 1)
        self.assertEqual(len(updates), 1)
        self.assertEqual(updates[0]["idnum"], 2)
        self.assertTrue(str(updates[0]["pw"]).startswith("$pbkdf2-sha256$100000$"))
        self.assertTrue(verify_password_pbkdf2("123", str(updates[0]["pw"])))
        self.assertFalse(verify_password_pbkdf2("123", hashed_existing))


if __name__ == "__main__":
    unittest.main()
