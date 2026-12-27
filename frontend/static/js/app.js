(() => {
  "use strict";

  const TOKEN_KEY = "fw_token";
  const FCM_TOKEN_KEY = "fw_fcm_token";
  const NOTIFY_ENABLED_KEY = "fw_notify_enabled";
  const MAX_CHART_POINTS = 30;
  const API_BASE =
    window.location.port && window.location.port !== "5000"
      ? `${window.location.protocol}//${window.location.hostname}:5000`
      : "";

  const state = {
    token: localStorage.getItem(TOKEN_KEY) || "",
    fcmToken: localStorage.getItem(FCM_TOKEN_KEY) || "",
    notifyEnabled: localStorage.getItem(NOTIFY_ENABLED_KEY) === "true",
    fcmActive: false,
    commandBusy: false,
    user: null,
    nodes: [],
    selectedId: null,
    telemetry: [],
    alerts: [],
    alertCategory: "",
    onlySubscribed: false,
    pendingSubscribeNodeId: null,
    mapFitted: false,
  };

  let fcmMessageBound = false;

  const $ = (id) => document.getElementById(id);

  let map = null;
  let markers = new Map();
  let chart = null;
  let socket = null;
  let toastTimer = null;

  function escapeHtml(value) {
    return String(value ?? "")
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;")
      .replace(/'/g, "&#39;");
  }

  function showToast(message) {
    const el = $("toast");
    el.textContent = message;
    el.hidden = false;
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => {
      el.hidden = true;
    }, 4000);
  }

  function formatTime(isoString) {
    if (!isoString) return "Chưa có dữ liệu";
    const d = new Date(isoString);
    if (Number.isNaN(d.getTime())) return "Chưa có dữ liệu";
    return d.toLocaleTimeString("vi-VN", {
      hour: "2-digit",
      minute: "2-digit",
      second: "2-digit",
    });
  }

  function formatDateTime(isoString) {
    if (!isoString) return "";
    const d = new Date(isoString);
    if (Number.isNaN(d.getTime())) return "";
    return d.toLocaleString("vi-VN", {
      hour: "2-digit",
      minute: "2-digit",
      day: "2-digit",
      month: "2-digit",
    });
  }

  function getNodeColor(node) {
    if (!node || node.status !== "online") return "#7c8ea6";
    if (node.alert_level === "DANGER") return "#dc4040";
    if (node.alert_level === "WARNING") return "#b77909";
    return "#16834b";
  }

  function getAlertMeta(alertLevel) {
    if (alertLevel === "DANGER") return { label: "Nguy hiểm", color: "#dc4040" };
    if (alertLevel === "WARNING") return { label: "Cảnh báo", color: "#b77909" };
    return { label: "An toàn", color: "#16834b" };
  }

  function getEventColor(eventType) {
    switch (eventType) {
      case "LEVEL_DANGER":
        return "var(--danger)";
      case "LEVEL_WARNING":
        return "var(--warn)";
      case "LEVEL_NORMAL":
        return "var(--safe)";
      case "PUMP_ON":
        return "var(--accent)";
      default:
        return "var(--offline)";
    }
  }

  function shortPinLabel(nodeId) {
    const match = String(nodeId || "").match(/(\d+)$/);
    if (match) return match[1].padStart(2, "0");
    return String(nodeId || "?").slice(0, 3).toUpperCase();
  }

  async function apiFetch(path, options = {}) {
    const headers = { ...(options.headers || {}) };
    if (options.body && !headers["Content-Type"]) {
      headers["Content-Type"] = "application/json";
    }
    if (state.token) {
      headers.Authorization = `Bearer ${state.token}`;
    }

    const res = await fetch(`${API_BASE}${path}`, { ...options, headers });
    const data = await res.json().catch(() => ({}));
    if (!res.ok) {
      const err = new Error(data.error || `HTTP ${res.status}`);
      err.status = res.status;
      throw err;
    }
    return data;
  }

  /* ---------------- Auth ---------------- */

  function renderAuthHeader() {
    const loggedIn = Boolean(state.user);
    $("userBadge").hidden = !loggedIn;
    $("logoutBtn").hidden = !loggedIn;
    $("accountBtn").hidden = loggedIn;
    $("onlySubWrap").hidden = !loggedIn;

    if (loggedIn) {
      $("userBadge").textContent = state.user.full_name || state.user.username;
    } else {
      state.onlySubscribed = false;
      $("onlySubCheck").checked = false;
    }
  }

  function setAuthMode(mode) {
    const isLogin = mode === "login";
    $("tabLogin").classList.toggle("active", isLogin);
    $("tabRegister").classList.toggle("active", !isLogin);
    $("loginForm").hidden = !isLogin;
    $("registerForm").hidden = isLogin;
    $("authError").hidden = true;
  }

  function openAuthDialog(mode = "login") {
    setAuthMode(mode);
    $("authDialog").showModal();
  }

  function setToken(token, user) {
    state.token = token || "";
    state.user = user || null;
    if (state.token) {
      localStorage.setItem(TOKEN_KEY, state.token);
    } else {
      localStorage.removeItem(TOKEN_KEY);
    }
    renderAuthHeader();
  }

  async function restoreSession() {
    if (!state.token) {
      renderAuthHeader();
      return;
    }
    try {
      const data = await apiFetch("/api/auth/me");
      state.user = data.user;
    } catch {
      setToken("", null);
    }
    renderAuthHeader();
  }

  async function handleAuthSuccess(data) {
    setToken(data.token, data.user);
    $("authDialog").close();
    $("loginForm").reset();
    $("registerForm").reset();
    showToast(`Xin chào, ${data.user.full_name || data.user.username}!`);

    if (state.pendingSubscribeNodeId) {
      const targetId = state.pendingSubscribeNodeId;
      state.pendingSubscribeNodeId = null;
      await subscribeNode(targetId, true);
    }
    if (state.fcmToken) {
      syncFcmTokenToBackend(state.fcmToken).catch(() => {});
    }
    await Promise.all([loadNodes(), loadAlerts()]);
  }

  /* ---------------- Notifications & FCM ---------------- */

  function isFirebaseConfigured() {
    const cfg = window.FLOODWATCH_FIREBASE_CONFIG;
    return Boolean(
      cfg &&
        cfg.apiKey &&
        cfg.projectId &&
        cfg.messagingSenderId &&
        cfg.appId &&
        cfg.vapidKey
    );
  }

  function renderNotifyButton() {
    const btn = $("notifyBtn");
    if (!btn) return;
    if (!("Notification" in window)) {
      btn.textContent = "Không hỗ trợ TB";
      btn.disabled = true;
      btn.classList.remove("notify-active");
      return;
    }
    if (Notification.permission === "denied") {
      btn.textContent = "Thông báo bị chặn";
      btn.disabled = true;
      btn.classList.remove("notify-active");
      return;
    }
    btn.disabled = false;
    if (state.fcmActive) {
      btn.textContent = "✓ Thông báo FCM";
      btn.classList.add("notify-active");
    } else if (state.notifyEnabled && Notification.permission === "granted") {
      btn.textContent = "✓ Thông báo trình duyệt";
      btn.classList.add("notify-active");
    } else {
      btn.textContent = "Bật thông báo";
      btn.classList.remove("notify-active");
    }
  }

  async function syncFcmTokenToBackend(token) {
    if (!token) return;
    await apiFetch("/api/devices/fcm-token", {
      method: "POST",
      body: JSON.stringify({
        token,
        device_name: (navigator.userAgent || "Web Browser").slice(0, 120),
      }),
    });
  }

  function showLocalOsNotification(title, body, tag) {
    if (!("Notification" in window) || Notification.permission !== "granted") {
      return;
    }
    try {
      new Notification(title, { body, tag });
    } catch {
      // Mot so trinh duyet yeu cau ServiceWorkerRegistration.showNotification
    }
  }

  async function enableNotifications(silent = false) {
    if (!("Notification" in window)) {
      if (!silent) showToast("Trình duyệt không hỗ trợ thông báo đẩy.");
      renderNotifyButton();
      return;
    }

    if (!silent) {
      const perm = await Notification.requestPermission();
      if (perm !== "granted") {
        state.notifyEnabled = false;
        localStorage.setItem(NOTIFY_ENABLED_KEY, "false");
        renderNotifyButton();
        showToast("Bạn đã từ chối quyền thông báo trên trình duyệt.");
        return;
      }
    } else if (Notification.permission !== "granted") {
      renderNotifyButton();
      return;
    }

    state.notifyEnabled = true;
    localStorage.setItem(NOTIFY_ENABLED_KEY, "true");

    let swReg = null;
    if ("serviceWorker" in navigator && window.isSecureContext) {
      try {
        swReg = await navigator.serviceWorker.register("/firebase-messaging-sw.js", {
          scope: "/",
        });
      } catch {
        swReg = null;
      }
    }

    if (isFirebaseConfigured() && typeof firebase !== "undefined") {
      try {
        const cfg = window.FLOODWATCH_FIREBASE_CONFIG;
        if (!firebase.apps || !firebase.apps.length) {
          firebase.initializeApp({
            apiKey: cfg.apiKey,
            authDomain: cfg.authDomain,
            projectId: cfg.projectId,
            storageBucket: cfg.storageBucket,
            messagingSenderId: cfg.messagingSenderId,
            appId: cfg.appId,
          });
        }
        const messaging = firebase.messaging();
        const token = await messaging.getToken({
          vapidKey: cfg.vapidKey,
          serviceWorkerRegistration: swReg || undefined,
        });
        if (token) {
          state.fcmToken = token;
          state.fcmActive = true;
          localStorage.setItem(FCM_TOKEN_KEY, token);
          await syncFcmTokenToBackend(token);
        }
        if (!fcmMessageBound) {
          fcmMessageBound = true;
          messaging.onMessage((payload) => {
            const notif = (payload && payload.notification) || {};
            const data = (payload && payload.data) || {};
            const title = notif.title || "FloodWatch IoT";
            const body = notif.body || data.message || "Có thông báo mới.";
            showToast(body);
            showLocalOsNotification(title, body, `fw-fg-${data.node_id || "node"}`);
          });
        }
        renderNotifyButton();
        if (!silent) {
          showToast("Đã bật thông báo đẩy FCM thành công.");
        }
        return;
      } catch (err) {
        state.fcmActive = false;
        if (!silent) {
          showToast(`FCM chưa sẵn sàng (${err.message}); đang dùng thông báo trình duyệt.`);
        }
      }
    } else if (!silent) {
      showToast("Đã bật thông báo trình duyệt (điền firebase-config.js để kích hoạt FCM).");
    }

    renderNotifyButton();
  }

  /* ---------------- Map & Nodes ---------------- */

  function initMap() {
    map = L.map("map", { zoomControl: true }).setView([21.003, 105.815], 13);
    L.tileLayer("https://tile.openstreetmap.org/{z}/{x}/{y}.png", {
      attribution: "&copy; OpenStreetMap contributors",
      maxZoom: 19,
    }).addTo(map);
  }

  function syncMapMarkers() {
    if (!map) return;

    const seenIds = new Set();
    const bounds = [];

    state.nodes.forEach((node) => {
      seenIds.add(node.node_id);
      const lat = Number(node.latitude);
      const lng = Number(node.longitude);
      if (Number.isNaN(lat) || Number.isNaN(lng)) return;

      bounds.push([lat, lng]);
      const color = getNodeColor(node);
      const isActive = node.node_id === state.selectedId;
      const icon = L.divIcon({
        className: "",
        html: `<div class="fw-pin ${isActive ? "active" : ""}" style="background:${color}">${escapeHtml(
          shortPinLabel(node.node_id)
        )}</div>`,
        iconSize: [38, 38],
        iconAnchor: [19, 19],
      });

      const tooltipText = `${node.name} · ${Number(node.water_level_cm ?? 0).toFixed(1)} cm`;
      let marker = markers.get(node.node_id);
      if (!marker) {
        marker = L.marker([lat, lng], { icon }).addTo(map);
        marker.on("click", () => selectNode(node.node_id));
        markers.set(node.node_id, marker);
      } else {
        marker.setLatLng([lat, lng]);
        marker.setIcon(icon);
      }
      marker.bindTooltip(tooltipText, { direction: "top", offset: [0, -16] });
    });

    for (const [id, marker] of markers.entries()) {
      if (!seenIds.has(id)) {
        map.removeLayer(marker);
        markers.delete(id);
      }
    }

    if (!state.mapFitted && bounds.length > 0) {
      map.fitBounds(bounds, { padding: [36, 36], maxZoom: 14 });
      state.mapFitted = true;
    }
  }

  function renderSummary() {
    const total = state.nodes.length;
    const online = state.nodes.filter((n) => n.status === "online").length;
    const warn = state.nodes.filter(
      (n) => n.alert_level === "WARNING" || n.alert_level === "DANGER"
    ).length;
    const pumps = state.nodes.filter((n) => n.pump_active).length;

    $("sumOnline").textContent = `${online}/${total}`;
    $("sumWarn").textContent = String(warn).padStart(2, "0");
    $("sumPump").textContent = String(pumps).padStart(2, "0");
  }

  function renderNodesList() {
    const container = $("nodesList");
    if (!state.nodes.length) {
      container.innerHTML = `<p class="muted empty-state">Chưa có nút cảm biến nào.</p>`;
      return;
    }

    container.innerHTML = state.nodes
      .map((n) => {
        const active = n.node_id === state.selectedId ? "active" : "";
        const color = getNodeColor(n);
        const subTag = n.is_subscribed ? `<span class="tag">Đang theo dõi</span>` : "";
        const statusText = n.status === "online" ? `${Number(n.water_level_cm ?? 0).toFixed(1)} cm` : "Ngoại tuyến";
        return `
          <button class="node ${active}" type="button" data-node-id="${escapeHtml(n.node_id)}">
            <span class="node-main">
              <i class="dot" style="--dot:${color}"></i>
              <span class="node-title">${escapeHtml(n.node_id.toUpperCase())} · ${escapeHtml(n.name)}</span>
            </span>
            <span class="node-meta">
              ${subTag}
              <small>${escapeHtml(statusText)}</small>
            </span>
          </button>
        `;
      })
      .join("");

    container.querySelectorAll("[data-node-id]").forEach((btn) => {
      btn.addEventListener("click", () => selectNode(btn.dataset.nodeId));
    });
  }

  /* ---------------- Node Detail & Chart ---------------- */

  function initChart() {
    const ctx = $("telemetryChart").getContext("2d");
    const gradient = ctx.createLinearGradient(0, 0, 0, 200);
    gradient.addColorStop(0, "rgba(37, 99, 235, 0.28)");
    gradient.addColorStop(1, "rgba(37, 99, 235, 0.0)");

    chart = new Chart(ctx, {
      type: "line",
      data: {
        labels: [],
        datasets: [
          {
            label: "Mực nước (cm)",
            data: [],
            borderColor: "#2563eb",
            backgroundColor: gradient,
            fill: true,
            tension: 0.3,
            borderWidth: 2.5,
            pointRadius: 2,
            yAxisID: "y",
          },
          {
            label: "Tốc độ thay đổi mực nước (cm/s)",
            data: [],
            borderColor: "#0d9488",
            backgroundColor: "transparent",
            fill: false,
            tension: 0.3,
            borderWidth: 2,
            borderDash: [5, 4],
            pointRadius: 2,
            yAxisID: "y1",
          },
        ],
      },
      options: {
        responsive: true,
        maintainAspectRatio: false,
        interaction: { mode: "index", intersect: false },
        plugins: {
          legend: {
            display: true,
            labels: { boxWidth: 12, color: "#526780", font: { size: 11 } },
          },
          tooltip: {
            callbacks: {
              label(ctx) {
                const val = Number(ctx.parsed.y ?? 0);
                if (ctx.dataset.yAxisID === "y") {
                  return `${ctx.dataset.label}: ${val.toFixed(1)} cm`;
                }
                const sign = val > 0 ? "+" : "";
                return `${ctx.dataset.label}: ${sign}${val.toFixed(2)} cm/s`;
              },
            },
          },
        },
        scales: {
          x: {
            grid: { display: false },
            ticks: { maxTicksLimit: 6, color: "#526780", font: { size: 11 } },
          },
          y: {
            position: "left",
            beginAtZero: true,
            title: { display: true, text: "cm", color: "#526780", font: { size: 11 } },
            grid: { color: "#dce6f2" },
            ticks: { color: "#526780", font: { size: 11 } },
          },
          y1: {
            position: "right",
            title: { display: true, text: "cm/s", color: "#526780", font: { size: 11 } },
            grid: { drawOnChartArea: false },
            ticks: { color: "#526780", font: { size: 11 } },
          },
        },
      },
    });
  }

  function renderChart() {
    if (!chart) return;
    chart.data.labels = state.telemetry.map((t) => formatTime(t.timestamp));
    chart.data.datasets[0].data = state.telemetry.map((t) => t.water_level_cm);
    chart.data.datasets[1].data = state.telemetry.map((t) => t.level_rate_cm_s);
    chart.update("none");
  }

  function renderSelectedNodeDetail() {
    const node = state.nodes.find((n) => n.node_id === state.selectedId);
    if (!node) return;

    const statusLabel = node.status === "online" ? "Trực tuyến" : "Ngoại tuyến";
    const meta = getAlertMeta(node.alert_level);

    $("detailNodeId").textContent = `${node.node_id.toUpperCase()} · ${statusLabel}`;
    $("detailName").textContent = node.name;
    $("detailLocation").textContent = node.location_desc || "";

    const pill = $("detailStatusPill");
    pill.textContent = node.status === "online" ? meta.label : "Ngoại tuyến";
    pill.style.color = node.status === "online" ? meta.color : "var(--offline)";

    $("detailLevel").textContent = `${Number(node.water_level_cm ?? 0).toFixed(1)} cm`;
    const rate = Number(node.level_rate_cm_s ?? 0);
    const rateSign = rate > 0 ? "+" : "";
    $("detailFlow").textContent = `${rateSign}${rate.toFixed(2)} cm/s`;
    $("detailPump").textContent = node.pump_active ? "Đang bật" : "Đang tắt";
    $("detailPump").style.color = node.pump_active ? "var(--accent)" : "var(--text)";
    $("detailMode").textContent = `Chế độ: ${node.mode || "AUTO"}`;
    $("detailUpdated").textContent = node.last_seen
      ? `Cập nhật lúc ${formatTime(node.last_seen)}`
      : "Chưa có dữ liệu từ cảm biến";

    const followBtn = $("followBtn");
    followBtn.classList.toggle("following", Boolean(node.is_subscribed));
    followBtn.textContent = node.is_subscribed ? "✓ Đang theo dõi" : "+ Theo dõi nút";

    renderPumpControls(node);
  }

  function renderPumpControls(node) {
    const btnAuto = $("btnPumpAuto");
    const btnOn = $("btnPumpOn");
    const btnOff = $("btnPumpOff");
    const hint = $("pumpControlHint");
    if (!btnAuto || !btnOn || !btnOff || !hint) return;

    const disabled = !node || state.commandBusy;
    btnAuto.disabled = disabled;
    btnOn.disabled = disabled;
    btnOff.disabled = disabled;

    btnAuto.classList.remove("active");
    btnOn.classList.remove("active-safe");
    btnOff.classList.remove("active-danger");

    if (!node) {
      hint.textContent = "Chọn một nút để điều khiển";
      return;
    }

    const mode = String(node.mode || "AUTO").toUpperCase();
    if (mode === "AUTO") {
      btnAuto.classList.add("active");
      hint.textContent = "Chế độ tự động theo cảm biến";
    } else if (node.pump_active) {
      btnOn.classList.add("active-safe");
      hint.textContent = "Đang giữ chế độ thủ công: BẬT bơm";
    } else {
      btnOff.classList.add("active-danger");
      hint.textContent = "Đang giữ chế độ thủ công: TẮT bơm";
    }
  }

  async function sendPumpCommand(mode, pumpCommand) {
    if (!state.selectedId || state.commandBusy) return;
    const nodeId = state.selectedId;
    state.commandBusy = true;
    renderPumpControls(state.nodes.find((n) => n.node_id === nodeId));

    try {
      const ack = await apiFetch(`/api/nodes/${encodeURIComponent(nodeId)}/command`, {
        method: "POST",
        body: JSON.stringify({ mode, pump_command: Boolean(pumpCommand) }),
      });
      const idx = state.nodes.findIndex((n) => n.node_id === nodeId);
      if (idx >= 0) {
        state.nodes[idx].mode = ack.mode || mode;
        if (state.nodes[idx].mode === "MANUAL") {
          state.nodes[idx].pump_active = Boolean(ack.pump_command);
        }
      }
      renderSummary();
      renderSelectedNodeDetail();
      const label =
        mode === "AUTO" ? "AUTO" : pumpCommand ? "MANUAL - BẬT bơm" : "MANUAL - TẮT bơm";
      showToast(
        ack.mqtt_delivered
          ? `Đã gửi lệnh ${label} tới ${nodeId.toUpperCase()}`
          : `Đã lưu lệnh ${label} (MQTT chưa kết nối)`
      );
    } catch (err) {
      showToast(`Không gửi được lệnh bơm: ${err.message}`);
    } finally {
      state.commandBusy = false;
      renderPumpControls(state.nodes.find((n) => n.node_id === state.selectedId));
    }
  }

  async function selectNode(nodeId) {
    if (!nodeId) return;
    const prevId = state.selectedId;
    if (prevId && prevId !== nodeId && socket) {
      socket.emit("leave_node", { node_id: prevId });
    }

    state.selectedId = nodeId;
    renderNodesList();
    syncMapMarkers();
    renderSelectedNodeDetail();

    if (socket && socket.connected) {
      socket.emit("join_node", { node_id: nodeId });
    }

    try {
      const data = await apiFetch(`/api/nodes/${encodeURIComponent(nodeId)}?limit=${MAX_CHART_POINTS}`);
      const idx = state.nodes.findIndex((n) => n.node_id === nodeId);
      if (idx >= 0) {
        state.nodes[idx] = data.node;
      } else {
        state.nodes.push(data.node);
      }
      state.telemetry = data.telemetry || [];
      renderSummary();
      renderNodesList();
      syncMapMarkers();
      renderSelectedNodeDetail();
      renderChart();
    } catch (err) {
      showToast(`Không tải được chi tiết nút: ${err.message}`);
    }
  }

  async function loadNodes() {
    try {
      const data = await apiFetch("/api/nodes");
      state.nodes = data.nodes || [];
      renderSummary();
      renderNodesList();
      syncMapMarkers();

      if (state.nodes.length > 0) {
        const exists = state.nodes.some((n) => n.node_id === state.selectedId);
        const nextId = exists ? state.selectedId : state.nodes[0].node_id;
        await selectNode(nextId);
      }
    } catch (err) {
      showToast(`Không tải được danh sách nút: ${err.message}`);
    }
  }

  async function subscribeNode(nodeId, follow) {
    try {
      if (follow) {
        const data = await apiFetch(`/api/nodes/${encodeURIComponent(nodeId)}/subscribe`, {
          method: "POST",
          body: JSON.stringify({ notify_alert: true, notify_pump: true }),
        });
        const idx = state.nodes.findIndex((n) => n.node_id === nodeId);
        if (idx >= 0 && data.node) state.nodes[idx] = data.node;
        showToast(`Đã đăng ký theo dõi ${nodeId.toUpperCase()}`);
      } else {
        await apiFetch(`/api/nodes/${encodeURIComponent(nodeId)}/subscribe`, {
          method: "DELETE",
        });
        const idx = state.nodes.findIndex((n) => n.node_id === nodeId);
        if (idx >= 0) state.nodes[idx].is_subscribed = false;
        showToast(`Đã bỏ theo dõi ${nodeId.toUpperCase()}`);
      }
      renderNodesList();
      renderSelectedNodeDetail();
      if (state.onlySubscribed) loadAlerts();
    } catch (err) {
      showToast(`Lỗi cập nhật theo dõi: ${err.message}`);
    }
  }

  /* ---------------- Alerts ---------------- */

  function renderAlerts() {
    const container = $("alertsList");
    $("alertsCount").textContent = `${state.alerts.length} sự kiện`;

    if (!state.alerts.length) {
      container.innerHTML = `<p class="muted empty-state">Chưa có thông báo nào phù hợp.</p>`;
      return;
    }

    container.innerHTML = state.alerts
      .map(
        (a) => `
          <div class="alert">
            <i class="dot" style="--dot:${getEventColor(a.event_type)}"></i>
            <div>
              <strong>${escapeHtml((a.node_id || "").toUpperCase())} · ${escapeHtml(a.event_type)}</strong>
              <p class="muted">${escapeHtml(a.message)} · ${escapeHtml(formatDateTime(a.created_at))}</p>
            </div>
          </div>
        `
      )
      .join("");
  }

  async function loadAlerts() {
    const params = new URLSearchParams({ limit: "25" });
    if (state.alertCategory) params.set("category", state.alertCategory);
    if (state.onlySubscribed && state.user) params.set("only_subscribed", "true");

    try {
      const data = await apiFetch(`/api/alerts?${params.toString()}`);
      state.alerts = data.alerts || [];
      renderAlerts();
    } catch (err) {
      $("alertsList").innerHTML = `<p class="muted empty-state">Lỗi tải thông báo: ${escapeHtml(err.message)}</p>`;
    }
  }

  function matchesAlertFilter(alert) {
    if (state.alertCategory === "alert" && !String(alert.event_type || "").startsWith("LEVEL_")) {
      return false;
    }
    if (state.alertCategory === "pump" && !String(alert.event_type || "").startsWith("PUMP_")) {
      return false;
    }
    if (state.onlySubscribed && state.user) {
      const node = state.nodes.find((n) => n.node_id === alert.node_id);
      if (!node || !node.is_subscribed) return false;
    }
    return true;
  }

  /* ---------------- Socket.IO ---------------- */

  function setConnectionStatus(connected) {
    $("connDot").style.setProperty("--dot", connected ? "var(--safe)" : "var(--danger)");
    $("connText").textContent = connected ? "Kết nối trực tiếp" : "Mất kết nối";
  }

  function initSocket() {
    socket = io(API_BASE || undefined, {
      transports: ["websocket", "polling"],
    });

    socket.on("connect", () => {
      setConnectionStatus(true);
      if (state.selectedId) {
        socket.emit("join_node", { node_id: state.selectedId });
      }
    });

    socket.on("disconnect", () => setConnectionStatus(false));
    socket.on("connect_error", () => setConnectionStatus(false));

    socket.on("map_node_update", (payload) => {
      if (!payload || !payload.node_id) return;
      const idx = state.nodes.findIndex((n) => n.node_id === payload.node_id);
      if (idx >= 0) {
        state.nodes[idx] = {
          ...state.nodes[idx],
          ...payload,
          last_seen: payload.timestamp || state.nodes[idx].last_seen,
        };
        renderSummary();
        renderNodesList();
        syncMapMarkers();
        if (payload.node_id === state.selectedId) {
          renderSelectedNodeDetail();
        }
      } else {
        loadNodes();
      }
    });

    socket.on("telemetry_update", (payload) => {
      if (!payload || payload.node_id !== state.selectedId) return;
      const idx = state.nodes.findIndex((n) => n.node_id === payload.node_id);
      if (idx >= 0) {
        state.nodes[idx] = {
          ...state.nodes[idx],
          ...payload,
          last_seen: payload.timestamp || state.nodes[idx].last_seen,
        };
      }
      state.telemetry.push({
        water_level_cm: payload.water_level_cm,
        level_rate_cm_s: payload.level_rate_cm_s,
        pump_active: payload.pump_active,
        alert_level: payload.alert_level,
        timestamp: payload.timestamp,
      });
      if (state.telemetry.length > MAX_CHART_POINTS) {
        state.telemetry.shift();
      }
      renderSelectedNodeDetail();
      renderChart();
    });

    socket.on("pump_status_update", (payload) => {
      if (!payload || payload.node_id !== state.selectedId) return;
      const idx = state.nodes.findIndex((n) => n.node_id === payload.node_id);
      if (idx >= 0) {
        state.nodes[idx].pump_active = payload.pump_active;
        state.nodes[idx].mode = payload.mode;
        state.nodes[idx].level_rate_cm_s = payload.level_rate_cm_s;
        renderSelectedNodeDetail();
      }
    });

    socket.on("new_alert", (alert) => {
      if (!alert) return;
      if (matchesAlertFilter(alert)) {
        const exists = state.alerts.some((a) => a.id && a.id === alert.id);
        if (!exists) {
          state.alerts.unshift(alert);
          if (state.alerts.length > 25) state.alerts.pop();
          renderAlerts();
        }
      }
      const msg = alert.message || "Có thông báo mới từ hệ thống";
      showToast(msg);

      if (state.notifyEnabled && !state.fcmActive) {
        const node = state.nodes.find((n) => n.node_id === alert.node_id);
        const hasAnySub = Boolean(
          state.user && state.nodes.some((n) => n.is_subscribed)
        );
        if (!hasAnySub || (node && node.is_subscribed)) {
          const isPump = String(alert.event_type || "").startsWith("PUMP_");
          const title = isPump
            ? `Thông tin máy bơm - ${(alert.node_id || "").toUpperCase()}`
            : `Cảnh báo ngập lụt - ${(alert.node_id || "").toUpperCase()}`;
          showLocalOsNotification(title, msg, `fw-local-${alert.node_id || "node"}-${isPump ? "pump" : "alert"}`);
        }
      }
    });

    socket.on("node_status", (payload) => {
      if (!payload || !payload.node_id) return;
      const idx = state.nodes.findIndex((n) => n.node_id === payload.node_id);
      if (idx >= 0) {
        state.nodes[idx].status = payload.status || state.nodes[idx].status;
        if (payload.last_seen) {
          state.nodes[idx].last_seen = payload.last_seen;
        }
        renderSummary();
        renderNodesList();
        syncMapMarkers();
        if (payload.node_id === state.selectedId) {
          renderSelectedNodeDetail();
        }
      } else {
        loadNodes();
      }
    });

    socket.on("command_ack", (payload) => {
      if (!payload || !payload.node_id) return;
      const idx = state.nodes.findIndex((n) => n.node_id === payload.node_id);
      if (idx >= 0) {
        state.nodes[idx].mode = payload.mode || state.nodes[idx].mode;
        if (payload.mode === "MANUAL") {
          state.nodes[idx].pump_active = Boolean(payload.pump_command);
        }
        renderSummary();
        if (payload.node_id === state.selectedId) {
          renderSelectedNodeDetail();
        }
      }
    });
  }

  /* ---------------- Event Bindings ---------------- */

  function bindEvents() {
    $("accountBtn").addEventListener("click", () => openAuthDialog("login"));
    $("closeAuthBtn").addEventListener("click", () => $("authDialog").close());
    $("cancelLoginBtn").addEventListener("click", () => $("authDialog").close());
    $("cancelRegisterBtn").addEventListener("click", () => $("authDialog").close());

    $("tabLogin").addEventListener("click", () => setAuthMode("login"));
    $("tabRegister").addEventListener("click", () => setAuthMode("register"));

    $("logoutBtn").addEventListener("click", async () => {
      setToken("", null);
      showToast("Đã đăng xuất");
      await Promise.all([loadNodes(), loadAlerts()]);
    });

    $("loginForm").addEventListener("submit", async (e) => {
      e.preventDefault();
      $("authError").hidden = true;
      const fd = new FormData(e.target);
      try {
        const data = await apiFetch("/api/auth/login", {
          method: "POST",
          body: JSON.stringify({
            username: fd.get("identifier"),
            password: fd.get("password"),
          }),
        });
        await handleAuthSuccess(data);
      } catch (err) {
        $("authError").textContent = err.message;
        $("authError").hidden = false;
      }
    });

    $("registerForm").addEventListener("submit", async (e) => {
      e.preventDefault();
      $("authError").hidden = true;
      const fd = new FormData(e.target);
      try {
        const data = await apiFetch("/api/auth/register", {
          method: "POST",
          body: JSON.stringify({
            username: fd.get("username"),
            full_name: fd.get("full_name"),
            email: fd.get("email"),
            password: fd.get("password"),
          }),
        });
        await handleAuthSuccess(data);
      } catch (err) {
        $("authError").textContent = err.message;
        $("authError").hidden = false;
      }
    });

    $("followBtn").addEventListener("click", () => {
      if (!state.selectedId) return;
      const node = state.nodes.find((n) => n.node_id === state.selectedId);
      if (!node) return;
      if (!state.user) {
        state.pendingSubscribeNodeId = state.selectedId;
        openAuthDialog("login");
        return;
      }
      subscribeNode(state.selectedId, !node.is_subscribed);
    });

    document.querySelectorAll("[data-category]").forEach((btn) => {
      btn.addEventListener("click", () => {
        document.querySelectorAll("[data-category]").forEach((b) => b.classList.remove("active"));
        btn.classList.add("active");
        state.alertCategory = btn.dataset.category || "";
        loadAlerts();
      });
    });

    $("onlySubCheck").addEventListener("change", (e) => {
      state.onlySubscribed = Boolean(e.target.checked);
      loadAlerts();
    });

    $("notifyBtn").addEventListener("click", () => {
      enableNotifications(false);
    });

    $("btnPumpAuto").addEventListener("click", () => sendPumpCommand("AUTO", false));
    $("btnPumpOn").addEventListener("click", () => sendPumpCommand("MANUAL", true));
    $("btnPumpOff").addEventListener("click", () => sendPumpCommand("MANUAL", false));
  }

  async function bootstrap() {
    initMap();
    initChart();
    bindEvents();
    renderNotifyButton();
    renderPumpControls(null);
    await restoreSession();
    initSocket();
    await Promise.all([loadNodes(), loadAlerts()]);
    if (
      "Notification" in window &&
      Notification.permission === "granted" &&
      state.notifyEnabled
    ) {
      enableNotifications(true);
    }
  }

  document.addEventListener("DOMContentLoaded", bootstrap);
})();
