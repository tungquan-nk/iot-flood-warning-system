# Frontend Dashboard

Dashboard chạy trong template Flask `frontend/templates/index.html` và JavaScript `frontend/static/js/app.js`.

## Chức năng

- Hiển thị map Leaflet với marker node.
- Hiển thị thống kê node online, cảnh báo và máy bơm đang bật.
- Gọi REST để lấy danh sách node, chi tiết, telemetry, cảnh báo và tài khoản.
- Kết nối Socket.IO để nhận cập nhật realtime.
- Cho user đăng ký/bỏ theo dõi node.
- Hiển thị chart mực nước và lưu lượng.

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

Socket.IO client gửi:

- `join_node`: vào room `node:<node_id>`.
- `leave_node`: rời room `node:<node_id>`.

Socket.IO client nhận:

- `map_node_update`
- `telemetry_update`
- `pump_status_update`
- `new_alert`
- `node_status`
- `command_ack`

Chi tiết payload xem [docs/data_contract.md](../docs/data_contract.md).

## Quy tắc dữ liệu

- `status=online|offline`.
- `alert_level=NORMAL|WARNING|DANGER`.
- `mode=AUTO|MANUAL`.
- `flow_rate_lpm > 0`: đang thoát nước.
- `flow_rate_lpm < 0`: nước đang dâng.
- `flow_rate_lpm = 0`: gần như không đổi hoặc dưới deadband.

Biểu đồ hiện giữ hai trục và dashboard tự cắt chuỗi 30 điểm. Khi phát triển, trục lưu lượng nên cho phép giá trị âm thay vì ép `beginAtZero=true`.

## Chạy giao diện

Frontend được serve trực tiếp từ backend:

```powershell
cd backend
python run.py
```

Sau đó mở `http://localhost:5000`.

Nếu chạy frontend ở origin/cổng khác, `app.js` sẽ ưu tiên gọi backend tại `http://<hostname>:5000`.
