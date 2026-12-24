# Backend - Hệ thống Giám sát & Cảnh báo Ngập lụt IoT (Nhóm 5)

Backend Flask nhận MQTT từ Mosquitto, lưu SQLite, cung cấp REST/Socket.IO và gửi FCM.

## Tài liệu liên quan

- [Kiến trúc hệ thống](../docs/architecture.md)
- [Hợp đồng dữ liệu/API](../docs/data_contract.md)
- [Hàng đợi và trạng thái làm việc](../WORKLOG.md)

## Cấu trúc thư mục

- `app/__init__.py`: khởi tạo Flask app, migration schema, DB, Socket.IO và Blueprint.
- `app/config.py`: đọc biến môi trường.
- `app/models.py`: model SQLAlchemy và serialization (`water_level_cm` 1 chữ số, `level_rate_cm_s` 2 chữ số).
- `app/mqtt_client.py`: subscribe/publish MQTT.
- `app/services/telemetry_service.py`: xử lý telemetry, trạng thái, event và realtime.
- `app/services/auth_service.py`: tạo/xác minh Bearer token.
- `app/services/fcm_service.py`: gửi Firebase Cloud Messaging (mặc định mock nếu thiếu credential).
- `app/routes/`: REST API auth, node và alert.
- `mosquitto/config/mosquitto.conf`: cấu hình broker demo.
- `scripts/`: simulator ESP32 đơn lẻ và đội node `node_03..node_10`.
- `tests/`: smoke test sử dụng `unittest` và SQLite in-memory.

## Khởi chạy nhanh

```powershell
Copy-Item .env.example .env
pip install -r requirements.txt
python run.py
```

Hoặc chạy cùng Mosquitto bằng Docker Compose:

```powershell
Copy-Item .env.example .env
docker compose up --build
```

## Chạy smoke test

```powershell
python -m unittest discover -s tests -v
```

## Chạy simulator

```powershell
# Simulator 1 node (node_01)
python scripts/mock_esp32.py

# Mô phỏng 8 node bổ sung (node_03..node_10)
python scripts/mock_nodes_fleet.py --seed-api http://localhost:5000
```

## Cấu hình quan trọng

- `MQTT_BROKER_HOST` mặc định `localhost`; với Docker Compose backend dùng `mosquitto`.
- `DATABASE_URL` mặc định SQLite `sqlite:///flood_system.db`.
- `FIREBASE_CRED_PATH` để trống sẽ chạy ở chế độ mock FCM.
- `MIRROR_TELEMETRY_TO_VIRTUAL_NODES=false` là mặc định để các node giả lập giữ telemetry độc lập.
