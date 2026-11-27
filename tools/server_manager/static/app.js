(() => {
  "use strict";

  const state = {
    logs: [],
    lastStatus: null,
    activeTab: "dashboard",
  };

  const $ = (id) => document.getElementById(id);

  function esc(str) {
    return String(str ?? "").replace(/[&<>"']/g, (c) => ({
      "&": "&amp;",
      "<": "&lt;",
      ">": "&gt;",
      '"': "&quot;",
      "'": "&#39;",
    }[c]));
  }

  function formatUptime(sec) {
    if (!sec || sec <= 0) return "--";
    const h = Math.floor(sec / 3600);
    const m = Math.floor((sec % 3600) / 60);
    const s = sec % 60;
    if (h > 0) return `${h}h ${m}m`;
    if (m > 0) return `${m}m ${s}s`;
    return `${s}s`;
  }

  function toast(message, ok = true) {
    const el = document.createElement("div");
    el.className = `toast ${ok ? "ok" : "err"}`;
    el.textContent = message;
    $("toast-stack").appendChild(el);
    setTimeout(() => el.remove(), 3800);
  }

  async function api(url, method = "GET", body = null) {
    const opts = { method, headers: {} };
    if (body !== null) {
      opts.headers["Content-Type"] = "application/json";
      opts.body = JSON.stringify(body);
    }
    const resp = await fetch(url, opts);
    const data = await resp.json().catch(() => ({}));
    if (!resp.ok && data.error) {
      throw new Error(data.error);
    }
    return data;
  }

  function switchTab(tabId) {
    state.activeTab = tabId;
    document.querySelectorAll(".nav-item").forEach((btn) => {
      btn.classList.toggle("active", btn.dataset.tab === tabId);
    });
    document.querySelectorAll(".tab-panel").forEach((panel) => {
      panel.classList.toggle("active", panel.id === `tab-${tabId}`);
    });
    if (tabId === "database") refreshDbHealth();
    if (tabId === "config") loadConfigOverview();
  }

  function renderStatus(data) {
    state.lastStatus = data;

    // Sidebar state
    const cState = data.cluster_state || "OFFLINE";
    $("cluster-state-text").textContent = cState;
    const dot = $("cluster-dot");
    dot.className = "dot " + (cState === "ONLINE" ? "online" : cState === "OFFLINE" ? "offline" : "warn");
    $("game-version-badge").textContent = data.game_version ? `v${data.game_version}` : "v---";

    const mConn = Boolean(data.master_protocol && data.master_protocol.connected);
    $("master-dot").className = "mini-dot " + (mConn ? "online" : "offline");
    $("master-link-text").textContent = mConn ? "Master TCP: Connected" : "Master TCP: Disconnected";

    $("side-services-up").textContent = `${data.running_count} / ${data.total_count}`;
    const tel = data.telemetry || {};
    $("side-players").textContent = String(tel.user_count || 0);

    // Operation / Countdown banner
    const op = data.operation || {};
    const banner = $("op-banner");
    if (op.active) {
      banner.classList.remove("hidden");
      $("op-phase").textContent = op.phase || op.mode || "Working...";
      $("op-countdown").textContent = op.remaining_sec > 0 ? `${op.remaining_sec}s` : "";
      const pct = op.total ? Math.round((op.progress / op.total) * 100) : 0;
      $("op-progress-bar").style.width = `${pct}%`;
      $("btn-cancel-graceful").classList.toggle("hidden", op.mode !== "graceful");
    } else {
      banner.classList.add("hidden");
    }

    // Header badges
    const maint = Boolean(tel.maintenance_mode);
    const pillMaint = $("pill-maint");
    pillMaint.textContent = maint ? "Maintenance: LOCKED" : "Logins: Open";
    pillMaint.className = "pill " + (maint ? "warn" : "on");

    const pExp = $("pill-bonus-exp");
    pExp.textContent = tel.bonus_exp ? "EXP Bonus: ON" : "EXP Bonus: Off";
    pExp.className = "pill " + (tel.bonus_exp ? "on" : "");

    const pMake = $("pill-bonus-make");
    pMake.textContent = tel.bonus_make ? "Craft Bonus: ON" : "Craft Bonus: Off";
    pMake.className = "pill " + (tel.bonus_make ? "on" : "");

    // KPIs
    $("kpi-services").textContent = `${data.running_count} / ${data.total_count}`;
    $("kpi-services-sub").textContent = data.running_count === 0
      ? "All services stopped"
      : `${data.total_count - data.running_count} stopped`;

    $("kpi-players").textContent = String(tel.user_count || 0);
    $("kpi-players-sub").textContent = `Peak: ${tel.max_user_count || 0} | NPCs: ${tel.npc_count || 0}`;

    $("kpi-fps").textContent = `${tel.fps || 0} FPS`;
    $("kpi-db-init").textContent = tel.db_init_complete ? "World DB Ready" : "World DB Pending";

    const dbh = data.db_health || {};
    $("kpi-db-latency").textContent = dbh.reachable ? `${tel.db_latency_ms || dbh.latency_ms || 0} ms` : "Offline";
    $("kpi-sql-status").textContent = dbh.reachable
      ? (dbh.all_provisioned ? "All 3 DBs Online" : "SQL Up (DBs Not Created)")
      : "SQL Unreachable";

    $("kpi-ram").textContent = `${data.total_ram_mb || 0} MB`;
    $("kpi-cpu").textContent = `CPU: ${data.total_cpu_percent || 0}%`;

    // Dashboard Matrix
    const matrix = $("dashboard-matrix");
    matrix.innerHTML = (data.services || []).map((s) => `
      <div class="matrix-card">
        <div class="matrix-top">
          <span>${esc(s.display_name)}</span>
          <span class="status-tag ${s.running ? "running" : "stopped"}">${esc(s.status)}</span>
        </div>
        <div class="matrix-meta">
          <span>PID: ${s.pid || "--"}</span>
          <span>${s.ram_mb || 0} MB / ${s.cpu_percent || 0}%</span>
        </div>
        <div class="matrix-meta">
          <span>Ports: ${esc((s.listening_ports || []).join(", ") || "none")}</span>
          <span>${formatUptime(s.uptime_sec)}</span>
        </div>
      </div>
    `).join("");

    // Online Players Table
    const players = tel.players || [];
    $("online-count-badge").textContent = String(players.length);
    const pBody = $("online-players-body");
    if (players.length === 0) {
      pBody.innerHTML = `<tr><td colspan="9" class="empty-cell">No online players</td></tr>`;
    } else {
      pBody.innerHTML = players.map((p) => `
        <tr>
          <td><strong>${esc(p.name)}</strong></td>
          <td>${esc(p.account_id)}</td>
          <td>${p.level}</td>
          <td>${p.map_index}</td>
          <td>(${p.x}, ${p.y})</td>
          <td>${Number(p.money || 0).toLocaleString()}</td>
          <td>${p.gm_level}</td>
          <td>${esc(p.ip || "")}</td>
          <td>
            <button class="btn btn-xs btn-warn" data-kick="${esc(p.name)}">Kick</button>
            <button class="btn btn-xs btn-danger" data-ban="${esc(p.name)}">Ban</button>
          </td>
        </tr>
      `).join("");
    }

    // Services Tab Table
    $("services-table-body").innerHTML = (data.services || []).map((s) => `
      <tr>
        <td>T${s.tier}</td>
        <td><strong>${esc(s.display_name)}</strong><div class="muted">${esc(s.description)}</div></td>
        <td><span class="status-tag ${s.running ? "running" : "stopped"}">${esc(s.status)}</span></td>
        <td>${s.pid || "--"}</td>
        <td>${s.cpu_percent || 0}%</td>
        <td>${s.ram_mb || 0} MB</td>
        <td>${esc((s.listening_ports || []).join(", ") || (s.expected_ports || []).map((p) => `(${p})`).join(", "))}</td>
        <td>${formatUptime(s.uptime_sec)}</td>
        <td>
          <div class="btn-row">
            <button class="btn btn-xs btn-primary" data-svc="${esc(s.name)}" data-act="start">Start</button>
            <button class="btn btn-xs btn-danger" data-svc="${esc(s.name)}" data-act="stop">Stop</button>
            <button class="btn btn-xs" data-svc="${esc(s.name)}" data-act="restart">Restart</button>
            ${s.is_gui ? `<button class="btn btn-xs" data-svc="${esc(s.name)}" data-act="window" data-visible="${!s.window_visible}">${s.window_visible ? "Hide UI" : "Show UI"}</button>` : ""}
          </div>
        </td>
      </tr>
    `).join("");

    renderDbHealth(dbh);
  }

  function renderDbHealth(dbh) {
    if (!dbh) return;
    $("db-server-name").textContent = dbh.server || "--";
    $("db-meta-badge").textContent = dbh.reachable
      ? `${dbh.version} (${dbh.auth_mode}, ${dbh.latency_ms} ms)`
      : "Unreachable";

    $("db-cards").innerHTML = (dbh.databases || []).map((d) => `
      <div class="db-card">
        <div class="matrix-top">
          <span>${esc(d.name)}</span>
          <span class="status-tag ${d.exists ? "running" : "stopped"}">${esc(d.state)}</span>
        </div>
        <div class="muted">Role: ${esc(d.role)}</div>
        <div class="muted">Size: ${d.size_mb || 0} MB | Sessions: ${d.sessions || 0}</div>
      </div>
    `).join("");

    const alertBox = $("db-alert-box");
    if (!dbh.reachable) {
      alertBox.textContent = `SQL Server unreachable: ${dbh.error || "Check SQLEXPRESS service."}`;
      alertBox.classList.remove("hidden");
    } else if (!dbh.all_provisioned) {
      alertBox.textContent = "SQL Server is running, but game databases are not created/restored yet (db/ scripts pending).";
      alertBox.classList.remove("hidden");
    } else {
      alertBox.classList.add("hidden");
    }
  }

  function renderLogs() {
    const svc = $("log-service-filter").value;
    const lvl = $("log-level-filter").value;
    const q = $("log-search").value.trim().toLowerCase();
    const viewer = $("log-viewer");
    const filtered = state.logs.filter((e) => {
      if (svc !== "all" && e.service !== svc) return false;
      if (lvl !== "ALL" && e.level !== lvl) return false;
      if (q && !e.message.toLowerCase().includes(q) && !e.service.toLowerCase().includes(q)) return false;
      return true;
    }).slice(-500);

    viewer.innerHTML = filtered.map((e) => `
      <div class="log-line">
        <span class="log-ts">${esc(e.ts)}</span>
        <span class="log-svc">[${esc(e.service)}]</span>
        <span class="log-lvl-${esc(e.level)}">${esc(e.message)}</span>
      </div>
    `).join("");

    if ($("log-autoscroll").checked) {
      viewer.scrollTop = viewer.scrollHeight;
    }
  }

  function appendLogEntry(entry) {
    state.logs.push(entry);
    if (state.logs.length > 2000) state.logs.shift();
    renderLogs();
  }

  async function initialLoad() {
    try {
      const [status, logs] = await Promise.all([api("/api/status"), api("/api/logs?limit=300")]);
      renderStatus(status);
      state.logs = logs.entries || [];
      renderLogs();
    } catch (err) {
      toast(err.message, false);
    }
  }

  function startSSE() {
    const es = new EventSource("/api/events");
    es.addEventListener("status", (ev) => {
      try { renderStatus(JSON.parse(ev.data)); } catch (_) {}
    });
    es.addEventListener("log", (ev) => {
      try { appendLogEntry(JSON.parse(ev.data)); } catch (_) {}
    });
    es.onerror = () => {
      // EventSource automatically retries; keep UI responsive
    };
  }

  async function refreshDbHealth() {
    try {
      const dbh = await api("/api/db/health?force=1");
      renderDbHealth(dbh);
    } catch (err) {
      toast(err.message, false);
    }
  }

  async function searchAccounts() {
    const q = $("acc-search").value.trim();
    const body = $("accounts-body");
    try {
      const res = await api(`/api/db/accounts?q=${encodeURIComponent(q)}`);
      if (!res.available) {
        body.innerHTML = `<tr><td colspan="5" class="empty-cell">${esc(res.reason)}</td></tr>`;
        return;
      }
      const list = res.accounts || [];
      body.innerHTML = list.length ? list.map((a) => `
        <tr>
          <td>${a.id_num}</td>
          <td><strong>${esc(a.account_id)}</strong></td>
          <td>${a.gm_level}</td>
          <td>${a.status ? "BANNED" : "ACTIVE"}</td>
          <td>
            <button class="btn btn-xs" data-acc-gm="${esc(a.account_id)}">Set GM</button>
            <button class="btn btn-xs ${a.status ? "btn-primary" : "btn-danger"}" data-acc-ban="${esc(a.account_id)}" data-cur="${a.status ? 1 : 0}">${a.status ? "Unban" : "Ban"}</button>
          </td>
        </tr>
      `).join("") : `<tr><td colspan="5" class="empty-cell">No matching accounts</td></tr>`;
    } catch (err) {
      toast(err.message, false);
    }
  }

  async function searchChars() {
    const q = $("char-search").value.trim();
    const body = $("chars-body");
    try {
      const res = await api(`/api/db/characters?q=${encodeURIComponent(q)}`);
      if (!res.available) {
        body.innerHTML = `<tr><td colspan="5" class="empty-cell">${esc(res.reason)}</td></tr>`;
        return;
      }
      const list = res.characters || [];
      body.innerHTML = list.length ? list.map((c) => `
        <tr>
          <td>${c.person_id}</td>
          <td><strong>${esc(c.name)}</strong></td>
          <td>${c.level}</td>
          <td>${Number(c.money || 0).toLocaleString()}</td>
          <td>${c.map_index}</td>
        </tr>
      `).join("") : `<tr><td colspan="5" class="empty-cell">No matching characters</td></tr>`;
    } catch (err) {
      toast(err.message, false);
    }
  }

  async function loadConfigOverview() {
    try {
      const cfg = await api("/api/config");
      const m = ((cfg.serverinfo || {}).sections || {}).masterserver || {};
      const acc = ((cfg.serverinfo || {}).sections || {}).accountdb || {};
      if (m.PublicIP) $("sync-public-ip").value = m.PublicIP;
      if (m.PrivateIP) $("sync-private-ip").value = m.PrivateIP;
      if (acc.PublicIP) $("sync-db-ip").value = acc.PublicIP;
      try {
        const patch = await api("/api/patch/status");
        if (patch.ok) {
          $("patch-file-count").textContent = String(patch.file_count ?? 0);
          $("patch-total-bytes").textContent = formatBytes(patch.total_bytes ?? 0);
          $("patch-manifest-url").textContent = patch.patch_url || `${location.origin}/patch/manifest.json`;
          $("patch-updated-at").textContent = patch.updated_at ? patch.updated_at.slice(0, 19).replace("T", " ") : "-";
        }
      } catch (_) {}
      await loadSelectedConfigFile();
    } catch (err) {
      toast(err.message, false);
    }
  }

  async function loadSelectedConfigFile() {
    const key = $("cfg-file-select").value;
    try {
      const res = await api(`/api/config/file?key=${encodeURIComponent(key)}`);
      $("cfg-file-path").textContent = res.path || "";
      $("cfg-editor").value = res.content || "";
    } catch (err) {
      toast(err.message, false);
    }
  }

  function wireEvents() {
    $("nav-menu").addEventListener("click", (ev) => {
      const btn = ev.target.closest(".nav-item");
      if (btn) switchTab(btn.dataset.tab);
    });
    $("btn-goto-logs").addEventListener("click", () => switchTab("services"));

    $("btn-start-all").addEventListener("click", async () => {
      try {
        const res = await api("/api/cluster/start", "POST", {});
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    });
    $("btn-stop-all").addEventListener("click", async () => {
      try {
        const res = await api("/api/cluster/stop", "POST", {});
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    });

    $("btn-open-graceful").addEventListener("click", () => $("graceful-modal").classList.remove("hidden"));
    $("btn-graceful-close").addEventListener("click", () => $("graceful-modal").classList.add("hidden"));
    $("btn-graceful-confirm").addEventListener("click", async () => {
      try {
        const res = await api("/api/cluster/graceful-restart", "POST", {
          countdown_sec: Number($("graceful-sec").value || 0),
          message: $("graceful-msg").value,
          restart: $("graceful-restart-chk").checked,
        });
        $("graceful-modal").classList.add("hidden");
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    });
    $("btn-cancel-graceful").addEventListener("click", async () => {
      try {
        const res = await api("/api/cluster/graceful-cancel", "POST", {});
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    });

    // Per-service table actions
    $("services-table-body").addEventListener("click", async (ev) => {
      const btn = ev.target.closest("button[data-svc]");
      if (!btn) return;
      const svc = btn.dataset.svc;
      const act = btn.dataset.act;
      const body = act === "window" ? { visible: btn.dataset.visible === "true" } : {};
      try {
        const res = await api(`/api/service/${encodeURIComponent(svc)}/${act}`, "POST", body);
        toast(res.message, res.ok);
        await initialLoad();
      } catch (e) { toast(e.message, false); }
    });

    // Online player inline Kick/Ban
    $("online-players-body").addEventListener("click", async (ev) => {
      const kickBtn = ev.target.closest("button[data-kick]");
      if (kickBtn) {
        const res = await api("/api/admin/player/kick", "POST", { name: kickBtn.dataset.kick });
        toast(res.message, res.ok);
        return;
      }
      const banBtn = ev.target.closest("button[data-ban]");
      if (banBtn) {
        const res = await api("/api/admin/player/ban", "POST", { name: banBtn.dataset.ban, days: 1, reason: "Admin ban" });
        toast(res.message, res.ok);
      }
    });

    // Logs filtering
    ["log-service-filter", "log-level-filter"].forEach((id) => $(id).addEventListener("change", renderLogs));
    $("log-search").addEventListener("input", renderLogs);
    $("btn-clear-logs").addEventListener("click", async () => {
      await api("/api/logs/clear", "POST", {});
      state.logs = [];
      renderLogs();
    });

    // Admin tab actions
    $("btn-announce-nt").addEventListener("click", async () => {
      try {
        const res = await api("/api/admin/announce", "POST", { message: $("announce-text").value, mode: "nt" });
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    });
    $("btn-announce-admin").addEventListener("click", async () => {
      try {
        const res = await api("/api/admin/announce", "POST", { message: $("announce-text").value, mode: "ntadmin" });
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    });
    document.querySelectorAll(".preset-msg").forEach((b) => {
      b.addEventListener("click", () => { $("announce-text").value = b.dataset.msg; });
    });

    $("btn-maint-on").addEventListener("click", async () => {
      const res = await api("/api/admin/maintenance", "POST", { enabled: true });
      toast(res.message, res.ok);
    });
    $("btn-maint-off").addEventListener("click", async () => {
      const res = await api("/api/admin/maintenance", "POST", { enabled: false });
      toast(res.message, res.ok);
    });
    $("btn-kick-all").addEventListener("click", async () => {
      const res = await api("/api/admin/gm-command", "POST", { command: "/out" });
      toast(res.message, res.ok);
    });

    document.querySelectorAll("button[data-bonus]").forEach((b) => {
      b.addEventListener("click", async () => {
        const res = await api("/api/admin/bonus", "POST", { type: b.dataset.bonus, enabled: b.dataset.on === "1" });
        toast(res.message, res.ok);
      });
    });

    $("btn-player-kick").addEventListener("click", async () => {
      try {
        const res = await api("/api/admin/player/kick", "POST", { name: $("mod-char-name").value });
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    });
    $("btn-player-ban").addEventListener("click", async () => {
      try {
        const res = await api("/api/admin/player/ban", "POST", {
          name: $("mod-char-name").value,
          days: Number($("mod-ban-days").value || 1),
          reason: $("mod-ban-reason").value,
        });
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    });
    $("btn-player-unban").addEventListener("click", async () => {
      try {
        const res = await api("/api/admin/player/unban", "POST", { name: $("mod-char-name").value });
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    });

    document.querySelectorAll(".reload-btn").forEach((b) => {
      b.addEventListener("click", async () => {
        const target = b.dataset.target;
        const res = await api("/api/admin/reload", "POST", { target });
        toast(res.message, res.ok);
      });
    });

    const runRawGm = async () => {
      const cmd = $("gm-raw-input").value.trim();
      if (!cmd) return;
      try {
        const res = await api("/api/admin/gm-command", "POST", { command: cmd });
        $("gm-console-out").textContent += `\n> ${cmd}\n${res.message}`;
        $("gm-console-out").scrollTop = $("gm-console-out").scrollHeight;
        toast(res.message, res.ok);
      } catch (e) {
        $("gm-console-out").textContent += `\n> ${cmd}\nERROR: ${e.message}`;
        toast(e.message, false);
      }
    };
    $("btn-gm-send").addEventListener("click", runRawGm);
    $("gm-raw-input").addEventListener("keydown", (ev) => {
      if (ev.key === "Enter") runRawGm();
    });

    // Database & Accounts
    $("btn-refresh-db").addEventListener("click", refreshDbHealth);
    $("btn-search-accounts").addEventListener("click", searchAccounts);
    $("btn-search-chars").addEventListener("click", searchChars);
    $("btn-create-account").addEventListener("click", async () => {
      try {
        const res = await api("/api/db/accounts", "POST", {
          account_id: $("acc-new-id").value,
          password: $("acc-new-pw").value,
          gm_level: Number($("acc-new-gm").value || 0),
        });
        toast(`Created account ${res.account_id}`, true);
        await searchAccounts();
      } catch (e) { toast(e.message, false); }
    });
    $("accounts-body").addEventListener("click", async (ev) => {
      const gmBtn = ev.target.closest("button[data-acc-gm]");
      if (gmBtn) {
        const lvl = prompt(`Enter GM level (0-110) for ${gmBtn.dataset.accGm}:`, "105");
        if (lvl === null) return;
        const res = await api("/api/db/accounts/update", "POST", { account_id: gmBtn.dataset.accGm, gm_level: Number(lvl) });
        toast(res.ok ? "Updated GM level" : res.error, res.ok);
        await searchAccounts();
        return;
      }
      const banBtn = ev.target.closest("button[data-acc-ban]");
      if (banBtn) {
        const cur = banBtn.dataset.cur === "1";
        const res = await api("/api/db/accounts/update", "POST", { account_id: banBtn.dataset.accBan, banned: !cur });
        toast(res.ok ? "Updated ban status" : res.error, res.ok);
        await searchAccounts();
      }
    });

    // Config & Network
    $("btn-sync-ip").addEventListener("click", async () => {
      try {
        const res = await api("/api/config/sync-ip", "POST", {
          public_ip: $("sync-public-ip").value,
          private_ip: $("sync-private-ip").value,
          db_ip: $("sync-db-ip").value,
        });
        toast(res.ok ? "Synced serverinfo.txt and Setting.ini" : res.error, res.ok);
        await loadSelectedConfigFile();
      } catch (e) { toast(e.message, false); }
    });
    $("cfg-file-select").addEventListener("change", loadSelectedConfigFile);
    $("btn-cfg-load").addEventListener("click", loadSelectedConfigFile);
    $("btn-cfg-save").addEventListener("click", async () => {
      try {
        const res = await api("/api/config/file", "POST", {
          key: $("cfg-file-select").value,
          content: $("cfg-editor").value,
        });
        toast(res.ok ? `Saved ${res.path}` : res.error, res.ok);
      } catch (e) { toast(e.message, false); }
    });
    $("btn-rebuild-patch").addEventListener("click", async () => {
      try {
        const res = await api("/api/patch/rebuild", "POST", {});
        toast(res.ok ? `Patch manifest rebuilt (${res.file_count} files)` : res.error, res.ok);
        await loadConfigOverview();
      } catch (e) { toast(e.message, false); }
    });
  }

  wireEvents();
  initialLoad();
  startSSE();
})();
