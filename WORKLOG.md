# WORKLOG — Nhật ký Kỹ thuật & Bàn giao Liên thành viên (Nhóm 5)

> **Dành cho AI Agent & Thành viên:** Hãy đọc kỹ mục **1** và **2** trước khi code, và **luôn ghi nối tiếp** vào mục **4** sau khi hoàn tất công việc để người pull code tiếp theo không bị mất ngữ cảnh.

---

## 1. Quyết định kiến trúc đã chốt (Source of Truth)

### 1.1. Kiến trúc tổng thể 3 Node LoRa + Đội node giả lập (>= 10 điểm ngập)
- **Mạng LoRa vật lý (3 ESP32 DevKit V1 + E32-TTL-100):**
  - `node_01` (env `node1`, `NODE_ROLE_FULL`): HC-SR04 + YF-S401 + Relay/Bơm 5V + 3 LED đơn (Đỏ/Vàng/Xanh) + LoRa E32.
  - `node_02` (env `node2`, `NODE_ROLE_SENSOR_ONLY`): HC-SR04 + LoRa E32 (`flow_rate_lpm = 0.0`, `pump_active = false`).
  - `gateway_01` (env `node3`, `NODE_ROLE_GATEWAY`): Chỉ gắn LoRa E32, làm Gateway nhận gói LoRa từ `node_01` & `node_02` rồi kết nối WiFi/MQTT đẩy lên Broker (và chuyển tiếp lệnh điều khiển từ MQTT xuống `node_01` qua LoRa).
- **Mở rộng quy mô >= 10 điểm ngập trên bản đồ:**
  - Firmware `node3` giữ gọn nhẹ cho đúng 2 node thật (`node_01`, `node_02`).
  - Các điểm ngập mở rộng (`node_03`..`node_10`) chạy bằng script `backend/scripts/mock_nodes_fleet.py` trên máy tính/server, kết nối song song tới cùng MQTT Broker để Backend & Frontend nhận đủ **10 node độc lập** (có LWT online/offline và nhận lệnh command riêng từng node).

### 1.2. Sơ đồ chân GPIO (đã đối chiếu với `docs/circuit/node-1/2/3.ckt`)
| Chức năng | GPIO ESP32 | Áp dụng | Lưu ý phần cứng |
| :--- | :--- | :--- | :--- |
| HC-SR04 `TRIG` / `ECHO` | `GPIO32` / `GPIO34` | `node1`, `node2` | `GPIO34` input-only (không `INPUT_PULLUP`). Cần cầu phân áp 1kΩ/2kΩ ở `ECHO` (5V→3.3V) khi chạy thật. |
| YF-S401 `Signal` | `GPIO26` | `node1` | Ngắt ngoài `RISING`, `INPUT_PULLUP`. |
| Relay 5V Bơm `IN` | `GPIO33` | `node1` | Mặc định `RELAY_ACTIVE_LOW = 0` (`config.h`). |
| 3 LED Đỏ / Vàng / Xanh | `GPIO5` / `GPIO18` / `GPIO19` | `node1` | Thực tế dùng 3 LED đơn theo mạch `node-1.ckt` (điều chỉnh so với ghi chú WS2812 ở Sheet). |
| LoRa E32 `M0` / `M1` | `GPIO22` / `GPIO21` | `node1`, `node2`, `node3` | Kéo `LOW`/`LOW` chạy Transparent Mode (`AUX` không nối). |
| LoRa E32 `TXD` / `RXD` | `GPIO16 (RX2)` / `GPIO17 (TX2)` | `node1`, `node2`, `node3` | UART2 `9600-8N1`. |

### 1.3. Giao thức LoRa E32 (Transparent Mode, gói < 50 byte)
- **Telemetry (`node_01`/`node_02` -> `gateway_01`):**
  `$T,<node_id>,<water_level_cm>,<flow_rate_lpm>,<pump_0_1>,<alert_0_1_2>*<XX>\n`
  *(Checksum `XX` = XOR 2 ký tự HEX viết hoa của phần chuỗi nằm giữa `$` và `*`).*
- **Command (`gateway_01` -> `node_01`):**
  `$C,<node_id>,<A|M>,<0|1>*<XX>\n`
- **Chống đụng độ:** `node_01` gửi mỗi `2500ms + jitter(0..150ms)`, `node_02` gửi mỗi `2800ms + jitter(0..250ms)`.

### 1.4. Logic điều khiển Bơm (`node_01`)
- **`AUTO`:** Bật bơm khi `(water_level_cm >= PUMP_START_LEVEL_CM && flow_rate_lpm < MIN_DRAIN_FLOW_LPM)` **HOẶC** `water_level_cm >= LEVEL_DANGER_CM`. Tắt bơm khi `water_level_cm <= PUMP_STOP_LEVEL_CM` (vùng trễ hysteresis chống chạy khô và nhấp nhả relay).
- **`MANUAL`:** Ghi đè trực tiếp theo `pump_command` nhận từ MQTT → LoRa.

---

## 2. Hàng đợi bàn giao (Handoff Queue)

### Dành cho Thành viên 2 (WiFi & MQTT trên Node 3)
- [ ] Mở [firmware/include/config.h](firmware/include/config.h) mục 5 (`TODO [TV2]`): cập nhật `WIFI_SSID`, `WIFI_PASSWORD`, `MQTT_BROKER_HOST`, `MQTT_BROKER_PORT`.
- [ ] Mở [firmware/src/mqtt_client.cpp](firmware/src/mqtt_client.cpp): hoàn thiện 4 hàm (`mqttInit`, `mqttLoop`, `mqttPublishTelemetry`, `mqttPublishNodeStatus`) theo khung JSON & topic đã dựng sẵn và đúng `docs/data_contract.md`.
- [ ] Nạp thử ngay với 1 ESP32 duy nhất bằng env `node3_mock`: `pio run -e node3_mock -t upload` (đã có dữ liệu LoRa giả lập cho `node_01` & `node_02` mỗi 2s, không phụ thuộc mạch cảm biến của TV1).
- [ ] Khi nhận command từ topic `flood_system/nodes/+/command`, parse JSON `{"mode":"AUTO"|"MANUAL","pump_command":bool}` và gọi `g_commandCallback(cmd)` để Gateway tự đẩy xuống LoRa.

### Dành cho Thành viên 3 (Backend Flask)
- [ ] **Đồng bộ `node_02` thành node thật:** Trong `backend/app/__init__.py`, đổi `node_02` từ `is_virtual=True` sang `is_virtual=False` (vì `node_02` có mạch ESP32 + HC-SR04 + LoRa thật).
- [ ] **Tắt/giảm xung đột cơ chế nhân bản ảo khi chạy 10 node qua MQTT:** Trong `backend/app/services/telemetry_service.py` (dòng 158–180), hiện mỗi gói telemetry thật đang tự nhân bản sang các `is_virtual=True`. Khi demo với `backend/scripts/mock_nodes_fleet.py` (`node_03`..`node_10` bắn trực tiếp lên Mosquitto Broker), cần bỏ hoặc thêm biến env tắt đoạn nhân bản đó để không ghi đè chéo giữa `node_01` và `node_02`.
- [ ] **Test nhanh 10 node:** Khởi động Flask + Mosquitto rồi chạy:
  `python backend/scripts/mock_nodes_fleet.py --seed-api http://localhost:5000`

### Dành cho Thành viên 4 (Frontend Dashboard & App)
- [ ] Giao diện bản đồ cần hiển thị mượt **>= 10 marker** (`node_01`..`node_10`) với màu theo `alert_level` và trạng thái `online`/`offline`.
- [ ] Màn hình chi tiết `node_02` cần hiển thị hợp lý dù trạm chỉ có cảm biến mực nước (`flow_rate_lpm = 0.0`, `pump_active = false`).

### Dành cho Thành viên 1 (Hiệu chỉnh phần cứng sau)
- [ ] Gắn cầu phân áp 1kΩ / 2kΩ cho chân `ECHO` HC-SR04 (`GPIO34`) trên `node_01` & `node_02`.
- [ ] Đo đạc thực tế trên mô hình bể nước và hiệu chỉnh các hằng số `// TODO [CALIBRATE]` trong [firmware/include/config.h](firmware/include/config.h): `TANK_HEIGHT_CM`, `WATER_LEVEL_OFFSET_CM`, `KALMAN_PROCESS_NOISE_Q`, `KALMAN_MEASUREMENT_NOISE_R`, `FLOW_CALIBRATION_FACTOR`, `LEVEL_WARNING_CM`, `LEVEL_DANGER_CM`, `PUMP_START_LEVEL_CM`, `PUMP_STOP_LEVEL_CM`, `MIN_DRAIN_FLOW_LPM`, `RELAY_ACTIVE_LOW`.

---

## 3. Mẫu ghi nhật ký cho AI Agent / Thành viên

```markdown
### [YYYY-MM-DD HH:MM] - [TVx - Tên/Vai trò]
- **Mục tiêu:** ...
- **Đã thực hiện:** ...
- **File thay đổi:** `path/to/file1`, `path/to/file2`
- **Kiểm chứng đã chạy:** (lệnh đã chạy và kết quả thực tế)
- **Lưu ý / Bàn giao tiếp:** ...
```

---

## 4. Nhật ký phiên làm việc

### [2026-12-14 22:45] - [TV1 - Phần cứng & Firmware Cảm biến/Bơm/LoRa]
- **Mục tiêu:** Dựng toàn bộ khung firmware 3 node LoRa E32, hoàn thiện lớp cảm biến + lọc nhiễu + bơm + LED + LoRa, tách ranh giới sạch cho TV2 làm WiFi/MQTT không phụ thuộc hiệu chỉnh cảm biến, bổ sung giả lập >= 10 node và worklog nhóm.
- **Đã thực hiện:**
  - Dời các file header rỗng sai vị trí từ `firmware/lib/*.h` sang `firmware/include/`, cấu hình 4 env PlatformIO (`node1`, `node2`, `node3`, `node3_mock`) trong `firmware/platformio.ini`.
  - Khai báo toàn bộ pinout theo `docs/circuit/node-1/2/3.ckt`, gom toàn bộ hằng số hiệu chỉnh (`// TODO [CALIBRATE]`) và thông số mạng cho TV2 (`// TODO [TV2]`) vào `firmware/include/config.h`, định nghĩa kiểu dữ liệu chuẩn trong `firmware/include/types.h`.
  - Triển khai `sensors.h/.cpp` (HC-SR04 non-blocking ring-buffer Median-5 + Kalman 1D, YF-S401 ISR `IRAM_ATTR` + `portMUX_TYPE`, hỗ trợ `USE_MOCK_SENSORS`).
  - Triển khai `pump_led.h/.cpp` (bơm `AUTO` kết hợp mực nước + lưu lượng với hysteresis + ghi đè `MANUAL`, 3 LED đơn `D5`/`D18`/`D19` nháy non-blocking).
  - Triển khai `lora_comm.h/.cpp` (E32 Transparent Mode 9600 bps, khung ASCII `< 50 byte` có checksum XOR, tích hợp `USE_MOCK_LORA` cho `node3_mock`).
  - Tạo giao diện stub `mqtt_client.h/.cpp` (dựng sẵn JSON đúng `docs/data_contract.md` với `ArduinoJson` v7 + `TODO [TV2]`), hoàn thiện `main.cpp` cho cả 3 vai trò (kèm theo dõi timeout online/offline tại Gateway), viết `firmware/README.md`.
  - Tạo script giả lập đội node `backend/scripts/mock_nodes_fleet.py` (mặc định mô phỏng 8 trạm Hà Nội `node_03`..`node_10` độc lập qua MQTT để đủ 10 node trên bản đồ).
  - Tạo `AGENTS.md` và `WORKLOG.md`.
- **File thay đổi:** `firmware/platformio.ini`, `firmware/include/config.h`, `firmware/include/types.h`, `firmware/include/sensors.h`, `firmware/include/pump_led.h`, `firmware/include/lora_comm.h`, `firmware/include/mqtt_client.h`, `firmware/src/sensors.cpp`, `firmware/src/pump_led.cpp`, `firmware/src/lora_comm.cpp`, `firmware/src/mqtt_client.cpp`, `firmware/src/main.cpp`, `firmware/README.md`, `backend/scripts/mock_nodes_fleet.py`, `AGENTS.md`, `WORKLOG.md` (và xóa `firmware/lib/config.h`, `firmware/lib/sensors.h`, `firmware/lib/mqtt_client.h`).
- **Kiểm chứng đã chạy:**
  - `pio run` (tại `firmware/`): **4/4 môi trường build thành công** (`node1`, `node2`, `node3`, `node3_mock` — 0 lỗi).
  - `python -m py_compile backend/scripts/mock_nodes_fleet.py`: **exit code 0**.
- **Lưu ý / Bàn giao tiếp:** TV2 lấy code về dùng env `node3_mock` để code WiFi/MQTT ngay; TV3 kiểm tra mục bàn giao để tắt `is_virtual` cũ khi chạy `mock_nodes_fleet.py`.
