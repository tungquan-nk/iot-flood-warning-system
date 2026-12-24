# IoT Flood Warning System (Nhóm 5 — HUST)

[![CI](https://github.com/tuannguyentat/iot-flood-warning-system/actions/workflows/ci.yml/badge.svg)](https://github.com/tuannguyentat/iot-flood-warning-system/actions/workflows/ci.yml)
[![Build Report PDF](https://github.com/tuannguyentat/iot-flood-warning-system/actions/workflows/build-report.yml/badge.svg)](https://github.com/tuannguyentat/iot-flood-warning-system/actions/workflows/build-report.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

Hệ thống giám sát và cảnh báo ngập lụt thời gian thực sử dụng **ESP32**, **LoRa E32**, **Eclipse Mosquitto (MQTT)**, **Flask + SQLite + Socket.IO**, **Firebase Cloud Messaging (FCM)** và **Web Dashboard (Leaflet + Chart.js)**.

## Tổng quan kiến trúc

- **Mạng LoRa vật lý (3 ESP32 DevKit V1 + E32-TTL-100):**
  - `node_01` (hầm chui): HC-SR04 (mực nước & tốc độ biến thiên `+dh/dt`), YF-S401 (đầu ra bơm phát hiện chạy khô/hỏng), relay bơm 5V, 3 LED cảnh báo, LoRa E32.
  - `node_02` (đường trên): HC-SR04 (`+dh/dt`), 3 LED cảnh báo, LoRa E32.
  - `gateway_01` (Node 3): cầu nối 2 chiều LoRa ↔ WiFi/MQTT (kèm bản giả lập `node3_mock` để kiểm thử độc lập).
- **Mở rộng quy mô (≥ 10 điểm ngập):** Script `backend/scripts/mock_nodes_fleet.py` mô phỏng thêm `node_03..node_10` kết nối trực tiếp tới cùng MQTT broker.
- **Backend & Web Dashboard:** Flask nhận telemetry từ Mosquitto, lưu SQLite, phát realtime qua Socket.IO, gửi push FCM theo node đăng ký và phục vụ Dashboard bản đồ/biểu đồ.

```text
node_01 / node_02 --(LoRa E32)--> gateway_01 --(MQTT)--> Mosquitto --> Flask Backend
node_03..node_10  ----------------------------(MQTT)--------^            |-- SQLite
                                                                         |-- REST / Socket.IO --> Dashboard
Dashboard --(REST /command)--> Flask --(MQTT)--> gateway_01 --(LoRa)--> node_01 (Relay/Bơm)
```

## Cấu trúc thư mục

```text
iot-flood-warning-system/
├── .github/workflows/       # CI (backend, frontend, firmware) & auto-build báo cáo LaTeX
├── firmware/                # Project PlatformIO cho node_01, node_02, gateway_01
│   ├── include/             # config.h, secrets.example.h, types.h, header các module
│   └── src/                 # main.cpp, sensors.cpp, pump_led.cpp, lora_comm.cpp, mqtt_client.cpp
├── backend/                 # Flask API, MQTT subscriber, Socket.IO, FCM & Mosquitto config
│   ├── app/                 # models, mqtt_client, routes/, services/
│   ├── scripts/             # Simulator đơn lẻ & fleet 10 node
│   └── tests/               # Smoke test (unittest)
├── frontend/                # Template HTML, CSS & JS (Leaflet + Chart.js + Socket.IO)
├── docs/                    # Kiến trúc, hợp đồng dữ liệu, sơ đồ mạch, mô hình 3D & báo cáo LaTeX
├── AGENTS.md                # Quy ước phối hợp đa thành viên / AI coding agent
├── WORKLOG.md               # Nhật ký kỹ thuật & hàng đợi bàn giao
└── LICENSE                  # Giấy phép MIT
```

## Khởi chạy nhanh

### 1. Backend & Mosquitto (Docker Compose)

```powershell
cd backend
Copy-Item .env.example .env
docker compose up --build
```

Dashboard chạy tại `http://localhost:5000`. Kiểm tra nhanh:

```powershell
curl http://localhost:5000/api/health
curl http://localhost:5000/api/nodes
```

### 2. Chạy Backend local & smoke test

```powershell
cd backend
Copy-Item .env.example .env
pip install -r requirements.txt
python -m unittest discover -s tests -v
python run.py
```

### 3. Giả lập thêm các điểm ngập (`node_03..node_10`)

```powershell
cd backend
python scripts/mock_nodes_fleet.py --seed-api http://localhost:5000
```

### 4. Firmware ESP32 (PlatformIO)

```powershell
cd firmware
Copy-Item include/secrets.example.h include/secrets.h
# Chỉnh WiFi 2.4GHz và IP MQTT broker trong firmware/include/secrets.h (đã được .gitignore)
pio run
pio run -e node1 -t upload
pio run -e node2 -t upload
pio run -e node3 -t upload
```

## Sơ đồ chân GPIO chính

| Chức năng | GPIO | Node 1 | Node 2 | Node 3 | Ghi chú |
| :--- | :--- | :---: | :---: | :---: | :--- |
| HC-SR04 `TRIG` / `ECHO` | `32` / `34` | ✓ | ✓ | — | `GPIO34` input-only; dùng cầu phân áp 1kΩ/2kΩ ở `ECHO` |
| YF-S401 `Signal` | `26` | ✓ | — | — | Đầu ra bơm chống chạy khô (`INPUT_PULLUP`, ngắt ngoài) |
| Relay 5V bơm `IN` | `33` | ✓ | — | — | Mặc định `RELAY_ACTIVE_LOW = 0` |
| 3 LED Đỏ / Vàng / Xanh | `5` / `18` / `19` | ✓ | ✓ | — | `NORMAL` / `WARNING` / `DANGER` / `FAULT_LOCKED` |
| LoRa E32 `M0` / `M1` | `22` / `21` | ✓ | ✓ | ✓ | `LOW`/`LOW` — Transparent Mode |
| LoRa E32 `TXD` / `RXD` | `16` / `17` | ✓ | ✓ | ✓ | `Serial2` 9600-8N1 |

## Phân công & Tài liệu

| Thành viên | Phân hệ | Thư mục / file chính |
| :--- | :--- | :--- |
| TV1 | Cảm biến, bơm, LED, LoRa | `firmware/include/`, `firmware/src/sensors.cpp`, `pump_led.cpp`, `lora_comm.cpp`, `main.cpp` |
| TV2 | WiFi & MQTT trên Gateway | `firmware/src/mqtt_client.cpp`, `firmware/include/secrets.example.h` |
| TV3 | Backend Flask, SQLite & Mosquitto | `backend/app/`, `backend/mosquitto/`, `backend/scripts/`, `backend/tests/` |
| TV4 | Dashboard Web & FCM | `frontend/` |

- [Kiến trúc hệ thống](docs/architecture.md)
- [Hợp đồng dữ liệu MQTT / REST / Socket.IO](docs/data_contract.md)
- [Hướng dẫn Firmware](firmware/README.md) · [Backend](backend/README.md) · [Frontend](frontend/README.md)
- [Nhật ký kỹ thuật & bàn giao](WORKLOG.md) · [Quy ước làm việc](AGENTS.md)

## Giấy phép

Phát hành theo [giấy phép MIT](LICENSE).
