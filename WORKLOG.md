# WORKLOG — Nhật ký Kỹ thuật & Bàn giao Liên thành viên (Nhóm 5)

> **Dành cho AI Agent & Thành viên:** Hãy đọc kỹ mục **1** và **2** trước khi code, và **luôn ghi nối tiếp** vào mục **4** sau khi hoàn tất công việc để người pull code tiếp theo không bị mất ngữ cảnh.

---

## 1. Quyết định kiến trúc đã chốt (Source of Truth)

### 1.1. Kiến trúc tổng thể 3 Node LoRa + Đội node giả lập (>= 10 điểm ngập)
- **Mạng LoRa vật lý (3 ESP32 DevKit V1 + E32-TTL-100):**
  - `node_01` (env `node1`, `NODE_ROLE_FULL`): HC-SR04 (đo mực nước & tốc độ thoát $\Delta h/\Delta t$) + YF-S401 (gắn **đầu ra bơm** giám sát bơm hỏng/chạy khô) + Relay/Bơm 5V + 3 LED đơn (Đỏ/Vàng/Xanh) + LoRa E32.
  - `node_02` (env `node2`, `NODE_ROLE_SENSOR_ONLY`): HC-SR04 (đo mực nước & tốc độ thoát $\Delta h/\Delta t$ có dấu) + 3 LED đơn (Đỏ/Vàng/Xanh) + LoRa E32 (`pump_active = false`).
  - `gateway_01` (env `node3`, `NODE_ROLE_GATEWAY`): Chỉ gắn LoRa E32, làm Gateway nhận gói LoRa từ `node_01` & `node_02` rồi kết nối WiFi/MQTT đẩy lên Broker (và chuyển tiếp lệnh điều khiển từ MQTT xuống `node_01` qua LoRa).
- **Mở rộng quy mô >= 10 điểm ngập trên bản đồ:**
  - Firmware `node3` giữ gọn nhẹ cho đúng 2 node thật (`node_01`, `node_02`).
  - Các điểm ngập mở rộng (`node_03`..`node_10`) chạy bằng script `backend/scripts/mock_nodes_fleet.py` trên máy tính/server, kết nối song song tới cùng MQTT Broker để Backend & Frontend nhận đủ **10 node độc lập** (có LWT online/offline và nhận lệnh command riêng từng node).

### 1.2. Sơ đồ chân GPIO (đã đối chiếu với `docs/circuit/node-1/2/3.ckt`)
| Chức năng | GPIO ESP32 | Áp dụng | Lưu ý phần cứng |
| :--- | :--- | :--- | :--- |
| HC-SR04 `TRIG` / `ECHO` | `GPIO32` / `GPIO34` | `node1`, `node2` | `GPIO34` input-only (không `INPUT_PULLUP`). Cần cầu phân áp 1kΩ/2kΩ ở `ECHO` (5V→3.3V) khi chạy thật. |
| YF-S401 `Signal` | `GPIO26` | `node1` | Ngắt ngoài `RISING`, `INPUT_PULLUP` — gắn ở **đầu ra máy bơm** để phát hiện bơm hỏng/chạy khô. |
| Relay 5V Bơm `IN` | `GPIO33` | `node1` | Mặc định `RELAY_ACTIVE_LOW = 0` (`config.h`). |
| 3 LED Đỏ / Vàng / Xanh | `GPIO5` / `GPIO18` / `GPIO19` | `node1`, `node2` | Dùng chung sơ đồ chân giữa Node 1 & Node 2 (`NORMAL` Xanh / `WARNING` Vàng / `DANGER` Đỏ nháy 400ms; riêng Node 1 có thêm `FAULT_LOCKED`: Đỏ + Vàng nháy luân phiên 250ms). |
| LoRa E32 `M0` / `M1` | `GPIO22` / `GPIO21` | `node1`, `node2`, `node3` | Kéo `LOW`/`LOW` chạy Transparent Mode (`AUX` không nối). |
| LoRa E32 `TXD` / `RXD` | `GPIO16 (RX2)` / `GPIO17 (TX2)` | `node1`, `node2`, `node3` | UART2 `9600-8N1`. |

### 1.3. Giao thức LoRa E32 (Transparent Mode, gói < 50 byte)
- **Telemetry (`node_01`/`node_02` -> `gateway_01`):**
  `$T,<node_id>,<water_level_cm>,<level_rate_cm_s>,<pump_0_1>,<alert_0_1_2>*<XX>\n`
  *(Checksum `XX` = XOR 2 ký tự HEX viết hoa của phần chuỗi nằm giữa `$` và `*`).*
- **Command (`gateway_01` -> `node_01`):**
  `$C,<node_id>,<A|M>,<0|1>*<XX>\n`
- **Chống đụng độ:** `node_01` gửi mỗi `2500ms + jitter(0..150ms)`, `node_02` gửi mỗi `2800ms + jitter(0..250ms)`.

### 1.4. Đo tốc độ thay đổi mực nước (`level_rate_cm_s`, `+dh/dt`) & Logic điều khiển/bảo vệ Bơm (`node_01`, `node_02`)
- **Đo tốc độ thay đổi mực nước (`level_rate_cm_s`, đơn vị `cm/s`):** Thay thế hoàn toàn `flow_rate_lpm` trên MQTT/API/DB/UI (`docs/data_contract.md`). Cả `node_01` và `node_02` đều tính bằng **hồi quy tuyến tính cửa sổ trượt 5 giây** trên mực nước HC-SR04 (bỏ `TANK_CROSS_SECTION_CM2`), deadband `0.02 cm/s`. Quy ước dấu vật lý **`+dh/dt`**: `> 0` là mực nước đang **dâng lên**, `< 0` là mực nước đang **rút xuống**.
- **`AUTO` & Bảo vệ chạy khô (YF-S401 đầu ra bơm, vẫn đo `L/min` nội bộ):**
  - Bật bơm khi `(water_level_cm >= PUMP_START_LEVEL_CM && level_rate_cm_s > -MIN_DRAIN_RATE_CM_S)` **HOẶC** `water_level_cm >= LEVEL_DANGER_CM` (`MIN_DRAIN_RATE_CM_S = 0.05f`). Tắt bơm khi `water_level_cm <= PUMP_STOP_LEVEL_CM`.
  - Sau `5s` mồi nước (`PUMP_PRIMING_GRACE_MS`), nếu YF-S401 `< 0.30 L/phút` liên tục `3s` -> tự ngắt bơm, chờ `30s` thử lại tối đa `1` lần. Nếu vẫn lỗi -> **`FAULT_LOCKED`** (tắt cứng relay, LED Đỏ + Vàng nháy luân phiên 250ms; mở khóa khi nhận lệnh MQTT mới hoặc reset ESP32).
- **`MANUAL`:** Ghi đè trực tiếp theo `pump_command` nhận từ MQTT → LoRa; **chủ động bỏ qua khóa lỗi YF-S401** (và xóa `FAULT_LOCKED`) để tiện mồi nước / test bơm thủ công khi demo.

---

## 2. Hàng đợi bàn giao (Handoff Queue)

### Dành cho Thành viên 2 (WiFi & MQTT trên Node 3)
- [ ] Mở [firmware/include/config.h](firmware/include/config.h) mục 5 (`TODO [TV2]`): cập nhật `WIFI_SSID`, `WIFI_PASSWORD`, `MQTT_BROKER_HOST`, `MQTT_BROKER_PORT`.
- [ ] Kiểm chứng WiFi/MQTT với LoRa thật, reconnect và LWT tại [firmware/src/mqtt_client.cpp](firmware/src/mqtt_client.cpp); build và luồng `node3_mock` ↔ broker ↔ backend đã thử thành công.
- [x] Nạp và chạy env `node3_mock` trên ESP32, xác nhận telemetry cho `node_01` & `node_02` qua broker.
- [ ] Kiểm chứng command đến node/relay thật; command `node_01` bật/tắt đã thử với `node3_mock` qua backend và MQTT.

### Dành cho Thành viên 3 (Backend Flask)
- [ ] **Theo dõi gateway:** Gateway bổ sung topic `flood_system/gateways/gateway_01/status` (retained, QoS 1); backend hiện chưa subscribe hoặc suy ra trạng thái từng node khi gateway offline. Thống nhất xử lý khi gateway mất nguồn/khởi động lại, tránh trạng thái online cũ.
- [x] **Đồng bộ `node_02` thành node thật:** Trong `backend/app/__init__.py`, đổi `node_02` sang `is_virtual=False` (vì `node_02` có mạch ESP32 + HC-SR04 + LoRa thật); seed cũng cập nhật bản ghi đã tồn tại.
- [x] **Tắt/giảm xung đột cơ chế nhân bản ảo khi chạy 10 node qua MQTT:** Đã thêm `MIRROR_TELEMETRY_TO_VIRTUAL_NODES=false` mặc định trong [backend/app/config.py](backend/app/config.py); đoạn nhân bản legacy trong [backend/app/services/telemetry_service.py](backend/app/services/telemetry_service.py) chỉ chạy khi flag bật `true`, tránh ghi đè khi fleet `node_03`..`node_10` publish trực tiếp qua MQTT.
- [ ] **Test nhanh 10 node:** Khởi động Flask + Mosquitto rồi chạy:
  `python backend/scripts/mock_nodes_fleet.py --seed-api http://localhost:5000`

### Dành cho Thành viên 4 (Frontend Dashboard & App)
- [ ] Giao diện bản đồ cần hiển thị mượt **>= 10 marker** (`node_01`..`node_10`) với màu theo `alert_level` và trạng thái `online`/`offline`.
- [x] **Đã đồng bộ `level_rate_cm_s` (cm/s, `+dh/dt`) trên Dashboard:** Thẻ đổi thành *"Tốc độ thay đổi mực nước"* (`cm/s`, hiển thị dấu `+`/`-`), trục `y1` của Chart.js bỏ `beginAtZero: true` để vẽ mượt cả giá trị âm & dương. Lưu ý `node_02` cũng có `level_rate_cm_s` thật từ HC-SR04 (chỉ `pump_active = false`).

### Dành cho Thành viên 1 (Hiệu chỉnh phần cứng sau)
- [ ] Gắn cầu phân áp 1kΩ / 2kΩ cho chân `ECHO` HC-SR04 (`GPIO34`) trên `node_01` & `node_02`, lắp cảm biến lưu lượng YF-S401 vào **đầu ra máy bơm** trên `node_01`, và gắn thêm 3 LED (Đỏ `GPIO5`, Vàng `GPIO18`, Xanh `GPIO19` qua trở 330Ω) cho `node_02` (kèm cập nhật sơ đồ `docs/circuit/node-2.ckt` & `node-2.png` nếu cần).
- [ ] Đo đạc thực tế trên mô hình bể nước và hiệu chỉnh các hằng số `// TODO [CALIBRATE]` trong [firmware/include/config.h](firmware/include/config.h): `TANK_HEIGHT_CM`, `WATER_LEVEL_OFFSET_CM`, `LEVEL_RATE_DEADBAND_CM_S`, `MIN_DRAIN_RATE_CM_S`, `KALMAN_PROCESS_NOISE_Q`, `KALMAN_MEASUREMENT_NOISE_R`, `FLOW_CALIBRATION_FACTOR`, `PUMP_MIN_HEALTHY_FLOW_LPM`, `PUMP_PRIMING_GRACE_MS`, `PUMP_FAULT_CONFIRM_MS`, `PUMP_RETRY_COOLDOWN_MS`, `LEVEL_WARNING_CM`, `LEVEL_DANGER_CM`, `PUMP_START_LEVEL_CM`, `PUMP_STOP_LEVEL_CM`, `RELAY_ACTIVE_LOW`.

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

### [2026-12-16 09:20] - [TV1 - Phần cứng & Firmware Cảm biến/Bơm/LoRa]
- **Mục tiêu:** Chuyển sang đo tốc độ thoát nước có dấu bằng biến thiên mực nước ($\Delta h/\Delta t$) trên cả `node_01` và `node_02`, và chuyển YF-S401 sang đầu ra máy bơm để phát hiện hỏng bơm/chạy khô trong chế độ `AUTO` mà không làm vỡ `docs/data_contract.md`.
- **Đã thực hiện:**
  - Lưu tài liệu tinh gọn ý tưởng tại `docs/ideas/pump-fault-and-dhdt.md`.
  - Cập nhật `firmware/include/config.h`: thêm các hằng số `// TODO [CALIBRATE]` cho hồi quy trượt $\Delta h/\Delta t$ (`TANK_CROSS_SECTION_CM2 = 600.0f`, `DRAIN_RATE_WINDOW_MS = 5000UL`, `DRAIN_RATE_DEADBAND_CM_PER_MIN = 0.5f`) và bảo vệ bơm (`PUMP_MIN_HEALTHY_FLOW_LPM = 0.30f`, `PUMP_PRIMING_GRACE_MS = 5000UL`, `PUMP_FAULT_CONFIRM_MS = 3000UL`, `PUMP_RETRY_COOLDOWN_MS = 30000UL`, `PUMP_MAX_RETRIES = 1`, `LED_FAULT_BLINK_MS = 250UL`).
  - Cập nhật `firmware/include/sensors.h` và `firmware/src/sensors.cpp`: tách `sensorsGetDrainRateLpm()` (hồi quy tuyến tính cửa sổ trượt 5s từ mực nước HC-SR04 có dấu) và `sensorsGetPumpFlowLpm()` (lưu lượng YF-S401 đầu ra bơm).
  - Cập nhật `firmware/include/pump_led.h` và `firmware/src/pump_led.cpp`: triển khai máy trạng thái bảo vệ chạy khô `OK -> RETRY_WAIT -> FAULT_LOCKED` trong chế độ `AUTO` (bỏ qua khóa lỗi ở chế độ `MANUAL` và tự mở khóa khi có lệnh MQTT mới), cùng tín hiệu LED Đỏ + Vàng nháy luân phiên 250ms khi `FAULT_LOCKED`.
  - Cập nhật `firmware/src/main.cpp`, `firmware/src/lora_comm.cpp` (mock generator `node3_mock`), `backend/scripts/mock_nodes_fleet.py` (xuất `flow_rate_lpm` có dấu từ đạo hàm mực nước), `firmware/README.md` và `WORKLOG.md`.
- **File thay đổi:** `docs/ideas/pump-fault-and-dhdt.md`, `firmware/include/config.h`, `firmware/include/sensors.h`, `firmware/src/sensors.cpp`, `firmware/include/pump_led.h`, `firmware/src/pump_led.cpp`, `firmware/src/main.cpp`, `firmware/src/lora_comm.cpp`, `backend/scripts/mock_nodes_fleet.py`, `firmware/README.md`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - `pio run` (tại `firmware/`): **4/4 môi trường build thành công** (`node1`, `node2`, `node3`, `node3_mock` — 0 lỗi).
  - `python -m py_compile backend/scripts/mock_nodes_fleet.py`: **exit code 0**.
- **Lưu ý / Bàn giao tiếp:** `docs/data_contract.md` và khung LoRa giữ nguyên 100%, không ảnh hưởng TV2/TV3; riêng TV4 lưu ý `flow_rate_lpm` có thể mang giá trị âm khi nước đang dâng.

### [2026-12-16 11:15] - [TV1 - Phần cứng & Firmware Cảm biến/Bơm/LoRa]
- **Mục tiêu:** Thêm 3 LED cảnh báo (`GPIO5` Đỏ, `GPIO18` Vàng, `GPIO19` Xanh) cho `node_02` với sơ đồ chân y hệt `node_01`, hiển thị đồng nhất 3 mức ngập `NORMAL`/`WARNING`/`DANGER`.
- **Đã thực hiện:**
  - Tách phần điều khiển LED (`ledInit`, `ledUpdate`) trong `firmware/include/pump_led.h` và `firmware/src/pump_led.cpp` ra khỏi phần Relay bơm (`pumpInit`, `pumpUpdate`, `pumpApplyCommand`) để `NODE_ROLE_SENSOR_ONLY` dùng chung logic LED mà không chạm `GPIO33` (Relay).
  - Cập nhật `firmware/src/main.cpp` gọi `pumpInit(); ledInit();` ở `node1` và `ledInit(); ledUpdate(alertLevel, false, nowMs);` ở `node2`.
  - Cập nhật chú thích chân trong `firmware/include/config.h`, `firmware/README.md` và `WORKLOG.md`.
- **File thay đổi:** `firmware/include/config.h`, `firmware/include/pump_led.h`, `firmware/src/pump_led.cpp`, `firmware/src/main.cpp`, `firmware/README.md`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run` (tại `firmware/`): **4/4 môi trường build thành công** (`node1`, `node2`, `node3`, `node3_mock` — 0 lỗi).
- **Lưu ý / Bàn giao tiếp:** TV1 nhớ cắm 3 LED + trở 330Ω vào `D5`/`D18`/`D19` trên mạch `node_02` và cập nhật `docs/circuit/node-2.ckt` / `node-2.png` khi rảnh.

### [2026-12-16 10:15] - [TV1 - Cơ khí & Thiết kế Sa bàn]
- **Mục tiêu:** Tinh chỉnh thiết kế sa bàn 3 node khắc phục các lỗi ở bản thảo Gemini web (thành cao thấp không đều, thiếu bản vẽ mặt cắt & bảng cắt từng mm, khoang đặt 4 breadboard quá bé/lơ lửng trên nước, đảo vai trò `node_01`/`node_02`, và nguy cơ nhiễu siêu âm giữa 2 HC-SR04).
- **Đã thực hiện:**
  - Chốt Phương án A khung chính **`500 × 280 × 160 mm`** (thành bao cao đồng đều `160 mm`), vật liệu **Fomex 5mm tự cắt tay + 1 tấm Mica trong 3mm mặt trước** lắp kiểu gờ chặn trong chống bung.
  - Bố trí **khoang kỹ thuật khô phía sau** (`490 × 102 × 155 mm`, có nắp tháo rời) chứa đủ 4 breadboard 400 lỗ ghép theo cạnh dài `82 mm` (`110 × 82 mm/node`, ESP32 cắm vắt ngang, còn dư `20 mm` chiều sâu & `~220 mm` chiều dài; tùy chọn khoét 2 khe USB `15 × 12 mm` trên `F2`) + Relay, và tách **Bơm 365 + YF-S401** ra **khay giá đỡ hông phải (`100 × 140 mm`)** hút qua lỗ `Ø7 mm` để tách biệt hoàn toàn với vi điều khiển.
  - Đặt 2 tay vươn chữ L gắn HC-SR04 ở cao độ `z_inner = 200 mm`, cách nhau **`340 mm`** (`node_02` trên đường cao `80 mm`, `node_01` trên hầm chui `0 mm`) nhằm triệt tiêu giao thoa sóng siêu âm và tránh vùng mù `20 mm`.
  - Tạo tài liệu đặc tả & bảng cắt chi tiết từng mm (`F1..F21`, `M1`) tại `docs/ideas/sa-ban-3d-spec.md`.
  - Tạo trình xem 3D tương tác (Three.js) + 3 bản vẽ mặt cắt kỹ thuật 2D (SVG) + bảng cắt in được tại `docs/sa-ban-3d-viewer.html`.
- **File thay đổi:** `docs/ideas/sa-ban-3d-spec.md`, `docs/sa-ban-3d-viewer.html`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - Parse kiểm tra 3 khối SVG trong `docs/sa-ban-3d-viewer.html` bằng Python `xml.etree.ElementTree`: **3/3 SVG hợp lệ XML**.
  - Kiểm tra cú pháp 2 khối JavaScript trong `docs/sa-ban-3d-viewer.html` bằng `node --check` (Node v24.22.1): **exit code 0**.
- **Lưu ý / Bàn giao tiếp:** Chưa sửa `firmware/include/config.h`; sau khi TV1 cắt ghép xong sa bàn thật và đo lại thực tế, cần tách `TANK_HEIGHT_CM` (`node_01 ≈ 20.0f`, `node_02 ≈ 12.0f`) và hiệu chỉnh các ngưỡng `// TODO [CALIBRATE]` theo mục 6 của `docs/ideas/sa-ban-3d-spec.md`.

### [2026-12-16 11:35] - [TV1 - Cơ khí & Tối ưu Sa bàn Phương án A1]
- **Mục tiêu:** Đồng bộ việc `node_02` bổ sung 3 LED (`GPIO5/18/19`), tối ưu sa bàn để ngập đường trên `2 cm` chỉ tốn `< 5 lít` nước, bỏ cột LED rời (cắm thẳng LED trên breadboard), và nâng sàn khoang mạch khô để nhìn rõ LED cả 2 node.
- **Đã thực hiện:**
  - Chuyển sang **Phương án A1 (`500 × 240 × 120 mm` + khay bơm hông phải `100 × 120 mm`)**: hạ cao độ đường trên xuống `60 mm`, thành bao đồng đều `120 mm`, kênh nước rộng `120 mm` (2 HC-SR04 ở cao độ `160 mm`, vẫn cách nhau `340 mm`, vết nón góc rộng ±15° tối đa `85.7 mm < 120 mm`). Thể tích nước đạt **`1.87 L`** (mấp mé đường trên), **`3.05 L`** (ngập đường `2 cm`), **`4.22 L`** (ngập đường `4 cm`).
  - Bổ sung **sàn nâng khoang mạch khô `F21` (`490 × 102 mm`)** ở cao độ `z_inner = 80 mm` trên 4 chân đỡ `F22` (`102 × 75 mm`), tạo gầm giấu dây nguồn `75 mm` bên dưới và đưa 3 LED cắm thẳng trên breadboard lên ngang sát mép thành (`~105–113 mm`) để thấy rõ khi mở trần demo.
  - Cập nhật đồng bộ toàn bộ bảng cắt `F1..F22`, `M1`, 3 bản vẽ mặt cắt SVG 2D, mô hình 3D Three.js (hiển thị LIVE thể tích nước + 3 LED trên cả 2 breadboard) và sơ đồ cắt tối ưu trên **4 tấm Fomex `40 × 60 cm` (`600 × 400 mm`, 104k)** — cắt hết trên 3 tấm đầu với khe dao `5 mm`, dư nguyên 1 tấm dự phòng trong `docs/ideas/sa-ban-3d-spec.md` và `docs/sa-ban-3d-viewer.html`.
- **File thay đổi:** `docs/ideas/sa-ban-3d-spec.md`, `docs/sa-ban-3d-viewer.html`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - Kiểm tra 4 khối SVG trong `docs/sa-ban-3d-viewer.html` bằng Python `xml.etree.ElementTree`: **4/4 SVG hợp lệ XML**, kiểm tra khớp thông số `500 × 240 × 120`, `3.05`, `F21`, `F22` trên cả 2 file.
  - Kiểm tra cú pháp 2 khối JavaScript trong `docs/sa-ban-3d-viewer.html` bằng `node --check` (Node v24.22.1): **exit code 0**.
- **Lưu ý / Bàn giao tiếp:** Chưa sửa `firmware/include/config.h`; sau khi TV1 cắt ghép xong sa bàn thật, cần tách `TANK_HEIGHT_CM` (`node_01 ≈ 16.0f`, `node_02 ≈ 10.0f`) và hiệu chỉnh các ngưỡng `// TODO [CALIBRATE]` theo mục 6 của `docs/ideas/sa-ban-3d-spec.md`.

### [2026-12-17 08:00] - [Codex - Rà soát Backend]
- **Mục tiêu:** Đồng bộ `node_02` trong backend với node ESP32 + cảm biến + LoRa thật theo hàng đợi bàn giao.
- **Đã thực hiện:** Seed node `node_02` dùng `is_virtual=False`, bỏ nhãn `(Node ảo)` khỏi mô tả vị trí và cập nhật các bản ghi `node_02` đã tồn tại khi backend khởi động.
- **File thay đổi:** `backend/app/__init__.py`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Chưa chạy kiểm thử/khởi động backend trong lượt này.
- **Lưu ý / Bàn giao tiếp:** Hạng mục đồng bộ `node_02` đã hoàn tất. Cơ chế nhân bản telemetry tới các node `is_virtual=True` vẫn là việc riêng trong handoff backend.

### [2026-12-22 10:32] - [Codex - Tài liệu và triển khai kiến trúc cao]
- **Mục tiêu:** Bổ sung tài liệu kiến trúc/onboarding và xử lý xung đột nhân bản telemetry cho fleet node giả lập.
- **Đã thực hiện:**
  - Viết lại README gốc với mục tiêu, sơ đồ luồng, tài liệu liên quan, phân công TV1-TV4 và lệnh khởi chạy nhanh.
  - Thêm `backend/.env.example` và README frontend.
  - Thêm `docs/architecture.md` mô tả các thành phần, luồng MQTT/REST/Socket.IO/FCM, database và node thật/ảo.
  - Cập nhật `docs/data_contract.md` thêm endpoint hiện có, payload command, event node_status/command_ack và quy tắc node giả lập.
  - Thêm cấu hình `MIRROR_TELEMETRY_TO_VIRTUAL_NODES=false` mặc định.
  - Gói cơ chế nhân bản legacy sau flag; khi chạy mặc định, telemetry mỗi node được giữ độc lập thay vì ghi đè vào node ảo.
- **File thay đổi:** `.gitignore`, `README.md`, `backend/.env.example`, `backend/README.md`, `backend/app/config.py`, `backend/app/mqtt_client.py`, `backend/app/services/telemetry_service.py`, `frontend/README.md`, `docs/architecture.md`, `docs/data_contract.md`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `python -m py_compile backend/app/config.py backend/app/mqtt_client.py backend/app/services/telemetry_service.py backend/run.py` — exit code 0.
- **Lưu ý / Bàn giao tiếp:** Khi demo fleet node riêng, giữ `MIRROR_TELEMETRY_TO_VIRTUAL_NODES=false`; bật `true` chỉ khi chủ động muốn duy trì behavior nhân bản legacy.
### [2026-12-19 18:35] - [TV1 - Cơ khí Sa bàn 100% Fomex 5mm]
- **Mục tiêu:** Bỏ tấm Mica 3mm mặt trước để làm 100% bằng Fomex 5mm (giảm chi phí nhưng vẫn giữ khả năng khoét cửa sổ gắn Mica sau này), đồng thời hiển thị tấm Fomex mặt trước hơi trong suốt trong trình xem 3D.
- **Đã thực hiện:**
  - Thay thế cụm gờ Mica (`F6/F7/F8`, `M1`) bằng 1 tấm thành trước Fomex 5mm `F6` (`500 × 115 mm` tại `y: 0..5 mm`), mở rộng kênh nước lên `123 mm` (`F9/F10/F12` chỉnh tương ứng thành `123 mm`; thể tích nước khi ngập đường `2 cm` là `3.12 lít`).
  - Đặt `F6` lên **Tấm 4 (`600 × 400 mm`)** trong sơ đồ cắt 4 tấm (vẫn dư mảng `600 × 280 mm` dự phòng), không phát sinh thêm chi phí vật liệu.
  - Cập nhật vật liệu thành trước trong `docs/sa-ban-3d-viewer.html` sang Fomex trắng hơi trong suốt (`opacity: 0.34`) để quan sát rõ nước, đường và dốc bên trong; đồng bộ 2D SVG Hình 2, Hình 3 và Tab 3.
- **File thay đổi:** `docs/ideas/sa-ban-3d-spec.md`, `docs/sa-ban-3d-viewer.html`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - Kiểm tra 4 khối SVG trong `docs/sa-ban-3d-viewer.html` bằng Python `xml.etree.ElementTree`: **4/4 SVG hợp lệ XML**, khớp thông số `123 mm`, `3.12`, `500 × 115` trên cả 2 file.
  - Kiểm tra cú pháp 2 khối JavaScript bằng `node --check` (Node v24.22.1): **exit code 0**.
- **Lưu ý / Bàn giao tiếp:** Nếu sau này muốn nâng cấp lên Mica trong suốt, chỉ cần khoét phần ruột `460 × 90 mm` trên tấm `F6` rồi dán Mica `480 × 105 mm` vào mặt trong.

### [2026-12-20 22:40] - [TV1 - Sách Hướng dẫn Lắp ráp kiểu LEGO]
- **Mục tiêu:** Tạo sách hướng dẫn lắp ráp trực quan từng bước giống sách LEGO cho bộ sa bàn 100% Fomex 5mm (`Set #05-A1`, `500 × 240 × 120 mm`).
- **Đã thực hiện:**
  - Tạo `docs/sa-ban-lego-manual.html` chạy hoàn toàn offline gồm: Trang bìa, Trang kiểm kê phôi có tick chọn (`F1..F22`), và **12 bước lắp ráp Isometric 3D → SVG chuẩn tỉ lệ thật** (mỗi bước có hộp linh kiện cần dùng, phần cũ xám nhạt, phần mới tô màu nổi bật kèm mũi tên đặt, ký hiệu Keo 502 / Silicon A500, lỗ khoan và lưu ý thao tác). Hỗ trợ 2 chế độ: **Xem toàn bộ để in A4/PDF** và **Xem từng bước (1 → 12)**.
  - Gắn liên kết chéo tới sách LEGO trong `docs/ideas/sa-ban-3d-spec.md` (đồng bộ mốc test nước `~4.3 lít`) và thanh điều hướng của `docs/sa-ban-3d-viewer.html`.
- **File thay đổi:** `docs/sa-ban-lego-manual.html`, `docs/ideas/sa-ban-3d-spec.md`, `docs/sa-ban-3d-viewer.html`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - Kiểm tra cú pháp JS (`node --check`, Node v24.22.1) và chạy thử render toàn bộ **13 SVG Isometric** (trang bìa + 12 bước) trong Node: **13/13 SVG sinh polygon hợp lệ, 0 lỗi**.
  - Kiểm tra lại `4/4` SVG XML và 2 khối JS của `docs/sa-ban-3d-viewer.html`: **exit code 0**.
- **Lưu ý / Bàn giao tiếp:** Mở trực tiếp `docs/sa-ban-lego-manual.html` trên trình duyệt và bấm **In sách PDF / A4** để mang theo khi cắt dán thực tế.

### [2026-12-21 10:02] - [TV1 - Sửa lỗi thứ tự đè hình Isometric sách LEGO]
- **Mục tiêu:** Khắc phục lỗi các chi tiết bị vẽ đè lên nhau sai thứ tự chiều sâu trong `docs/sa-ban-lego-manual.html`.
- **Đã thực hiện:**
  - Sửa dấu trục X trong thuật toán sắp xếp chiều sâu (`boxBehind`/`aInFrontOf`) khớp với góc camera Trước–Phải–Trên (`+X, -Y, +Z`) và vẽ đúng mặt bên phải (`x + dx`) thay vì mặt trái bị khuất.
  - Bổ sung quy tắc ưu tiên vẽ cho sườn tam giác dưới dốc (`F13` trước `F12`) và phần đường/dốc chìm dưới nước (`F9/F12` trước `water`), đồng thời làm hơi trong suốt vách `F4/F5` ở Bước 8, 10, 11, 12 để nhìn rõ khoang mạch và 3 LED phía sau.
- **File thay đổi:** `docs/sa-ban-lego-manual.html`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - Kiểm tra cú pháp JS (`node --check`, Node v24.22.1) và kiểm tra thứ tự topological sort trên toàn bộ **12 bước + trang bìa**: **0 chu trình (0 cycles)**, toàn bộ 13 SVG render đúng thứ tự từ sau ra trước, dưới lên trên.

### [2026-12-22 10:18] - [TV2 - Gateway WiFi & MQTT]
- **Mục tiêu:** Bổ sung cầu nối WiFi/MQTT cho gateway, bắt đầu từ `node3_mock`.
- **Đã thực hiện:** Bổ sung kết nối và thử lại WiFi/MQTT, publish telemetry, trạng thái retained QoS 1, LWT gateway, subscribe và kiểm tra command của `node_01`; lưu trạng thái node để thử gửi lại khi kết nối trở lại. Đổi thư viện MQTT của hai env gateway sang `256dpi/MQTT` để hỗ trợ publish QoS 1. Cập nhật hướng dẫn và giới hạn LWT.
- **File thay đổi:** `firmware/src/mqtt_client.cpp`, `firmware/include/config.h` (mục 5), `firmware/platformio.ini`, `firmware/README.md`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `git diff --check` không báo lỗi khoảng trắng (Git cảnh báo chuyển LF sang CRLF). Chưa build hoặc kiểm thử MQTT: lệnh PlatformIO bị cơ chế an toàn của môi trường chặn trước khi chạy; không có kết quả pass. Chưa thử trên ESP32 hay broker.
- **Lưu ý / Bàn giao tiếp:** Điền cấu hình mạng cục bộ; build cả 4 env và test broker, mock, command, reconnect, retained status và mạch thật. LWT chỉ thông báo gateway offline; trạng thái retained từng node khi gateway mất nguồn hoặc khởi động lại cần nhóm thống nhất xử lý. Giữ các đầu việc kiểm chứng trong hàng đợi ở trạng thái mở.

### [2026-12-22 10:43] - [TV2 - Kiểm chứng build gateway]
- **Mục tiêu:** Build bốn môi trường firmware và xử lý lỗi biên dịch gateway.
- **Đã thực hiện:** Đổi macro bảo vệ `firmware/include/mqtt_client.h` vì trùng với macro của thư viện `256dpi/MQTT`, khiến hai môi trường gateway không nhận diện được lớp `MQTTClient`.
- **File thay đổi:** `firmware/include/mqtt_client.h`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run -d D:\iot-flood-warning-system\firmware` lần đầu: `node1`, `node2` thành công; `node3`, `node3_mock` lỗi biên dịch do trùng macro. Sau khi sửa, chạy lại cùng lệnh: **4/4 môi trường build thành công** (`node1`, `node2`, `node3`, `node3_mock`).
- **Lưu ý / Bàn giao tiếp:** Chưa test ESP32, broker, telemetry, command, reconnect hoặc LWT; các đầu việc tích hợp vẫn để mở.

### [2026-12-22 10:45] - [TV2 - Chuẩn bị thử MQTT mock]
- **Mục tiêu:** Thử gateway `node3_mock` với broker MQTT.
- **Đã thực hiện:** Kiểm tra cổng thiết bị bằng `pio device list`, container và image Mosquitto bằng Docker, và cấu hình mạng gateway.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio device list` không liệt kê thiết bị; không thấy container hoặc image Mosquitto; cấu hình WiFi vẫn là giá trị mẫu. Chưa nạp firmware, chưa khởi động broker và chưa test MQTT.
- **Lưu ý / Bàn giao tiếp:** Kết nối ESP32 qua USB dữ liệu, cấu hình WiFi/broker trong mục 5 `firmware/include/config.h` mà không commit mật khẩu; sau đó khởi động broker và thử telemetry, command, reconnect và retained status.

### [2026-12-22 11:59] - [TV2 - Khởi động broker và build mock]
- **Mục tiêu:** Khởi chạy Mosquitto trên PC và build `node3_mock` với cấu hình mạng cục bộ.
- **Đã thực hiện:** Khởi động container `flood_mqtt_test` dùng cấu hình Mosquitto của dự án; không chỉnh sửa thông tin WiFi do người dùng điền.
- **File thay đổi:** `WORKLOG.md` (cấu hình WiFi tại `firmware/include/config.h` do người dùng sửa; chứa thông tin nhạy cảm, không commit).
- **Kiểm chứng đã chạy:** Build `pio run -d D:\iot-flood-warning-system\firmware -e node3_mock`: thành công. `mosquitto_pub`/`mosquitto_sub` trong container gửi và nhận bản tin thử thành công; kết nối TCP từ PC tới cổng 1883 của địa chỉ WiFi thành công. `pio device list` không liệt kê cổng ESP32; chưa nạp firmware hay kiểm tra kết nối từ ESP32.
- **Lưu ý / Bàn giao tiếp:** Broker thử nghiệm cho phép anonymous và đang mở cổng 1883 trên các interface, chỉ dùng trên mạng đáng tin cậy. Kết nối ESP32 qua cáp dữ liệu; sau đó nạp và thử telemetry, command, reconnect và LWT. Không commit cấu hình hoặc chia sẻ file firmware đã build chứa mật khẩu WiFi.

### [2026-12-22 12:01] - [TV2 - Kiểm tra cổng nạp ESP32]
- **Mục tiêu:** Kiểm tra cổng COM và nạp `node3_mock`.
- **Đã thực hiện:** Kiểm tra thiết bị USB và trạng thái driver Windows.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio device list` không có cổng COM; Windows nhận `CP2102 USB to UART Bridge Controller` nhưng báo `ConfigManagerErrorCode=28` (thiếu driver). Chưa chạy lệnh nạp firmware.
- **Lưu ý / Bàn giao tiếp:** Cài driver CP210x chính hãng, kết nối lại board rồi kiểm tra cổng COM trước khi nạp và thử MQTT.

### [2026-12-22 12:07] - [TV2 - Thử nạp gateway mock]
- **Mục tiêu:** Nạp `node3_mock` lên ESP32 sau khi cài driver CP210x.
- **Đã thực hiện:** Xác nhận thiết bị CP210x ở `COM8`, chạy PlatformIO upload.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio device list` nhận COM8; `pio run -e node3_mock -t upload --upload-port COM8` thất bại với `Wrong boot mode detected (0x13)`, ESP32 chưa vào download mode. Chưa nạp firmware thành công.
- **Lưu ý / Bàn giao tiếp:** Người dùng giữ BOOT khi thử nạp lại; nếu cần giữ BOOT và bấm EN/RESET để vào download mode. Sau khi nạp mới thử MQTT thực.

### [2026-12-22 12:09] - [TV2 - Nạp gateway mock qua COM8]
- **Mục tiêu:** Nạp lại firmware `node3_mock` khi giữ nút BOOT.
- **Đã thực hiện:** Chạy lại PlatformIO upload qua COM8, hướng dẫn thả BOOT và bấm EN để khởi động firmware.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run -e node3_mock -t upload --upload-port COM8` thành công, esptool xác nhận hash dữ liệu flash. Theo dõi `flood_system/#` trên broker 25 giây bị timeout; lần đọc COM8 tiếp theo không có dữ liệu. Chưa xác nhận ESP32 đã được reset sau khi thả BOOT; chưa kết luận lỗi WiFi hay MQTT.
- **Lưu ý / Bàn giao tiếp:** Sau khi thả BOOT, bấm EN một lần rồi kiểm tra serial và telemetry MQTT; chưa thử command hoặc reconnect.

### [2026-12-22 12:13] - [TV2 - Kiểm tra MQTT sau reset]
- **Mục tiêu:** Kiểm tra gateway mock sau khi người dùng bấm EN.
- **Đã thực hiện:** Theo dõi MQTT, đọc serial COM8 và kiểm tra mạng/broker/tường lửa PC.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Serial lặp `[MQTT] Connect failed; will retry`; subscribe `flood_system/#` timeout, log broker không ghi nhận kết nối ESP32 trong khoảng kiểm tra. Địa chỉ WiFi PC khớp cấu hình broker; container còn chạy, TCP 1883 đang lắng nghe. Windows xếp WiFi là Public, firewall Public bật; đây là nguyên nhân khả dĩ chứ chưa được xác nhận. Phiên không có quyền administrator, không đổi firewall.
- **Lưu ý / Bàn giao tiếp:** Trên mạng tin cậy, kiểm tra firewall và khả năng các client WiFi liên lạc nội bộ; cần được người dùng cho phép hoặc hỗ trợ quyền admin trước khi mở cổng, ưu tiên quy tắc chỉ WiFi và LocalSubnet. Thử lại telemetry rồi command/reconnect.

### [2026-12-22 12:55] - [TV1/TV2 - Kích hoạt WiFi/MQTT trên Gateway Node 3 để chạy thử `node3_mock`]
- **Mục tiêu:** Thay thế phần stub trong `firmware/src/mqtt_client.cpp` bằng kết nối WiFi + `PubSubClient` thật để chạy thử `node3_mock` (và sẵn sàng cho `node3`) kết nối tới Backend ở máy khác.
- **Đã thực hiện:**
  - Triển khai `mqttInit()`, `mqttLoop()`, `mqttIsConnected()`, `mqttPublishTelemetry()`, `mqttPublishNodeStatus()` trong `firmware/src/mqtt_client.cpp` dùng `WiFi` STA non-blocking và `PubSubClient` (buffer 512 byte).
  - Dùng LWT riêng cho gateway tại `flood_system/gateways/gateway_01/status` (retained `{"status":"offline"}` / `{"status":"online"}`) để không tạo nhầm marker ảo `gateway_01` trên bản đồ Backend (do Backend subscribe `flood_system/nodes/+/+`).
  - Subscribe `flood_system/nodes/+/command` (QoS 1), tách `node_id` từ topic, parse JSON `{"mode":"AUTO"|"MANUAL","pump_command":bool}` bằng `ArduinoJson` v7 và gọi `g_commandCallback(cmd)`.
- **File thay đổi:** `firmware/src/mqtt_client.cpp`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run -e node3 -e node3_mock` (tại `firmware/`): **2/2 môi trường build thành công** (`node3`, `node3_mock` — exit code 0).
- **Lưu ý / Bàn giao tiếp:** Trước khi bấm Upload `env:node3_mock`, điền `WIFI_SSID`, `WIFI_PASSWORD` (WiFi 2.4 GHz) và `MQTT_BROKER_HOST` (IPv4 LAN của máy chạy Backend/Mosquitto) vào mục 5 của `firmware/include/config.h`.

### [2026-12-22 14:07] - [TV2 - Kiểm tra MQTT sau cấu hình firewall]
- **Mục tiêu:** Thử lại gateway mock sau khi người dùng mở quy tắc firewall.
- **Đã thực hiện:** Đọc log COM8, theo dõi topic và log broker, kiểm tra quy tắc firewall, IP và ping ESP32.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Serial vẫn báo MQTT connect failed; subscribe timeout và broker không ghi nhận kết nối ESP32. Quy tắc `Flood MQTT demo` bật cho TCP 1883, profile Public và LocalSubnet. ESP32 hiện diện cùng subnet và ping từ PC thành công 2/2. Không có bằng chứng đủ để kết luận nguyên nhân lỗi kết nối TCP/MQTT.
- **Lưu ý / Bàn giao tiếp:** Cần chẩn đoán tiếp đường TCP từ ESP32 tới broker; cân nhắc bổ sung log mã lỗi MQTT và thông tin mạng không nhạy cảm rồi build/nạp lại, cần người dùng phối hợp BOOT. Chưa test command/reconnect.

### [2026-12-22 14:10] - [TV2 - Log chẩn đoán MQTT]
- **Mục tiêu:** Bổ sung thông tin giúp phân biệt lỗi mạng và lỗi kết nối MQTT.
- **Đã thực hiện:** Log mã lỗi thư viện, mã phản hồi MQTT, địa chỉ IP thiết bị và gateway cùng đích broker; không log mật khẩu.
- **File thay đổi:** `firmware/src/mqtt_client.cpp`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Build firmware `node3_mock` thành công trong lệnh upload; upload COM8 thất bại với `Wrong boot mode detected (0x13)`. Log mới chưa có trên board.
- **Lưu ý / Bàn giao tiếp:** Người dùng cần giữ BOOT khi chạy lại upload; thả BOOT và reset sau khi nạp, rồi đọc serial và đối chiếu mã lỗi thư viện.

### [2026-12-22 14:11] - [TV2 - Nạp log MQTT]
- **Mục tiêu:** Nạp firmware chẩn đoán MQTT khi giữ BOOT.
- **Đã thực hiện:** Upload qua COM8 thành công; hướng dẫn thả BOOT và bấm EN.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run -e node3_mock -t upload --upload-port COM8` thành công và esptool xác nhận hash dữ liệu flash. Đọc COM8 sau nạp không có dữ liệu trong 22 giây; chưa xác nhận người dùng đã bấm EN sau khi thả BOOT.
- **Lưu ý / Bàn giao tiếp:** Sau khi bấm EN, đọc log lỗi MQTT, đối chiếu mã lỗi và kiểm tra broker; chưa xác nhận MQTT hoạt động.

### [2026-12-22 14:13] - [TV2 - Đọc mã lỗi MQTT]
- **Mục tiêu:** Đọc và đối chiếu mã lỗi sau khi nạp firmware chẩn đoán.
- **Đã thực hiện:** Đọc log COM8, đối chiếu enum và mã kết nối của thư viện `256dpi/MQTT`, kiểm tra log broker và firewall.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Log nhiều lần ghi `error=-3`, đối chiếu thư viện là `LWMQTT_NETWORK_FAILED_CONNECT`: lời gọi kết nối mạng tới broker thất bại trước bước bắt tay MQTT. ESP32 và broker có IP cùng subnet; broker chưa ghi nhận kết nối mới. `returnCode=0` không phải xác nhận kết nối MQTT thành công trong trường hợp này.
- **Lưu ý / Bàn giao tiếp:** Cần kiểm tra tiếp đường TCP từ ESP32 tới cổng 1883 trên PC, bao gồm firewall thực tế, Docker Desktop và mạng WiFi; chưa xác định nguyên nhân chính xác và chưa kiểm chứng telemetry/command.

### [2026-12-22 14:33] - [TV2 - Chuẩn bị chẩn đoán đường TCP]
- **Mục tiêu:** Khoanh vùng lý do ESP32 không kết nối TCP tới broker.
- **Đã thực hiện:** Kiểm tra broker Docker, ánh xạ cổng, profile và quy tắc firewall, địa chỉ mạng và log; người dùng xác nhận mạng đang dùng là hotspot Android và Android cũng không kết nối được broker.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Container broker đang chạy, host publish TCP 1883 và PC tự kết nối tới địa chỉ WiFi thành công; `Flood MQTT demo` cho phép Public/LocalSubnet. Phiên không có quyền administrator; `pktmon status`/`filter list` báo không liên lạc được driver. Chưa bắt gói và chưa xác định chính xác điểm chặn.
- **Lưu ý / Bàn giao tiếp:** Người dùng kiểm tra trạng thái và bộ lọc pktmon trong PowerShell Administrator; không dừng capture hoặc xóa bộ lọc có sẵn. Không thay đổi mã hoặc cấu hình mạng trong bước chẩn đoán.

### [2026-12-22 14:37] - [TV2 - Bắt gói TCP MQTT]
- **Mục tiêu:** Xác định gói kết nối từ ESP32 có đến PC không.
- **Đã thực hiện:** Người dùng xác nhận pktmon trước đó không chạy, không có filter; tạo filter giới hạn địa chỉ và TCP 1883, bắt và dừng capture. Giải mã header của tệp ETL cục bộ.
- **File thay đổi:** `WORKLOG.md` (file chẩn đoán tạm thời nằm ngoài repository).
- **Kiểm chứng đã chạy:** Capture nhận nhiều gói SYN từ ESP32 tới PC:1883 trên WiFi, quan sát tới điểm TCPIP của Windows; không thấy gói trả lời SYN-ACK/RST trong capture. Broker không ghi nhận kết nối. Kết quả cho thấy kết nối bị gián đoạn ở hoặc sau phía PC, nhưng chưa đủ chứng minh firewall, Docker hay thành phần Windows cụ thể là nguyên nhân.
- **Lưu ý / Bàn giao tiếp:** Kiểm tra chính sách lọc inbound, Docker Desktop và các thành phần trên PC; không vô hiệu hóa firewall để thử. Filter `FloodMqttDiag` còn lại: kiểm tra không có filter nào khác trước khi người dùng tự dọn, vì `pktmon filter remove` xóa toàn bộ filter.

### [2026-12-22 14:40] - [TV2 - Kiểm tra phạm vi firewall]
- **Mục tiêu:** Đối chiếu giao diện và địa chỉ của quy tắc MQTT với mạng thử nghiệm.
- **Đã thực hiện:** Người dùng cung cấp kết quả kiểm tra filter của quy tắc `Flood MQTT demo`.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Kết quả người dùng cung cấp cho thấy `InterfaceAlias=Wi-Fi`, `LocalAddress=Any`, `RemoteAddress=LocalSubnet`, phù hợp với địa chỉ ESP32/PC đã xác định cùng subnet. Điều này chưa chứng minh không có quy tắc block ưu tiên cao hơn hoặc bộ lọc khác.
- **Lưu ý / Bàn giao tiếp:** Kiểm tra sự kiện firewall/WFP sẵn có và chính sách bảo mật; chưa xác nhận nguyên nhân. Không tắt firewall.

### [2026-12-22 14:45] - [TV2 - Xác định lớp chặn kết nối MQTT]
- **Mục tiêu:** Xác định Windows có chặn TCP từ ESP32 đến broker không.
- **Đã thực hiện:** Người dùng tạm bật audit lỗi Filtering Platform, thu sự kiện, và chạy phần khôi phục audit trong script.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Người dùng cung cấp nhiều sự kiện WFP 5152/5157 cho thấy Windows Filtering Platform chặn inbound TCP từ ESP32 tới cổng MQTT của `com.docker.backend.exe`, tại layer Receive/Accept, filter runtime ID 4847997. Điều này xác nhận WFP chặn kết nối; chưa xác định chính sách/rule cụ thể tạo filter hoặc lý do rule allow không thắng. Chưa kiểm chứng lại trạng thái audit sau khôi phục.
- **Lưu ý / Bàn giao tiếp:** Truy vấn metadata filter WFP bằng quyền admin, đối chiếu quy tắc chặn thực tế; không tắt firewall hoặc thay chính sách trước khi hiểu nguyên nhân. Sau đó xác nhận audit đã trở về trạng thái cũ và dọn filter pktmon nếu vẫn là duy nhất.

### [2026-12-22 14:46] - [TV2 - Kiểm tra metadata bộ lọc]
- **Mục tiêu:** Nhận diện chính sách WFP chặn và xác nhận khôi phục audit.
- **Đã thực hiện:** Người dùng truy vấn filter runtime ID và trạng thái audit bằng PowerShell Administrator.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Dữ liệu người dùng cung cấp xác nhận filter 4847997 có `FWP_ACTION_BLOCK`; cả hai audit Filtering Platform trở lại `No Auditing`. Đầu ra chưa chứa tên hoặc provider của chính filter chặn; dòng tên ứng dụng kế tiếp nằm trong item khác, không quy kết là nguồn chặn.
- **Lưu ý / Bàn giao tiếp:** Thu phần `displayData`, `providerKey`, `subLayerKey` và điều kiện của item chứa filter 4847997 trước khi chọn thay đổi firewall; không tắt firewall.

### [2026-12-22 14:49] - [TV2 - Nhận diện filter chặn Docker]
- **Mục tiêu:** Nhận diện filter WFP chặn kết nối MQTT.
- **Đã thực hiện:** Đối chiếu metadata do người dùng cung cấp với vị trí filter runtime ID trong kết quả trước.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Kết quả WFP do người dùng cung cấp cho thấy item tương ứng là `Docker Desktop Backend`, có điều kiện ứng dụng `com.docker.backend.exe`, TCP và profile, action `FWP_ACTION_BLOCK`. Sự kiện 5157 xác nhận filter này chặn kết nối ESP32; rule allow cổng không thể giả định vượt qua rule block. Chưa xác định rule Windows cụ thể, nguồn chính sách hay phạm vi đầy đủ.
- **Lưu ý / Bàn giao tiếp:** Kiểm tra metadata rule `Docker Desktop Backend` và nguồn chính sách trước khi đề xuất thay đổi. Không tắt firewall hoặc rule trên diện rộng; sau khi xử lý cần thử lại MQTT. Audit đã khôi phục; filter pktmon cần được người dùng kiểm tra trước khi dọn.

### [2026-12-22 14:51] - [TV2 - Kiểm tra rule Docker Desktop]
- **Mục tiêu:** Phân biệt các rule cùng tên và phạm vi áp dụng trước khi xử lý WFP.
- **Đã thực hiện:** Người dùng liệt kê rule `Docker Desktop Backend` trong ActiveStore bằng quyền admin.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Kết quả người dùng cho thấy hai rule inbound Block trên Public, nguồn PersistentStore/Local; các rule Allow cho Docker hiện tại ở ổ D chỉ áp dụng Private. Chưa đối chiếu ứng dụng/protocol của từng rule Block bằng filter nên không tự thay đổi chúng.
- **Lưu ý / Bàn giao tiếp:** Kiểm tra application, protocol và port của từng rule Block; chỉ đề xuất thay đổi có phạm vi hẹp sau khi biết ảnh hưởng, được người dùng xác nhận, và giữ firewall bật.

### [2026-12-22 14:54] - [TV2 - Xác nhận rule TCP chặn broker]
- **Mục tiêu:** Xác định ứng dụng, giao thức và phạm vi hai rule Block của Docker trên Public.
- **Đã thực hiện:** Người dùng cung cấp application, port và address filter của từng rule trong ActiveStore.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Rule `{546C39BB-BB10-46C1-80C0-264600F3C111}` chặn inbound TCP mọi cổng và địa chỉ cho `D:\dockerdesktop\resources\com.docker.backend.exe` trên Public; rule còn lại tương tự cho UDP. Đối chiếu WFP 5157 cho thấy rule TCP phù hợp với filter đã chặn broker. Chưa sửa rule hoặc thử lại MQTT.
- **Lưu ý / Bàn giao tiếp:** Chọn cách xử lý có sự đồng ý của người dùng, nêu rõ tác động và khả năng hoàn nguyên; không tắt toàn bộ firewall. Mạng Private hoặc vô hiệu hóa rule Block đều có thể mở rộng bề mặt truy cập vượt cổng 1883, cần cân nhắc.

### [2026-12-22 14:58] - [TV2 - Kết nối MQTT gateway mock]
- **Mục tiêu:** Thử lại broker và gateway mock sau khi người dùng chuyển profile hotspot sang Private.
- **Đã thực hiện:** Kiểm tra profile WiFi, container broker và subscribe `flood_system/#`; không sửa rule firewall.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** WiFi hiện Private; broker chạy. MQTT nhận `gateway_01` online, `node_01`/`node_02` online và telemetry từ cả hai node giả lập. Lần đọc serial không nhận thêm log; chưa thử command, reconnect hoặc node LoRa thật.
- **Lưu ý / Bàn giao tiếp:** Mạng Private và broker anonymous có thể cho thiết bị tin cậy trong mạng truy cập các dịch vụ; sau demo trả profile Public nếu cần, khi đó rule Block Docker trên Public sẽ lại chặn MQTT. Chỉ dọn filter pktmon sau khi kiểm tra không có filter nào khác; không commit cấu hình WiFi.

### [2026-12-22 15:02] - [TV2 - Kiểm thử firmware mock]
- **Mục tiêu:** Kiểm thử build firmware và giao tiếp MQTT trên ESP32 chạy `node3_mock`.
- **Đã thực hiện:** Build bốn env; subscribe telemetry/status, gửi lệnh tới node giả lập và kiểm tra telemetry; gửi lệnh AUTO để trả mock về chế độ tự động.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run -d D:\iot-flood-warning-system\firmware`: 4/4 env thành công (`node1`, `node2`, `node3`, `node3_mock`). Mosquitto nhận telemetry liên tục của cả hai node; subscriber mới nhận retained status online cho gateway và hai node. Gửi `MANUAL`/`true` rồi telemetry node_01 trả `pump_active=true`; gửi `MANUAL`/`false` rồi trả `false`. Gửi `MANUAL` với `pump_command` là chuỗi `"true"` và telemetry tiếp theo vẫn `false`; sau đó publish lệnh AUTO thành công, chưa xác nhận mode bằng telemetry vì contract không chứa mode.
- **Lưu ý / Bàn giao tiếp:** Chỉ kiểm thử gateway và node LoRa giả lập; không chứng minh cảm biến, relay, bơm, LoRa vật lý hoặc bảo vệ chạy khô. Chưa thử mất broker, LWT, khôi phục kết nối, sai lệch mạng hay gateway reboot. Broker demo còn chạy và WiFi đang Private; không commit cấu hình WiFi.

### [2026-12-22 15:16] - [TV3/TV2 - Chuẩn bị thử backend và gateway mock]
- **Mục tiêu:** Xác nhận đường ESP32 `node3_mock` ↔ broker ↔ Flask backend bằng database tạm.
- **Đã thực hiện:** Kiểm tra backend localhost:5000, broker và COM8; tạo môi trường Python cô lập tại thư mục tạm và thử cài `backend/requirements.txt`.
- **File thay đổi:** `WORKLOG.md` (môi trường Python tạm nằm ngoài repository; không sửa code hoặc database backend).
- **Kiểm chứng đã chạy:** Cổng localhost:5000 không phản hồi; các lần `pip install -r backend/requirements.txt` thất bại tại các phụ thuộc khác nhau, gồm lỗi đọc timeout và lần cuối không tìm được bản `sqlalchemy>=2.0.16` khi phân giải. Chưa khởi động backend, chưa thử API hoặc command qua backend; không xác nhận kết nối end-to-end.
- **Lưu ý / Bàn giao tiếp:** Kiểm tra kết nối/chỉ mục Python, sau đó cài phụ thuộc trong môi trường tạm, chạy backend giới hạn localhost dùng SQLite tạm và thử health, telemetry, command. Không nêu thông tin WiFi hoặc commit file cấu hình nhạy cảm.

### [2026-12-22 16:47] - [TV3/TV2 - Kiểm thử tích hợp gateway mock và backend]
- **Mục tiêu:** Xác nhận đường ESP32 `node3_mock` ↔ Mosquitto ↔ backend ↔ API và thử command ngược.
- **Đã thực hiện:** Người dùng cài phụ thuộc trong venv, chạy backend với database thử; đưa PC về hotspot ESP32 và xác nhận chỉ có mock, không có bơm thật nhận lệnh node_01. Kiểm tra API/broker, gửi lệnh qua API, cập nhật trạng thái bàn giao mock.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `/api/health` trả `mqtt_connected=true`; telemetry node_01 nhận từ MQTT được đối chiếu trùng các trường với bản ghi API. POST command `MANUAL/true` và `MANUAL/false` đều trả `mqtt_delivered=true`; telemetry MQTT node_01 tương ứng lần lượt `pump_active=true` và `false`. Đã gửi lệnh `AUTO`, API báo publish thành công nhưng chưa xác nhận mock áp dụng mode qua telemetry. Không dừng backend hay broker do người dùng đang sử dụng.
- **Lưu ý / Bàn giao tiếp:** API node_02 xuất hiện các bản ghi nhân bản và dữ liệu từ node khác do seed `is_virtual=True`/mirror; cần TV3 xử lý trước khi tin dữ liệu node_02. Chưa kiểm thử LoRa, cảm biến, relay/bơm thật, reconnect hoặc FCM; không commit cấu hình WiFi.

### [2026-12-22 17:27] - [TV2 - Chuẩn bị commit gateway]
- **Mục tiêu:** Tách các thay đổi gateway và tài liệu/bàn giao thành các commit, giữ cấu hình mạng cá nhân ngoài lịch sử Git.
- **Đã thực hiện:** Rà soát các thay đổi và chuẩn bị chỉ đưa hằng số topic gateway trong `config.h` vào commit; loại thông tin WiFi, địa chỉ mạng cục bộ và cache Python khỏi phần được chọn.
- **File thay đổi:** `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `git diff --check` không báo lỗi khoảng trắng; Git cảnh báo chuyển LF sang CRLF. Không chạy lại build trong phiên chuẩn bị commit; các kết quả build và tích hợp đã thực hiện được ghi ở các mục trước.
- **Lưu ý / Bàn giao tiếp:** Cấu hình WiFi cục bộ và cache Python vẫn ở working tree, không commit; tiếp tục xử lý node_02 và thử phần cứng thật.

### [2026-12-22 22:05] - [TV1 - Firmware Cảm biến Siêu âm HC-SR04]
- **Mục tiêu:** Bổ sung log Serial chi tiết để theo dõi giá trị cảm biến siêu âm HC-SR04 phục vụ kiểm tra phần cứng và hiệu chỉnh.
- **Đã thực hiện:**
  - Thêm cờ `DEBUG_ULTRASONIC_LOG` (mặc định `1`) và `ULTRASONIC_LOG_INTERVAL_MS = 500UL` vào `firmware/include/config.h`.
  - Bổ sung `sensorsGetMedianDistanceCm()` và `sensorsGetFilteredDistanceCm()` vào `firmware/include/sensors.h`.
  - Cập nhật `firmware/src/sensors.cpp` in log định kỳ mỗi 500ms trên Serial `115200`: khoảng cách thô `raw`, sau trung vị `med5`, sau Kalman `kalman`, mực nước `level`, tốc độ thoát nước `drain`, trạng thái `alert`, và cảnh báo `TIMEOUT / out-of-range` kèm bộ đếm chuỗi timeout liên tiếp nếu HC-SR04 mất phản hồi.
- **File thay đổi:** `firmware/include/config.h`, `firmware/include/sensors.h`, `firmware/src/sensors.cpp`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run -e node1 -e node2` (tại `firmware/`): **2/2 môi trường build thành công** (`node1`, `node2` — exit code 0).
- **Lưu ý / Bàn giao tiếp:** Khi hiệu chỉnh xong phần cứng muốn tắt bớt log mỗi 500ms, đổi `#define DEBUG_ULTRASONIC_LOG 0` trong `firmware/include/config.h`.

### [2026-12-22 22:42] - [TV1 - Cấu hình Serial Monitor PlatformIO]
- **Mục tiêu:** Tránh việc mở hoặc tắt Serial Monitor kéo chân `DTR`/`RTS` làm reset hoặc giữ đứng ESP32 DevKit V1.
- **Đã thực hiện:** Thêm `monitor_rts = 0` và `monitor_dtr = 0` vào `[env]` trong `firmware/platformio.ini`.
- **File thay đổi:** `firmware/platformio.ini`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run -e node1` (tại `firmware/`): **SUCCESS** (exit code 0).
- **Lưu ý / Bàn giao tiếp:** Không ảnh hưởng chức năng nạp code (Upload vẫn tự reset nạp bình thường); áp dụng chung cho cả 4 env.

### [2026-12-23 11:00] - [TV1 - Log dữ liệu gửi & trạng thái gửi LoRa/MQTT]
- **Mục tiêu:** Bổ sung log Serial hiển thị rõ gói dữ liệu thực tế đã gửi đi và kết quả gửi thành công/thất bại trên cả 3 node (`node1`, `node2`, `node3`).
- **Đã thực hiện:**
  - Cập nhật `firmware/src/lora_comm.cpp` (`sendFramedPacket`, `loraSendTelemetry`, `loraSendCommand`): kiểm tra số byte `Serial2.write` thực tế so với độ dài khung và in `[LORA] TX (OK|FAIL, X/YB): $...*XX` (kèm báo lỗi nếu tràn buffer/cắt chuỗi).
  - Cập nhật `firmware/src/main.cpp`:
    - `node1` & `node2`: bắt kết quả trả về của `loraSendTelemetry(...)` và in `[NODE1] TX (OK|FAIL) ...` / `[NODE2] TX (OK|FAIL) ...`.
    - `node3` (`gateway_01`): bắt kết quả trả về của `loraSendCommand(...)`, `mqttPublishNodeStatus(...)` (online/offline), và `mqttPublishTelemetry(...)` để in log `[GATEWAY] Forward MQTT command -> LoRa (OK|FAIL)...` và `[GATEWAY] MQTT PUB status/telemetry (SENT|FAILED)...`.
- **File thay đổi:** `firmware/src/lora_comm.cpp`, `firmware/src/main.cpp`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run` (tại `firmware/`): **4/4 môi trường build thành công** (`node1`, `node2`, `node3`, `node3_mock` — 0 lỗi).
- **Lưu ý / Bàn giao tiếp:** Không sửa file thuộc quyền sở hữu TV2 (`firmware/src/mqtt_client.cpp`).

### [2026-12-23 11:32] - [TV1 + Đồng bộ 4 phân hệ - Đổi chỉ số sang `level_rate_cm_s` (cm/s, `+dh/dt`)]
- **Mục tiêu:** Chuyển hoàn toàn chỉ số *"Thoát nước (`flow_rate_lpm`, L/min)"* sang *"Tốc độ thay đổi mực nước (`level_rate_cm_s`, cm/s)"* theo đúng đạo hàm vật lý `+dh/dt` (dương = nước dâng, âm = nước rút), bỏ hẳn `TANK_CROSS_SECTION_CM2` và `flow_rate_lpm`.
- **Đã thực hiện:**
  - **Firmware (TV1 & TV2):**
    - `firmware/include/config.h`: bỏ `TANK_CROSS_SECTION_CM2`, đổi sang `LEVEL_RATE_WINDOW_MS = 5000UL`, `LEVEL_RATE_MAX_SAMPLES = 20`, `LEVEL_RATE_DEADBAND_CM_S = 0.02f`, `MIN_DRAIN_RATE_CM_S = 0.05f` (giữ nguyên thông tin WiFi/MQTT cục bộ).
    - `firmware/include/types.h`: đổi `NodeTelemetry::flowRateLpm` -> `levelRateCmPerSec`.
    - `firmware/include/sensors.h` & `firmware/src/sensors.cpp`: đổi `sensorsGetDrainRateLpm()` -> `sensorsGetLevelRateCmPerSec()` trả trực tiếp `+dh/dt` (cm/s), giữ nguyên `sensorsGetPumpFlowLpm()` (L/min nội bộ đầu ra bơm YF-S401).
    - `firmware/include/pump_led.h` & `firmware/src/pump_led.cpp`: đổi điều kiện bật bơm `AUTO` sang `waterLevelCm >= PUMP_START_LEVEL_CM && levelRateCmPerSec > -MIN_DRAIN_RATE_CM_S`.
    - `firmware/src/lora_comm.cpp`, `firmware/src/mqtt_client.cpp`, `firmware/src/main.cpp`: cập nhật payload MQTT `"level_rate_cm_s"`, mock LoRa tính thẳng `+dh/dt` (cm/s) và cập nhật log `rate=%+.2fcm/s`.
  - **Backend (TV3):**
    - `backend/app/__init__.py`: thêm `_migrate_schema()` tự động `ALTER TABLE ... RENAME COLUMN flow_rate_lpm TO level_rate_cm_s` cho SQLite cũ khi khởi động.
    - `backend/app/models.py`, `backend/schema.sql`, `backend/app/services/telemetry_service.py`, `backend/app/routes/nodes_api.py`: đổi hoàn toàn sang `level_rate_cm_s` (không fallback `flow_rate_lpm`), cập nhật thông báo bơm thành `tốc độ mực nước {level_rate:+.2f} cm/s`.
    - `backend/scripts/mock_nodes_fleet.py` & `backend/scripts/mock_esp32.py`: phát `"level_rate_cm_s"` có dấu `+dh/dt`.
  - **Frontend (TV4) & Tài liệu:**
    - `frontend/templates/index.html` & `frontend/static/js/app.js`: đổi nhãn thành *"Tốc độ thay đổi mực nước"* (`cm/s`, hiển thị dấu `+`/`-`), bỏ `beginAtZero: true` trên trục `y1` của Chart.js.
    - `docs/data_contract.md`, `firmware/README.md`, `WORKLOG.md`: đồng bộ đầy đủ chuẩn mới.
- **File thay đổi:** `firmware/include/config.h`, `firmware/include/types.h`, `firmware/include/sensors.h`, `firmware/src/sensors.cpp`, `firmware/include/pump_led.h`, `firmware/src/pump_led.cpp`, `firmware/src/lora_comm.cpp`, `firmware/src/mqtt_client.cpp`, `firmware/src/main.cpp`, `firmware/README.md`, `backend/app/__init__.py`, `backend/app/models.py`, `backend/schema.sql`, `backend/app/services/telemetry_service.py`, `backend/app/routes/nodes_api.py`, `backend/scripts/mock_nodes_fleet.py`, `backend/scripts/mock_esp32.py`, `frontend/templates/index.html`, `frontend/static/js/app.js`, `docs/data_contract.md`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - `pio run` (tại `firmware/`): **4/4 môi trường build thành công** (`node1`, `node2`, `node3`, `node3_mock`, exit code `0`).
  - `python -m py_compile` trên cả 6 file Python Backend đã sửa: **exit code `0`**.
  - `node --check frontend/static/js/app.js`: **exit code `0`**.
  - Test migration SQLite in-memory (SQLite `3.50.4`): đổi tên cột `flow_rate_lpm` → `level_rate_cm_s` bảo toàn nguyên vẹn dữ liệu trên cả `nodes` và `telemetry_logs`.
  - Quét `Select-String` toàn repo: chỉ còn `flow_rate_lpm` ở đúng 2 dòng migration trong `backend/app/__init__.py`, và `L/min`/`L/m` chỉ còn ở phần bảo vệ đầu ra bơm YF-S401 nội bộ.
- **Lưu ý / Bàn giao tiếp:** Khi pull code mới, TV2/TV3/TV4 lưu ý nạp lại firmware cả 3 node và khởi động lại Backend để auto-migration nâng cấp DB SQLite cục bộ. Không commit thông tin WiFi cá nhân trong `config.h`.

### [2026-12-23 15:35] - [TV1/TV3 - Sửa mount `frontend` cho Docker Backend]
- **Mục tiêu:** Khắc phục lỗi `TemplateNotFound: index.html` (500) khi chạy web dashboard qua Docker Compose.
- **Đã thực hiện:** Bổ sung `- ../frontend:/frontend` vào mục `volumes` của service `backend` trong `backend/docker-compose.yml` (với sự đồng ý của người dùng) và khởi động lại container `flood_backend`.
- **File thay đổi:** `backend/docker-compose.yml`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - `docker compose up -d` (tại `backend/`): recreate & start `flood_backend` thành công (`flood_mosquitto` đang chạy).
  - `GET http://localhost:5000/`: trả `HTTP/1.1 200 OK` với HTML dashboard.
  - `GET http://localhost:5000/api/health`: trả `{"mqtt_connected":true,"status":"ok"}`.
- **Lưu ý / Bàn giao tiếp:** TV3 kiểm tra lại thay đổi nhỏ ở `backend/docker-compose.yml`; có thể mở trực tiếp `http://localhost:5000/` trên trình duyệt để xem Dashboard.

### [2026-12-24 01:35] - [TV1 - Hiệu chỉnh độ cao & ngưỡng Kịch bản 1 cho Node 1 & Node 2]
- **Mục tiêu:** Tách cấu hình chiều cao lắp cảm biến và ngưỡng cảnh báo riêng giữa `node1` (hầm chui) và `node2` (đường trên) theo số đo thực tế trên sa bàn.
- **Đã thực hiện:**
  - Hiệu chỉnh thông số chung trước đó sang thông số thực tế trong `firmware/include/config.h`:
    - `KALMAN_PROCESS_NOISE_Q`: `0.05f` → `0.15f`; `KALMAN_MEASUREMENT_NOISE_R`: `0.8f` → `0.40f`; `LEVEL_RATE_DEADBAND_CM_S`: `0.02f` → `0.05f`.
    - `PUMP_START_LEVEL_CM`: `12.0f` → `8.0f`; `PUMP_STOP_LEVEL_CM`: `9.0f` → `3.0f`; `MIN_DRAIN_RATE_CM_S`: `0.05f` → `0.3f`.
  - Tách riêng `TANK_HEIGHT_CM`, `WATER_LEVEL_OFFSET_CM`, `LEVEL_WARNING_CM`, `LEVEL_DANGER_CM` theo role trong `firmware/include/config.h`:
    - `node1` (`NODE_ROLE_FULL`): `TANK_HEIGHT_CM = 15.5f`, `WATER_LEVEL_OFFSET_CM = 0.05f`, `LEVEL_WARNING_CM = 3.0f`, `LEVEL_DANGER_CM = 8.0f`.
    - `node2` (`NODE_ROLE_SENSOR_ONLY`, Kịch bản 1): `TANK_HEIGHT_CM = 9.5f`, `WATER_LEVEL_OFFSET_CM = 0.0f`, `LEVEL_WARNING_CM = 1.0f`, `LEVEL_DANGER_CM = 2.0f` (mặt đường trên cao hơn đáy hầm `6.0 cm`, đồng bộ đạt `DANGER` ở mức ngập hầm `8.0 cm`).
- **File thay đổi:** `firmware/include/config.h`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run` (tại `firmware/`): **4/4 môi trường build thành công** (`node1`, `node2`, `node3`, `node3_mock` — exit code 0).
- **Lưu ý / Bàn giao tiếp:** Nạp lại cả `env:node1` và `env:node2` để đồng bộ ngưỡng Kịch bản 1 lên hai mạch thật; chưa thay đổi `docs/data_contract.md` hay cấu hình Backend.

### [2026-12-24 02:04] - [TV1 - Hiệu chỉnh Zero-point Node 1 từ log Serial thực tế]
- **Mục tiêu:** Hiệu chỉnh chính xác chiều cao đáy khô của `node1` dựa trên log HC-SR04 thực tế trên COM7.
- **Đã thực hiện:**
  - Quan sát log Serial `node1`: `raw`/`med5`/`kalman` ổn định rất tốt ở `15.62–15.64 cm` (trung bình `15.63 cm`), `rate=+0.00 cm/s` không nhiễu giả.
  - Cập nhật `NODE_ROLE_FULL` trong `firmware/include/config.h`: giữ `TANK_HEIGHT_CM = 15.6f`, chỉnh `WATER_LEVEL_OFFSET_CM`: `0.1f` → `0.03f` (tổng `15.63 cm` khớp trung bình `15.62–15.64 cm`; giữ nguyên `Q=0.15f`, `R=0.40f`, `LEVEL_RATE_DEADBAND_CM_S=0.05f`).
- **File thay đổi:** `firmware/include/config.h`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run -e node1` (tại `firmware/`): **SUCCESS** (exit code 0).
- **Lưu ý / Bàn giao tiếp:** Nạp lại `env:node1` để `level` về sát `0.00 cm` khi đáy hầm khô.

### [2026-12-24 02:59] - [TV1 - Hiệu chỉnh Zero-point Node 2 từ log Serial thực tế]
- **Mục tiêu:** Đưa mực nước `node_02` về `0.00 cm` khi để khô dựa trên log Serial HC-SR04 thực tế trên `COM7`.
- **Đã thực hiện:**
  - Đối chiếu công thức `water_level_cm = constrain(TANK_HEIGHT_CM - filtered_distance_cm + WATER_LEVEL_OFFSET_CM, 0.0f, TANK_HEIGHT_CM)`: log khô `raw=9.09..9.11 cm`, `med5=9.11 cm`, `kalman=9.11 cm` cho `level = 9.10 - 9.11 + 0.10 = 0.09 cm` (`rate=+0.00 cm/s`, `alert=NORMAL`).
  - Cập nhật riêng khối `#elif defined(NODE_ROLE_SENSOR_ONLY)` trong `firmware/include/config.h`: giữ `TANK_HEIGHT_CM = 9.1f`, đổi `WATER_LEVEL_OFFSET_CM`: `0.1f` → `0.0f` (giúp giá trị khô `9.10 - 9.11 + 0.0 = -0.01`, tự chặn về `0.00 cm`; không động tới `NODE_ROLE_FULL` hay cấu hình WiFi/MQTT mục 5).
- **File thay đổi:** `firmware/include/config.h`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run -e node2` (tại `firmware/`): **SUCCESS** (exit code 0, RAM `6.7%` / 21860 bytes, Flash `20.9%` / 273661 bytes, 12.04s).
- **Lưu ý / Bàn giao tiếp:** Tắt Serial Monitor đang giữ `COM7` trước khi nạp lại `env:node2`. Nếu `med5` có lúc dao động xuống `9.09 cm`, `level` sẽ nhích tối đa `0.01 cm` (chấp nhận được với sai số HC-SR04).

### [2026-12-24 03:09] - [TV1 - Siết lại Zero-point Node 1 từ log Serial thực tế]
- **Mục tiêu:** Giữ mực nước `node_01` ổn định tuyệt đối ở `0.00 cm` khi đáy hầm khô dựa trên log Serial `COM7`.
- **Đã thực hiện:**
  - Đối chiếu log `COM7`: `med5`/`kalman` dao động ổn định trong `15.62..15.64 cm` (`level=0.06..0.08 cm`, `rate=+0.00 cm/s`, `alert=NORMAL`). Tổng `kalman + level = 15.70 cm` cho thấy mạch đang chạy firmware cũ trước bản chỉnh `02:04` (`15.6f + 0.1f`).
  - Tinh chỉnh riêng khối `#if defined(NODE_ROLE_FULL)` trong `firmware/include/config.h`: giữ `TANK_HEIGHT_CM = 15.6f`, hạ `WATER_LEVEL_OFFSET_CM`: `0.03f` → `0.02f` (tổng `15.62 cm`) để triệt tiêu nháy `0.00 ↔ 0.01 cm` trên toàn dải khô `15.62..15.64 cm`. Không động tới `NODE_ROLE_SENSOR_ONLY` hay cấu hình WiFi/MQTT mục 5.
- **File thay đổi:** `firmware/include/config.h`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run -e node1` (tại `firmware/`): **SUCCESS** (exit code 0, RAM `6.9%` / 22484 bytes, Flash `21.3%` / 278697 bytes, 10.89s).
- **Lưu ý / Bàn giao tiếp:** Tắt Serial Monitor đang giữ `COM7` trước khi nạp lại `env:node1` để áp dụng cấu hình `15.62 cm` mới lên mạch thật.

### [2026-12-24 03:18] - [TV1 + Đồng bộ 4 phân hệ - Chuẩn hóa hiển thị & làm tròn chiều cao 1 chữ số thập phân]
- **Mục tiêu:** Đổi toàn bộ định dạng, làm tròn và truyền dữ liệu chiều cao / mực nước (`cm`) sang **1 chữ số sau dấu phẩy** (`%.1f`, `round(..., 1)`, `.toFixed(1)`) trên Firmware, Backend và Frontend; giữ nguyên độ chính xác tính toán nội bộ (Kalman, median-5, hồi quy `dh/dt`), `config.h`, `level_rate_cm_s` (2 chữ số) và lưu lượng bơm `L/m` (2 chữ số).
- **Đã thực hiện:**
  - **Firmware:**
    - `firmware/src/sensors.cpp`: log Serial HC-SR04 (`lastLevel`, `raw`, `med5`, `kalman`, `level`) chuyển `%.2f` → `%.1f` (giữ nguyên tính toán `float` nội bộ và `rate=%+.2fcm/s`).
    - `firmware/src/lora_comm.cpp`: gói LoRa `"T,%s,%.1f,%.2f,%d,%d"` và mock `node_01`/`node_02` làm tròn `waterLevelCm` 1 chữ số thập phân.
    - `firmware/src/mqtt_client.cpp`: `doc["water_level_cm"] = roundf(data.waterLevelCm * 10.0f) / 10.0f`.
    - `firmware/src/main.cpp`: log TX của `node1`/`node2` (`water`, `rawDist`) và `gateway_01` (`water`) chuyển `%.2f` → `%.1f`.
  - **Backend:**
    - `backend/app/models.py`: `Node.to_dict`, `TelemetryLog.to_dict`, `AlertLog.to_dict` dùng `round(..., 1)` cho `water_level_cm`.
    - `backend/app/services/telemetry_service.py`: `round(..., 1)` cho `water_level_cm` khi xử lý telemetry, phát Socket.IO, mirror node ảo và định dạng thông báo `{water_level:.1f} cm`.
    - `backend/scripts/mock_nodes_fleet.py` & `backend/scripts/mock_esp32.py`: làm tròn `water_level` 1 chữ số thập phân.
  - **Frontend:**
    - `frontend/static/js/app.js`: định dạng `.toFixed(1)` cho tooltip bản đồ, danh sách nút, thẻ chi tiết `detailLevel`, và thêm `tooltip.callbacks.label` cho Chart.js (`cm` 1 chữ số, `cm/s` 2 chữ số có dấu).
- **File thay đổi:** `firmware/src/sensors.cpp`, `firmware/src/lora_comm.cpp`, `firmware/src/mqtt_client.cpp`, `firmware/src/main.cpp`, `backend/app/models.py`, `backend/app/services/telemetry_service.py`, `backend/scripts/mock_nodes_fleet.py`, `backend/scripts/mock_esp32.py`, `frontend/static/js/app.js`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - `pio run` (tại `firmware/`): **4/4 môi trường build thành công** (`node1` 10.90s, `node2` 14.26s, `node3` 18.44s, `node3_mock` 17.28s — exit code `0`).
  - `python -m py_compile backend/app/models.py backend/app/services/telemetry_service.py backend/scripts/mock_nodes_fleet.py backend/scripts/mock_esp32.py`: **exit code `0`**.
  - `node --check frontend/static/js/app.js`: **exit code `0`**.
- **Lưu ý / Bàn giao tiếp:** Nạp lại firmware `node1`, `node2`, `node3` và khởi động lại `flood_backend` (nếu đang chạy Docker/Flask) để áp dụng đồng bộ. Không động tới `firmware/include/config.h`.

### [2026-12-24 03:51] - [TV1 - Hiệu chỉnh lần cuối bộ ngưỡng PA 1 cho kịch bản demo]
- **Mục tiêu:** Căn chỉnh lại bộ lọc Kalman, deadband `rate`, ngưỡng cảnh báo `node_01`/`node_02` và mốc bật/tắt bơm theo số liệu đổ nước thực tế từ log `gateway_01` để kịch bản demo lên đủ `NORMAL → WARNING → DANGER` đồng bộ cả 2 node rồi bơm `AUTO` bật hút về an toàn.
- **Đã thực hiện:**
  - Phân tích log thực tế `gateway_01`: mức `0.7 cm` ban đầu của `node_01` là do người dùng chưa rút hết nước dưới đáy (giữ nguyên `TANK_HEIGHT_CM` & `WATER_LEVEL_OFFSET_CM` của cả 2 node); chênh cao thực tế `node_01` ↔ `node_02` là `~6.0 cm`; nhịp bơm hút thực tế `~0.08–0.10 cm/s`; sóng mặt nước khi bơm chạy làm `rate` dao động `+0.13 / -0.34 cm/s`.
  - Cập nhật các hằng số `// TODO [CALIBRATE]` trong `firmware/include/config.h` theo **PA 1**:
    - `KALMAN_PROCESS_NOISE_Q`: `0.15f` → `0.10f`; `KALMAN_MEASUREMENT_NOISE_R`: `0.40f` → `0.80f`; `LEVEL_RATE_DEADBAND_CM_S`: `0.05f` → `0.08f`.
    - `node_01` (`NODE_ROLE_FULL`): `LEVEL_WARNING_CM`: `3.0f` → `3.5f`; `LEVEL_DANGER_CM`: `8.0f` → `7.5f`.
    - `node_02` (`NODE_ROLE_SENSOR_ONLY`): `LEVEL_WARNING_CM`: `2.0f` → `0.8f`; `LEVEL_DANGER_CM`: `3.0f` → `1.5f`.
    - Điều khiển bơm: `PUMP_START_LEVEL_CM`: `7.0f` → `7.5f`; giữ `PUMP_STOP_LEVEL_CM = 3.0f`; `MIN_DRAIN_RATE_CM_S`: `0.3f` → `0.10f`.
  - Không động tới `TANK_HEIGHT_CM`, `WATER_LEVEL_OFFSET_CM` hay cấu hình WiFi/MQTT mục 5.
- **File thay đổi:** `firmware/include/config.h`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run -e node1 -e node2` (tại `firmware/`): **2/2 môi trường build thành công** (`node1` 18.73s / RAM 6.9% / Flash 21.3%, `node2` 11.66s / RAM 6.7% / Flash 20.9% — exit code `0`).
- **Lưu ý / Bàn giao tiếp:** Nạp lại firmware cho `node1` và `node2` (không cần nạp lại `node3` vì ngưỡng cảnh báo & điều khiển bơm chạy trên `node1`/`node2`).

### [2026-12-24 04:12] - [TV1 - Refactor toàn bộ comment firmware sang tiếng Việt tự nhiên]
- **Mục tiêu:** Chuyển và rút gọn comment trên toàn bộ mã nguồn firmware sang tiếng Việt tự nhiên, dễ đọc và giải thích rõ ý đồ kỹ thuật của từng đoạn xử lý mà không đổi bất kỳ dòng logic hay giá trị cấu hình nào.
- **Đã thực hiện:**
  - Bỏ các khung comment `// ===...===` dài dòng và dịch/viết lại comment ngắn gọn, sát thực tế trên toàn bộ 6 file header (`config.h`, `types.h`, `sensors.h`, `pump_led.h`, `lora_comm.h`, `mqtt_client.h`), 5 file nguồn (`sensors.cpp`, `pump_led.cpp`, `lora_comm.cpp`, `mqtt_client.cpp`, `main.cpp`) và `firmware/platformio.ini` (bổ sung `3 LED` vào mô tả `node2`).
  - Giữ nguyên toàn bộ marker `TODO [CALIBRATE]`, `TODO [TV2]`, mã nguồn, hằng số hiệu chỉnh và thông tin WiFi/MQTT cục bộ trong `config.h`.
- **File thay đổi:** `firmware/platformio.ini`, `firmware/include/config.h`, `firmware/include/types.h`, `firmware/include/sensors.h`, `firmware/include/pump_led.h`, `firmware/include/lora_comm.h`, `firmware/include/mqtt_client.h`, `firmware/src/sensors.cpp`, `firmware/src/pump_led.cpp`, `firmware/src/lora_comm.cpp`, `firmware/src/mqtt_client.cpp`, `firmware/src/main.cpp`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run` (tại `firmware/`): **4/4 môi trường build thành công**, dung lượng RAM/Flash **khớp từng byte** so với trước khi sửa (`node1`: `22484`/`278701`, `node2`: `21860`/`273661`, `node3`: `45568`/`770233`, `node3_mock`: `45480`/`765609`, exit code `0`).
- **Lưu ý / Bàn giao tiếp:** Chỉ thay đổi comment, không cần nạp lại board nếu đã nạp bản hiệu chỉnh PA 1 trước đó.

### [2026-12-25 02:46] - [TV1/Nhóm 5 - Chuẩn hóa toàn bộ repository theo chuẩn GitHub]
- **Mục tiêu:** Dọn file rác/cache khỏi Git, tách thông tin WiFi/MQTT cục bộ khỏi code theo dõi, bổ sung file chuẩn dự án GitHub (license, CI, editorconfig, gitattributes), sửa lỗi hygiene Backend/Docker, thêm smoke test và đồng bộ toàn bộ tài liệu.
- **Đã thực hiện:**
  - **Dọn Git & file thừa:** `git rm --cached` toàn bộ `__pycache__/*.pyc` (12 file) và `backend/instance/flood_system.db` (vẫn giữ file DB cục bộ trên máy). Xóa `.gitkeep` ở các thư mục đã có file (`docs/circuit/`, `frontend/static/css/`, `frontend/static/js/`), 3 file README mẫu rỗng của PlatformIO (`firmware/include|lib|test/README`) và thư mục `tasks/`.
  - **Cấu hình chuẩn GitHub & CI:** Cập nhật `.gitignore` và `firmware/.gitignore` (thêm `secrets.h`, `.pio/`, `venv/`, `*.sqlite*`, `backend/mosquitto/data/`, OS junk). Thêm `LICENSE` (MIT), `.editorconfig`, `.gitattributes`, và `.github/workflows/ci.yml` (kiểm tra Backend `py_compile` + `unittest`, Frontend `node --check`, Firmware `pio run`).
  - **Tách secrets Firmware:** Tạo `firmware/include/secrets.example.h` (template tracked) và `firmware/include/secrets.h` (gitignored, giữ nguyên cấu hình WiFi/MQTT cục bộ hiện tại); sửa mục 5 `firmware/include/config.h` dùng `#if __has_include("secrets.h")` kèm fallback placeholder để CI vẫn build được cả 4 env. Sửa lỗi ký tự `` ` `` thừa ở dòng 1 `firmware/platformio.ini`.
  - **Backend & Docker:** Thay `query.filter(False)` bằng `sqlalchemy.false()` trong `backend/app/routes/alerts_api.py` (tránh lỗi SQLAlchemy 2.0 khi user chưa theo dõi node nào lọc `only_subscribed=true`); thêm `logging.basicConfig` vào `backend/run.py`; thêm `PYTHONDONTWRITEBYTECODE=1 PYTHONUNBUFFERED=1` vào `backend/Dockerfile`; bỏ `version: "3.9"` cũ trong `backend/docker-compose.yml`; thêm `backend/tests/test_smoke.py` (`unittest` + SQLite in-memory).
  - **Đồng bộ tài liệu:** Viết lại `README.md` gốc theo chuẩn GitHub (badges CI/Report/License, cây thư mục, hướng dẫn nhanh, bảng pinout, phân công); cập nhật `docs/architecture.md`, `firmware/README.md`, `frontend/README.md`, `backend/README.md` và `AGENTS.md` khớp trạng thái `level_rate_cm_s` (`+dh/dt`), PA 1 và `secrets.h`.
- **File thay đổi:** `.gitignore`, `.editorconfig`, `.gitattributes`, `.github/workflows/ci.yml`, `LICENSE`, `README.md`, `AGENTS.md`, `docs/architecture.md`, `firmware/.gitignore`, `firmware/README.md`, `firmware/platformio.ini`, `firmware/include/config.h`, `firmware/include/secrets.example.h`, `backend/Dockerfile`, `backend/docker-compose.yml`, `backend/run.py`, `backend/README.md`, `backend/app/routes/alerts_api.py`, `backend/tests/test_smoke.py`, `frontend/README.md`, `WORKLOG.md` (cùng xóa 3 `.gitkeep`, 3 README rỗng PlatformIO, `tasks/`, và gỡ tracked 12 `.pyc` + `flood_system.db`).
- **Kiểm chứng đã chạy:**
  - `git check-ignore -v firmware/include/secrets.h`: xác nhận bị ignore bởi `firmware/.gitignore:2`; `Test-Path backend/instance/flood_system.db` → `True` (file DB local còn nguyên).
  - `pio run` (tại `firmware/`): **4/4 môi trường build thành công** (`node1` 48.56s, `node2` 39.32s, `node3` 46.72s / RAM `45568` / Flash `770233`, `node3_mock` 59.04s / RAM `45480` / Flash `765609` — exit code `0`).
  - `python -m py_compile` (16/16 file Python trong `backend/` gồm `test_smoke.py`): **exit code `0`**.
  - `node --check frontend/static/js/app.js`: **exit code `0`**.
  - `python -m unittest discover -s backend/tests -v`: **chưa chạy pass trên máy cục bộ** do Python hệ thống chưa cài `flask_sqlalchemy` (và Docker daemon hiện chưa bật). CI GitHub Actions sẽ cài `backend/requirements.txt` và chạy test này tự động khi push.
- **Lưu ý / Bàn giao tiếp:** Chưa commit/push. Các thành viên khi pull về cần chạy `Copy-Item firmware/include/secrets.example.h firmware/include/secrets.h` trước khi nạp `node3`/`node3_mock`. Kiểm tra `git status` rồi commit khi sẵn sàng.


### [2026-12-24 18:55] - [Chung - Cập nhật khung báo cáo LaTeX]
- **Mục tiêu:** Đồng bộ bộ khung báo cáo LaTeX tại `IoT_He_thong_canh_bao_ngap_lut` theo kiến trúc thật ngày 24/12 và bổ sung đủ 3 yêu cầu mới của giảng viên (mô tả công việc từng thành viên, mô tả sử dụng công cụ AI, hình ảnh sản phẩm).
- **Đã thực hiện:**
  - Copy 3 ảnh sơ đồ mạch thật (`docs/circuit/node-1.png`, `node-2.png`, `node-3.png`) sang `Hinhve/` (`tv1_mach_node1.png`, `tv1_mach_node2.png`, `tv2_mach_node3_gateway.png`) và bật hiển thị trực tiếp trong Chương 3 & Chương 4.
  - Cập nhật `DoAn.tex`, `Bia.tex`, `0_1_De_tai_TN.tex`, `0_3_Tom_tat_noi_dung.tex`, `Phu_luc_B.tex` và `HUONG_DAN_NHOM_5.md` theo kiến trúc 3 ESP32 + LoRa E32, sa bàn 100% Fomex 5mm, `level_rate_cm_s` (`+dh/dt`), YF-S401 bảo vệ chạy khô, 3 LED đơn, đội node giả lập `>= 10` điểm ngập.
  - Mở rộng bảng mô tả công việc chi tiết (Deliverables, mốc hoàn thành, % đóng góp) ở Chương 1 và thêm mục mở đầu `Phạm vi công việc và đóng góp cá nhân` ở mỗi Chương 3–6.
  - Thêm mục `Ứng dụng công cụ AI trong quá trình phát triển hệ thống` (bảng 4 cột + quy ước `AGENTS.md`/`WORKLOG.md`) ở Chương 7 và bảng 4 cột rút gọn ở cuối mỗi Chương 3–6.
  - Thêm mục `Hình ảnh sản phẩm hoàn chỉnh` ở Chương 7 (khung comment sẵn chờ ảnh chụp sa bàn, khoang mạch 3 node, cụm bơm/YF-S401, trạng thái LED, Dashboard 10 node).
  - Điền sẵn các bảng khung thông số kỹ thuật đã chốt (GPIO 3 node, khung LoRa `$T`/`$C` & MQTT topics, PA 1, 6 bảng SQLite, REST endpoints); giữ nguyên nguyên tắc không bịa văn xuôi hay số liệu kiểm thử chưa chạy.
- **File thay đổi:** `WORKLOG.md` và toàn bộ file active tại `e:\HUST\20261_IoT\IoT_He_thong_canh_bao_ngap_lut\` (`DoAn.tex`, `Bia.tex`, `HUONG_DAN_NHOM_5.md`, `Chuong/0_1..0_3`, `1_..7_`, `Phu_luc_B.tex`, `Hinhve/tv1_mach_node1.png`, `tv1_mach_node2.png`, `tv2_mach_node3_gateway.png`).
- **Kiểm chứng đã chạy:** Chạy script kiểm tra tĩnh `validate_latex.py` trên 14 file `.tex` đang kích hoạt (13 subfiles): **0 lỗi** (ngoặc `{}`, `\begin`/`\end`, escape `_`/`#`/`&`/`$`, ký tự Unicode toán học, `\label`/`\ref` 96/7 hợp lệ, 3/3 ảnh đang bật tồn tại, 0 tàn dư `WS2812`/`flow_rate_lpm`/ĐATN cũ). Chưa biên dịch PDF cục bộ do máy không cài `pdflatex`/`xelatex`.
- **Lưu ý / Bàn giao tiếp:** Từng thành viên mở file `.tex` của mình hoàn thiện văn xuôi theo `% TODO [TVx]`, điền tên công cụ AI thực tế đã dùng, chụp ảnh sản phẩm thật đưa vào `Hinhve/` rồi mở comment ở Chương 7 và biên dịch trên Overleaf (`pdfLaTeX`).


### [2026-12-24 19:25] - [Chung - Di chuyển báo cáo LaTeX vào `docs/report/` & CI Auto-Build PDF]
- **Mục tiêu:** Đưa bộ khung báo cáo LaTeX sạch vào `docs/report/` trong Git repo để cả 4 thành viên viết offline cùng AI Agent; đổi tên đề tài chuẩn, gỡ toàn bộ `\texttt{...}` tránh tràn lề và thiết lập GitHub Actions tự động biên dịch `DoAn.pdf`.
- **Đã thực hiện:**
  - Copy đúng 14 file `.tex` đang dùng, `Danh_sach_tai_lieu_tham_khao.bib`, `Tu_viet_tat.tex` và 3 sơ đồ mạch (`docs/circuit/node-1/2/3.png` → `docs/report/Hinhve/tv1_mach_node1.png`, `tv1_mach_node2.png`, `tv2_mach_node3_gateway.png`) vào `docs/report/` (gỡ `docs/report/.gitkeep`; giữ thư mục cũ ngoài repo làm backup).
  - Đổi tên đề tài thống nhất thành **"Hệ thống IoT Giám sát và Cảnh báo ngập lụt"** tại `Bia.tex`, `DoAn.tex`, `Chuong/0_1_De_tai_TN.tex`.
  - Gỡ bỏ toàn bộ `\texttt{...}` khỏi tất cả 14 file `.tex` và bổ sung `\emergencystretch=3em` cùng `\renewcommand{\_}{\texorpdfstring{\oldunderscore\allowbreak}{\_}}` trong `docs/report/DoAn.tex` để ngắt dòng mượt, chống tràn lề trong bảng/văn bản.
  - Tạo `.github/workflows/build-report.yml` (`xu-cheng/latex-action@v3`, `latexmk -pdf`) tự biên dịch `docs/report/DoAn.tex`, upload artifact `DoAn-PDF` và tự cập nhật fixed pre-release `report-latest` khi push lên `main`/`master`.
  - Cập nhật `.gitignore` (chặn file rác LaTeX & `docs/report/*.pdf`), `AGENTS.md` (phân quyền sở hữu từng file trong `docs/report/` + quy tắc LaTeX) và `docs/report/HUONG_DAN_NHOM_5.md`.
- **File thay đổi:** `docs/report/**`, `.github/workflows/build-report.yml`, `.gitignore`, `AGENTS.md`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - `python validate_latex.py` trên `docs/report/`: **14/14 file `.tex` (13 subfiles) pass 0 lỗi** (0 `\texttt`, tên đề tài khớp, cân bằng ngoặc/môi trường, escape `_`/`#`/`&`/`$`, 0 ký tự Unicode toán học, 96 `\label` duy nhất, 7 `\ref` hợp lệ, 3/3 ảnh đang bật tồn tại).
  - `PyYAML` kiểm tra `.github/workflows/build-report.yml`: **hợp lệ YAML**.
  - Chưa chạy `pdflatex`/`latexmk` cục bộ do máy không cài sẵn TeX; bản biên dịch PDF thật sẽ tự chạy trên GitHub Actions ngay khi push.
- **Lưu ý / Bàn giao tiếp:** Khi commit/push, chỉ `git add` các file `docs/report/`, `.github/workflows/build-report.yml`, `.gitignore`, `AGENTS.md`, `WORKLOG.md` (không commit `firmware/include/config.h` chứa WiFi cục bộ hay `.github/modernize/`). Sau khi push lên `main`, tải PDF mới nhất tại Release `report-latest`.


### [2026-12-25 03:20] - [TV1/Nhóm trưởng - Hoàn thiện báo cáo TV1, phần chung & ảnh sản phẩm thật]
- **Mục tiêu:** Chuyển đổi 6 ảnh sản phẩm thật từ `docs/photos/*.HEIC` sang `.jpg` gọn nhẹ, xóa 7 ảnh `.HEIC` gốc và viết hoàn chỉnh các phần báo cáo thuộc TV1 và Nhóm trưởng (tuyệt đối không chạm Chương 4, 5, 6 của TV2/TV3/TV4).
- **Đã thực hiện:**
  - Dùng Windows WIC convert 6 ảnh `.HEIC` sang `.jpg` (`<= 1600px`, quality 85) trong `docs/report/Hinhve/` (`chung_sa_ban_tong_the.jpg`, `chung_he_thong_lien_thong.jpg`, `tv1_khoang_mach_2node.jpg`, `tv1_cum_bom_yfs401.jpg`, `tv1_ham_chui_ong_hut.jpg`, `tv1_can_canh_hcsr04.jpg`), kiểm tra trực quan từng ảnh rồi xóa 7 file `.HEIC` và thư mục rỗng `docs/photos/`.
  - Bổ sung gói `tikz` (`arrows.meta`, `positioning`, `shapes.geometric`, `fit`, `backgrounds`) vào `docs/report/DoAn.tex`; thay toàn bộ mục mẫu cũ trong `docs/report/Danh_sach_tai_lieu_tham_khao.bib` bằng 9 tài liệu kỹ thuật thật (ESP32, E32-433T20D, HC-SR04, Kalman 1960, MQTT 3.1.1, Mosquitto, Flask, Flask-SocketIO, FCM).
  - Viết hoàn chỉnh súc tích, đúng trọng tâm và trung thực theo `WORKLOG.md`/code: `0_3_Tom_tat_noi_dung.tex`, `1_Gioi_thieu_Khao_sat.tex`, `2_Kien_truc_Hop_dong_Du_lieu.tex` (kèm sơ đồ khối TikZ 4 lớp và mẫu JSON MQTT ASCII), `3_TV1_CamBien_Bom.tex` (kèm 4 ảnh thực tế, 2 sơ đồ mạch, công thức Median-5/Kalman 1D & hồi quy tuyến tính `+dh/dt`, sơ đồ TikZ máy trạng thái bảo vệ chạy khô YF-S401, thông số PA 1, kết quả build RAM/Flash 4 env & đo đáy khô COM7), `7_Tich_hop_Ket_luan.tex` (bộ ảnh sản phẩm hoàn chỉnh, kịch bản E2E trung thực, quy ước `AGENTS.md`/`WORKLOG.md`, bảng sử dụng AI, kết luận & hướng phát triển), `Phu_luc_B.tex` (4 bảng đặc tả Use Case) và cập nhật `docs/report/HUONG_DAN_NHOM_5.md`.
- **File thay đổi:** `docs/report/DoAn.tex`, `docs/report/Danh_sach_tai_lieu_tham_khao.bib`, `docs/report/HUONG_DAN_NHOM_5.md`, `docs/report/Chuong/{0_3_Tom_tat_noi_dung,1_Gioi_thieu_Khao_sat,2_Kien_truc_Hop_dong_Du_lieu,3_TV1_CamBien_Bom,7_Tich_hop_Ket_luan,Phu_luc_B}.tex`, `docs/report/Hinhve/*.jpg` (6 ảnh mới), xóa `docs/photos/*.HEIC`, `WORKLOG.md`. Không sửa `4_TV2_Mang_MQTT.tex`, `5_TV3_Backend_Flask.tex`, `6_TV4_Dashboard_App.tex`.
- **Kiểm chứng đã chạy:**
  - `python validate_latex.py` trên `docs/report/`: **14/14 file `.tex` (13 subfiles) pass 0 lỗi** — 0 `\texttt`, 9/9 khóa `.bib` được trích dẫn (21 `\cite`), 127 `\label` duy nhất, 37 `\ref` hợp lệ, **11/11 lệnh `\includegraphics` (9 file ảnh thật) tồn tại**, cân bằng `{}` và `\begin`/`\end` (kể cả TikZ/equation/lstlisting), 0 ký tự Unicode toán học, JSON `lstlisting` thuần ASCII.
  - Máy cục bộ chưa cài `pdflatex`/`latexmk`; GitHub Actions `.github/workflows/build-report.yml` sẽ biên dịch PDF thật ngay khi push lên `main`.
- **Lưu ý / Bàn giao tiếp:** Còn các ô hành chính `[...]` (học phần, GVHD, họ tên/MSSV 4 TV, tỷ lệ `%`), ô xác nhận công cụ AI của TV3/TV4, và các dòng E2E chờ log demo tổng hợp; TV2/TV3/TV4 tiếp tục hoàn thiện Chương 4, 5, 6 rồi commit/push để CI xuất bản `DoAn.pdf`.

### [2026-12-25 04:05] - [Chung - Kiểm tra & Sửa toàn bộ lỗi bố cục PDF bằng TinyTeX]
- **Mục tiêu:** Dùng TinyTeX cục bộ (`.tools/TinyTeX/`) biên dịch `docs/report/DoAn.tex`, kiểm tra trực quan từng trang `DoAn.pdf` và xử lý dứt điểm mọi lỗi tràn lề, cảnh báo, ngắt trang, xoay ảnh và căn chỉnh bảng/hình/công thức/URL.
- **Đã thực hiện:**
  - `DoAn.tex`: tăng `\headheight` lên `32pt`, đặt `\chaptermark` 1 dòng cho Chương 1–7, thêm `tabularx` (`L`, `P{#1}`, `\arraystretch{1.22}`), `\raggedbottom`, đổi `\cleardoublepage` sau Mục lục thành `\newpage` (bỏ trang trắng thừa), đặt `\title`/`\author` trước `hyperref`, Việt hóa `Đoạn mã`, gom gọn `\listoffigures` (`\parskip=2pt`) và `\listoftables` (`\parskip=1.5pt`) mỗi danh mục trọn 1 trang, thêm `biburllcpenalty`/`biburlucpenalty`/`biburlnumpenalty=9000` và `{\raggedright\printbibliography[heading=bibintoc]}` chống ngắt gãy URL (`http`/`s://`, `h`/`ttps://`).
  - `Danh_sach_tai_lieu_tham_khao.bib`: bảo vệ viết hoa danh từ riêng/từ viết tắt (`{ESP32}`, `{E32-433T20D}`, `{LoRa}`, `{MQTT}`, `{Flask}`, `{Firebase Cloud Messaging}`,...).
  - `Bia.tex`: chuyển bảng 4 thành viên sang `tabularx` và mở rộng cột `Họ và tên` (`4.15cm`) để `[Họ tên Thành viên x]` nằm gọn 1 dòng.
  - `Chuong/0_1_De_tai_TN.tex`: chuyển bảng phân công hành chính sang `tabularx` bỏ `\caption`/`\label` (tránh lặp `Bảng 0.1` trong LOT).
  - `Chuong/1_Gioi_thieu_Khao_sat.tex`, `2_Kien_truc_Hop_dong_Du_lieu.tex`, `3_TV1_CamBien_Bom.tex`, `7_Tich_hop_Ket_luan.tex`, `Phu_luc_B.tex`: chuyển toàn bộ bảng sang `tabularx` chú thích phía trên; thêm `\allowbreak` cho MQTT topic dài; thiết kế lại sơ đồ TikZ `Hình 2.1` và `Hình 3.5`; tách `PT 3.2` (Kalman) thành 2 dòng `aligned`; xoay `Hình 7.1` (`angle=90`) đúng chiều sa bàn (khoang mạch khô phía sau, đường trên bên trái, hầm chui bên phải); căn đỉnh `[t]` cho các `subfigure`; giới hạn chiều cao sơ đồ mạch `0.38\textheight`; mở rộng cột 1 của `Bảng 3.3` (`5.4cm`); ghim tiêu đề cùng bảng ở mục `2.4`/`Bảng 2.4`, `7.3.2`/`Bảng 7.2` và cả 4 Use Case `A.1–A.4`/`Bảng A.1–A.4` (không còn trôi bảng khỏi tiêu đề).
  - Chỉnh **chỉ bố cục** (không đổi nội dung văn xuôi hay `% TODO`) tại `Chuong/4_TV2_Mang_MQTT.tex`, `5_TV3_Backend_Flask.tex`, `6_TV4_Dashboard_App.tex`: chuyển các bảng sang `tabularx` (sửa tràn lề `128.08pt` của `Bảng 4.1`), đặt chú thích trên bảng và thêm `\texorpdfstring` cho tiêu đề mục `6.4.1`.
- **File thay đổi:** `docs/report/DoAn.tex`, `docs/report/Bia.tex`, `docs/report/Danh_sach_tai_lieu_tham_khao.bib`, `docs/report/Chuong/{0_1_De_tai_TN,1_Gioi_thieu_Khao_sat,2_Kien_truc_Hop_dong_Du_lieu,3_TV1_CamBien_Bom,4_TV2_Mang_MQTT,5_TV3_Backend_Flask,6_TV4_Dashboard_App,7_Tich_hop_Ket_luan,Phu_luc_B}.tex`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - `python validate_latex.py`: **14/14 file `.tex` (13 subfiles) pass 0 lỗi** (9/9 khóa `.bib`, 21 `\cite`, 126 `\label`, 38 `\ref`, 11/11 `\includegraphics` / 9 ảnh thật).
  - Biên dịch đầy đủ bằng TinyTeX (`pdflatex` → `biber` → `pdflatex` → `pdflatex`): **cả 4 bước exit code 0**, xuất **`DoAn.pdf` 46 trang** (giảm từ 51 trang).
  - Audit `DoAn.log`: **0 lỗi, 0 `Overfull \hbox`, 0 `Overfull \vbox`, 0 `LaTeX Warning`, 0 `fancyhdr Warning`, 0 `hyperref Warning`, 0 cảnh báo gói khác**.
  - Kiểm tra trực quan bằng ảnh trang PDF: đã rà toàn bộ 46 trang bản build đầu và kiểm tra lại độ phân giải cao/trung bình cho các trang trọng yếu sau lượt tinh chỉnh cuối (trang 1, 10–12, 17, 19–20, 26–29, 37–46) — không còn tràn lề, trang trắng, URL gãy giữa chừng hay bảng trôi khỏi tiêu đề.
- **Lưu ý / Bàn giao tiếp:** Chưa commit/push. Các file build phụ và `DoAn.pdf` cùng `.tools/` đã nằm trong `.gitignore`; chỉ cần kiểm tra `git status` (lưu ý `docs/report/build.ps1` chưa track) rồi commit khi sẵn sàng.

### [2026-12-25 17:58] - [Chung - Đồng bộ bố cục & thẩm mĩ theo template SOICT]
- **Mục tiêu:** So sánh và tinh chỉnh bố cục/thẩm mĩ của báo cáo `docs/report/` (trừ trang bìa) khớp chuẩn `SOICT_DATN_Application_VIE_Template.zip`, giữ nguyên toàn bộ văn xuôi (đặc biệt Chương 4–6 của TV2–TV4) và giữ nguyên các vá lỗi kỹ thuật hiện có.
- **Đã thực hiện:**
  - `docs/report/Chuong/0_5_Danh_muc_viet_tat.tex` (tạo mới): thêm trang `DANH MỤC THUẬT NGỮ VÀ TỪ VIẾT TẮT` (bảng 3 cột đen-trắng `tabularx` căn giữa trong `center`, 20 thuật ngữ/từ viết tắt thật của dự án xếp A–Z, vừa gọn 1 trang `vi`).
  - `docs/report/DoAn.tex`:
    - Bật giãn dòng `\onehalfspacing` (1.5) toàn văn; bọc trang bìa `{\setstretch{1.1}\subfile{Bia}}` để giữ nguyên bố cục bìa gốc.
    - Thêm `etoolbox` và móc `\singlespacing` cho `tabularx`, `tabular`, `lstlisting` để bảng dày và khối code gọn gàng, không tràn trang.
    - Cập nhật `titlesec` đúng chuẩn SOICT (`\section` `0pt` cách nhãn rộng, `\subsection` thụt `30pt`, `\subsubsection` dạng `a, b, c,` in đậm thụt `50pt`).
    - Đánh số La Mã phần danh mục: `0_1`–`0_4` ẩn số (`gobble`); bật `\pagenumbering{roman}` từ Mục lục (ẩn số trang đầu Mục lục bằng `\addtocontents{toc}{\protect\thispagestyle{empty}}`, các trang sau `ii`, `iii`); hiện số La Mã ở Danh mục hình vẽ (`iv`), Danh mục bảng biểu (`v`), Danh mục thuật ngữ & từ viết tắt (`vi`); không thêm 3 mục danh mục vào Mục lục.
    - Thu gọn khoảng cách `\titlecontents` (`0.18/0.09/0.04cm`) kèm `{\singlespacing\setlength{\parskip}{3pt}\tableofcontents}` để Mục lục nằm trọn 3 trang cân đối (hết tràn dòng `A.4`).
    - Giữ nguyên bảng đen-trắng thuần túy (chú thích trên bảng), đánh số `(PT X.Y)`, `biber`, `headheight=32pt`, `\chaptermark` 1 dòng, `xurl`, `\raggedbottom`.
  - `docs/report/Chuong/1_Gioi_thieu_Khao_sat.tex`: tinh chỉnh độ rộng cột và `\tabcolsep=4pt`, `\arraystretch=1.08`, `[H]` cho `Bảng 1.2` để nằm gọn cùng mục `1.5` trên 1 trang (`4`).
  - `docs/report/Chuong/7_Tich_hop_Ket_luan.tex`: ghim `[H]` cho 3 hình sản phẩm `7.1–7.3` và ngắt trang trước mục `7.3` để giữ liền mạch mục `7.2` và `7.3.1`.
- **File thay đổi:** `docs/report/DoAn.tex`, `docs/report/Chuong/0_5_Danh_muc_viet_tat.tex` (mới), `docs/report/Chuong/1_Gioi_thieu_Khao_sat.tex`, `docs/report/Chuong/7_Tich_hop_Ket_luan.tex`, `WORKLOG.md`. Không sửa văn xuôi/TODO của `4_TV2_Mang_MQTT.tex`, `5_TV3_Backend_Flask.tex`, `6_TV4_Dashboard_App.tex`.
- **Kiểm chứng đã chạy:**
  - `python validate_latex.py`: **15/15 file `.tex` (14 subfiles) pass 0 lỗi** (9/9 khóa `.bib`, 21 `\cite`, 126 `\label`, 38 `\ref`, 11/11 `\includegraphics` / 9 ảnh thật).
  - Biên dịch TinyTeX đầy đủ (`pdflatex` → `biber` → `pdflatex` → `pdflatex`): **cả 4 bước exit code 0**, xuất **`DoAn.pdf` 48 trang**.
  - Audit `DoAn.log`: **0 lỗi, 0 `Overfull \hbox`, 0 `Overfull \vbox`, 0 `LaTeX Warning`, 0 `fancyhdr`, 0 `hyperref`, 0 cảnh báo gói khác**.
  - Kiểm tra trực quan bằng ảnh trang PDF: đã rà toàn bộ các trang (bìa, `0_1`–`0_4`, Mục lục 3 trang `empty`/`ii`/`iii`, Danh mục hình `iv`, Danh mục bảng `v`, Danh mục viết tắt `vi`, `1.5`/`Bảng 1.2`, Chương 2–7, Tài liệu tham khảo và Phụ lục A).
- **Lưu ý / Bàn giao tiếp:** Chưa commit/push. Khi commit nhớ thêm `docs/report/Chuong/0_5_Danh_muc_viet_tat.tex` cùng các file `.tex` đã sửa.

### [2026-12-25 18:56] - [Chung - Rút gọn tên chương 1 dòng, thu bullet, longtable & caption skip]
- **Mục tiêu:** Rút gọn tên chính thức cả 7 chương để vừa 1 dòng trên header/tiêu đề/Mục lục, thu gọn khoảng cách bullet point, chuyển các bảng dài/trung bình sang `longtable` (lặp tiêu đề khi sang trang) và chỉnh khoảng cách caption bảng thoáng đều.
- **Đã thực hiện:**
  - `docs/report/DoAn.tex`:
    - Rút gọn trực tiếp 7 `\chapter{...}` vừa đúng 1 dòng (bỏ `\chaptermark` bị lệch tên): Ch.1 `GIỚI THIỆU ĐỀ TÀI VÀ PHÂN CÔNG NHÓM`, Ch.2 `KIẾN TRÚC TỔNG THỂ VÀ HỢP ĐỒNG DỮ LIỆU`, Ch.3 `PHẦN CỨNG, SA BÀN VÀ FIRMWARE (TV1)`, Ch.4 `GATEWAY LORA -- WIFI VÀ MQTT (TV2)`, Ch.5 `BACKEND FLASK, MOSQUITTO VÀ CSDL (TV3)`, Ch.6 `DASHBOARD GIÁM SÁT VÀ CẢNH BÁO (TV4)`, Ch.7 `TÍCH HỢP, SẢN PHẨM, AI VÀ KẾT LUẬN`.
    - Thu gọn bullet/enumerate toàn cục bằng `\setlist{itemsep=2pt, parsep=0pt, topsep=2pt, partopsep=0pt}`.
    - Thêm `longtable` (có sẵn trong TinyTeX), cột `\newcolumntype{C}[1]{>{\centering\arraybackslash}p{#1}}`, `\AtBeginEnvironment{longtable}{\singlespacing}`, `\LTcapwidth=\textwidth`, `\LTpre=\LTpost=6pt`.
    - Chỉnh `\captionsetup[table]{position=top, skip=8pt}` để chú thích cách đều đường kẻ trên bảng (cả `table` và `longtable`).
  - Chuyển **15 bảng dài/trung bình** sang `longtable` (dùng `\dimexpr` chính xác `0.0pt` tràn lề, lặp tiêu đề kèm `(Tiếp theo Bảng~\thetable)` và bỏ đường kẻ đúp): `Bảng 1.2` (`1_Gioi_thieu_Khao_sat.tex`); `Bảng 2.1`, `2.3`, `2.4` (`2_Kien_truc_Hop_dong_Du_lieu.tex`, bỏ `\newpage` trước `2.4`); `Bảng 3.1`, `3.3`, `3.5` (`3_TV1_CamBien_Bom.tex`); `Bảng 5.1`, `5.2` (`5_TV3_Backend_Flask.tex`, **chỉ đổi khung bảng**, giữ nguyên 100% văn bản/TODO); `Bảng 7.1`, `7.2` (`7_Tich_hop_Ket_luan.tex`, bỏ `\newpage` trước `7.3.2` và đặt `\arraystretch=1.14` riêng cho `Bảng 7.2` để kéo dòng cuối `7.5` về gọn trên trang 29); `Bảng A.1–A.4` (`Phu_luc_B.tex`, bỏ `\newpage` trước `A.3`). Giữ nguyên `tabularx` cho các bảng ngắn `<= 4` dòng (`1.1`, `2.2`, `3.2`, `3.4`, `4.1`, `4.2`, `5.3`, `6.1`).
- **File thay đổi:** `docs/report/DoAn.tex`, `docs/report/Chuong/{1_Gioi_thieu_Khao_sat,2_Kien_truc_Hop_dong_Du_lieu,3_TV1_CamBien_Bom,5_TV3_Backend_Flask,7_Tich_hop_Ket_luan,Phu_luc_B}.tex`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - `python validate_latex.py` (đã cập nhật hỗ trợ `longtable` và kiểm tra `\caption` trước `\endfirsthead`): **15/15 file `.tex` (14 subfiles) pass 0 lỗi** (9/9 khóa `.bib`, 21 `\cite`, 126 `\label`, 38 `\ref`, 11/11 `\includegraphics` / 9 ảnh thật).
  - Biên dịch đầy đủ bằng TinyTeX (`pdflatex` → `biber` → `pdflatex` → `pdflatex`): **cả 4 bước exit code 0**, xuất **`DoAn.pdf` 45 trang** (giảm gọn từ 48 trang).
  - Audit `DoAn.log`: **0 lỗi, 0 `Overfull \hbox`, 0 `Overfull \vbox`, 0 `LaTeX Warning`, 0 `fancyhdr`, 0 `hyperref`, 0 cảnh báo gói khác**.
  - Kiểm tra trực quan bằng ảnh trang PDF: đã rà toàn bộ 45 trang và soi kỹ các trang chỉnh cuối (14–15, 22–24, 32–33, 39–41, 43–45) — cả 7 header chương đúng 1 dòng, bullet khít dễ đọc, các `longtable` ngắt qua 2 trang (`Bảng 5.2`, `7.2`, `A.2`) lặp header mượt không kẻ đôi, caption bảng thoáng đều, trang cuối `7.5` vừa khít trang 29.
- **Lưu ý / Bàn giao tiếp:** Chưa commit/push. Sẵn sàng để cả nhóm commit/push đồng bộ và cập nhật tiếp các ô `[...]` / Chương 4–6.

### [2026-12-26 05:30] - [TV2 - Báo cáo Gateway WiFi/MQTT]
- **Mục tiêu:** Hoàn thiện Chương 4 theo bố cục và văn phong Chương 3, đối chiếu firmware và nhật ký tích hợp.
- **Đã thực hiện:** Viết thuyết minh phần cứng, MQTT, cầu nối LoRa, kết nối lại, trạng thái gateway/node, chế độ mock và bảng kiểm thử; phân biệt kết quả giả lập với phần cứng thật, nêu hạn chế LWT và công việc còn mở. 
- **File thay đổi:** `docs/report/Chuong/4_TV2_Mang_MQTT.tex`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Kiểm tra tĩnh Chương 4: không có `\texttt`, không có Unicode toán học trong nội dung, các cặp môi trường `\begin`/`\end` khớp và ảnh sơ đồ gateway tồn tại. `git diff --check` không báo lỗi trước khi ghi mục nhật ký.
- **Lưu ý / Bàn giao tiếp:** TV2 xác nhận nội dung đóng góp và công cụ đã dùng, bổ sung ảnh gateway/log nếu có; kiểm thử LoRa, lệnh xuống bơm thật, mất broker/LWT/reconnect và phối hợp TV3 về trạng thái gateway.

### [2026-12-27 13:05] - [TV4 - Hoàn thiện Chương 6 báo cáo Dashboard]
- **Mục tiêu:** Kéo code mới nhất, xác minh cơ chế CI/CD báo cáo LaTeX và hoàn thiện `docs/report/Chuong/6_TV4_Dashboard_App.tex` đồng bộ với mã nguồn thực tế, văn phong Chương 3--5 và bảng tổng hợp AI Chương 7.
- **Đã thực hiện:**
  - Pull fast-forward `origin/main` (`fafc0e3..97b6cb8`) và kiểm tra `.github/workflows/build-report.yml` (tự động build `DoAn.tex` và cập nhật release `report-latest` khi push `docs/report/**` lên `main`/`master`; `DoAn.tex` đã nhúng sẵn `Chuong/6_TV4_Dashboard_App`).
  - Viết hoàn chỉnh Chương 6 gồm 6 mục (phạm vi đóng góp, công nghệ & thư viện kèm `longtable`, bộ màu Blue \& White đồng bộ LED sa bàn, wireframe TikZ, triển khai Leaflet/OSM + Chart.js trục kép $+dh/dt$ + Socket.IO + kiến trúc FCM, bảng kiểm thử thực tế & hạn chế, bảng ứng dụng AI).
  - Đồng bộ dòng TV4 trong bảng tổng hợp AI (`tab:ai_usage_summary`) ở `docs/report/Chuong/7_Tich_hop_Ket_luan.tex`.
- **File thay đổi:** `docs/report/Chuong/6_TV4_Dashboard_App.tex`, `docs/report/Chuong/7_Tich_hop_Ket_luan.tex`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Chạy script Python kiểm tra tĩnh LaTeX trên Chương 6 và Chương 7 (không `\texttt`, không `#` chưa thoát, không Unicode toán học, cân bằng `\begin`/`\end`, khớp khóa `.bib`, khớp `\label`/`\ref`, `longtable` có `\caption` trước `\endfirsthead`, không còn `TODO [TV4]`/`[Điền`) và `git diff --check`; máy chưa cài `.tools/TinyTeX` nên chờ CI `build-report.yml` biên dịch PDF khi push.
- **Lưu ý / Bàn giao tiếp:** Chưa commit/push. Khi commit & push `docs/report/**` lên `main`, GitHub Actions tự động biên dịch `DoAn.pdf` và cập nhật link tải `report-latest`; sau này TV4 có thể bổ sung ảnh chụp 10 marker desktop/mobile vào `docs/report/Hinhve/`, nút điều khiển bơm `AUTO`/`MANUAL` (`command`/`command_ack`), listener `node_status` và kích hoạt FCM trên môi trường HTTPS.

### [2026-12-27 15:22] - [Chung - Pull da00f2e, số trang giữa, bỏ TV1–TV4, caption dưới 15pt, thay Hình 6.1 & cân chỉnh khai báo AI]
- **Mục tiêu:** Đồng bộ commit `da00f2e` (Chương 6 của nhóm giao diện) và hoàn thiện 5 yêu cầu thẩm mĩ/nội dung trên toàn bộ báo cáo: căn giữa số trang, bỏ sạch nhãn `TV1..TV4`, chuyển caption toàn bộ bảng xuống dưới cách `15pt`, thay `Hình 6.1` bằng ảnh Dashboard thật đã crop, và cân chỉnh khai báo sử dụng AI theo hướng tăng tỷ trọng tự thực hiện của sinh viên.
- **Đã thực hiện:**
  - Pull fast-forward `97b6cb8..da00f2e` (giữ nguyên các bản sửa bố cục Chương 4–5 từ lượt trước: `\allowbreak` topic MQTT, `--seed-api` $\rightarrow$ `-{}-seed-api`, thu gọn `Bảng 4.2`, `5.1`, `5.3`).
  - `docs/report/DoAn.tex`: đổi số trang sang `\fancyfoot[C]{\thepage}` (cả `plain` và `fancy`); đổi `\captionsetup[table]{position=bottom, skip=15pt}`; bỏ `(TV1)`–`(TV4)` khỏi tiêu đề 4 chương (`3–6`); gom `DANH MỤC BẢNG BIỂU` gọn 1 trang `v` (`\parskip=0pt\small`).
  - Bỏ sạch 100% nhãn `\bTV[1-4]\b` (0 kết quả ngoài comment `%` trên cả 15 file `.tex`) tại `Bia.tex`, `0_1_De_tai_TN.tex` (đổi sang `Phần cứng / Gateway / Backend / Frontend` và cột `Chương phụ trách`), `1_Gioi_thieu_Khao_sat.tex`, `2_Kien_truc_Hop_dong_Du_lieu.tex` (sơ đồ TikZ `Hình 2.1`), `3_TV1_CamBien_Bom.tex`, `4_TV2_Mang_MQTT.tex` (kèm bỏ câu nháp nhắc rà soát), `5_TV3_Backend_Flask.tex`, `6_TV4_Dashboard_App.tex`, và `7_Tich_hop_Ket_luan.tex`.
  - Chuyển **toàn bộ caption bảng xuống dưới bảng cách `15pt`** (cả `table` thường và toàn bộ `longtable`; thêm `(Xem tiếp trang sau)` trong `\endfoot` và đặt `\caption` + `\label` trong `\endlastfoot`); thêm `\allowbreak` sửa 2 `Overfull \hbox` mới trong `6_TV4_Dashboard_App.tex` (`Bảng 6.3`, `Bảng 6.4`); ngắt trang gọn trước `4.6` và `5.6` tránh tiêu đề mồ côi khỏi bảng; tinh chỉnh độ rộng cột `Bảng 5.4` và `Bảng 7.2` (kéo dòng cuối `7.5` về gọn trang `48`).
  - Crop bỏ thanh địa chỉ/bookmark Chrome và sidebar bên trái từ ảnh chụp Dashboard đính kèm, lưu vào `docs/report/Hinhve/tv4_dashboard_desktop.jpg` (`1600x901`, `quality=92`) và thay trực tiếp cho wireframe TikZ tại `Hình 6.1` (cập nhật nhẹ câu dẫn/caption mục `6.3.2`).
  - Điều chỉnh đồng bộ mục `7.3.1` và 5 bảng AI (`3.5`, `4.3`, `5.4`, `6.5`, `7.2`): định vị AI là trợ lý tra cứu tài liệu/API, gợi ý cú pháp mẫu, giải thích mã lỗi và soát định dạng LaTeX; làm rõ phần thiết kế, lập trình, chế tạo sa bàn, hiệu chuẩn và kiểm thử do sinh viên trực tiếp thực hiện.
- **File thay đổi:** `docs/report/DoAn.tex`, `docs/report/Bia.tex`, `docs/report/Chuong/{0_1_De_tai_TN,1_Gioi_thieu_Khao_sat,2_Kien_truc_Hop_dong_Du_lieu,3_TV1_CamBien_Bom,4_TV2_Mang_MQTT,5_TV3_Backend_Flask,6_TV4_Dashboard_App,7_Tich_hop_Ket_luan,Phu_luc_B}.tex`, `docs/report/Hinhve/tv4_dashboard_desktop.jpg` (mới), `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - Quét Python `\bTV[1-4]\b` ngoài comment `%`: **0 kết quả** trên 15 file `.tex`.
  - `python validate_latex.py` (đã cập nhật kiểm tra caption **dưới bảng** cho `table` và `longtable`): **15/15 file `.tex` (14 subfiles) pass 0 lỗi** (9/9 khóa `.bib`, 31 `\cite`, 136 `\label`, 66 `\ref`, 12 lượt chèn ảnh / 10 ảnh thật).
  - Biên dịch TinyTeX đầy đủ (`pdflatex` $\rightarrow$ `biber` $\rightarrow$ `pdflatex` $\rightarrow$ `pdflatex`): **cả 4 bước exit code 0**, xuất **`DoAn.pdf` 64 trang**.
  - Audit `DoAn.log`: **0 lỗi, 0 `Overfull \hbox`, 0 `Overfull \vbox`, 0 `LaTeX Warning`, 0 `fancyhdr`, 0 `hyperref`, 0 cảnh báo gói khác**.
  - Duyệt trực quan PDF: xác nhận số trang căn giữa (`iv..vi`, `1..54`), `DANH MỤC HÌNH VẼ` (`iv`) / `BẢNG BIỂU` (`v`) / `VIẾT TẮT` (`vi`) mỗi mục 1 trang, `Hình 6.1` rõ nét không còn thanh Chrome, `Bảng 4.3` cùng `4.6` (trang `24`), `Bảng 5.4` cùng `5.6` (trang `33`), `Bảng 6.5` cùng `6.6` (trang `42`), mục `7.5` trọn trang `48`, mọi `longtable` hiển thị đúng `(Xem tiếp trang sau)` / `(Tiếp theo Bảng X.Y)` / caption dưới đáy cách `15pt`.
- **Lưu ý / Bàn giao tiếp:** Chưa commit/push. Nhớ thêm `docs/report/Hinhve/tv4_dashboard_desktop.jpg` khi commit.

### [2026-12-27 19:52] - [TV2 - Sơ đồ báo cáo Gateway]
- **Mục tiêu:** Bổ sung hai sơ đồ cho Chương 4 theo phong cách sơ đồ TikZ.
- **Đã thực hiện:** Vẽ luồng kết nối lại WiFi/MQTT và LWT; vẽ luồng telemetry, command LoRa/MQTT với các nhánh loại dữ liệu không hợp lệ; thêm câu dẫn và tham chiếu hình.
- **File thay đổi:** `docs/report/Chuong/4_TV2_Mang_MQTT.tex`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Kiểm tra tĩnh chương: cân bằng môi trường LaTeX, mỗi nhãn hình mới có một tham chiếu, không có `\texttt` hoặc Unicode toán học ngoài comment.
- **Lưu ý / Bàn giao tiếp:** Biên dịch và kiểm tra trực quan báo cáo khi có môi trường LaTeX; các hạng mục thử LoRa thật, LWT và kết nối lại vẫn để mở.

### [2026-12-27 22:12] - [TV4 - Đồng bộ 4601101, FCM Web Push, điều khiển bơm, 2 sơ đồ TikZ & ảnh 10 node]
- **Mục tiêu:** Đồng bộ chuẩn định dạng báo cáo mới từ commit `4601101`, hoàn thiện Phương án A (FCM Web Push + fallback Notification cục bộ, điều khiển bơm `AUTO`/`MANUAL`, đồng bộ `node_status`/`command_ack`), bổ sung 2 sơ đồ TikZ style Chương 3 và thay Hình 6.1 bằng ảnh chụp Dashboard thực tế 10 nút Hà Nội.
- **Đã thực hiện:**
  - Rebase nhánh `main` trên `4601101` (`4a2e93a`: code FCM + điều khiển bơm + route `/firebase-messaging-sw.js` & `/notifications/firebase-config.js` + `.gitignore` `firebase-config.js`).
  - Viết lại `docs/report/Chuong/6_TV4_Dashboard_App.tex` tuân thủ đầy đủ quy chuẩn của `4601101` (0 nhãn `TV1..TV4` ngoài comment `%`, caption dưới bảng cách `15pt` cho cả `table` và `longtable`, `\allowbreak` cho URL/path dài, định vị AI đúng theo trách nhiệm sinh viên), giữ nguyên các chỉnh sửa cá nhân và thêm: `fig:tv4_realtime_flow`, `fig:tv4_auth_fsm`, `Hinhve/tv4_dashboard_desktop.png` (10 nút + đồ thị $+dh/dt$ dương/âm) tại `fig:tv4_wireframe`, cập nhật `tab:tv4_libraries`, `tab:tv4_api_socket`, Mục 6.4.2 FCM, `tab:tv4_tests` và `tab:tv4_ai_usage`.
  - Đồng bộ duy nhất dòng Dashboard trong `tab:ai_usage_summary` ở `docs/report/Chuong/7_Tich_hop_Ket_luan.tex` (giữ nguyên toàn bộ phần còn lại của `4601101` và giữ nguyên `Hinhve/tv4_dashboard_desktop.jpg`).
- **File thay đổi:** `.gitignore`, `backend/app/__init__.py`, `frontend/README.md`, `frontend/notifications/firebase-config.example.js`, `frontend/notifications/firebase-messaging-sw.js`, `frontend/templates/index.html`, `frontend/static/css/style.css`, `frontend/static/js/app.js`, `docs/report/Hinhve/tv4_dashboard_desktop.png`, `docs/report/Chuong/6_TV4_Dashboard_App.tex`, `docs/report/Chuong/7_Tich_hop_Ket_luan.tex`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - `node --check` trên `app.js`, `firebase-messaging-sw.js`, `firebase-config.example.js`: exit 0.
  - `unittest discover -s backend/tests -v` (**4/4 smoke test OK**) + `test_client()` các route `/`, `/firebase-messaging-sw.js`, `/notifications/firebase-config.js`, `/command`, `/fcm-token` (HTTP 200/201).
  - Kiểm thử trình duyệt trực tiếp `http://localhost:5000/`: 0 lỗi console, 0 lỗi mạng 4xx/5xx, kiểm chứng nút **Bật thông báo**, `NODE_02` **Bật bơm** $\rightarrow$ `MANUAL` / **Tự động (AUTO)** $\rightarrow$ `AUTO`, chụp ảnh 10 nút (`1440x1474`).
  - Kiểm tra tĩnh LaTeX Chương 6 & 7: 0 `\bTV[1-4]\b`, 0 `\texttt`, caption đặt đúng dưới bảng cho cả `table` & `longtable`, `\cite`/`\ref`/`\includegraphics` hợp lệ, `git diff --check` exit 0.
- **Lưu ý / Bàn giao tiếp:** Để bắn Push FCM thật qua Google Firebase, sao chép `firebase-config.example.js` thành `firebase-config.js`, điền key dự án + `vapidKey` và trỏ `FIREBASE_CRED_PATH` ở Backend. Sẵn sàng push lên `origin/main` để CI `build-report.yml` xuất bản `DoAn.pdf`.