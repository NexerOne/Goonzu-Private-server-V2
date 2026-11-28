"""Unit and HTTP API smoke tests for the Luminary V2 Unified Server Manager."""

from __future__ import annotations

from http.client import HTTPConnection
import json
import os
import struct
import threading
import unittest

from tools.server_manager.config import (
    CONFIG_FILES,
    SERVICE_SPECS,
    parse_latest_version,
    parse_serverinfo,
    parse_setting_ini,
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
from tools.server_manager.server import create_server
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
        self.assertEqual(len(SERVICE_SPECS), 8)
        si = parse_serverinfo(CONFIG_FILES["serverinfo"])
        master = si["sections"]["masterserver"]
        self.assertRegex(master["PublicIP"], r"^\d+\.\d+\.\d+\.\d+$")
        self.assertEqual(master["ClientListenPort"], "8200")
        self.assertEqual(master["ServiceArea"], "ENGLISH")
        self.assertEqual(len(si["worlds"]), 1)
        ini = parse_setting_ini(CONFIG_FILES["logdb_ini"])
        self.assertEqual(ini["LOGDB"]["ServerIP"], r".\SQLEXPRESS")
        self.assertEqual(parse_latest_version(CONFIG_FILES["versioninfo"]), 573)


class HttpServerSmokeTests(unittest.TestCase):
    def test_api_endpoints(self) -> None:
        httpd, ctx = create_server("127.0.0.1", 0)
        port = httpd.server_address[1]
        t = threading.Thread(target=httpd.serve_forever, daemon=True)
        t.start()
        try:
            conn = HTTPConnection("127.0.0.1", port, timeout=5)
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
            conn.close()
        finally:
            httpd.shutdown()
            ctx.close()
            httpd.server_close()

    def test_dedicated_lan_patch_http_server(self) -> None:
        from tools.server_manager.patch_server import create_patch_http_server

        patch_srv = create_patch_http_server("127.0.0.1", 0)
        port = patch_srv.server_address[1]
        t = threading.Thread(target=patch_srv.serve_forever, daemon=True)
        t.start()
        try:
            conn = HTTPConnection("127.0.0.1", port, timeout=5)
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


if __name__ == "__main__":
    unittest.main()
