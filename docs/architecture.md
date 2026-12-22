# Kiến trúc hệ thống

Tài liệu này mô tả kiến trúc mức cao của hệ thống giám sát và cảnh báo ngập lụt. Hợp đồng trường dữ liệu chi tiết nằm tại [data_contract.md](data_contract.md); trạng thái công việc và các quyết định hiện hành nằm tại [WORKLOG.md](../WORKLOG.md).

## 1. Thành phần

```text
+----------------------+      LoRa E32      +----------------------+
| node_01             | <=================> |                      |
| Cảm biến + bơm + LED |                    | gateway_01           |
| TV1                 |                    | LoRa + WiFi + MQTT   |
+----------------------+                    | TV2                  |
                                            +----------+-----------+
+----------------------+      LoRa E32                  |
| node_02             | <=================>              |
| Cảm biến + LED       |                               | MQTT
| TV1                 |                               v
+----------------------+                 +----------------------+
                                         | Eclipse Mosquitto    |
                                         | TCP 1883             |
                                         +----------+-----------+
+----------------------+                            |
| node_03..node_10     | -------- MQTT -------------+
| Simulator trên máy   |                            |
+----------------------+                            v
                                         +----------------------+
                                         | Flask Backend        |
                                         | REST + MQTT + Socket |
                                         | SQLAlchemy           |
                                         +----------+-----------+
                                                    |
                              +---------------------+-------------------+
                              |                                         |
                              v                                         v
                     +-----------------+                         +----------------+
                     | SQLite          |                         | Socket.IO/FCM  |
                     | Node/Telemetry  |                         | Realtime/push  |
                     | Alert/User      |                         +-------+--------+
                     +-----------------+                                 |
                                                                        v
                                                              +----------------+
                                                              | Browser        |
                                                              | Leaflet/Chart  |
                                                              | TV4            |
                                                              +----------------+
```

## 2. Vai trò node

| Thành phần | Vai trò chính | Truyền dữ liệu |
|---|---|---|
| `node_01` | Đo mực nước/lưu lượng, điều khiển bơm, LED cảnh báo | LoRa tới gateway |
| `node_02` | Đo mực nước/lưu lượng, LED cảnh báo | LoRa tới gateway |
| `gateway_01` | Chuyển telemetry LoRa sang MQTT và command MQTT xuống LoRa | MQTT tới broker |
| `node_03..node_10` | Node giả lập cho demo >=10 marker | MQTT trực tiếp |

Node hiện vật trong backend được đánh dấu `is_virtual=false`. Node mô phỏng phải được seed đúng metadata và gửi telemetry/status theo cùng topic với thiết bị thật.

## 3. Luồng telemetry

```text
ESP32 node
  -> đo mực nước, flow và pump state
  -> đóng gói LoRa
  -> gateway nhận
  -> publish flood_system/nodes/<node_id>/telemetry
  -> Mosquitto
  -> Flask MqttManager._on_message
  -> telemetry_service.process_telemetry
  -> cập nhật Node
  -> ghi TelemetryLog
  -> ghi AlertLog nếu có chuyển trạng thái
  -> emit Socket.IO
  -> gửi FCM cho subscription phù hợp
```

Telemetry được publish mỗi khoảng 2 giây với QoS 0. Trạng thái online/offline dùng QoS 1 và retained message.

## 4. Luồng điều khiển bơm

```text
Dashboard
  -> POST /api/nodes/<node_id>/command
  -> Flask kiểm tra mode AUTO/MANUAL
  -> publish MQTT /command QoS 1
  -> gateway nhận
  -> parse JSON
  -> đóng gói LoRa
  -> node_01 nhận và điều khiển pump
  -> node phản hồi telemetry mới
```

Payload command:

```json
{"mode":"MANUAL","pump_command":true}
```

## 5. Luồng realtime và push

- REST được frontend dùng để tải dữ liệu ban đầu và lịch sử.
- Socket.IO được frontend dùng để nhận cập nhật tức thời.
- Room `node:<node_id>` giới hạn telemetry/pump update cho client đang xem node.
- `map_node_update` broadcast để cập nhật marker và summary.
- `new_alert` gửi cho room node và broadcast.
- FCM gửi theo `NodeSubscription`; điều kiện alert/pump tách bằng `notify_alert` và `notify_pump`.

## 6. Luồng dữ liệu database

Các nhóm model chính:

```text
User
  1-n NodeSubscription n-1 Node

Node
  1-n TelemetryLog
  1-n AlertLog

FcmToken
  n-1 User (optional)
```

SQLite lưu:

- Trạng thái hiện tại trong `nodes`.
- Chuỗi đo trong `telemetry_logs`.
- Sự kiện cảnh báo/bơm/status trong `alert_logs`.
- Tài khoản và subscription trong `users`/`node_subscriptions`.
- FCM token trong `fcm_tokens`.

## 7. Node thật, node giả lập và nhân bản

Trước đây backend có thể tự nhân bản telemetry từ một node thật sang mọi node có `is_virtual=true`. Cơ chế này đang không còn chạy mặc định:

- `MIRROR_TELEMETRY_TO_VIRTUAL_NODES=false` là giá trị mặc định.
- Khi chạy đội node riêng `node_03..node_10`, mỗi node publish telemetry/status bằng MQTT của chính nó.
- Khi legacy demo được bật bằng biến môi trường `true`, backend mới nhân bản telemetry sang node ảo.

Quy tắc này tránh node ảo đè telemetry của node thật hoặc các node giả lập khác.

## 8. Thứ tự khởi chạy

1. Mosquitto khởi động và lắng nghe cổng 1883.
2. Flask tạo bảng, seed node và kết nối MQTT.
3. Device hoặc simulator publish retained online status.
4. Backend nhận telemetry và cập nhật SQLite.
5. Frontend tải REST rồi mở Socket.IO.
6. Frontend join room khi chọn node.

## 9. Điểm hiện chưa hoàn tất

- Firmware gateway MQTT trong [mqtt_client.cpp](../firmware/src/mqtt_client.cpp) vẫn là TODO TV2.
- Mosquitto demo đang cho phép kết nối anonymous.
- Một số endpoint tạo node và command chưa yêu cầu auth trong implementation hiện tại.
- Frontend đang hỗ trợ trục lưu lượng, nhưng chưa ép trục đủ rõ cho giá trị âm.
- FCM chỉ hoạt động khi có credential Firebase hợp lệ.
