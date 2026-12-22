# Backend - Hệ thống Giám sát & Cảnh báo Ngập lụt IoT (Nhóm 5)

Backend Flask nhận MQTT từ Mosquitto, lưu SQLite, cung cấp REST/Socket.IO và gửi FCM.

## Tài liệu liên quan

- [Kiến trúc hệ thống](../docs/architecture.md)
- [Hợp đồng dữ liệu/API](../docs/data_contract.md)
- [Hàng đợi và trạng thái làm việc](../WORKLOG.md)

## Cấu trúc thư mục

- `app/__init__.py`: khởi tạo Flask app, DB, Socket.IO và Blueprint.
- `app/config.py`: đọc biến môi trường.
- `app/models.py`: model SQLAlchemy và serialization.
- `app/mqtt_client.py`: subscribe/publish MQTT.
- `app/services/telemetry_service.py`: xử lý telemetry, trạng thái, event và realtime.
- `app/services/auth_service.py`: tạo/xác minh Bearer token.
- `app/services/fcm_service.py`: gửi Firebase Cloud Messaging.
- `app/routes/`: REST API auth, node và alert.
- `mosquitto/config/mosquitto.conf`: cấu hình broker demo.
- `scripts/`: simulator ESP32 đơn lẻ và đội node.

## APIs chính

- `GET /api/nodes`: danh sách node cho bản đồ.
- `GET /api/nodes/<node_id>`: chi tiết node, telemetry và alert gần nhất.
- `GET /api/nodes/<node_id>/telemetry`: chuỗi telemetry.
- `POST /api/nodes/<node_id>/subscribe` và `DELETE`: đăng ký theo dõi.
- `POST /api/nodes/<node_id>/command`: gửi mode/pump command qua MQTT.
- `POST /api/auth/register`, `POST /api/auth/login`, `GET /api/auth/me`: tài khoản.
- `GET /api/alerts`: lịch sử cảnh báo/bơm.

Chi tiết request/response/event xem [docs/data_contract.md](../docs/data_contract.md).

## Khởi chạy nhanh
```bash
cp .env.example .env
pip install -r requirements.txt
python run.py
```

Chạy giả lập ESP32 trong terminal thứ 2:
```bash
python scripts/mock_esp32.py
```

Chạy mô phỏng 8 node bổ sung:
```bash
python scripts/mock_nodes_fleet.py --seed-api http://localhost:5000
```

## Cấu hình quan trọng

- `MQTT_BROKER_HOST` mặc định `localhost`; với Docker Compose backend dùng `mosquitto`.
- `DATABASE_URL` mặc định SQLite `sqlite:///flood_system.db`.
- `FIREBASE_CRED_PATH` để trống sẽ chạy ở chế độ mock FCM.
- `MIRROR_TELEMETRY_TO_VIRTUAL_NODES=false` là mặc định. Bật `true` chỉ khi cần duy trì demo nhân bản cũ.

Khi chạy đội node riêng `node_03..node_10`, mỗi node nên có `is_virtual=false` hoặc metadata seed đúng, đồng thời giữ flag nhân bản ở mức false để tránh telemetry node bị ghi đè.
