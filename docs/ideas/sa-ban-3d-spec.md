# Thiết kế Chi tiết Sa bàn IoT Cảnh báo Ngập lụt & Hầm chui (Phương án A — 500 × 280 × 160 mm)

> **Tài liệu nguồn cho gia công cơ khí & lắp ráp phần cứng (TV1).**
> Đã đối chiếu đồng bộ với [WORKLOG.md](../../WORKLOG.md), [docs/data_contract.md](../data_contract.md) và [firmware/include/config.h](../../firmware/include/config.h).
> Xem mô hình 3D tương tác và 3 bản vẽ mặt cắt kỹ thuật 2D tại [docs/sa-ban-3d-viewer.html](../sa-ban-3d-viewer.html).

---

## 1. Problem Statement (How Might We)

*Làm thế nào thiết kế một sa bàn mô phỏng ngập hầm chui + đường trên có thành chắn cao đồng đều, kích thước gọn nhẹ nhất có thể, có khoang kỹ thuật khô rộng rãi chứa đủ 4 breadboard 400 lỗ + Relay, tách bơm 365 khỏi cụm vi điều khiển, triệt tiêu hoàn toàn nhiễu chéo giữa 2 cảm biến HC-SR04, kèm bản vẽ mặt cắt & bảng cắt vật liệu chính xác từng milimét để tự cắt tay bằng Fomex 5mm + Mica 3mm?*

### Đối chiếu kiến trúc với `WORKLOG.md` (Khắc phục lỗi bản thảo Gemini web)

Bản thảo Gemini web ban đầu bị đảo vai trò giữa `node_01` và `node_02`, đồng thời đặt breadboard lơ lửng giữa bể nước. Thiết kế chuẩn theo firmware hiện tại của nhóm như sau:

| Node / Thành phần | Vai trò đúng theo `config.h` & `WORKLOG.md` | Vị trí trên sa bàn mới | Linh kiện gắn kèm |
| :--- | :--- | :--- | :--- |
| **`node_01`** (`NODE_ROLE_FULL`) | **Trạm bơm hầm chui** (bên phải sa bàn) | Khoang mạch khô (nửa phải) + tay vươn HC-SR04 tại hầm chui | 2 breadboard 400 lỗ, ESP32, LoRa E32, Relay 5V, cột 3 LED (Đỏ/Vàng/Xanh), HC-SR04 (`GPIO32/34`), YF-S401 (`GPIO26`) + Bơm 365 (đặt ở giá đỡ hông phải) |
| **`node_02`** (`NODE_ROLE_SENSOR_ONLY`) | **Trạm đo đường trên** (bên trái sa bàn) | Khoang mạch khô (nửa trái) + tay vươn HC-SR04 tại đường trên | 2 breadboard 400 lỗ, ESP32, LoRa E32, HC-SR04 (`GPIO32/34`) |
| **`gateway_01`** (`node_03`) | **Gateway LoRa → WiFi/MQTT** | Đặt rời bên ngoài cạnh Laptop/Router | 1 ESP32 + 1 LoRa E32 (cắm nguồn USB Laptop) |

---

## 2. Recommended Direction

Chọn **Phương án A: Khung chính `500 × 280 × 160 mm` + Giá đỡ bơm hông phải `100 × 140 mm`**, gia công tự cắt tay **Fomex 5mm** kết hợp **1 tấm Mica trong suốt 3mm** ở mặt trước:

1. **Thành bao ngoài cao đồng đều `160 mm`:** Đáy tổng `500 × 280 × 5 mm`, 4 mặt quanh cao đồng đều `155 mm` (tổng chiều cao ngoài đúng `160 mm`).
2. **Chia 2 khoang song song theo chiều sâu `Y` (`5 + 3 + 160 + 5 + 102 + 5 = 280 mm`):**
   - **Phía trước (`y: 8..168 mm`, lọt lòng `490 × 160 × 155 mm`):** Kênh nước **1 bể thông hoàn toàn** gồm:
     - **Đường trên (`node_02`):** dài `170 mm`, mặt đường cao `80 mm` so với đáy trong bể (đặt dưới gầm 2 sườn gân chống võng + 1 vách đứng chặn đáy).
     - **Dốc nghiêng hầm chui:** hình chiếu ngang `120 mm`, cao `75 mm` (lên mép dưới mặt đường `5 mm` = tổng `80 mm`), chiều dài mặt dốc `√(120² + 75²) ≈ 141.5 mm` (cắt `145 mm` và vát nhẹ 2 đầu để khít góc `~32°`).
     - **Đáy hầm chui (`node_01`):** dài `200 mm`, cao độ đáy `0 mm`.
   - **Vách ngăn kín nước (`y: 168..173 mm`):** Fomex 5mm dài `490 × 155 mm`, bo keo Silicon Apollo A500 cả hai mặt tiếp xúc với đáy và 2 thành hông.
   - **Phía sau (`y: 173..275 mm`, lọt lòng `490 × 102 × 155 mm`):** Khoang kỹ thuật khô có nắp đậy tháo rời. Mỗi node ghép **2 breadboard 400 lỗ (`82 × 55 mm`) áp sát theo cạnh dài `82 mm`** để cắm ESP32 DevKit V1 vắt ngang giữa 2 breadboard (kích thước mỗi cụm: **`110 × 82 mm`**, cạnh `82 mm` đặt theo chiều sâu `Y` nên còn dư `20 mm` đi dây; cạnh `110 mm` đặt theo chiều dài `X`):
     - Nửa trái (`node_02`): cụm 2 breadboard `110 × 82 mm`.
     - Nửa phải (`node_01`): cụm 2 breadboard `110 × 82 mm` + module Relay 1 kênh `50 × 26 mm` (vẫn dư `~220 mm` chiều dài toàn khoang để bố trí cầu đấu nguồn, diode 1N4007, tụ 470µF và đi dây thoáng). Có thể khoét thêm **2 khe USB (`15 × 12 mm`)** ở thành sau `F2` để cắm thẳng cáp nạp/nguồn vào ESP32.
3. **Kính Mica 3mm mặt trước lắp kiểu "gờ chặn trong":**
   - Không dán Mica ở mặt ngoài (áp lực nước dễ đẩy bung mối keo). Thay vào đó dựng khung đỡ Fomex 5mm ở mặt trước (`y: 0..5 mm`), lồng tấm Mica 3mm (`y: 5..8 mm`) áp phía trong khung, giữ bằng 2 nẹp chặn đứng hai bên và miết kín Silicon A500 ở mặt trong tiếp xúc nước. Càng đổ nhiều nước, áp lực thủy tĩnh càng ép tấm Mica khít vào khung.
4. **Tách Bơm 365 & YF-S401 ra giá đỡ hông phải (`100 × 140 mm`):**
   - Đặt ngoài thành phải (`x: 500..600 mm`), có gờ viền cao `15 mm` hứng nước nếu khớp nối rỉ giọt — **tuyệt đối không chung khoang với ESP32/Relay**.
   - Thành phải khoan 1 lỗ `Ø7 mm` (lắp ống silicon `Ø6×8 mm` có đệm Silicon A500) tại tâm cách đáy trong `15 mm` để bơm 365 hút tự mồi dễ dàng, qua cảm biến lưu lượng YF-S401 rồi xả ra bình chứa ngoài.

---

## 3. Tọa độ Hình học, Chống nhiễu HC-SR04 & Thể tích nước

### 3.1. Hệ quy chiếu chuẩn (`X, Y, Z` tính từ góc ngoài Trước–Trái–Đáy, đơn vị `mm`)

- **Trục `X` (Chiều dài `0..500 mm`):** `0..5` Thành trái | `5..175` Đường trên (`170 mm`) | `175..295` Dốc nghiêng (`120 mm`) | `295..495` Đáy hầm (`200 mm`) | `495..500` Thành phải | `500..600` Giá đỡ bơm ngoài.
- **Trục `Y` (Chiều sâu `0..280 mm`):** `0..5` Khung gờ Mica trước | `5..8` Kính Mica 3mm | `8..168` Kênh nước lọt lòng (`160 mm`) | `168..173` Vách ngăn kín nước (`5 mm`) | `173..275` Khoang mạch khô (`102 mm`) | `275..280` Thành sau (`5 mm`).
- **Trục `Z` (Chiều cao `0..160 mm`):** `0..5` Đáy tổng (`5 mm`) | `5..160` Thân thành bể cao đồng đều (`155 mm`) | `z_inner = Z - 5`: chiều cao tính từ đáy trong hầm chui (`0..155 mm`).

### 3.2. Tính toán chống nhiễu siêu âm HC-SR04

Cả 2 cảm biến gắn trên 2 tay vươn chữ L cố định vào mặt sau vách ngăn (`y = 173 mm`), vươn ra đúng tâm kênh nước (`y = 88 mm`, tức cách thành trước/sau kênh nước `80 mm`), mặt đầu dò hướng thẳng xuống dưới tại độ cao **`z_inner = 200 mm`** (cao hơn mép thành `45 mm`):

| Thông số hình học | `node_02` (Đường trên) | `node_01` (Hầm chui) | Ghi chú kiểm chứng |
| :--- | :--- | :--- | :--- |
| Tâm trục `X` (`x_inner` từ thành trái) | `X = 85 mm` (`x_inner = 80 mm`) | `X = 425 mm` (`x_inner = 420 mm`) | Khoảng cách tâm–tâm = **`340 mm` (`34 cm`)** |
| Khoảng cách tới bề mặt khô (`D_max`) | `200 - 80 = 120 mm` (`12.0 cm`) | `200 - 0 = 200 mm` (`20.0 cm`) | Xa hơn vùng mù `20 mm` của HC-SR04 |
| Khoảng hở tối thiểu khi ngập cực đại (`13 cm` hầm / `5 cm` đường) | `120 - 50 = 70 mm` (`7.0 cm`) | `200 - 130 = 70 mm` (`7.0 cm`) | An toàn tuyệt đối (gấp 3.5× vùng mù `2 cm`) |
| Đường kính vết nón 15° (`2 · D_max · tan(7.5°)`) | `31.6 mm` (với side-lobe 30°: `64.3 mm`) | `52.7 mm` (với side-lobe 30°: `107.2 mm`) | Lọt gọn trong bề rộng kênh `160 mm` (dư `≥ 26 mm` mỗi bên) và cách xa vách/dốc |
| Rủi ro giao thoa chéo giữa 2 cảm biến | Không thể giao thoa | Không thể giao thoa | Cách nhau `340 mm` + thời gian đọc lệch pha |

### 3.3. Thể tích nước tương ứng theo mực nước hầm chui (`h_ham`)

*Tính với bề rộng kênh nước `160 mm` (`16 cm`):*
- **`h_ham = 8.0 cm` (mấp mé mặt đường trên):** chỉ ngập phần hầm (`20 × 16 × 8`) + tam giác dưới dốc (`0.5 × 12 × 8 × 16`) ≈ **`3.33 lít`**.
- **`h_ham = 12.0 cm` (`LEVEL_WARNING_CM`, ngập `4.0 cm` trên đường trên):** `3.33 + (49 × 16 × 4) - (0.5 × ...)` ≈ **`6.47 lít`**.
- **`h_ham = 13.5 cm` (mức demo ngập nặng, vẫn thấp hơn mép thành `2.0 cm`):** ≈ **`7.65 lít`** (dễ bê và dễ xả ra can 10L).

---

## 4. Bảng cắt vật liệu chi tiết từng mm (Cut List & BOM)

### 4.1. Fomex 5mm (Tổng diện tích ~`0.76 m²` → Mua 2 tấm `600 × 900 mm` hoặc 1 tấm `1200 × 800 mm` để dư cắt thử)

| STT | Tên chi tiết | Kích thước cắt (`mm`) | SL | Ghi chú gia công & Vị trí lắp |
| :-: | :--- | :--- | :-: | :--- |
| F1 | **Đáy tổng sa bàn** | `500 × 280` | 1 | Tấm nền phẳng toàn bộ cụm chính |
| F2 | **Thành sau** | `500 × 155` | 1 | Dựng tại `y: 275..280`, mép trên cao đúng `160 mm`. *Tùy chọn: khoét 2 khe `15 × 12 mm` đúng vị trí cổng USB của 2 ESP32 để cắm cáp thẳng từ phía sau* |
| F3 | **Thành trái** | `270 × 155` | 1 | Dựng tại `x: 0..5, y: 5..275` |
| F4 | **Thành phải** | `270 × 155` | 1 | Dựng tại `x: 495..500, y: 5..275`. **Khoan 1 lỗ `Ø7 mm`** tại tâm cách mép trước `83 mm` (`y = 88 mm`), cách mép dưới `15 mm` (`z_inner = 15 mm`) |
| F5 | **Vách ngăn kín nước** | `490 × 155` | 1 | Dựng tại `x: 5..495, y: 168..173`. Khoét 2 rãnh chữ U nông `12 × 6 mm` ở mép trên tại `x = 85 mm` và `x = 425 mm` nếu muốn giấu dây jumper chui qua dưới nắp |
| F6 | **Gờ khung Mica — Thanh đứng trái/phải** | `15 × 155` | 2 | Dán mặt trước (`y: 0..5`) tại hai đầu trái/phải |
| F7 | **Gờ khung Mica — Thanh ngang đáy** | `470 × 15` | 1 | Dán mặt trước (`y: 0..5`) sát đáy, nằm giữa 2 thanh F6 |
| F8 | **Nẹp giữ trong Mica (chống xê dịch)** | `10 × 155` | 2 | Dán mặt trong thành trái/phải ngay sau tấm Mica (`y: 8..13`) để kẹp chặt Mica vào gờ F6 |
| F9 | **Mặt đường trên (`node_02`)** | `170 × 160` | 1 | Lắp ngang tại `x: 5..175, z: 80..85` (mặt trên cao `80 mm` so với đáy trong) |
| F10 | **Vách đứng chặn gầm đường trên** | `160 × 75` | 1 | Đỡ đầu phải đường trên tại `x = 170..175, z: 5..80` |
| F11 | **Sườn gân chống võng dưới đường trên** | `165 × 75` | 2 | Dán dọc gầm đường trên (tại `y = 60 mm` và `y = 115 mm`) chống nổi/lún |
| F12 | **Mặt dốc nghiêng hầm chui** | `145 × 160` | 1 | Lắp nối từ mép đường trên (`x = 175, z = 85`) xuống đáy hầm (`x = 295, z = 5`); mài vát nhẹ ~32° ở 2 cạnh `160 mm` cho khít mép |
| F13 | **Sườn tam giác đỡ dốc** | Tam giác vuông `120 × 75` | 2 | Dán dưới mặt dốc (tại `y = 60 mm` và `y = 115 mm`) tăng cứng |
| F14 | **Nắp khoang mạch khô (tháo rời)** | `500 × 110` | 1 | Đặt phủ trên khoang sau (`y: 170..280`), khoét 2 khe nhỏ `12 × 6 mm` ở mép trước tại `x = 85` & `425` để ôm trụ tay vươn HC-SR04 |
| F15 | **Thanh định vị dưới nắp khoang mạch** | `480 × 10` | 2 | Dán mặt dưới nắp F14 để nắp không bị trượt khỏi thành |
| F16 | **Giá đỡ bơm ngoài — Sàn** | `100 × 140` | 1 | Ghép ngoài thành phải tại `x: 500..600, y: 20..160` |
| F17 | **Giá đỡ bơm ngoài — Gờ chống tràn** | `100 × 15` (×2) + `130 × 15` (×1) | 3 | Dựng viền quanh 3 cạnh ngoài của sàn F16 thành khay hứng nước cao `15 mm` |
| F18 | **Tay vươn HC-SR04 — Trụ đứng** | `105 × 25` | 4 | Dán **chập đôi 2 tấm** cho mỗi trụ (thành dày `10 mm`, rất cứng); dán ốp mặt sau vách ngăn F5 (cao hơn mép thành `45 mm`, tức `z_inner = 200 mm`) tại `x = 85 mm` và `x = 425 mm` |
| F19 | **Tay vươn HC-SR04 — Tay ngang** | `100 × 25` | 4 | Dán **chập đôi 2 tấm** cho mỗi tay ngang, vươn từ vách ngăn (`y = 173 mm`) ra tâm kênh nước (`y = 88 mm`) |
| F20 | **Mặt bích gá HC-SR04** | `50 × 25` | 2 | Khoét **2 lỗ `Ø16 mm`** tâm cách nhau `26 mm` để ấn khít 2 mắt siêu âm HC-SR04 hướng thẳng xuống dưới |
| F21 | **Bảng gá 3 LED cảnh báo `node_01`** | `30 × 65` | 1 | Khoan 3 lỗ `Ø5 mm` thẳng hàng dọc cho LED Đỏ/Vàng/Xanh, dán đứng trên mép vách ngăn F5 tại `x = 340 mm` |

### 4.2. Mica trong suốt 3mm

| STT | Tên chi tiết | Kích thước cắt (`mm`) | SL | Ghi chú |
| :-: | :--- | :--- | :-: | :--- |
| M1 | **Mặt kính quan sát trước** | `490 × 155` | 1 | Lồng khít vào khe `y: 5..8` giữa khung gờ F6/F7 và nẹp giữ F8 |

### 4.3. Vật tư phụ kiện & Linh kiện bảo vệ mạch

- **Kết dính & Chống thấm:** Keo 502 (3 lọ nhỏ), Keo Silicon Apollo A500 loại trong suốt (1 tuýp + súng bắn keo), giấy nhám mịn (vát mép dốc F12).
- **Thủy lực:** Bơm màng/bơm 365 DC 3–5V, cảm biến lưu lượng YF-S401, ống silicon dẻo `Ø6×8 mm` (~1 m), 2 đai siết mini (hoặc dây rút nhựa) giữ ống vào đầu bơm & YF-S401, ca/bình hứng nước xả 8–10 lít.
- **Điện tử (bắt buộc theo `WORKLOG.md` & `config.h`):**
  - 4 breadboard 400 lỗ (`82 × 55 mm`), băng keo xốp 2 mặt dán cố định xuống đáy khoang khô.
  - **Cầu phân áp 1kΩ / 2kΩ** cho chân `ECHO` HC-SR04 (5V → 3.3V) vào `GPIO34` trên cả `node_01` & `node_02`.
  - **Diode 1N4007** mắc ngược song song 2 cực bơm 365 (dập xung ngược bảo vệ Relay/ESP32) + **tụ 470µF** lọc nguồn 5V.
  - Adapter nguồn 5V-2A/3A + jack DC 5.5×2.1 mm cái (cấp riêng nguồn 5V ổn định cho bơm 365 + Relay, nối chung `GND` với ESP32 `node_01`).
- **Trang trí đường (tùy chọn):** Đề can đen nhám dán mặt đường trên & mặt dốc, cắt vạch kẻ đường trắng bằng đề can/giấy trắng (tránh dán decal dày quá `1 mm` làm lệch mực nước đo ở `node_02`).

---

## 5. Quy trình Lắp ráp & Kiểm tra Chống thấm (6 bước)

1. **Cắt & ướm khô toàn bộ phôi:** Cắt Fomex theo bảng mục 4 bằng dao rọc giấy sắc và thước thép (rạch 3–4 lượt nhẹ theo thước để vết cắt vuông góc, không bẹp mép). Khoan sẵn lỗ `Ø7 mm` trên thành phải F4 và lỗ gá HC-SR04 F20.
2. **Dựng khung vỏ chính (Keo 502 định vị):**
   - Dán thành sau F2, thành trái F3, thành phải F4 và vách ngăn F5 lên tấm đáy F1.
   - Dán khung gờ Mica trước (F6, F7).
   - **Lắp kết cấu đường & dốc trước khi lắp Mica:** Dán sườn F11, vách F10 và sườn tam giác F13 xuống đáy & thành sau, sau đó dán mặt đường F9 và mặt dốc F12 (nhớ dán kín khe giữa dốc – đường – vách).
3. **Lắp Mica mặt trước & Bắn Silicon A500 chống thấm:**
   - Đặt tấm Mica M1 áp sát vào mặt trong khung gờ F6/F7 rồi dán nẹp F8 giữ cố định.
   - Dùng súng bắn keo **Silicon Apollo A500** miết đều một đường liền mạch (dùng ngón tay nhúng nước rửa chén loãng vuốt phẳng góc) dọc theo **toàn bộ các đường ghép tiếp xúc nước**: 4 góc đáy kênh nước, 2 mép dọc tấm Mica với thành trái/phải, khe tiếp giáp dưới/trên của mặt đường F9 & mặt dốc F12 (tuyệt đối không để nước lọt xuống gầm rỗng dưới đường trên gây nổi/bung).
4. **Lắp giá đỡ bơm & ống hút xuyên thành:**
   - Dán sàn F16 và viền F17 vào hông phải.
   - Luồn ống silicon `Ø6×8 mm` qua lỗ `Ø7 mm` trên F4 (thò vào trong hầm `~10 mm`), bắn Silicon A500 kín cả mặt trong lẫn mặt ngoài cổ ống.
   - Chờ **ít nhất 12–24 giờ** cho Silicon A500 khô hoàn toàn.
5. **Bài test ngâm nước 30 phút (BẮT BUỘC trước khi đặt mạch):**
   - Kê sa bàn lên giấy báo khô, đổ nước tới mức `13 cm` (ngập `5 cm` trên mặt đường trên), bịt đầu ống hút hoặc gắn sẵn bơm, để yên 30 phút.
   - Kiểm tra khoang mạch khô phía sau, gầm dưới đường trên (nhìn qua góc nếu có bọt khí/nước rỉ) và tờ giấy báo bên dưới. Chỉ sang bước 6 khi **khô tuyệt đối 100%**.
6. **Gắn tay vươn HC-SR04, đi dây & lắp mạch:**
   - Ghép đôi F18, F19 thành 2 tay vươn chữ L, gắn mặt bích F20, lắp 2 HC-SR04 và dán chắc lên mặt sau vách ngăn F5 tại `x = 85 mm` và `x = 425 mm`.
   - Dán 4 breadboard 400 lỗ + Relay vào khoang khô sau theo đúng bố cục nửa trái (`node_02`) / nửa phải (`node_01`). Đặt bơm 365 & YF-S401 lên khay hông phải, nối ống theo thứ tự: **Hầm chui → Bơm 365 → YF-S401 (đúng chiều mũi tên) → Bình xả ngoài**.

---

## 6. Key Assumptions, Scope & Lưu ý Hiệu chỉnh Firmware

### Key Assumptions to Validate
- [ ] **Độ kín gầm đường trên:** Giả định keo Silicon A500 giữ kín hoàn toàn gầm F9/F12 trước lực đẩy Ác-si-mét của Fomex khi ngập `4–5 cm` → kiểm chứng bằng bài test ngâm 30 phút ở Bước 5.
- [ ] **Khả năng tự mồi của bơm 365:** Giả định đặt lỗ hút ở `z_inner = 15 mm` giúp cột nước hầm chui đẩy nước vào buồng bơm không bị e khí → kiểm chứng ngay lần chạy thử đầu tiên ở mực nước `9–12 cm`.
- [ ] **Phản xạ sóng siêu âm tại mặt dốc:** Nón 15° của `node_02` (đường kính `31.6 mm` tại mặt đường `x = 85 mm`) nằm cách mép dốc `x = 175 mm` tới **`74 mm`** → không bị méo khoảng cách do mặt dốc. Kiểm chứng bằng cách đọc Serial Monitor khi bể khô (`node_02 ≈ 12.0 cm`, `node_01 ≈ 20.0 cm`).

### MVP Scope & Not Doing (and Why)
- **Trong phạm vi MVP:** Khung bể đồng đều `500 × 280 × 160 mm`, khoang mạch khô sau cho 4 breadboard 400 lỗ, khay bơm ngoài tách ẩm, tay vươn HC-SR04 chống nhiễu, bản vẽ 3D/2D & bảng cắt.
- **Không làm (Not Doing):**
  - *Không đặt bơm 365 hoặc YF-S401 vào chung khoang mạch ESP32:* tránh rủi ro rò ống nước làm cháy vi điều khiển khi demo.
  - *Không làm đường dốc liền vách ngăn nước:* giữ đúng yêu cầu 1 bể thông hoàn toàn để mô phỏng ngập tràn thực tế từ hầm chui lên đường trên.
  - *Không sửa đổi `firmware/include/config.h` trong bước thiết kế cơ khí này:* chờ cắt & đo đạc sa bàn thật xong mới hiệu chỉnh đồng loạt theo quy trình `TODO [CALIBRATE]`.

### Ghi chú hiệu chỉnh `firmware/include/config.h` sau khi lắp xong sa bàn thật (dành cho TV1)
Theo thiết kế mới, hai cảm biến gắn cùng cao độ `z_inner = 200 mm` nhưng mặt đáy chuẩn khác nhau (`node_01` đo tới đáy hầm `0 mm`, `node_02` đo tới mặt đường `80 mm`), đồng thời diện tích mặt thoáng của bể thông là `49 × 16 = 784 cm²` (khi ngập toàn mặt) hoặc `20 × 16 = 320 cm²` (khi chỉ ngập phần đáy hầm). Sau khi hoàn thiện phần cứng, TV1 cần cập nhật phần `// TODO [CALIBRATE]` trong [firmware/include/config.h](../../firmware/include/config.h):
- Tách `#if defined(NODE_ROLE_FULL)` (`TANK_HEIGHT_CM = 20.0f`) và `#elif defined(NODE_ROLE_SENSOR_ONLY)` (`TANK_HEIGHT_CM = 12.0f`).
- Cập nhật `TANK_CROSS_SECTION_CM2` và các ngưỡng `LEVEL_WARNING_CM`, `LEVEL_DANGER_CM`, `PUMP_START_LEVEL_CM`, `PUMP_STOP_LEVEL_CM` theo mực nước thực tế của sa bàn (ví dụ hầm chui: `WARNING = 9.0 cm`, `DANGER = 12.0 cm`, `PUMP_START = 9.0 cm`, `PUMP_STOP = 5.0 cm`).
