# Hệ thống Cảnh báo Ngập lụt IoT

Repo này triển khai hệ thống giám sát mực nước bằng ESP32, LoRa, MQTT, Flask, SQLite, Socket.IO, FCM và Dashboard web.

## Tổng quan

- **Firmware:** Node `node_01`, `node_02` đo môi trường và gửi dữ liệu qua LoRa tới gateway `gateway_01`.
- **Gateway:** ESP32 Node 3 chuyển LoRa sang WiFi/MQTT.
- **MQTT Broker:** Eclipse Mosquitto nhận telemetry, trạng thái và command.
- **Backend:** Flask lưu trạng thái/lịch sử trong SQLite, cung cấp REST và Socket.IO, gửi FCM.
- **Frontend:** Dashboard Leaflet/Chart.js hiển thị bản đồ, chi tiết node, cảnh báo và đăng ký theo dõi.

Luồng chính:

```text
ESP32/LoRa/Fleet gia lap
  -> MQTT
  -> Flask Backend
  -> SQLite + REST
  -> Socket.IO + Dashboard

Dashboard
  -> REST command
  -> MQTT
  -> Gateway
  -> LoRa
  -> Relay/pump
```

## Tài liệu

- [Kiến trúc hệ thống](docs/architecture.md)
- [Hợp đồng dữ liệu và API](docs/data_contract.md)
- [Nhật ký quyết định và bàn giao](WORKLOG.md)
- [Quy tắc làm việc đa thành viên](AGENTS.md)
- [Firmware ESP32](firmware/README.md)
- [Backend Flask](backend/README.md)
- [Frontend Dashboard](frontend/README.md)

## Khởi chạy nhanh

Chạy Mosquitto và backend bằng Docker Compose:

```powershell
cd backend
Copy-Item .env.example .env
docker compose up --build
```

Backend chạy tại `http://localhost:5000`. Chạy các simulator cùng trong terminal khác:

```powershell
cd backend
pip install -r requirements.txt
python scripts/mock_esp32.py

# Terminal khác: mô phỏng node_03..node_10
python scripts/mock_nodes_fleet.py --seed-api http://localhost:5000
```

Khi chạy backend không dùng Docker, Mosquitto cũng có thể chạy local rồi khởi động `python run.py`.

## Phân hệ

| Thành viên | Phân hệ | File chính |
|---|---|---|
| TV1 | Cảm biến, bơm, LED, LoRa | `firmware/include/`, `firmware/src/sensors.cpp`, `pump_led.cpp`, `lora_comm.cpp` |
| TV2 | WiFi và MQTT trên gateway | `firmware/src/mqtt_client.cpp`, `firmware/include/config.h` |
| TV3 | Flask, SQLite, Mosquitto | `backend/app/`, `backend/mosquitto/`, `backend/scripts/` |
| TV4 | Dashboard và notification | `frontend/` |

## Kiểm tra nhanh

```powershell
curl http://localhost:5000/api/health
curl http://localhost:5000/api/nodes
```

Địa chỉ và payload đầy đủ xem tại [docs/data_contract.md](docs/data_contract.md). Trạng thái công việc và các hạng mục chưa hoàn tất xem tại [WORKLOG.md](WORKLOG.md).
