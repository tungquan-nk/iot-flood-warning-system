# Frontend Dashboard

Dashboard chạy trong template Flask `frontend/templates/index.html` và JavaScript `frontend/static/js/app.js`.

## Chức năng

- Hiển thị bản đồ Leaflet (OpenStreetMap) với marker cho tất cả các node (`node_01..node_10`).
- Hiển thị thống kê nhanh: node trực tuyến, điểm cần chú ý và máy bơm đang hoạt động.
- Gọi REST để lấy danh sách node, chi tiết, lịch sử telemetry, cảnh báo, tài khoản và điều khiển máy bơm.
- Điều khiển máy bơm từ xa (`AUTO`, `MANUAL` bật/tắt) qua `POST /api/nodes/<node_id>/command` và đồng bộ phản hồi `command_ack`.
- Kết nối Socket.IO để nhận cập nhật realtime (kèm trạng thái `node_status` online/offline).
- Cho phép đăng ký/bỏ theo dõi từng node để lọc thông báo.
- Vẽ biểu đồ 2 trục (Chart.js): mực nước (`cm`, 1 chữ số thập phân) và tốc độ thay đổi mực nước (`cm/s`, 2 chữ số có dấu).
- Thông báo đẩy Web Push qua Firebase Cloud Messaging (Service Worker `frontend/notifications/firebase-messaging-sw.js`, được Flask phục vụ tại `/firebase-messaging-sw.js`), tự động fallback sang Browser Notification cục bộ khi chưa cấu hình khóa Firebase.

## Cấu hình Firebase Cloud Messaging (tùy chọn)

1. Sao chép `frontend/notifications/firebase-config.example.js` thành `frontend/notifications/firebase-config.js` (file này đã nằm trong `.gitignore`).
2. Điền thông số Web App từ Firebase Console và khóa Web Push `vapidKey`.
3. Backend phục vụ file này tại `/notifications/firebase-config.js` (nếu chưa tạo, trả `self.FLOODWATCH_FIREBASE_CONFIG = null;` để không phát sinh lỗi 404).
4. Trên trình duyệt, nhấn nút **Bật thông báo** trên thanh header. Khi đã cấu hình `firebase-config.js`, client lấy FCM token và gửi lên `POST /api/devices/fcm-token` (tự gắn với `user_id` nếu đã đăng nhập).

## Giao tiếp backend

REST chính:

- `GET /api/nodes`
- `GET /api/nodes/<node_id>?limit=30`
- `GET /api/nodes/<node_id>/telemetry`
- `GET /api/alerts`
- `POST /api/auth/register`
- `POST /api/auth/login`
- `GET /api/auth/me`
- `POST /api/nodes/<node_id>/subscribe`
- `DELETE /api/nodes/<node_id>/subscribe`
- `POST /api/nodes/<node_id>/command`
- `POST /api/devices/fcm-token`

Socket.IO client gửi: `join_node`, `leave_node` (room `node:<node_id>`).

Socket.IO client nhận: `map_node_update`, `telemetry_update`, `pump_status_update`, `new_alert`, `node_status`, `command_ack`.

Chi tiết payload xem [docs/data_contract.md](../docs/data_contract.md).

## Quy tắc dữ liệu

- `status`: `online` | `offline`.
- `alert_level`: `NORMAL` | `WARNING` | `DANGER`.
- `mode`: `AUTO` | `MANUAL`.
- `water_level_cm`: hiển thị 1 chữ số sau dấu phẩy (ví dụ `7.5 cm`).
- `level_rate_cm_s` (`+dh/dt`, hiển thị 2 chữ số có dấu):
  - `> 0`: mực nước đang dâng lên.
  - `< 0`: mực nước đang rút xuống.
  - `0.00`: gần như không đổi hoặc dưới deadband.

Trục `y1` của Chart.js tự co giãn theo dữ liệu âm/dương (không ép `beginAtZero: true`).

## Chạy giao diện

Frontend được serve trực tiếp từ backend:

```powershell
cd backend
python run.py
```

Sau đó mở `http://localhost:5000`. Nếu chạy frontend ở origin/cổng khác, `app.js` tự động gọi backend tại `http://<hostname>:5000`.
