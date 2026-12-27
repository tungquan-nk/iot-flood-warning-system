/* FloodWatch IoT — Firebase Cloud Messaging Service Worker */
"use strict";

try {
  importScripts("/notifications/firebase-config.js");
} catch (_err) {
  self.FLOODWATCH_FIREBASE_CONFIG = null;
}

const cfg = self.FLOODWATCH_FIREBASE_CONFIG;
const hasFirebaseConfig = Boolean(
  cfg &&
    cfg.apiKey &&
    cfg.projectId &&
    cfg.messagingSenderId &&
    cfg.appId
);

if (hasFirebaseConfig) {
  try {
    importScripts(
      "https://www.gstatic.com/firebasejs/10.14.1/firebase-app-compat.js",
      "https://www.gstatic.com/firebasejs/10.14.1/firebase-messaging-compat.js"
    );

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
    messaging.onBackgroundMessage((payload) => {
      const data = (payload && payload.data) || {};
      const notif = (payload && payload.notification) || {};
      const isPump = data.category === "pump" || typeof data.pump_active !== "undefined";
      const nodeId = data.node_id || "node";
      const category = isPump ? "pump" : "alert";

      const title =
        notif.title ||
        (isPump
          ? `Thông tin máy bơm - ${nodeId.toUpperCase()}`
          : `Cảnh báo ngập lụt - ${nodeId.toUpperCase()}`);
      const body =
        notif.body ||
        data.message ||
        "Có cập nhật mới từ hệ thống FloodWatch IoT.";

      self.registration.showNotification(title, {
        body,
        tag: `fw-${nodeId}-${category}`,
        requireInteraction: data.alert_level === "DANGER",
        data: {
          url: `/?node=${encodeURIComponent(nodeId)}`,
          node_id: nodeId,
          category,
        },
      });
    });
  } catch (_err) {
    // Khong chan qua trinh cai dat Service Worker khi offline hoac thieu SDK.
  }
}

self.addEventListener("notificationclick", (event) => {
  event.notification.close();
  const targetUrl =
    (event.notification.data && event.notification.data.url) || "/";

  event.waitUntil(
    clients
      .matchAll({ type: "window", includeUncontrolled: true })
      .then((windowClients) => {
        for (const client of windowClients) {
          if (client.url.startsWith(self.location.origin) && "focus" in client) {
            return client.focus();
          }
        }
        if (clients.openWindow) {
          return clients.openWindow(targetUrl);
        }
        return undefined;
      })
  );
});
