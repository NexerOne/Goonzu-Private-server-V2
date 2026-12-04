(() => {
  "use strict";

  const state = {
    logs: [],
    lastStatus: null,
    activeTab: "dashboard",
    gmCatalog: [],
    gmCategory: "ALL",
    scheduleLoadedOnce: false,
    dropTables: {},
    itemNames: {},
    itemNamesLoaded: false,
    resetPwAccount: "",
    shopsData: null,
    selectedShopKind: "KIND_WAITINGWOMAN",
    shopDraftItems: [],
    towns: [],
    rankTypes: [],
    selectedTownUnique: 2,
    dormancy: null,
    skillsCatalog: [],
    boxFilter: "all",
    boxesList: [],
    selectedBoxUnique: 0,
    boxDraftEntries: [],
    boxDraftType: 1,
    ieFiles: [],
    ieItems: [],
    selectedEditorItem: null,
  };

  const $ = (id) => document.getElementById(id);

  function formatBytes(bytes) {
    const n = Number(bytes || 0);
    if (n < 1024) return `${n} B`;
    if (n < 1024 * 1024) return `${(n / 1024).toFixed(1)} KB`;
    if (n < 1024 * 1024 * 1024) return `${(n / (1024 * 1024)).toFixed(2)} MB`;
    return `${(n / (1024 * 1024 * 1024)).toFixed(2)} GB`;
  }

  function formatCountdown(sec) {
    const s = Math.max(0, Number(sec || 0));
    if (s <= 0) return "";
    const m = Math.floor(s / 60);
    const rem = s % 60;
    return `${m}m ${String(rem).padStart(2, "0")}s left`;
  }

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
    if (tabId === "events") { loadEventSchedule(); loadDormancyEvent(); loadDropTables(); }
    if (tabId === "admin" && state.gmCatalog.length === 0) loadGmCatalog();
    if (tabId === "admin") {
      searchItemsInto("give-item-search", "give-item-results", "give-item-id", "give-item-selected");
      loadSkillsCatalog();
    }
    if (tabId === "shops") loadNpcShops();
    if (tabId === "boxes") {
      loadBoxes();
      searchItemsInto("box-add-search", "box-add-results", "box-add-id", "box-add-selected");
    }
    if (tabId === "itemeditor") loadItemEditorTab();
    if (tabId === "towns") loadTowns();
    if (tabId === "visibility") loadVisibilityTab();
    if (tabId === "mapeditor") loadMapEditorTab();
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
    $("master-link-text").textContent = mConn ? "Admin API: Connected" : "Admin API: Disconnected";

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

    const pDark = $("pill-dark-army");
    const baOn = Boolean(tel.black_war_active);
    pDark.textContent = baOn
      ? `Dark Army: ACTIVE${tel.black_war_left_sec ? ` (${Math.ceil(tel.black_war_left_sec / 60)}m)` : ""}`
      : "Dark Army: Idle";
    pDark.className = "pill " + (baOn ? "warn" : "");

    const pExp = $("pill-bonus-exp");
    const expPct = tel.bonus_exp ? (tel.bonus_exp_pct || 200) : 100;
    pExp.textContent = tel.bonus_exp ? `Hunt EXP: ${expPct}%` : "Hunt EXP: 100%";
    pExp.className = "pill " + (tel.bonus_exp ? "on" : "");

    const pMake = $("pill-bonus-make");
    const makePct = tel.bonus_make ? (tel.bonus_make_pct || 200) : 100;
    pMake.textContent = tel.bonus_make ? `Craft EXP: ${makePct}%` : "Craft EXP: 100%";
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
            <button class="btn btn-xs btn-primary" data-give="${esc(p.name)}">Give Item</button>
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
    renderEventLiveStatus(data.event_schedule, tel);
    syncGmTargetSelect(players);
  }

  function syncGmTargetSelect(players) {
    state.onlinePlayers = players || [];
    const sel = $("gm-target-select");
    if (!sel) return;
    const prev = sel.value;
    const opts = ['<option value="">-- Select online player --</option>'];
    state.onlinePlayers.forEach((p) => {
      opts.push(`<option value="${esc(p.name)}">${esc(p.name)} (Lv.${p.level}, Map ${p.map_index})</option>`);
    });
    sel.innerHTML = opts.join("");
    if (prev && state.onlinePlayers.some((p) => p.name === prev)) {
      sel.value = prev;
    }
    syncGmActiveQuests();
  }

  function syncGmActiveQuests() {
    const qSel = $("gm-active-quest");
    if (!qSel) return;
    const targetName = ($("gm-target-name").value || $("gm-target-select").value || "").trim().toLowerCase();
    const prev = qSel.value;
    const player = (state.onlinePlayers || []).find((p) => (p.name || "").toLowerCase() === targetName);
    const quests = (player && Array.isArray(player.quests)) ? player.quests : [];
    const opts = ['<option value="-1">Auto-detect first active quest</option>'];
    quests.forEach((q) => {
      opts.push(`<option value="${q.type}">[Type ${q.type} / #${q.unique}] ${esc(q.title || "Quest")}</option>`);
    });
    qSel.innerHTML = opts.join("");
    if (prev && quests.some((q) => String(q.type) === String(prev))) {
      qSel.value = prev;
    }
  }

  function renderEventLiveStatus(schedData, tel) {
    if (!schedData || !schedData.events) return;
    const clk = $("ev-server-time");
    if (clk && schedData.server_time) clk.textContent = `Server Clock: ${schedData.server_time}`;
    const events = schedData.events;
    Object.keys(events).forEach((key) => {
      const ev = events[key];
      const badge = $(`ev-${key}-badge`);
      const meta = $(`ev-${key}-meta`);
      const nextEl = $(`sched-${key}-next`);
      if (badge) {
        badge.className = `status-tag ${ev.live_active ? "running" : "stopped"}`;
        if (key === "dark_army" || key === "giant_raccoon") {
          badge.textContent = ev.live_active ? "ACTIVE" : "IDLE";
        } else if (key === "hunt_exp") {
          badge.textContent = ev.live_active ? `${(tel && tel.bonus_exp_pct) || ev.bonus_pct || 200}%` : "100%";
        } else {
          badge.textContent = ev.live_active ? `${(tel && tel.bonus_make_pct) || ev.bonus_pct || 200}%` : "100%";
        }
      }
      if (meta) {
        const remTxt = formatCountdown(ev.remaining_sec);
        const extra = key === "dark_army" && ev.live_active && tel && tel.black_war_left_units > 0
          ? ` (${tel.black_war_left_units} units left)`
          : "";
        meta.textContent = ev.live_active
          ? `Status: ACTIVE ${remTxt ? "— " + remTxt : ""}${extra}`
          : `Status: Inactive | Next: ${ev.next_run || "--"}`;
      }
      if (nextEl) {
        nextEl.textContent = ev.live_active
          ? `ACTIVE (${formatCountdown(ev.remaining_sec) || "running"})`
          : (ev.next_run || "--");
      }
    });
    if (!state.scheduleLoadedOnce) {
      applyScheduleInputs(schedData);
      state.scheduleLoadedOnce = true;
    }
  }

  function applyScheduleInputs(schedData) {
    const events = (schedData && schedData.events) || {};
    ["dark_army", "giant_raccoon", "hunt_exp", "manu_exp"].forEach((key) => {
      const ev = events[key];
      if (!ev) return;
      const en = $(`sched-${key}-enabled`);
      if (en) en.checked = Boolean(ev.enabled);
      const t = ev.times || [];
      if ($(`sched-${key}-t1`) && t[0]) $(`sched-${key}-t1`).value = t[0];
      if ($(`sched-${key}-t2`) && t[1]) $(`sched-${key}-t2`).value = t[1];
      if ($(`sched-${key}-t3`) && t[2]) $(`sched-${key}-t3`).value = t[2];
      if ($(`sched-${key}-dur`)) $(`sched-${key}-dur`).value = ev.duration_min || 60;
      if ($(`sched-${key}-pct`) && ev.bonus_pct) $(`sched-${key}-pct`).value = ev.bonus_pct;
    });
  }

  async function loadEventSchedule() {
    try {
      const data = await api("/api/events/schedule");
      applyScheduleInputs(data);
      renderEventLiveStatus(data, (state.lastStatus || {}).telemetry || {});
      state.scheduleLoadedOnce = true;
    } catch (err) {
      toast(err.message, false);
    }
  }

  async function saveEventSchedule() {
    const payload = {};
    ["dark_army", "giant_raccoon", "hunt_exp", "manu_exp"].forEach((key) => {
      payload[key] = {
        enabled: $(`sched-${key}-enabled`).checked,
        times: [
          $(`sched-${key}-t1`).value,
          $(`sched-${key}-t2`).value,
          $(`sched-${key}-t3`).value,
        ],
        duration_min: Number($(`sched-${key}-dur`).value || 30),
      };
      const pctEl = $(`sched-${key}-pct`);
      if (pctEl) payload[key].bonus_pct = Number(pctEl.value || 200);
    });
    try {
      const res = await api("/api/events/schedule", "POST", payload);
      applyScheduleInputs(res);
      renderEventLiveStatus(res, (state.lastStatus || {}).telemetry || {});
      toast("Saved 3x/day event schedule", true);
    } catch (err) {
      toast(err.message, false);
    }
  }

  async function loadGmCatalog() {
    try {
      const res = await api("/api/gm/catalog");
      state.gmCatalog = res.commands || [];
      $("gm-cmd-count").textContent = String(state.gmCatalog.length);
      renderGmCategories();
      renderGmCatalog();
    } catch (err) {
      toast(err.message, false);
    }
  }

  function renderGmCategories() {
    const cats = ["ALL", ...new Set(state.gmCatalog.map((c) => c.category))];
    $("gm-cat-filters").innerHTML = cats.map((cat) => `
      <button type="button" class="cat-pill ${state.gmCategory === cat ? "active" : ""}" data-cat="${esc(cat)}">${esc(cat)}</button>
    `).join("");
  }

  function renderGmCatalog() {
    const q = ($("gm-cmd-search").value || "").trim().toLowerCase();
    const list = state.gmCatalog.filter((c) => {
      if (state.gmCategory !== "ALL" && c.category !== state.gmCategory) return false;
      if (!q) return true;
      return (
        c.command.toLowerCase().includes(q)
        || c.syntax.toLowerCase().includes(q)
        || c.description.toLowerCase().includes(q)
        || c.category.toLowerCase().includes(q)
      );
    });
    const body = $("gm-catalog-body");
    if (!list.length) {
      body.innerHTML = `<tr><td colspan="5" class="empty-cell">No matching GM commands</td></tr>`;
      return;
    }
    body.innerHTML = list.map((c) => `
      <tr class="cmd-row" data-cmd-example="${esc(c.example)}">
        <td><code>${esc(c.command)}</code></td>
        <td class="muted">${esc(c.category)}</td>
        <td><code>${esc(c.syntax)}</code></td>
        <td>${esc(c.description)}</td>
        <td><button type="button" class="btn btn-xs" data-use-example="${esc(c.example)}">Use</button></td>
      </tr>
    `).join("");
  }

  function activeTargetToken() {
    const raw = ($("gm-target-name").value || "").trim();
    return raw ? raw.replace(/\s+/g, "_") : "";
  }

  async function sendGm(cmd) {
    try {
      const res = await api("/api/admin/gm-command", "POST", { command: cmd });
      $("gm-console-out").textContent += `\n> ${cmd}\n${res.message}`;
      $("gm-console-out").scrollTop = $("gm-console-out").scrollHeight;
      toast(res.message, res.ok);
    } catch (e) {
      $("gm-console-out").textContent += `\n> ${cmd}\nERROR: ${e.message}`;
      toast(e.message, false);
    }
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
            <button class="btn btn-xs btn-warn" data-acc-pw="${esc(a.account_id)}">Reset PW</button>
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
        body.innerHTML = `<tr><td colspan="6" class="empty-cell">${esc(res.reason)}</td></tr>`;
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
          <td><button type="button" class="btn btn-xs btn-danger" data-char-wipe="${esc(c.name)}">Wipe Inv</button></td>
        </tr>
      `).join("") : `<tr><td colspan="6" class="empty-cell">No matching characters</td></tr>`;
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

  function updateGiveItemOptions(supportsRarity, warrantyDays, elementSlot = "none") {
    const gradeSel = $("give-item-grade");
    const rHint = $("give-item-rarity-hint");
    const noWarChk = $("give-item-no-warranty");
    const wHint = $("give-item-warranty-hint");
    const elemSel = $("give-item-element");
    const elemLvl = $("give-item-element-level");
    const eHint = $("give-item-element-hint");
    if (gradeSel) {
      gradeSel.disabled = !supportsRarity;
      if (!supportsRarity) gradeSel.value = "normal";
    }
    if (rHint) {
      rHint.textContent = supportsRarity
        ? "Applies to non-stackable gear/equipment"
        : "Not applicable for consumables/stackables";
    }
    const days = Number(warrantyDays || 0);
    if (noWarChk) {
      noWarChk.disabled = days <= 0;
      if (days <= 0) noWarChk.checked = false;
    }
    if (wHint) {
      wHint.textContent = days > 0
        ? `Default warranty: ${days} days`
        : "No default warranty on item";
    }
    const canElem = elementSlot === "weapon" || elementSlot === "armor";
    if (elemSel) {
      elemSel.disabled = !canElem;
      if (!canElem) elemSel.value = "none";
    }
    if (elemLvl) {
      elemLvl.disabled = !canElem || !elemSel || elemSel.value === "none";
    }
    if (eHint) {
      eHint.textContent = elementSlot === "weapon"
        ? "Weapon Attack Element"
        : (elementSlot === "armor" ? "Armor Defense Element" : "Not applicable");
    }
  }

  async function searchItemsInto(searchInputId, resultsId, idInputId, badgeId) {
    const q = ($(searchInputId).value || "").trim();
    const box = $(resultsId);
    if (!box) return;
    try {
      const res = await api(`/api/game/items?q=${encodeURIComponent(q)}&limit=60`);
      const items = res.items || [];
      if (!items.length) {
        box.innerHTML = `<div class="empty-cell">No matching items</div>`;
        return;
      }
      const curId = Number($(idInputId).value || 0);
      box.innerHTML = items.map((it) => `
        <div class="item-pick-row ${it.unique === curId ? "selected" : ""}" data-uid="${it.unique}" data-name="${esc(it.name)}" data-rarity="${it.supports_rarity ? 1 : 0}" data-warranty="${it.default_warranty_days || 0}" data-element="${esc(it.element_slot || "none")}">
          <span><strong>[${it.unique}]</strong> ${esc(it.name)}</span>
          <span class="muted">${esc(it.category)}</span>
        </div>
      `).join("");
      if (resultsId === "give-item-results") {
        const matched = items.find((it) => it.unique === curId);
        if (matched) updateGiveItemOptions(Boolean(matched.supports_rarity), matched.default_warranty_days || 0, matched.element_slot || "none");
      }
    } catch (e) {
      box.innerHTML = `<div class="empty-cell">${esc(e.message)}</div>`;
    }
  }

  function renderNpcShopVendors() {
    const data = state.shopsData;
    const listEl = $("shop-vendor-list");
    if (!data || !listEl) return;
    const vendors = data.vendors || [];
    listEl.innerHTML = vendors.map((v) => `
      <button type="button" class="shop-vendor-btn ${v.kind === state.selectedShopKind ? "active" : ""}" data-kind="${esc(v.kind)}">
        <span><strong>${esc(v.name)}</strong></span>
        <span class="badge-muted">${v.item_count} / ${v.max_items}</span>
      </button>
    `).join("");
  }

  function selectNpcShop(kind) {
    const data = state.shopsData;
    if (!data) return;
    const vendor = (data.vendors || []).find((v) => v.kind === kind) || (data.vendors || [])[0];
    if (!vendor) return;
    state.selectedShopKind = vendor.kind;
    state.shopDraftItems = (vendor.items || []).map((it) => ({ ...it }));
    renderNpcShopVendors();
    renderSelectedNpcShop();
  }

  function renderSelectedNpcShop() {
    const data = state.shopsData;
    const vendor = data ? (data.vendors || []).find((v) => v.kind === state.selectedShopKind) : null;
    if (!vendor) return;
    $("shop-vendor-title").textContent = `${vendor.name} (${vendor.kind})`;
    $("shop-vendor-sub").textContent = `${vendor.role} — ${state.shopDraftItems.length} / ${vendor.max_items} items`;
    const body = $("shop-items-body");
    if (!state.shopDraftItems.length) {
      body.innerHTML = `<tr><td colspan="5" class="empty-cell">No items configured for this vendor</td></tr>`;
      return;
    }
    body.innerHTML = state.shopDraftItems.map((it, idx) => `
      <tr>
        <td><code>${it.item_unique}</code></td>
        <td><strong>${esc(it.item_name)}</strong></td>
        <td class="muted">${esc(it.category || "")}</td>
        <td><input type="number" class="price-input" min="1" value="${it.price}" data-shop-price-idx="${idx}"></td>
        <td><button type="button" class="btn btn-xs btn-danger" data-shop-remove-idx="${idx}">Remove</button></td>
      </tr>
    `).join("");
  }

  async function loadNpcShops() {
    try {
      const data = await api("/api/npc-shops");
      state.shopsData = data;
      selectNpcShop(state.selectedShopKind);
      await searchItemsInto("shop-add-search", "shop-add-results", "shop-add-id", "shop-add-selected");
    } catch (e) {
      toast(e.message, false);
    }
  }

  function wireEvents() {
    $("nav-menu").addEventListener("click", (ev) => {
      const btn = ev.target.closest(".nav-item");
      if (btn) switchTab(btn.dataset.tab);
    });
    $("btn-goto-logs").addEventListener("click", () => switchTab("services"));
    $("btn-goto-events").addEventListener("click", () => switchTab("events"));

    // Events & 3x/Day Schedule tab actions
    ["dark_army", "giant_raccoon", "hunt_exp", "manu_exp"].forEach((key) => {
      $(`ev-${key}-start`).addEventListener("click", async () => {
        try {
          const payload = {
            event: key,
            action: "start",
            duration_min: Number($(`ev-${key}-dur`).value || 0),
          };
          const pctEl = $(`ev-${key}-pct`);
          if (pctEl) payload.bonus_pct = Number(pctEl.value || 200);
          const res = await api("/api/events/trigger", "POST", payload);
          toast(res.message, res.ok);
        } catch (e) { toast(e.message, false); }
      });
      $(`ev-${key}-stop`).addEventListener("click", async () => {
        try {
          const res = await api("/api/events/trigger", "POST", { event: key, action: "stop" });
          toast(res.message, res.ok);
        } catch (e) { toast(e.message, false); }
      });
    });
    // World mob drop tables. Rows are held in state and written as a whole table,
    // so an invalid edit cannot half-write the file. Item names come from the item
    // catalog by ItemUnique.
    const DROP_TABLES = [
      { key: "black_army", maxTotal: 100 },
      { key: "giant_raccoon", maxTotal: 10000 },
    ];

    async function loadDropTables() {
      try {
        const res = await api("/api/events/drops");
        DROP_TABLES.forEach((t) => {
          const src = res[t.key] || {};
          state.dropTables[t.key] = (src.rows || []).map((r) => ({ ...r }));
        });
        await ensureItemNames();
        DROP_TABLES.forEach(renderDropTable);
      } catch (e) {
        DROP_TABLES.forEach((t) => {
          const body = $(`drops-${t.key}-body`);
          if (body) body.innerHTML = `<tr><td colspan="6" class="empty-cell">${esc(e.message)}</td></tr>`;
        });
      }
    }

    // The item catalog drives the Give Items search and the drop-row dropdowns.
    // The backend caps limit at 200, so page through it until it returns short.
    async function ensureItemNames() {
      if (state.itemNamesLoaded) return;
      state.dropCatalog = [];
      try {
        for (let page = 0; page < 40; page++) {
          const res = await api(`/api/game/items?limit=200&offset=${page * 200}`);
          const items = res.items || [];
          items.forEach((it) => {
            if (!it || !it.unique) return;
            if (state.itemNames[it.unique]) return;
            state.itemNames[it.unique] = it.name;
            state.dropCatalog.push({ unique: Number(it.unique), name: it.name });
          });
          if (items.length < 200) break;
        }
        state.dropCatalog.sort((a, b) => a.name.localeCompare(b.name));
      } catch (_) { /* names are cosmetic; keep going without them */ }
      state.itemNamesLoaded = true;
    }

    // Searchable item picker for one drop row: a text filter plus a list of
    // matching catalog items, so an ItemUnique never has to be typed.
    function dropItemPicker(def, idx, currentUnique, currentName) {
      const selected = currentUnique
        ? `<button type="button" class="drop-item-btn" data-drop-pick="${def.key}-${idx}">${esc(currentName || `#${currentUnique}`)}</button>`
        : `<button type="button" class="drop-item-btn muted" data-drop-pick="${def.key}-${idx}">Choose item…</button>`;
      return `<div class="drop-item-cell" data-drop-cell="${def.key}-${idx}">
        ${selected}
        <input type="hidden" value="${Number(currentUnique) || 0}" data-drop-table="${def.key}" data-drop-idx="${idx}" data-drop-field="item_unique">
        <div class="drop-item-pop" data-drop-pop="${def.key}-${idx}" style="display:none;">
          <input type="text" class="drop-item-filter" placeholder="Filter by name or ID…" data-drop-filter="${def.key}-${idx}">
          <div class="drop-item-list" data-drop-list="${def.key}-${idx}"></div>
        </div>
      </div>`;
    }

    function renderDropItemList(def, idx) {
      const pop = document.querySelector(`[data-drop-pop="${def.key}-${idx}"]`);
      const list = document.querySelector(`[data-drop-list="${def.key}-${idx}"]`);
      const filterEl = document.querySelector(`[data-drop-filter="${def.key}-${idx}"]`);
      if (!pop || !list) return;
      const q = filterEl ? filterEl.value.trim().toLowerCase() : "";
      const cat = state.dropCatalog || [];
      const matches = (q ? cat.filter((it) => it.name.toLowerCase().includes(q) || String(it.unique).includes(q)) : cat).slice(0, 200);
      list.innerHTML = matches.length
        ? matches.map((it) => `<div class="drop-item-opt" data-drop-opt="${def.key}-${idx}" data-unique="${it.unique}"><span class="muted">#${it.unique}</span> ${esc(it.name)}</div>`).join("")
        : '<div class="empty-cell">No matching items</div>';
    }

    async function resolveItemName(unique) {
      if (!unique) return "";
      if (state.itemNames[unique]) return state.itemNames[unique];
      try {
        const res = await api(`/api/game/items?q=${encodeURIComponent(unique)}&limit=5`);
        const hit = (res.items || []).find((it) => Number(it.unique) === Number(unique));
        if (hit) {
          state.itemNames[unique] = hit.name;
          return hit.name;
        }
      } catch (_) { /* ignore */ }
      return "";
    }

    function renderDropTable(def) {
      const body = $(`drops-${def.key}-body`);
      if (!body) return;
      const rows = state.dropTables[def.key] || [];
      if (!rows.length) {
        body.innerHTML = '<tr><td colspan="5" class="empty-cell">No drop rows. Click Add Row.</td></tr>';
      } else {
        body.innerHTML = rows.map((r, idx) => `
          <tr>
            <td>${dropItemPicker(def, idx, r.item_unique, state.itemNames[r.item_unique])}</td>
            <td><input type="number" min="1" max="${def.maxTotal}" value="${Number(r.chance) || 0}" data-drop-table="${def.key}" data-drop-idx="${idx}" data-drop-field="chance" class="num-sm"></td>
            <td><input type="number" min="1" value="${Number(r.min) || 1}" data-drop-table="${def.key}" data-drop-idx="${idx}" data-drop-field="min" class="num-sm"></td>
            <td><input type="number" min="1" value="${Number(r.max) || 1}" data-drop-table="${def.key}" data-drop-idx="${idx}" data-drop-field="max" class="num-sm"></td>
            <td><button class="btn btn-danger btn-xs" data-drop-del="${def.key}-${idx}">Remove</button></td>
          </tr>`).join("");
        rows.forEach(async (r, idx) => {
          if (state.itemNames[r.item_unique]) {
            const btn = document.querySelector(`[data-drop-pick="${def.key}-${idx}"]`);
            if (btn) btn.textContent = state.itemNames[r.item_unique];
            return;
          }
          if (!r.item_unique) return;
          const name = await resolveItemName(r.item_unique);
          const btn = document.querySelector(`[data-drop-pick="${def.key}-${idx}"]`);
          if (btn && name) btn.textContent = name;
        });
      }
      const summary = $(`drops-${def.key}-summary`);
      if (summary) {
        const total = rows.reduce((a, r) => a + (Number(r.chance) || 0), 0);
        const unit = def.maxTotal === 100 ? "1%" : "0.01%";
        summary.textContent = `Total chance: ${total} / ${def.maxTotal} (${(total * (def.maxTotal === 100 ? 1 : 0.01)).toFixed(2)}% ${unit} per roll)`;
      }
    }

    async function saveDropTables() {
      let okAll = true;
      for (const def of DROP_TABLES) {
        try {
          const res = await api("/api/events/drops", "POST", {
            table: def.key,
            [def.key]: state.dropTables[def.key] || [],
          });
          if (!res.ok) {
            okAll = false;
            toast(`${def.key}: ${res.error || res.message}`, false);
          } else {
            state.dropTables[def.key] = (res[def.key] && res[def.key].rows) || state.dropTables[def.key];
          }
        } catch (e) {
          okAll = false;
          toast(`${def.key}: ${e.message}`, false);
        }
      }
      if (okAll) {
        DROP_TABLES.forEach(renderDropTable);
        toast("Drop tables saved", true);
      }
    }

    $("btn-drops-refresh").addEventListener("click", loadDropTables);
    $("btn-drops-save").addEventListener("click", saveDropTables);
    DROP_TABLES.forEach((def) => {
      $(`drops-${def.key}-add`).addEventListener("click", () => {
        state.dropTables[def.key] = state.dropTables[def.key] || [];
        state.dropTables[def.key].push({ item_unique: 24000, chance: 100, min: 1, max: 1 });
        renderDropTable(def);
      });
      $(`drops-${def.key}-body`).addEventListener("input", (ev) => {
        const filter = ev.target.closest("input[data-drop-filter]");
        if (filter) {
          const parts = filter.dataset.dropFilter.split("-");
          const idx = Number(parts.pop());
          const key = parts.join("-");
          renderDropItemList(DROP_TABLES.find((t) => t.key === key), idx);
          return;
        }
        const inp = ev.target.closest("input[data-drop-idx]");
        if (!inp || inp.type === "hidden") return;
        const rows = state.dropTables[def.key] || [];
        const idx = Number(inp.dataset.dropIdx);
        if (!rows[idx]) return;
        rows[idx][inp.dataset.dropField] = Number(inp.value || 0);
        renderDropTable(def);
      });

      $(`drops-${def.key}-body`).addEventListener("click", (ev) => {
        const pickBtn = ev.target.closest("button[data-drop-pick]");
        if (pickBtn) {
          const parts = pickBtn.dataset.dropPick.split("-");
          const idx = Number(parts.pop());
          const key = parts.join("-");
          document.querySelectorAll("[data-drop-pop]").forEach((el) => { el.style.display = "none"; });
          const pop = document.querySelector(`[data-drop-pop="${key}-${idx}"]`);
          if (pop) {
            pop.style.display = "block";
            renderDropItemList(DROP_TABLES.find((t) => t.key === key), idx);
            const filter = document.querySelector(`[data-drop-filter="${key}-${idx}"]`);
            if (filter) { filter.value = ""; filter.focus(); }
          }
          return;
        }
        const pick = ev.target.closest("div[data-drop-opt]");
        if (pick) {
          const parts = pick.dataset.dropOpt.split("-");
          const idx = Number(parts.pop());
          const key = parts.join("-");
          const rows = state.dropTables[key] || [];
          if (!rows[idx]) return;
          rows[idx].item_unique = Number(pick.dataset.unique);
          renderDropTable(DROP_TABLES.find((t) => t.key === key));
          return;
        }
      });
      $(`drops-${def.key}-body`).addEventListener("click", (ev) => {
        const btn = ev.target.closest("button[data-drop-del]");
        if (!btn) return;
        const idx = Number(btn.dataset.dropDel.split("-").pop());
        state.dropTables[def.key] = (state.dropTables[def.key] || []).filter((_, i) => i !== idx);
        renderDropTable(def);
      });
    });

    $("btn-sched-refresh").addEventListener("click", loadEventSchedule);
    $("btn-sched-save").addEventListener("click", saveEventSchedule);
    $("btn-dorm-refresh").addEventListener("click", loadDormancyEvent);
    $("btn-dorm-save").addEventListener("click", saveDormancyEvent);
    $("btn-dorm-acc-apply").addEventListener("click", applyDormancyAccount);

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

    // Online player inline Kick/Ban/Give
    $("online-players-body").addEventListener("click", async (ev) => {
      const giveBtn = ev.target.closest("button[data-give]");
      if (giveBtn) {
        $("gm-target-name").value = giveBtn.dataset.give;
        $("give-target-mode").value = "player";
        switchTab("admin");
        $("give-item-search").focus();
        return;
      }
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
      if (!confirm("Disconnect all online players?")) return;
      const res = await api("/api/admin/gm-command", "POST", { command: "/out" });
      toast(res.message, res.ok);
    });
    $("btn-autobonus-off").addEventListener("click", () => sendGm("/autobonustime 0"));
    $("btn-autobonus-on").addEventListener("click", () => sendGm("/autobonustime 1"));

    $("gm-target-select").addEventListener("change", () => {
      if ($("gm-target-select").value) {
        $("gm-target-name").value = $("gm-target-select").value;
        if (!$("skill-char-name").value.trim()) $("skill-char-name").value = $("gm-target-select").value;
      }
      syncGmActiveQuests();
    });
    $("gm-target-name").addEventListener("input", syncGmActiveQuests);

    // Add Skill EXP panel
    $("btn-skill-load").addEventListener("click", loadPlayerSkills);
    document.querySelectorAll(".skill-preset").forEach((btn) => {
      btn.addEventListener("click", () => {
        $("skill-exp-amount").value = btn.dataset.amt || "10000";
      });
    });
    $("btn-skill-add-exp").addEventListener("click", async () => {
      const charName = ($("skill-char-name").value || $("gm-target-name").value || "").trim();
      const skillUnique = Number($("skill-select").value || 0);
      const amount = Number($("skill-exp-amount").value || 0);
      if (!charName) { toast("Enter a character name first.", false); return; }
      if (skillUnique <= 0) { toast("Select a skill first.", false); return; }
      if (amount <= 0) { toast("Enter a positive EXP amount.", false); return; }
      try {
        const res = await api("/api/admin/add-skill-exp", "POST", {
          char_name: charName,
          skill_unique: skillUnique,
          amount,
        });
        toast(res.message || "Skill EXP added", res.ok);
        if (res.ok) await loadPlayerSkills();
      } catch (e) { toast(e.message, false); }
    });

    const needTarget = () => {
      const tok = activeTargetToken();
      if (!tok) toast("Select or enter a target character name first.", false);
      return tok;
    };

    $("btn-gm-money").addEventListener("click", () => {
      const t = needTarget();
      if (t) sendGm(`/money ${t} ${Number($("gm-gold-amt").value || 0)}`);
    });

    // Give Items panel
    let giveSearchTimer = null;
    $("give-item-search").addEventListener("input", () => {
      clearTimeout(giveSearchTimer);
      giveSearchTimer = setTimeout(() => searchItemsInto("give-item-search", "give-item-results", "give-item-id", "give-item-selected"), 160);
    });
    if ($("give-item-element")) {
      $("give-item-element").addEventListener("change", () => {
        const sel = $("give-item-element");
        const lvl = $("give-item-element-level");
        if (lvl) lvl.disabled = sel.disabled || sel.value === "none";
      });
    }
    $("give-item-results").addEventListener("click", (ev) => {
      const row = ev.target.closest(".item-pick-row");
      if (!row) return;
      const uid = Number(row.dataset.uid || 0);
      $("give-item-id").value = String(uid);
      $("give-item-selected").textContent = `ID ${uid} — ${row.dataset.name}`;
      $("give-item-results").querySelectorAll(".item-pick-row").forEach((el) => el.classList.toggle("selected", el === row));
      updateGiveItemOptions(row.dataset.rarity === "1", Number(row.dataset.warranty || 0), row.dataset.element || "none");
    });
    $("btn-give-item").addEventListener("click", async () => {
      const mode = $("give-target-mode").value;
      const itemUnique = Number($("give-item-id").value || 0);
      const qty = Number($("give-item-qty").value || 1);
      const grade = ($("give-item-grade") && !$("give-item-grade").disabled) ? $("give-item-grade").value : "normal";
      const noWarranty = Boolean($("give-item-no-warranty") && !$("give-item-no-warranty").disabled && $("give-item-no-warranty").checked);
      const element = ($("give-item-element") && !$("give-item-element").disabled) ? $("give-item-element").value : "none";
      const elementLevel = (element !== "none" && $("give-item-element-level")) ? Number($("give-item-element-level").value || 1) : 0;
      const player = ($("gm-target-name").value || "").trim();
      if (mode === "player" && !player) {
        toast("Enter or select a Target Character Name first.", false);
        return;
      }
      if (itemUnique <= 0) {
        toast("Select a valid Item Unique ID.", false);
        return;
      }
      try {
        const res = await api("/api/admin/give-item", "POST", {
          target: mode,
          player,
          item_unique: itemUnique,
          qty,
          grade,
          no_warranty: noWarranty,
          element,
          element_level: elementLevel,
        });
        $("gm-console-out").textContent += `\n> ${res.command}\n${res.message}`;
        $("gm-console-out").scrollTop = $("gm-console-out").scrollHeight;
        toast(res.ok ? `Sent ${qty}x ${res.item_name}: ${res.message}` : (res.error || res.message), res.ok);
      } catch (e) {
        toast(e.message, false);
      }
    });

    // NPC Shops tab actions
    $("btn-shops-refresh").addEventListener("click", loadNpcShops);
    $("shop-vendor-list").addEventListener("click", (ev) => {
      const btn = ev.target.closest("button[data-kind]");
      if (btn) selectNpcShop(btn.dataset.kind);
    });
    $("shop-items-body").addEventListener("input", (ev) => {
      const inp = ev.target.closest("input[data-shop-price-idx]");
      if (!inp) return;
      const idx = Number(inp.dataset.shopPriceIdx);
      if (state.shopDraftItems[idx]) state.shopDraftItems[idx].price = Number(inp.value || 1);
    });
    $("shop-items-body").addEventListener("click", (ev) => {
      const btn = ev.target.closest("button[data-shop-remove-idx]");
      if (!btn) return;
      const idx = Number(btn.dataset.shopRemoveIdx);
      state.shopDraftItems.splice(idx, 1);
      renderSelectedNpcShop();
    });
    let shopSearchTimer = null;
    $("shop-add-search").addEventListener("input", () => {
      clearTimeout(shopSearchTimer);
      shopSearchTimer = setTimeout(() => searchItemsInto("shop-add-search", "shop-add-results", "shop-add-id", "shop-add-selected"), 160);
    });
    $("shop-add-results").addEventListener("click", (ev) => {
      const row = ev.target.closest(".item-pick-row");
      if (!row) return;
      const uid = Number(row.dataset.uid || 0);
      $("shop-add-id").value = String(uid);
      $("shop-add-selected").textContent = `ID ${uid} — ${row.dataset.name}`;
      $("shop-add-results").querySelectorAll(".item-pick-row").forEach((el) => el.classList.toggle("selected", el === row));
    });
    $("btn-shop-add-item").addEventListener("click", () => {
      const uid = Number($("shop-add-id").value || 0);
      const price = Number($("shop-add-price").value || 0);
      if (uid <= 0 || price < 1) {
        toast("Select an item and enter a valid base price (>= 1).", false);
        return;
      }
      if (state.shopDraftItems.length >= 20) {
        toast("Each NPC shop supports at most 20 items.", false);
        return;
      }
      if (state.shopDraftItems.some((it) => it.item_unique === uid)) {
        toast(`Item #${uid} is already in this shop.`, false);
        return;
      }
      const badgeText = $("shop-add-selected").textContent || "";
      const namePart = badgeText.includes("—") ? badgeText.split("—").slice(1).join("—").trim() : `Item #${uid}`;
      state.shopDraftItems.push({ item_unique: uid, item_name: namePart, category: "", price });
      renderSelectedNpcShop();
    });
    $("btn-shop-revert").addEventListener("click", () => selectNpcShop(state.selectedShopKind));
    $("btn-shop-save").addEventListener("click", async () => {
      try {
        const res = await api("/api/npc-shops/update", "POST", {
          npc_kind: state.selectedShopKind,
          items: state.shopDraftItems.map((it) => ({ item_unique: it.item_unique, price: Number(it.price || 1) })),
        });
        toast(
          res.reloaded
            ? `Saved & live-reloaded ${res.npc_kind} (${res.item_count} items)`
            : `Saved ${res.npc_kind} (${res.item_count} items). Reload: ${res.reload_message}`,
          true,
        );
        await loadNpcShops();
      } catch (e) {
        toast(e.message, false);
      }
    });

    // Towns & Ranks tab actions
    $("btn-towns-refresh").addEventListener("click", loadTowns);
    $("btn-town-open-all").addEventListener("click", async () => {
      try {
        const res = await api("/api/towns/open", "POST", { village_unique: 0, enabled: true });
        toast(res.ok ? `Opened General Meetings in ${res.affected} towns (live=${res.live_sync ? "OK" : res.live_message})` : res.error, res.ok);
        await loadTowns();
      } catch (e) { toast(e.message, false); }
    });
    $("btn-town-give-stock").addEventListener("click", async () => {
      const player = $("town-stock-player").value.trim();
      const vu = Number($("town-stock-village").value || 0);
      const amount = Number($("town-stock-amount").value || 0);
      try {
        const res = await api("/api/towns/give-stock", "POST", { player, village_unique: vu, amount });
        toast(res.ok ? `${res.player} now holds ${res.new_amount} shares in town #${res.village_unique} (total=${res.total_stock})` : res.error, res.ok);
        await loadTowns(vu);
      } catch (e) { toast(e.message, false); }
    });
    const submitTownRank = async (playerName) => {
      const vu = Number($("town-rank-village").value || 0);
      const rt = Number($("town-rank-type").value || 0);
      try {
        const res = await api("/api/towns/set-rank", "POST", { village_unique: vu, rank_type: rt, player: playerName });
        toast(res.ok ? (res.new_person_id > 0 ? `Assigned ${res.player} as ${res.rank_name} in town #${vu}` : `Vacated ${res.rank_name} in town #${vu}`) : res.error, res.ok);
        await loadTowns(vu);
      } catch (e) { toast(e.message, false); }
    };
    $("btn-town-set-rank").addEventListener("click", () => submitTownRank($("town-rank-player").value.trim()));
    $("btn-town-vacate-rank").addEventListener("click", () => submitTownRank(""));
    $("towns-table-body").addEventListener("click", async (ev) => {
      const toggleBtn = ev.target.closest("button[data-town-toggle]");
      if (toggleBtn) {
        const vu = Number(toggleBtn.dataset.townToggle);
        const nextEn = toggleBtn.dataset.cur !== "1";
        try {
          const res = await api("/api/towns/open", "POST", { village_unique: vu, enabled: nextEn });
          toast(res.ok ? `Town #${vu} meeting ${nextEn ? "OPENED" : "CLOSED"}` : res.error, res.ok);
          await loadTowns(vu);
        } catch (e) { toast(e.message, false); }
        return;
      }
      const inspBtn = ev.target.closest("button[data-town-inspect]");
      if (inspBtn) {
        const vu = Number(inspBtn.dataset.townInspect);
        state.selectedTownUnique = vu;
        $("town-stock-village").value = String(vu);
        $("town-rank-village").value = String(vu);
        await loadTownDetail(vu);
      }
    });
    $("btn-town-funds").addEventListener("click", async () => {
      const vu = Number(state.selectedTownUnique || 0);
      const amount = Number($("town-funds-amt").value || 0);
      try {
        const res = await api("/api/towns/funds", "POST", { village_unique: vu, amount });
        toast(res.ok ? `Adjusted town #${vu} funds by ${amount.toLocaleString()}` : (res.error || res.message), res.ok);
        await loadTowns(vu);
      } catch (e) { toast(e.message, false); }
    });
    const runTownIpo = async (action) => {
      const vu = Number(state.selectedTownUnique || 0);
      try {
        const res = await api("/api/towns/stock-offer", "POST", {
          village_unique: vu,
          action,
          total_offering: Number($("town-ipo-total").value || 50000),
          per_person: Number($("town-ipo-per").value || 5000),
          price: Number($("town-ipo-price").value || 5000),
        });
        toast(res.ok ? `IPO '${action}' sent for town #${vu}` : (res.error || res.message), res.ok);
        await loadTowns(vu);
      } catch (e) { toast(e.message, false); }
    };
    $("btn-town-ipo-start").addEventListener("click", () => runTownIpo("start"));
    $("btn-town-ipo-end").addEventListener("click", () => runTownIpo("end"));
    $("btn-town-ipo-lottery").addEventListener("click", () => runTownIpo("lottery"));

    // Restart Server Manager button
    $("btn-restart-manager").addEventListener("click", async () => {
      try {
        await api("/api/manager/restart", "POST", {});
        toast("Restarting Server Manager backend...", true);
        setTimeout(() => {
          const poll = setInterval(async () => {
            try {
              const r = await fetch("/api/status");
              if (r.ok) {
                clearInterval(poll);
                location.reload();
              }
            } catch (_) {}
          }, 500);
        }, 700);
      } catch (e) {
        toast(e.message, false);
      }
    });
    $("btn-gm-setlevel").addEventListener("click", () => {
      const t = needTarget();
      if (t) sendGm(`/setlevel ${t} ${Number($("gm-level-val").value || 1)}`);
    });
    $("btn-gm-incexp").addEventListener("click", () => {
      const t = needTarget();
      if (t) sendGm(`/incexp ${t} ${Number($("gm-exp-val").value || 1000)}`);
    });
    $("btn-gm-heal").addEventListener("click", () => {
      const t = needTarget();
      if (t) sendGm(`/heal ${t}`);
    });
    $("btn-gm-warp").addEventListener("click", () => {
      const t = needTarget();
      if (t) sendGm(`/warp ${t} ${Number($("gm-warp-map").value || 0)} ${Number($("gm-warp-x").value || 100)} ${Number($("gm-warp-y").value || 100)}`);
    });
    $("btn-gm-questskip").addEventListener("click", async () => {
      const player = ($("gm-target-name").value || "").trim();
      if (!player) {
        toast("Enter or select a Target Character Name first.", false);
        return;
      }
      const questType = Number($("gm-active-quest").value ?? -1);
      try {
        const res = await api("/api/admin/quest/complete-step", "POST", { player, quest_type: questType });
        $("gm-console-out").textContent += `\n> ${res.command || "/questskip"}\n${res.message}`;
        $("gm-console-out").scrollTop = $("gm-console-out").scrollHeight;
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    });
    $("btn-gm-wipeinv").addEventListener("click", async () => {
      const player = ($("gm-target-name").value || "").trim();
      if (!player) {
        toast("Enter or select a Target Character Name first.", false);
        return;
      }
      const scope = $("gm-wipe-scope").value || "inv";
      const label = scope === "all" ? "ALL items including equipped gear" : "inventory, horse & bags (keeping equipped gear)";
      if (!confirm(`Wipe ${label} for "${player}"?`)) return;
      try {
        const res = await api("/api/admin/wipe-inventory", "POST", { player, scope });
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    });

    async function setTargetGmMode(enabled) {
      const player = ($("gm-target-name").value || "").trim();
      if (!player) {
        toast("Enter or select a Target Character Name first.", false);
        return;
      }
      try {
        const res = await api("/api/admin/gm-mode", "POST", { player, enabled });
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    }
    $("btn-gm-mode-on").addEventListener("click", () => setTargetGmMode(true));
    $("btn-gm-mode-off").addEventListener("click", () => setTargetGmMode(false));

    $("btn-gm-restore-organs").addEventListener("click", async () => {
      const player = ($("gm-target-name").value || "").trim();
      if (!player) {
        toast("Enter or select a Target Character Name first.", false);
        return;
      }
      try {
        const res = await api("/api/admin/restore-organs", "POST", { player });
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    });

    $("btn-player-kick").addEventListener("click", async () => {
      try {
        const res = await api("/api/admin/player/kick", "POST", { name: $("gm-target-name").value });
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    });
    $("btn-player-mute").addEventListener("click", () => {
      const t = needTarget();
      if (t) sendGm(`/mute ${t} ${Number($("gm-mute-min").value || 30)}`);
    });
    $("btn-player-prison").addEventListener("click", () => {
      const t = needTarget();
      if (!t) return;
      const reason = ($("gm-prison-reason").value || "Admin").trim().replace(/\s+/g, "_") || "Admin";
      sendGm(`/prison ${t} ${Number($("gm-prison-min").value || 10)} ${reason}`);
    });
    $("btn-player-free").addEventListener("click", () => {
      const t = needTarget();
      if (t) sendGm(`/free ${t}`);
    });
    $("btn-player-ban").addEventListener("click", async () => {
      try {
        const res = await api("/api/admin/player/ban", "POST", {
          name: $("gm-target-name").value,
          days: Number($("mod-ban-days").value || 1),
          reason: $("mod-ban-reason").value,
        });
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    });
    $("btn-player-unban").addEventListener("click", async () => {
      try {
        const res = await api("/api/admin/player/unban", "POST", { name: $("gm-target-name").value });
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    });

    $("gm-cat-filters").addEventListener("click", (ev) => {
      const btn = ev.target.closest("button[data-cat]");
      if (!btn) return;
      state.gmCategory = btn.dataset.cat;
      renderGmCategories();
      renderGmCatalog();
    });
    $("gm-cmd-search").addEventListener("input", renderGmCatalog);
    $("gm-catalog-body").addEventListener("click", (ev) => {
      const row = ev.target.closest("tr[data-cmd-example]");
      const btn = ev.target.closest("button[data-use-example]");
      const ex = btn ? btn.dataset.useExample : (row ? row.dataset.cmdExample : "");
      if (!ex) return;
      const t = activeTargetToken();
      $("gm-raw-input").value = t ? ex.replace("<target>", t) : ex;
      $("gm-raw-input").focus();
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
    $("chars-body").addEventListener("click", async (ev) => {
      const wipeBtn = ev.target.closest("button[data-char-wipe]");
      if (!wipeBtn) return;
      const player = wipeBtn.dataset.charWipe;
      if (!confirm(`Wipe inventory, horse & bags for "${player}" (keeps equipped gear)?`)) return;
      try {
        const res = await api("/api/admin/wipe-inventory", "POST", { player, scope: "inv" });
        toast(res.message, res.ok);
      } catch (e) { toast(e.message, false); }
    });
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
      const pwBtn = ev.target.closest("button[data-acc-pw]");
      if (pwBtn) {
        state.resetPwAccount = pwBtn.dataset.accPw;
        $("reset-pw-account").textContent = state.resetPwAccount;
        $("reset-pw-input").value = "";
        $("reset-pw-input").type = "password";
        $("reset-pw-toggle").textContent = "Show";
        $("reset-pw-modal").classList.remove("hidden");
        $("reset-pw-input").focus();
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

    $("reset-pw-toggle").addEventListener("click", () => {
      const inp = $("reset-pw-input");
      const show = inp.type === "password";
      inp.type = show ? "text" : "password";
      $("reset-pw-toggle").textContent = show ? "Hide" : "Show";
    });
    $("btn-reset-pw-close").addEventListener("click", () => $("reset-pw-modal").classList.add("hidden"));
    $("btn-reset-pw-confirm").addEventListener("click", async () => {
      const pw = $("reset-pw-input").value;
      try {
        const res = await api("/api/db/accounts/reset-password", "POST", {
          account_id: state.resetPwAccount,
          password: pw,
        });
        $("reset-pw-modal").classList.add("hidden");
        toast(res.ok ? `Password reset for ${state.resetPwAccount}` : (res.error || "Failed"), res.ok);
      } catch (e) {
        toast(e.message, false);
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

    // Content Visibility
    document.querySelectorAll(".vis-subtab").forEach((btn) => {
      btn.addEventListener("click", () => {
        const mode = btn.dataset.vis;
        document.querySelectorAll(".vis-subtab").forEach((b) => {
          b.classList.toggle("active", b === btn);
          b.classList.toggle("btn-primary", b === btn);
        });
        $("vis-pane-items").classList.toggle("hidden", mode !== "items");
        $("vis-pane-mobs").classList.toggle("hidden", mode !== "mobs");
        $("vis-pane-hunting").classList.toggle("hidden", mode !== "hunting");
        if (mode === "items") loadVisibilityItems();
        if (mode === "mobs") loadVisibilityMobs();
        if (mode === "hunting") loadVisibilityHunting();
      });
    });
    $("btn-vis-item-refresh").addEventListener("click", loadVisibilityItems);
    $("vis-item-cat").addEventListener("change", loadVisibilityItems);
    $("vis-item-hidden-only").addEventListener("change", loadVisibilityItems);
    $("vis-item-q").addEventListener("keydown", (e) => { if (e.key === "Enter") loadVisibilityItems(); });
    $("vis-items-body").addEventListener("click", async (ev) => {
      const btn = ev.target.closest("button[data-vis-item]");
      if (!btn) return;
      const uid = Number(btn.dataset.visItem);
      const hidden = btn.dataset.hide === "1";
      try {
        const res = await api("/api/visibility/items/toggle", "POST", { item_unique: uid, hidden });
        toast(res.ok ? `Item #${uid} (${res.name}) -> ${hidden ? "HIDDEN" : "VISIBLE"} (restart GameServer)` : res.error, res.ok);
        if (res.ok) { await loadVisibilitySummary(); await loadVisibilityItems(); }
      } catch (e) { toast(e.message, false); }
    });

    $("btn-vis-mob-refresh").addEventListener("click", loadVisibilityMobs);
    $("vis-mob-hidden-only").addEventListener("change", loadVisibilityMobs);
    $("vis-mob-q").addEventListener("keydown", (e) => { if (e.key === "Enter") loadVisibilityMobs(); });
    $("vis-mobs-body").addEventListener("click", async (ev) => {
      const btn = ev.target.closest("button[data-vis-mob]");
      if (!btn) return;
      const kind = btn.dataset.visMob;
      const hidden = btn.dataset.hide === "1";
      try {
        const res = await api("/api/visibility/mobs/toggle", "POST", { kind_type: kind, hidden });
        toast(res.ok ? `${kind} -> ${hidden ? "HIDDEN" : "VISIBLE"} (restart GameServer)` : res.error, res.ok);
        if (res.ok) { await loadVisibilitySummary(); await loadVisibilityMobs(); }
      } catch (e) { toast(e.message, false); }
    });

    $("btn-vis-hg-refresh").addEventListener("click", loadVisibilityHunting);
    $("vis-hg-hidden-only").addEventListener("change", loadVisibilityHunting);
    $("vis-hg-q").addEventListener("keydown", (e) => { if (e.key === "Enter") loadVisibilityHunting(); });
    $("vis-hg-body").addEventListener("click", async (ev) => {
      const btn = ev.target.closest("button[data-vis-hg]");
      if (!btn) return;
      const midx = Number(btn.dataset.visHg);
      const hidden = btn.dataset.hide === "1";
      try {
        const res = await api("/api/visibility/hunting-grounds/toggle", "POST", { map_index: midx, hidden });
        toast(res.ok ? `Map #${midx} (${res.name}) -> ${hidden ? "HIDDEN" : "VISIBLE"} (restart GameServer)` : res.error, res.ok);
        if (res.ok) { await loadVisibilitySummary(); await loadVisibilityHunting(); }
      } catch (e) { toast(e.message, false); }
    });

    // Map Editor
    $("btn-me-launch").addEventListener("click", async () => {
      try {
        const res = await api("/api/map-editor/launch", "POST", { map_file: $("me-launch-file").value });
        toast(res.message || "Launched", res.ok);
        await loadMapEditorStatus();
      } catch (e) { toast(e.message, false); }
    });
    $("btn-me-stop").addEventListener("click", async () => {
      try {
        const res = await api("/api/map-editor/stop", "POST", {});
        toast(res.message || "Stopped", res.ok);
        await loadMapEditorStatus();
      } catch (e) { toast(e.message, false); }
    });
    $("btn-me-sync").addEventListener("click", async () => {
      try {
        const res = await api("/api/map-editor/sync", "POST", { direction: "client_to_server" });
        toast(res.ok ? `Synced .map files (patch staged: ${res.staged_patch_files}, manifest files: ${res.patch_file_count})` : res.error, res.ok);
      } catch (e) { toast(e.message, false); }
    });
    $("btn-me-refresh").addEventListener("click", loadMapEditorTab);
    $("me-map-q").addEventListener("keydown", (e) => { if (e.key === "Enter") loadMapEditorMaps(); });
    $("me-maps-body").addEventListener("click", async (ev) => {
      const launchBtn = ev.target.closest("button[data-me-open]");
      if (launchBtn) {
        try {
          const res = await api("/api/map-editor/launch", "POST", { map_file: launchBtn.dataset.meOpen });
          toast(res.message || "Launched", res.ok);
          await loadMapEditorStatus();
        } catch (e) { toast(e.message, false); }
        return;
      }
      const editBtn = ev.target.closest("button[data-me-edit]");
      if (editBtn) {
        const m = (state.mapList || []).find((x) => String(x.map_index) === editBtn.dataset.meEdit);
        if (!m) return;
        $("me-edit-idx").value = m.map_index;
        $("me-edit-idx-label").textContent = `#${m.map_index} ${m.map_name}`;
        $("me-edit-name").value = m.map_name;
        $("me-edit-minlv").value = m.min_level;
        $("me-edit-maxlv").value = m.max_level;
        $("me-edit-ulim").value = m.user_limit;
        $("me-edit-blockwarp").value = String(m.block_warp ? 1 : 0);
        $("me-edit-encount").value = String(m.encount_map ? 1 : 0);
        $("me-edit-pk").value = String(m.pk_map ? 1 : 0);
        $("me-edit-inst").value = String(m.instance || 0);
        $("me-gate-dst").value = m.map_index;
        await loadMapEditorGates(m.map_index);
      }
    });
    $("btn-me-save-map").addEventListener("click", async () => {
      const idx = Number($("me-edit-idx").value || 0);
      if (!idx) { toast("Select a map from the table first.", false); return; }
      try {
        const res = await api("/api/map-editor/map/update", "POST", {
          map_index: idx,
          map_name: $("me-edit-name").value,
          min_level: Number($("me-edit-minlv").value || 0),
          max_level: Number($("me-edit-maxlv").value || 0),
          user_limit: Number($("me-edit-ulim").value || 0),
          block_warp: Number($("me-edit-blockwarp").value || 0),
          encount_map: Number($("me-edit-encount").value || 0),
          pk_map: Number($("me-edit-pk").value || 0),
          instance: Number($("me-edit-inst").value || 0),
        });
        toast(res.ok ? `Updated map #${idx} (restart GameServer to apply)` : res.error, res.ok);
        if (res.ok) await loadMapEditorMaps();
      } catch (e) { toast(e.message, false); }
    });
    $("btn-me-clone").addEventListener("click", async () => {
      try {
        const res = await api("/api/map-editor/map/clone", "POST", {
          source_map_index: Number($("me-clone-src").value || 0),
          new_map_index: Number($("me-clone-idx").value || 0),
          new_name: $("me-clone-name").value,
          folder_name: $("me-clone-folder").value,
          min_level: Number($("me-clone-minlv").value || 0),
          max_level: Number($("me-clone-maxlv").value || 0),
          hidden_by_default: $("me-clone-hidden").checked,
        });
        toast(res.ok ? `Created dungeon #${res.map_index} (${res.map_file})` : res.error, res.ok);
        if (res.ok) await loadMapEditorTab();
      } catch (e) { toast(e.message, false); }
    });
    $("btn-me-gate-save").addEventListener("click", async () => {
      try {
        const res = await api("/api/map-editor/gates/save", "POST", {
          unique: Number($("me-gate-unique").value || 0),
          src_map: Number($("me-gate-src").value || 0),
          src_x: Number($("me-gate-sx").value || 0),
          src_y: Number($("me-gate-sy").value || 0),
          dst_map: Number($("me-gate-dst").value || 0),
          dst_x: Number($("me-gate-dx").value || 0),
          dst_y: Number($("me-gate-dy").value || 0),
          fo_unique: Number($("me-gate-fo").value || 7023),
          desc: $("me-gate-desc").value,
        });
        toast(res.ok ? `Saved gate #${res.unique}` : res.error, res.ok);
        if (res.ok) {
          $("me-gate-unique").value = "0";
          const sel = Number($("me-edit-idx").value || 0);
          await loadMapEditorGates(sel > 0 ? sel : null);
          await loadMapEditorMaps();
        }
      } catch (e) { toast(e.message, false); }
    });
    $("me-gates-body").addEventListener("click", async (ev) => {
      const ed = ev.target.closest("button[data-gate-edit]");
      if (ed) {
        const g = (state.gateList || []).find((x) => String(x.unique) === ed.dataset.gateEdit);
        if (!g) return;
        $("me-gate-unique").value = g.unique;
        $("me-gate-src").value = g.src_map;
        $("me-gate-sx").value = g.src_x;
        $("me-gate-sy").value = g.src_y;
        $("me-gate-dst").value = g.dst_map;
        $("me-gate-dx").value = g.dst_x;
        $("me-gate-dy").value = g.dst_y;
        $("me-gate-fo").value = g.fo_unique;
        $("me-gate-desc").value = g.desc || "";
        return;
      }
      const del = ev.target.closest("button[data-gate-del]");
      if (del) {
        const uniq = Number(del.dataset.gateDel);
        if (!confirm(`Delete Gate #${uniq}?`)) return;
        try {
          const res = await api("/api/map-editor/gates/delete", "POST", { unique: uniq });
          toast(res.ok ? `Deleted gate #${uniq}` : res.error, res.ok);
          if (res.ok) {
            const sel = Number($("me-edit-idx").value || 0);
            await loadMapEditorGates(sel > 0 ? sel : null);
            await loadMapEditorMaps();
          }
        } catch (e) { toast(e.message, false); }
      }
    });

    // Box Drops tab events
    $("btn-boxes-refresh").addEventListener("click", loadBoxes);
    $("btn-boxes-reload-live").addEventListener("click", async () => {
      try {
        const res = await api("/api/admin/gm-command", "POST", { command: "/reloadboxes" });
        toast(res.ok ? `Reloaded box tables: ${res.message}` : (res.error || res.message), res.ok);
      } catch (e) { toast(e.message, false); }
    });
    let boxSearchTimer = null;
    $("box-search").addEventListener("input", () => {
      clearTimeout(boxSearchTimer);
      boxSearchTimer = setTimeout(loadBoxes, 160);
    });
    $("box-filter-pills").addEventListener("click", (ev) => {
      const btn = ev.target.closest("button[data-box-filter]");
      if (!btn) return;
      state.boxFilter = btn.dataset.boxFilter;
      $("box-filter-pills").querySelectorAll(".cat-pill").forEach((b) => b.classList.toggle("active", b === btn));
      loadBoxes();
    });
    $("box-list").addEventListener("click", (ev) => {
      const btn = ev.target.closest("button[data-box-uid]");
      if (btn) selectBox(Number(btn.dataset.boxUid));
    });
    $("box-entries-body").addEventListener("input", (ev) => {
      const el = ev.target;
      const idx = Number(el.dataset.boxIdx ?? -1);
      const field = el.dataset.boxField;
      if (idx < 0 || !field || !state.boxDraftEntries[idx]) return;
      if (field === "can_notice") {
        state.boxDraftEntries[idx].can_notice = el.checked ? 1 : 0;
      } else {
        state.boxDraftEntries[idx][field] = Number(el.value || 0);
      }
      updateBoxProbSum();
    });
    $("box-entries-body").addEventListener("click", (ev) => {
      const btn = ev.target.closest("button[data-box-del-idx]");
      if (!btn) return;
      const idx = Number(btn.dataset.boxDelIdx);
      state.boxDraftEntries.splice(idx, 1);
      renderBoxEntries();
    });
    let boxAddTimer = null;
    $("box-add-search").addEventListener("input", () => {
      clearTimeout(boxAddTimer);
      boxAddTimer = setTimeout(() => searchItemsInto("box-add-search", "box-add-results", "box-add-id", "box-add-selected"), 160);
    });
    $("box-add-results").addEventListener("click", (ev) => {
      const row = ev.target.closest(".item-pick-row");
      if (!row) return;
      const uid = Number(row.dataset.uid || 0);
      $("box-add-id").value = String(uid);
      $("box-add-selected").textContent = `ID ${uid} — ${row.dataset.name}`;
      $("box-add-results").querySelectorAll(".item-pick-row").forEach((el) => el.classList.toggle("selected", el === row));
    });
    $("btn-box-add-entry").addEventListener("click", () => {
      if (!state.selectedBoxUnique) { toast("Select a box on the left first.", false); return; }
      const itemU = Number($("box-add-id").value || 0);
      const prob = Math.max(1, Number($("box-add-prob").value || 1000));
      if (itemU <= 0) { toast("Select or enter an Item ID first.", false); return; }
      const selTxt = $("box-add-selected").textContent || "";
      const namePart = selTxt.includes("—") ? selTxt.split("—").slice(1).join("—").trim() : `Item #${itemU}`;
      state.boxDraftEntries.push({
        item_unique: itemU,
        item_name: namePart,
        min_num: 1,
        max_num: 1,
        use_date: 0,
        probability: prob,
        can_notice: 0,
      });
      renderBoxEntries();
    });
    $("btn-box-balance").addEventListener("click", () => {
      const list = state.boxDraftEntries;
      if (!list.length) return;
      const base = Math.floor(10000 / list.length);
      const rem = 10000 - (base * list.length);
      list.forEach((e, i) => { e.probability = base + (i === list.length - 1 ? rem : 0); });
      renderBoxEntries();
    });
    $("btn-box-save").addEventListener("click", async () => {
      if (!state.selectedBoxUnique) { toast("Select a box first.", false); return; }
      try {
        const res = await api("/api/boxes/save", "POST", {
          box_unique: state.selectedBoxUnique,
          box_type: Number($("box-edit-type").value || 1),
          entries: state.boxDraftEntries,
        });
        toast(
          res.reloaded
            ? `Saved & live-reloaded Box #${res.box_unique} (${res.entry_count} entries)`
            : `Saved Box #${res.box_unique} (${res.entry_count} entries). Reload: ${res.reload_message}`,
          true,
        );
        await loadBoxes();
        await selectBox(state.selectedBoxUnique);
      } catch (e) { toast(e.message, false); }
    });
    $("btn-box-delete").addEventListener("click", async () => {
      if (!state.selectedBoxUnique) return;
      if (!confirm(`Delete custom drop table file for Box #${state.selectedBoxUnique}?`)) return;
      try {
        const res = await api("/api/boxes/delete", "POST", { box_unique: state.selectedBoxUnique });
        toast(res.ok ? `Deleted custom table for Box #${state.selectedBoxUnique}` : res.error, res.ok);
        await loadBoxes();
        await selectBox(state.selectedBoxUnique);
      } catch (e) { toast(e.message, false); }
    });
    $("btn-box-select-save").addEventListener("click", async () => {
      if (!state.selectedBoxUnique) return;
      try {
        const res = await api("/api/boxes/select/save", "POST", {
          box_unique: state.selectedBoxUnique,
          item1: Number($("box-sel-opt1").value || 0),
          item2: Number($("box-sel-opt2").value || 0),
        });
        toast(res.ok ? `Saved SelectBox #${res.box_unique} options` : res.error, res.ok);
        await loadBoxes();
        await selectBox(state.selectedBoxUnique);
      } catch (e) { toast(e.message, false); }
    });

    // Item Stat Editor tab events
    $("btn-ie-refresh").addEventListener("click", loadItemEditorItems);
    $("btn-ie-rebuild-patch").addEventListener("click", async () => {
      try {
        const res = await api("/api/patch/rebuild", "POST", {});
        toast(res.ok ? `Rebuilt patch manifest (${res.file_count} files)` : "Rebuild failed", res.ok);
      } catch (e) { toast(e.message, false); }
    });
    $("ie-cat-select").addEventListener("change", () => {
      populateIeFileSelect();
      loadItemEditorItems();
    });
    $("ie-file-select").addEventListener("change", loadItemEditorItems);
    $("ie-premium-only").addEventListener("change", loadItemEditorItems);
    let ieSearchTimer = null;
    $("ie-search").addEventListener("input", () => {
      clearTimeout(ieSearchTimer);
      ieSearchTimer = setTimeout(loadItemEditorItems, 160);
    });
    $("ie-item-list").addEventListener("click", (ev) => {
      const btn = ev.target.closest("button[data-ie-uid]");
      if (btn) selectEditorItem(Number(btn.dataset.ieUid), btn.dataset.ieFile);
    });
    $("ie-show-advanced").addEventListener("change", () => {
      $("ie-fields-advanced").classList.toggle("hidden", !$("ie-show-advanced").checked);
    });
    $("btn-ie-save").addEventListener("click", saveEditorItem);
  }

  async function loadDormancyEvent() {
    try {
      const data = await api("/api/events/dormancy");
      if (!data.ok) {
        toast(data.error || "Failed to load Dormancy config", false);
        return;
      }
      state.dormancy = data;
      const cfg = data.config || {};
      const st = data.stats || {};
      $("dorm-enabled").value = cfg.enabled ? "1" : "0";
      $("dorm-start").value = cfg.start_date || "2026-01-01";
      $("dorm-end").value = cfg.end_date || "2099-12-31";
      $("dorm-offline").value = cfg.offline_days ?? 30;
      $("dorm-duration").value = cfg.duration_days ?? 30;
      $("dorm-stats-badge").textContent = `Dormant: ${st.dormant_accounts ?? 0} | Tracked: ${st.tracked_rows ?? 0} | Points: ${st.total_points ?? 0}`;
      const items = data.items || [];
      $("dorm-items-body").innerHTML = items.length
        ? items.map((it) => `<tr>
            <td>${esc(it.category)}</td>
            <td><code>${it.item_unique}</code></td>
            <td><strong>${esc(it.name)}</strong></td>
            <td>${it.cost_pts != null ? `${it.cost_pts} pts` : "--"}</td>
            <td class="muted">${esc(it.notes)}</td>
          </tr>`).join("")
        : '<tr><td colspan="5" class="empty-cell">No items</td></tr>';
    } catch (e) {
      toast(e.message, false);
    }
  }

  async function saveDormancyEvent() {
    try {
      const res = await api("/api/events/dormancy", "POST", {
        enabled: $("dorm-enabled").value === "1",
        start_date: $("dorm-start").value,
        end_date: $("dorm-end").value,
        offline_days: Number($("dorm-offline").value || 30),
        duration_days: Number($("dorm-duration").value || 30),
      });
      toast(
        res.ok
          ? `Dormancy ${res.config.enabled ? "ENABLED" : "DISABLED"} (live=${res.live_sync ? "OK" : res.live_message})`
          : (res.error || "Save failed"),
        res.ok,
      );
      if (res.ok) await loadDormancyEvent();
    } catch (e) { toast(e.message, false); }
  }

  async function applyDormancyAccount() {
    const account_id = $("dorm-acc-id").value.trim();
    const char_name = $("dorm-char-name").value.trim();
    const stVal = $("dorm-acc-state").value;
    const dormancy_state = stVal === "" ? null : stVal === "1";
    const points_delta = Number($("dorm-pts-delta").value || 0);
    try {
      const res = await api("/api/events/dormancy/account", "POST", {
        account_id, char_name, dormancy_state, points_delta,
      });
      toast(
        res.ok
          ? `${res.account_id}: dormant=${res.dormancy_state ? "ON" : "OFF"}, points=${res.dormancy_points}`
          : (res.error || "Update failed"),
        res.ok,
      );
      if (res.ok) await loadDormancyEvent();
    } catch (e) { toast(e.message, false); }
  }

  async function loadTowns(focusVu = null) {
    try {
      const data = await api("/api/towns");
      if (!data.ok) {
        toast(data.error || "Failed loading towns", false);
        return;
      }
      state.towns = data.towns || [];
      state.rankTypes = data.rank_types || [];

      const townOpts = state.towns.map((t) => `<option value="${t.village_unique}">#${t.village_unique} ${esc(t.name)}</option>`).join("");
      const prevStockVu = $("town-stock-village").value;
      const prevRankVu = $("town-rank-village").value;
      $("town-stock-village").innerHTML = townOpts;
      $("town-rank-village").innerHTML = townOpts;
      if (prevStockVu) $("town-stock-village").value = prevStockVu;
      else if (state.towns.length > 1) $("town-stock-village").value = "2";
      if (prevRankVu) $("town-rank-village").value = prevRankVu;
      else if (state.towns.length > 1) $("town-rank-village").value = "2";

      if ($("town-rank-type").options.length === 0) {
        $("town-rank-type").innerHTML = state.rankTypes
          .map((r) => `<option value="${r.type}">${r.type}: ${esc(r.name)}</option>`)
          .join("");
      }

      const openCnt = state.towns.filter((t) => Number(t.general_meeting_on) === 1).length;
      $("towns-summary-badge").textContent = `${state.towns.length} towns | ${openCnt} elections open`;
      $("towns-table-body").innerHTML = state.towns.length
        ? state.towns.map((t) => `<tr>
            <td>${t.village_unique}</td>
            <td><strong>${esc(t.name)}</strong></td>
            <td>
              <span class="status-tag ${t.general_meeting_on ? "running" : "stopped"}">${t.general_meeting_on ? "OPEN" : "CLOSED"}</span>
              <button class="btn btn-xs" data-town-toggle="${t.village_unique}" data-cur="${t.general_meeting_on ? 1 : 0}">${t.general_meeting_on ? "Close" : "Open"}</button>
            </td>
            <td>${t.chief_name ? esc(t.chief_name) : '<span class="muted">Vacant</span>'}</td>
            <td>${Number(t.money || 0).toLocaleString()}</td>
            <td>${Number(t.total_stock || 0).toLocaleString()} (${t.shareholder_count || 0})</td>
            <td>${t.resident_num || 0}</td>
            <td><button class="btn btn-xs btn-primary" data-town-inspect="${t.village_unique}">Inspect</button></td>
          </tr>`).join("")
        : '<tr><td colspan="8" class="empty-cell">No towns found</td></tr>';

      const targetVu = focusVu || state.selectedTownUnique || 2;
      state.selectedTownUnique = targetVu;
      await loadTownDetail(targetVu);
    } catch (e) {
      toast(e.message, false);
    }
  }

  async function loadTownDetail(vu) {
    if (!vu) return;
    try {
      const data = await api(`/api/towns/detail?village_unique=${encodeURIComponent(vu)}`);
      if (!data.ok) return;
      const t = data.town;
      $("town-detail-title").textContent = `#${t.village_unique} ${t.name}`;
      $("town-detail-subtitle").textContent = `Treasury ${Number(t.money || 0).toLocaleString()}g | Stock Price ${Number(t.stock_price || 0).toLocaleString()}g | IPO Status ${t.offering_status}`;
      $("town-ranks-body").innerHTML = (data.ranks && data.ranks.length)
        ? data.ranks.map((r) => `<tr><td>${r.rank_type}: ${esc(r.rank_name)}</td><td><strong>${esc(r.name)}</strong></td><td>${r.person_id}</td></tr>`).join("")
        : '<tr><td colspan="3" class="empty-cell">All positions vacant</td></tr>';
      $("town-holders-body").innerHTML = (data.shareholders && data.shareholders.length)
        ? data.shareholders.map((h) => `<tr><td>${esc(h.name)}</td><td>${Number(h.amount || 0).toLocaleString()}</td></tr>`).join("")
        : '<tr><td colspan="2" class="empty-cell">No shareholders yet</td></tr>';
      $("town-residents-body").innerHTML = (data.residents && data.residents.length)
        ? data.residents.map((res) => `<tr><td>${esc(res.name)}</td><td>${res.grade}</td></tr>`).join("")
        : '<tr><td colspan="2" class="empty-cell">No residents</td></tr>';
    } catch (e) {
      toast(e.message, false);
    }
  }

  async function loadVisibilitySummary() {
    try {
      const data = await api("/api/visibility/summary");
      if (data.ok && data.stashed) {
        const s = data.stashed;
        $("vis-summary-badge").textContent = `Stashed Hidden — Items: ${s.items} | Mobs: ${s.mobs} | Hunting Grounds: ${s.hunting_grounds}`;
      }
    } catch (_) {}
  }

  async function loadVisibilityItems() {
    const q = $("vis-item-q").value.trim();
    const cat = $("vis-item-cat").value;
    const ho = $("vis-item-hidden-only").checked ? "1" : "0";
    try {
      const data = await api(`/api/visibility/items?q=${encodeURIComponent(q)}&category=${encodeURIComponent(cat)}&hidden_only=${ho}&limit=200`);
      if (!data.ok) { toast(data.error || "Failed loading items", false); return; }
      if ($("vis-item-cat").options.length <= 1 && Array.isArray(data.categories)) {
        $("vis-item-cat").innerHTML = '<option value="">All Categories</option>' +
          data.categories.map((c) => `<option value="${esc(c)}">${esc(c)}</option>`).join("");
      }
      const rows = data.items || [];
      $("vis-items-body").innerHTML = rows.length
        ? rows.map((it) => `<tr>
            <td><code>${it.unique}</code></td>
            <td><strong>${esc(it.name)}</strong></td>
            <td>${esc(it.category)}</td>
            <td class="muted">${esc(it.file)}</td>
            <td class="muted" style="max-width:240px;overflow:hidden;text-overflow:ellipsis;">${esc(it.atb || "")}</td>
            <td><span class="status-tag ${it.hidden ? "stopped" : "running"}">${it.hidden ? "HIDDEN" : "VISIBLE"}</span></td>
            <td><button class="btn btn-xs ${it.hidden ? "btn-primary" : "btn-warn"}" data-vis-item="${it.unique}" data-hide="${it.hidden ? "0" : "1"}">${it.hidden ? "Unhide" : "Hide"}</button></td>
          </tr>`).join("")
        : '<tr><td colspan="7" class="empty-cell">No matching items</td></tr>';
    } catch (e) { toast(e.message, false); }
  }

  async function loadVisibilityMobs() {
    const q = $("vis-mob-q").value.trim();
    const ho = $("vis-mob-hidden-only").checked ? "1" : "0";
    try {
      const data = await api(`/api/visibility/mobs?q=${encodeURIComponent(q)}&hidden_only=${ho}&limit=200`);
      if (!data.ok) { toast(data.error || "Failed loading mobs", false); return; }
      const rows = data.mobs || [];
      $("vis-mobs-body").innerHTML = rows.length
        ? rows.map((m) => `<tr>
            <td><code>${esc(m.kind_type)}</code></td>
            <td><strong>${esc(m.name)}</strong></td>
            <td class="muted" style="max-width:240px;overflow:hidden;text-overflow:ellipsis;">${esc(m.service_area_atb)}</td>
            <td class="muted" style="max-width:220px;overflow:hidden;text-overflow:ellipsis;">${esc(m.atb)}</td>
            <td><span class="status-tag ${m.hidden ? "stopped" : "running"}">${m.hidden ? "HIDDEN" : "VISIBLE"}</span></td>
            <td><button class="btn btn-xs ${m.hidden ? "btn-primary" : "btn-warn"}" data-vis-mob="${esc(m.kind_type)}" data-hide="${m.hidden ? "0" : "1"}">${m.hidden ? "Unhide" : "Hide"}</button></td>
          </tr>`).join("")
        : '<tr><td colspan="6" class="empty-cell">No matching mobs</td></tr>';
    } catch (e) { toast(e.message, false); }
  }

  async function loadVisibilityHunting() {
    const q = $("vis-hg-q").value.trim();
    const ho = $("vis-hg-hidden-only").checked ? "1" : "0";
    try {
      const data = await api(`/api/visibility/hunting-grounds?q=${encodeURIComponent(q)}&hidden_only=${ho}`);
      if (!data.ok) { toast(data.error || "Failed loading hunting grounds", false); return; }
      const rows = data.hunting_grounds || [];
      $("vis-hg-body").innerHTML = rows.length
        ? rows.map((h) => `<tr>
            <td><code>${h.map_index}</code></td>
            <td><strong>${esc(h.name)}</strong></td>
            <td class="muted">${esc(h.map_folder || h.map_unique_string)}</td>
            <td>${h.min_level} - ${h.max_level || "Max"}</td>
            <td>${h.in_hunt_list ? "Yes" : "No"}</td>
            <td>${h.incoming_gates}${h.stashed_gates ? ` (+${h.stashed_gates} stashed)` : ""}</td>
            <td><span class="status-tag ${h.hidden ? "stopped" : "running"}">${h.hidden ? "HIDDEN" : "VISIBLE"}</span></td>
            <td><button class="btn btn-xs ${h.hidden ? "btn-primary" : "btn-warn"}" data-vis-hg="${h.map_index}" data-hide="${h.hidden ? "0" : "1"}">${h.hidden ? "Unhide" : "Hide"}</button></td>
          </tr>`).join("")
        : '<tr><td colspan="8" class="empty-cell">No matching hunting grounds</td></tr>';
    } catch (e) { toast(e.message, false); }
  }

  async function loadVisibilityTab() {
    await loadVisibilitySummary();
    await loadVisibilityItems();
  }

  async function loadMapEditorStatus() {
    try {
      const s = await api("/api/map-editor/status");
      const pill = $("me-status-pill");
      pill.textContent = s.running ? `2D Editor: RUNNING (PID ${s.pid})` : "2D Editor: Idle";
      pill.className = "pill " + (s.running ? "on" : "");
      $("me-status-detail").textContent = s.running
        ? `Editing ${s.map_file} inside ${s.client_dir}`
        : `${s.map_files_count || 0} .map files available under ${s.client_dir}`;
      if (Array.isArray(s.map_files)) {
        const cur = $("me-launch-file").value;
        $("me-launch-file").innerHTML = '<option value="">MainMap/MainMap.map (Default World Map)</option>' +
          s.map_files.map((f) => `<option value="${esc(f)}">${esc(f)}</option>`).join("");
        if (cur) $("me-launch-file").value = cur;
      }
    } catch (_) {}
  }

  async function loadMapEditorMaps() {
    const q = $("me-map-q").value.trim();
    try {
      const data = await api(`/api/map-editor/maps?q=${encodeURIComponent(q)}`);
      if (!data.ok) { toast(data.error || "Failed loading maps", false); return; }
      state.mapList = data.maps || [];
      $("me-maps-body").innerHTML = state.mapList.length
        ? state.mapList.map((m) => `<tr>
            <td><code>${m.map_index}</code></td>
            <td><strong>${esc(m.map_name)}</strong></td>
            <td class="muted">${esc(m.map_file || m.map_folder || "-")}</td>
            <td>${m.header ? `${m.header.width}x${m.header.height}` : "-"}</td>
            <td>${m.min_level} - ${m.max_level || "Max"}</td>
            <td>${m.gates_in} / ${m.gates_out}</td>
            <td><span class="status-tag ${m.block_warp ? "stopped" : "running"}">${m.block_warp ? "Blocked" : "Open"}</span></td>
            <td>
              ${m.map_file ? `<button class="btn btn-xs btn-primary" data-me-open="${esc(m.map_file)}">Open 2D</button>` : ""}
              <button class="btn btn-xs" data-me-edit="${m.map_index}">Edit / Gates</button>
            </td>
          </tr>`).join("")
        : '<tr><td colspan="8" class="empty-cell">No maps matched</td></tr>';
    } catch (e) { toast(e.message, false); }
  }

  async function loadMapEditorGates(mapIndex = null) {
    try {
      const url = mapIndex != null ? `/api/map-editor/gates?map_index=${encodeURIComponent(mapIndex)}` : "/api/map-editor/gates";
      const data = await api(url);
      if (!data.ok) return;
      state.gateList = data.gates || [];
      $("me-gates-body").innerHTML = state.gateList.length
        ? state.gateList.map((g) => `<tr>
            <td><code>${g.unique}</code></td>
            <td>Map ${g.src_map} (${g.src_x}, ${g.src_y})</td>
            <td>Map ${g.dst_map} (${g.dst_x}, ${g.dst_y})</td>
            <td>${g.fo_unique}</td>
            <td>${esc(g.display_desc || g.desc)}</td>
            <td>
              <button class="btn btn-xs" data-gate-edit="${g.unique}">Edit</button>
              <button class="btn btn-xs btn-danger" data-gate-del="${g.unique}">Del</button>
            </td>
          </tr>`).join("")
        : '<tr><td colspan="6" class="empty-cell">No gates for selection</td></tr>';
    } catch (e) { toast(e.message, false); }
  }

  async function loadMapEditorTab() {
    await loadMapEditorStatus();
    await loadMapEditorMaps();
    const sel = Number($("me-edit-idx").value || 0);
    await loadMapEditorGates(sel > 0 ? sel : null);
  }

  // ===== SKILL EXP (Issue #31) =====
  async function loadSkillsCatalog() {
    try {
      if (state.skillsCatalog.length === 0) {
        const data = await api("/api/skills");
        if (data.ok && Array.isArray(data.skills)) state.skillsCatalog = data.skills;
      }
      const sel = $("skill-select");
      if (sel && state.skillsCatalog.length) {
        const cur = sel.value;
        const groups = {};
        state.skillsCatalog.forEach((s) => {
          (groups[s.category] = groups[s.category] || []).push(s);
        });
        sel.innerHTML = Object.entries(groups).map(([cat, list]) =>
          `<optgroup label="${esc(cat)}">${list.map((s) =>
            `<option value="${s.unique}">#${s.unique} ${esc(s.name)}</option>`
          ).join("")}</optgroup>`
        ).join("");
        if (cur) sel.value = cur;
      }
      const tgt = ($("gm-target-name").value || "").trim();
      if (tgt && !$("skill-char-name").value.trim()) $("skill-char-name").value = tgt;
    } catch (_) {}
  }

  async function loadPlayerSkills() {
    const cname = ($("skill-char-name").value || $("gm-target-name").value || "").trim();
    if (!cname) { toast("Enter a character name first.", false); return; }
    $("skill-char-name").value = cname;
    try {
      const data = await api(`/api/db/character-skills?name=${encodeURIComponent(cname)}`);
      if (!data.ok) { toast(data.error || "Failed loading player skills", false); return; }
      const rows = data.skills || [];
      $("skill-char-body").innerHTML = rows.length
        ? rows.map((r) => `<tr>
            <td><code>${r.skill_unique}</code></td>
            <td><strong>${esc(r.name)}</strong></td>
            <td class="muted">${esc(r.category)}</td>
            <td>${r.skill_level}</td>
            <td>${Number(r.skill_exp || 0).toLocaleString()}</td>
          </tr>`).join("")
        : `<tr><td colspan="5" class="empty-cell">No skill rows yet for ${esc(cname)}</td></tr>`;
    } catch (e) { toast(e.message, false); }
  }

  // ===== BOX DROP TABLES (Issue #28) =====
  async function loadBoxes() {
    const q = ($("box-search").value || "").trim();
    try {
      const data = await api(`/api/boxes?q=${encodeURIComponent(q)}&filter=${encodeURIComponent(state.boxFilter)}`);
      if (!data.ok) { toast(data.error || "Failed loading boxes", false); return; }
      state.boxesList = data.boxes || [];
      const c = data.counts || {};
      ["all", "premium", "configured", "missing", "gacha", "select"].forEach((k) => {
        const el = $(`box-cnt-${k}`);
        if (el) el.textContent = String(c[k] ?? 0);
      });
      $("box-list").innerHTML = state.boxesList.length
        ? state.boxesList.map((b) => {
            const active = b.unique === state.selectedBoxUnique ? "active" : "";
            const badge = b.source === "custom" ? `${b.entry_count} drops` : (b.source === "none" ? "No Table" : `${b.source} (${b.entry_count})`);
            return `<button class="shop-vendor-btn ${active}" data-box-uid="${b.unique}">
              <span><strong>#${b.unique}</strong> ${esc(b.name)}${b.is_premium ? " ★" : ""}</span>
              <span class="badge-muted">${esc(badge)}</span>
            </button>`;
          }).join("")
        : '<div class="empty-cell">No matching boxes</div>';
      if (!state.selectedBoxUnique && state.boxesList.length) {
        await selectBox(state.boxesList[0].unique);
      }
    } catch (e) { toast(e.message, false); }
  }

  function updateBoxProbSum() {
    const sum = state.boxDraftEntries.reduce((acc, e) => acc + Number(e.probability || 0), 0);
    const pct = (sum / 100).toFixed(2);
    const badge = $("box-prob-sum-badge");
    badge.textContent = `Sum: ${sum} / 10000 (${pct}%)`;
    badge.style.color = sum === 10000 ? "#56d364" : "#ff7b72";
    state.boxDraftEntries.forEach((e, idx) => {
      const ch = $(`box-chance-${idx}`);
      if (ch) ch.textContent = `${(Number(e.probability || 0) / 100).toFixed(2)}%`;
    });
  }

  function renderBoxEntries() {
    const rows = state.boxDraftEntries;
    $("box-entries-body").innerHTML = rows.length
      ? rows.map((e, i) => `<tr>
          <td><code>${e.item_unique}</code></td>
          <td><strong>${esc(e.item_name || `Item #${e.item_unique}`)}</strong></td>
          <td><input type="number" class="num-sm" min="1" value="${e.min_num}" data-box-idx="${i}" data-box-field="min_num"></td>
          <td><input type="number" class="num-sm" min="1" value="${e.max_num}" data-box-idx="${i}" data-box-field="max_num"></td>
          <td><input type="number" class="num-sm" min="0" value="${e.use_date}" data-box-idx="${i}" data-box-field="use_date"></td>
          <td><input type="number" class="num-sm" min="1" max="10000" value="${e.probability}" data-box-idx="${i}" data-box-field="probability"></td>
          <td id="box-chance-${i}">${(Number(e.probability || 0) / 100).toFixed(2)}%</td>
          <td><input type="checkbox" ${e.can_notice ? "checked" : ""} data-box-idx="${i}" data-box-field="can_notice"></td>
          <td><button class="btn btn-xs btn-danger" data-box-del-idx="${i}">Remove</button></td>
        </tr>`).join("")
      : '<tr><td colspan="9" class="empty-cell">No drop entries yet. Add items below or use SelectBox options above.</td></tr>';
    updateBoxProbSum();
  }

  async function selectBox(boxUnique) {
    if (!boxUnique) return;
    state.selectedBoxUnique = boxUnique;
    $("box-list").querySelectorAll("button[data-box-uid]").forEach((b) => {
      b.classList.toggle("active", Number(b.dataset.boxUid) === boxUnique);
    });
    try {
      const data = await api(`/api/boxes/detail?box_unique=${encodeURIComponent(boxUnique)}`);
      if (!data.ok) { toast(data.error || "Failed loading box", false); return; }
      const b = data.box;
      $("box-editor-title").textContent = `#${b.unique} — ${b.name}`;
      $("box-editor-meta").textContent = `Source: ${b.source} | ${b.box_type_label}${b.is_premium ? " | Premium / ItemMall" : ""}`;
      $("box-edit-type").value = String(b.box_type || 1);
      $("btn-box-delete").classList.toggle("hidden", !b.has_custom_file);

      const selOpts = b.select_options || [];
      const showSelect = b.source === "select" || selOpts.length > 0;
      $("box-select-panel").classList.toggle("hidden", !showSelect);
      if (selOpts.length >= 2) {
        $("box-sel-opt1").value = String(selOpts[0].item_unique || 0);
        $("box-sel-opt2").value = String(selOpts[1].item_unique || 0);
      }

      state.boxDraftEntries = (b.entries || []).map((e) => ({ ...e }));
      renderBoxEntries();
    } catch (e) { toast(e.message, false); }
  }

  // ===== ITEM STAT EDITOR (Issue #32) =====
  function populateIeFileSelect() {
    const cat = $("ie-cat-select").value;
    const cur = $("ie-file-select").value;
    const files = state.ieFiles.filter((f) => !cat || f.category === cat);
    $("ie-file-select").innerHTML = '<option value="">All Item Files</option>' +
      files.map((f) => `<option value="${esc(f.file)}">${esc(f.label)} (${f.row_count})</option>`).join("");
    if (files.some((f) => f.file === cur)) $("ie-file-select").value = cur;
  }

  async function loadItemEditorTab() {
    try {
      if (state.ieFiles.length === 0) {
        const fdata = await api("/api/item-editor/files");
        if (fdata.ok) {
          state.ieFiles = fdata.files || [];
          $("ie-cat-select").innerHTML = '<option value="">All Categories</option>' +
            (fdata.categories || []).map((c) => `<option value="${esc(c)}">${esc(c)}</option>`).join("");
          populateIeFileSelect();
        }
      }
      await loadItemEditorItems();
    } catch (e) { toast(e.message, false); }
  }

  async function loadItemEditorItems() {
    const q = ($("ie-search").value || "").trim();
    const cat = $("ie-cat-select").value;
    const fn = $("ie-file-select").value;
    const prem = $("ie-premium-only").checked ? "1" : "0";
    try {
      const data = await api(
        `/api/item-editor/items?q=${encodeURIComponent(q)}&category=${encodeURIComponent(cat)}&file=${encodeURIComponent(fn)}&premium_only=${prem}&limit=150`
      );
      if (!data.ok) { toast(data.error || "Failed loading items", false); return; }
      state.ieItems = data.items || [];
      $("ie-item-list").innerHTML = state.ieItems.length
        ? state.ieItems.map((it) => {
            const active = state.selectedEditorItem && state.selectedEditorItem.unique === it.unique && state.selectedEditorItem.file === it.file ? "active" : "";
            return `<button class="shop-vendor-btn ${active}" data-ie-uid="${it.unique}" data-ie-file="${esc(it.file)}">
              <span><strong>#${it.unique}</strong> ${esc(it.name)}${it.is_premium ? " ★" : ""}<br><small class="muted">${esc(it.stats_preview)}</small></span>
              <span class="badge-muted">${esc(it.label)}</span>
            </button>`;
          }).join("")
        : '<div class="empty-cell">No matching items</div>';
    } catch (e) { toast(e.message, false); }
  }

  function renderIeFieldCard(col) {
    const ro = col.editable ? "" : "disabled";
    const inpType = col.input_type === "number" ? "number" : "text";
    return `<label class="ie-field-card ${col.group === "stat" ? "stat" : ""}">
      <strong>${esc(col.label)}</strong>
      <input type="${inpType}" value="${esc(col.value)}" data-ie-col="${col.col_index}" ${ro}>
    </label>`;
  }

  async function selectEditorItem(uid, fileName) {
    try {
      const data = await api(`/api/item-editor/item?unique=${encodeURIComponent(uid)}&file=${encodeURIComponent(fileName)}`);
      if (!data.ok) { toast(data.error || "Failed loading item", false); return; }
      const item = data.item;
      state.selectedEditorItem = item;
      $("ie-item-list").querySelectorAll("button[data-ie-uid]").forEach((b) => {
        b.classList.toggle("active", Number(b.dataset.ieUid) === uid && b.dataset.ieFile === fileName);
      });
      $("ie-editor-title").textContent = `#${item.unique} — ${item.name}`;
      $("ie-editor-meta").textContent = `${item.category} · ${item.file} (${item.columns.length} columns)`;
      $("btn-ie-save").disabled = false;

      const atbCol = item.columns.find((c) => c.header.trim().toLowerCase() === "atb");
      $("ie-atb-wrap").classList.toggle("hidden", !atbCol);
      if (atbCol) {
        const curFlags = new Set(String(atbCol.value || "").split("|").map((s) => s.trim()).filter((s) => s && s !== "0"));
        const allFlags = Array.from(new Set([...(item.known_atb_flags || []), ...curFlags]));
        $("ie-atb-flags").innerHTML = allFlags.map((fl) =>
          `<label class="checkbox-inline"><input type="checkbox" class="ie-atb-chk" value="${esc(fl)}" ${curFlags.has(fl) ? "checked" : ""}> ${esc(fl.replace("ITEMINFOATB_", ""))}</label>`
        ).join("");
        $("ie-atb-flags").onchange = () => {
          const checked = Array.from(document.querySelectorAll(".ie-atb-chk:checked")).map((c) => c.value);
          const inp = document.querySelector(`input[data-ie-col="${atbCol.col_index}"]`);
          if (inp) inp.value = checked.length ? checked.join("|") : "0";
        };
      }

      const primary = item.columns.filter((c) => c.group === "stat" || c.group === "requirement");
      const adv = item.columns.filter((c) => c.group !== "stat" && c.group !== "requirement");
      $("ie-fields-primary").innerHTML = primary.map(renderIeFieldCard).join("");
      $("ie-fields-advanced").innerHTML = adv.map(renderIeFieldCard).join("");
    } catch (e) { toast(e.message, false); }
  }

  async function saveEditorItem() {
    const item = state.selectedEditorItem;
    if (!item) return;
    const updates = [];
    document.querySelectorAll("#tab-itemeditor input[data-ie-col]").forEach((inp) => {
      if (inp.disabled) return;
      updates.push({ col_index: Number(inp.dataset.ieCol), value: inp.value });
    });
    try {
      const res = await api("/api/item-editor/save", "POST", {
        unique: item.unique,
        file: item.file,
        updates,
      });
      toast(res.ok ? `Saved #${item.unique} to server, client & patch (rebuilt manifest)` : res.error, res.ok);
      if (res.ok) {
        await loadItemEditorItems();
        await selectEditorItem(item.unique, item.file);
      }
    } catch (e) { toast(e.message, false); }
  }

  wireEvents();
  loadGmCatalog();
  initialLoad();
  startSSE();
})();
