# Thiết kế Chi tiết Sa bàn IoT Cảnh báo Ngập lụt & Hầm chui (Phương án A1 — 500 × 240 × 120 mm)

> **Tài liệu nguồn cho gia công cơ khí & lắp ráp phần cứng (TV1).**
> Đã đối chiếu đồng bộ với [WORKLOG.md](../../WORKLOG.md), [docs/data_contract.md](../data_contract.md) và [firmware/include/config.h](../../firmware/include/config.h).
> Xem mô hình 3D tương tác và 3 bản vẽ mặt cắt kỹ thuật 2D tại [docs/sa-ban-3d-viewer.html](../sa-ban-3d-viewer.html).

---

## 1. Problem Statement (How Might We)

*Làm thế nào thiết kế một sa bàn mô phỏng ngập hầm chui + đường trên có thành chắn cao đồng đều, tổng lượng nước test ngập qua mặt đường trên `2 cm` dưới `5 lít` (gọn nhẹ, dễ mang vác), có sàn nâng khoang mạch khô đủ chỗ cho 4 breadboard 400 lỗ ghép cạnh dài và giúp nhìn rõ 3 LED cắm thẳng trên breadboard của cả 2 node, tách bơm 365 khỏi vi điều khiển, triệt tiêu nhiễu siêu âm HC-SR04, kèm bản vẽ mặt cắt & bảng cắt từng milimét?*

### Đối chiếu kiến trúc với `WORKLOG.md` (Đã đồng bộ 3 LED cho cả 2 node)

| Node / Thành phần | Vai trò đúng theo `config.h` & `WORKLOG.md` | Vị trí trên sa bàn mới | Linh kiện gắn kèm |
| :--- | :--- | :--- | :--- |
| **`node_01`** (`NODE_ROLE_FULL`) | **Trạm bơm hầm chui** (bên phải sa bàn) | Sàn nâng khoang mạch khô (nửa phải) + tay vươn HC-SR04 tại hầm chui | 2 breadboard 400 lỗ ghép cạnh dài (`110 × 82 mm`), ESP32, LoRa E32, **3 LED Đỏ/Vàng/Xanh cắm thẳng trên breadboard**, Relay 5V, HC-SR04 (`GPIO32/34`), YF-S401 (`GPIO26`) + Bơm 365 (đặt ở khay hông phải) |
| **`node_02`** (`NODE_ROLE_SENSOR_ONLY`) | **Trạm đo đường trên** (bên trái sa bàn) | Sàn nâng khoang mạch khô (nửa trái) + tay vươn HC-SR04 tại đường trên | 2 breadboard 400 lỗ ghép cạnh dài (`110 × 82 mm`), ESP32, LoRa E32, **3 LED Đỏ/Vàng/Xanh cắm thẳng trên breadboard**, HC-SR04 (`GPIO32/34`) |
| **`gateway_01`** (`node_03`) | **Gateway LoRa → WiFi/MQTT** | Đặt rời bên ngoài cạnh Laptop/Router | 1 ESP32 + 1 LoRa E32 (cắm nguồn USB Laptop) |

---

## 2. Recommended Direction

Chọn **Phương án A1: Khung chính `500 × 240 × 120 mm` + Khay bơm hông phải `100 × 120 mm`**, gia công tự cắt tay **Fomex 5mm** kết hợp **1 tấm Mica trong suốt 3mm** ở mặt trước:

1. **Thành bao ngoài cao đồng đều `120 mm`:** Đáy tổng `500 × 240 × 5 mm`, 4 mặt quanh cao đồng đều `115 mm` (tổng chiều cao ngoài đúng `120 mm`).
2. **Tối ưu thể tích nước `< 5 lít` bằng kênh rộng `120 mm` & đường trên cao `60 mm` (`5 + 3 + 120 + 5 + 102 + 5 = 240 mm`):**
   - **Phía trước (`y: 8..128 mm`, lọt lòng `490 × 120 × 115 mm`):** Kênh nước **1 bể thông hoàn toàn** gồm:
     - **Đường trên (`node_02`):** dài `170 mm`, mặt đường cao **`60 mm`** so với đáy trong bể (đặt dưới gầm 2 sườn gân chống võng + 1 vách đứng chặn đáy).
     - **Dốc nghiêng hầm chui:** hình chiếu ngang `120 mm`, cao `55 mm` (tới mép dưới mặt đường `5 mm` = tổng `60 mm`), góc nghiêng `~26.6°`, chiều dài mặt dốc `√(120² + 60²) ≈ 134.2 mm` (cắt `135 mm` và mài vát nhẹ 2 đầu).
     - **Đáy hầm chui (`node_01`):** dài `200 mm`, cao độ đáy `0 mm`.
   - **Vách ngăn kín nước (`y: 128..133 mm`):** Fomex 5mm dài `490 × 115 mm`, bo keo Silicon Apollo A500 cả hai mặt tiếp xúc với đáy và 2 thành hông.
3. **Sàn nâng khoang kỹ thuật khô (`z_inner = 80 mm`) + Bỏ cột LED rời:**
   - Khoang sau lọt lòng `490 × 102 × 115 mm` được lắp thêm **sàn nâng Fomex 5mm (`F21`)** ở cao độ **`z_inner = 80 mm`** (kê trên 4 chân đỡ `F22` cao `75 mm`), chỉ thấp hơn mép thành bể `35 mm`.
   - **Gầm rỗng `490 × 102 × 75 mm` dưới sàn nâng:** Giấu gọn toàn bộ nguồn adapter 5V, dây bơm, cầu đấu nguồn và dây thừa qua 2–3 lỗ luồn dây `Ø15 mm` trên sàn `F21`.
   - **Trên mặt sàn nâng (`z_inner = 80 mm`):** Mỗi node ghép **2 breadboard 400 lỗ (`82 × 55 mm`) áp sát theo cạnh dài `82 mm`** để cắm ESP32 DevKit V1 vắt ngang giữa 2 tấm (kích thước mỗi cụm **`110 × 82 mm`**, dư `20 mm` chiều sâu và `~220 mm` chiều dài toàn khoang):
     - Nửa trái (`node_02`): cụm 2 breadboard `110 × 82 mm` + **3 LED 5mm (Đỏ/Vàng/Xanh) + trở 330Ω cắm thẳng trên breadboard**.
     - Nửa phải (`node_01`): cụm 2 breadboard `110 × 82 mm` + **3 LED 5mm cắm thẳng trên breadboard** + Relay 1 kênh `50 × 26 mm`.
   - Vì mặt trên breadboard ở `z_inner = 88.5 mm`, đầu 3 bóng LED nhô lên **`~105–113 mm`** — ngang sát mép trên thành bể (`115 mm`), khi **để mở trần lúc demo** sẽ nhìn rõ màu đèn của cả 2 node từ mặt trước lẫn góc nhìn trên (nắp `F14` chỉ dùng khi vận chuyển).
   - Có thể khoét thêm **2 khe USB (`15 × 12 mm`)** trên thành sau `F2` ở độ cao `z_inner = 88..100 mm` để cắm thẳng cáp USB vào ESP32.
4. **Kính Mica 3mm mặt trước lắp kiểu "gờ chặn trong":**
   - Lồng tấm Mica 3mm (`y: 5..8 mm`) phía trong khung gờ Fomex (`y: 0..5 mm`), kẹp bằng 2 nẹp giữ trong và miết kín Silicon A500. Càng nhiều nước, áp lực thủy tĩnh càng ép tấm Mica khít vào khung.
5. **Tách Bơm 365 & YF-S401 ra khay hông phải (`100 × 120 mm`):**
   - Đặt ngoài thành phải (`x: 500..600 mm, y: 8..128 mm`), có gờ viền cao `15 mm` hứng nước nếu khớp nối rỉ giọt — **tuyệt đối không chung khoang với ESP32/Relay**.
   - Thành phải khoan 1 lỗ `Ø7 mm` tại tâm cách đáy trong `15 mm` để bơm 365 hút tự mồi dễ dàng, qua cảm biến YF-S401 rồi xả ra bình chứa ngoài.

---

## 3. Tọa độ Hình học, Chống nhiễu HC-SR04 & Thể tích nước

### 3.1. Hệ quy chiếu chuẩn (`X, Y, Z` tính từ góc ngoài Trước–Trái–Đáy, đơn vị `mm`)

- **Trục `X` (Chiều dài `0..500 mm`):** `0..5` Thành trái | `5..175` Đường trên (`170 mm`) | `175..295` Dốc nghiêng (`120 mm`) | `295..495` Đáy hầm (`200 mm`) | `495..500` Thành phải | `500..600` Khay bơm ngoài.
- **Trục `Y` (Chiều sâu `0..240 mm`):** `0..5` Khung gờ Mica trước | `5..8` Kính Mica 3mm | `8..128` Kênh nước lọt lòng (`120 mm`) | `128..133` Vách ngăn kín nước (`5 mm`) | `133..235` Khoang mạch khô (`102 mm`) | `235..240` Thành sau (`5 mm`).
- **Trục `Z` (Chiều cao `0..120 mm`):** `0..5` Đáy tổng (`5 mm`) | `5..120` Thân thành bể cao đồng đều (`115 mm`) | `z_inner = Z - 5`: chiều cao tính từ đáy trong hầm chui (`0..115 mm`), sàn nâng mạch khô ở `z_inner = 80 mm`.

### 3.2. Tính toán chống nhiễu siêu âm HC-SR04

Cả 2 cảm biến gắn trên 2 tay vươn chữ L tựa chân lên sàn nâng (`z_inner = 80 mm`) và ốp sau vách ngăn `F5`, vươn ra đúng tâm kênh nước (`y = 68 mm`, cách thành trước/sau kênh nước `60 mm`), mặt đầu dò hướng thẳng xuống dưới tại độ cao **`z_inner = 160 mm`** (cao hơn mép thành `45 mm`):

| Thông số hình học | `node_02` (Đường trên) | `node_01` (Hầm chui) | Ghi chú kiểm chứng |
| :--- | :--- | :--- | :--- |
| Tâm trục `X` (`x_inner` từ thành trái) | `X = 85 mm` (`x_inner = 80 mm`) | `X = 425 mm` (`x_inner = 420 mm`) | Khoảng cách tâm–tâm = **`340 mm` (`34 cm`)** |
| Khoảng cách tới bề mặt khô (`D_max`) | `160 - 60 = 100 mm` (`10.0 cm`) | `160 - 0 = 160 mm` (`16.0 cm`) | Xa hơn vùng mù `20 mm` của HC-SR04 |
| Khoảng hở tối thiểu khi ngập max (`10 cm` hầm / `4 cm` đường) | `100 - 40 = 60 mm` (`6.0 cm`) | `160 - 100 = 60 mm` (`6.0 cm`) | Gấp 3× vùng mù `20 mm` — đo cực ổn định |
| Đường kính vết nón 15° (`2 · D_max · tan(7.5°)`) | `26.3 mm` (góc rộng ±15°: `53.6 mm`) | `42.1 mm` (góc rộng ±15°: `85.7 mm`) | Lọt gọn trong bề rộng kênh **`120 mm`** (dư `≥ 17 mm` mỗi bên kể cả góc rộng ±15°) |
| Rủi ro giao thoa chéo giữa 2 cảm biến | Không thể giao thoa | Không thể giao thoa | Cách nhau `340 mm` + đọc lệch pha |

### 3.3. Thể tích nước thực tế theo mực nước hầm chui (`h_ham`)

*Tính chính xác với chiều dài kênh `49 cm`, rộng `12 cm`, đáy hầm `20 cm`, dốc `12 cm` lên cao `6 cm`:*
- **`h_ham = 6.0 cm` (mấp mé mặt đường trên, `h_duong = 0 cm`):** `12 × (20 × 6 + 0.5 × 12 × 6) / 1000` = **`1.87 lít`**.
- **`h_ham = 8.0 cm` (ngập `2.0 cm` trên mặt đường trên):** `1.872 + 49 × 12 × 2 / 1000` = **`3.05 lít`** *(đạt mục tiêu `< 5 lít`, nhẹ chỉ ~`3 kg`)*.
- **`h_ham = 10.0 cm` (ngập `4.0 cm` trên đường trên, vẫn thấp hơn mép thành `1.5 cm`):** `1.872 + 49 × 12 × 4 / 1000` = **`4.22 lít`** *(vẫn `< 5 lít` kể cả khi test ngập nặng)*.

---

## 4. Bảng cắt vật liệu chi tiết từng mm (Cut List & BOM)

### 4.1. Fomex 5mm (Tổng diện tích ~`0.68 m²` → Mua **4 tấm `400 × 600 mm`**, cắt hết trên 3 tấm đầu và dư nguyên 1 tấm dự phòng)

| STT | Tên chi tiết | Kích thước cắt (`mm`) | SL | Ghi chú gia công & Vị trí lắp |
| :-: | :--- | :--- | :-: | :--- |
| F1 | **Đáy tổng sa bàn** | `500 × 240` | 1 | Tấm nền phẳng toàn bộ cụm chính |
| F2 | **Thành sau** | `500 × 115` | 1 | Dựng tại `y: 235..240`, mép trên cao đúng `120 mm`. *Tùy chọn: khoét 2 khe USB `15 × 12 mm` ở độ cao `z_inner = 88..100 mm`* |
| F3 | **Thành trái** | `230 × 115` | 1 | Dựng tại `x: 0..5, y: 5..235` |
| F4 | **Thành phải** | `230 × 115` | 1 | Dựng tại `x: 495..500, y: 5..235`. **Khoan 1 lỗ `Ø7 mm`** tại tâm cách mép trước `63 mm` (`y = 68 mm`), cách mép dưới `15 mm` (`z_inner = 15 mm`) |
| F5 | **Vách ngăn kín nước** | `490 × 115` | 1 | Dựng tại `x: 5..495, y: 128..133`, bo Silicon A500 hai mặt |
| F6 | **Gờ khung Mica — Thanh đứng trái/phải** | `15 × 115` | 2 | Dán mặt trước (`y: 0..5`) tại hai đầu trái/phải |
| F7 | **Gờ khung Mica — Thanh ngang đáy** | `470 × 15` | 1 | Dán mặt trước (`y: 0..5`) sát đáy, nằm giữa 2 thanh F6 |
| F8 | **Nẹp giữ trong Mica** | `10 × 115` | 2 | Dán mặt trong thành trái/phải ngay sau tấm Mica (`y: 8..13`) để kẹp chặt Mica vào gờ F6 |
| F9 | **Mặt đường trên (`node_02`)** | `170 × 120` | 1 | Lắp ngang tại `x: 5..175, z: 60..65` (mặt trên cao `60 mm` so với đáy trong) |
| F10 | **Vách đứng chặn gầm đường trên** | `120 × 55` | 1 | Đỡ đầu phải đường trên tại `x = 170..175, z: 5..60` |
| F11 | **Sườn gân chống võng dưới đường trên** | `165 × 55` | 2 | Dán dọc gầm đường trên (tại `y = 48 mm` và `y = 88 mm`) chống nổi/lún |
| F12 | **Mặt dốc nghiêng hầm chui** | `135 × 120` | 1 | Lắp nối từ mép đường trên (`x = 175, z = 65`) xuống đáy hầm (`x = 295, z = 5`); mài vát nhẹ ~27° ở 2 cạnh `120 mm` |
| F13 | **Sườn tam giác đỡ dốc** | Tam giác vuông `120 × 55` | 2 | Dán dưới mặt dốc (tại `y = 48 mm` và `y = 88 mm`) tăng cứng |
| F14 | **Nắp khoang mạch khô (vận chuyển)** | `500 × 110` | 1 | Tùy chọn đậy khi di chuyển (mở trần lúc demo để thấy rõ 3 LED); khoét 2 khe `12 × 6 mm` tại `x = 85` & `425` |
| F15 | **Thanh định vị dưới nắp** | `480 × 10` | 2 | Dán mặt dưới nắp F14 để chống trượt |
| F16 | **Khay bơm ngoài — Sàn** | `100 × 120` | 1 | Ghép ngoài thành phải tại `x: 500..600, y: 8..128` |
| F17 | **Khay bơm ngoài — Gờ chống tràn** | `100 × 15` (×2) + `110 × 15` (×1) | 3 | Dựng viền quanh 3 cạnh ngoài của sàn F16 thành khay hứng nước cao `15 mm` |
| F18 | **Tay vươn HC-SR04 — Trụ đứng** | `85 × 25` | 4 | Dán **chập đôi 2 tấm** cho mỗi trụ (thành dày `10 mm`); tựa chân lên sàn nâng (`z_inner = 80 mm`) và dán ốp sau vách F5 lên `z_inner = 165 mm` tại `x = 85` & `425` |
| F19 | **Tay vươn HC-SR04 — Tay ngang** | `80 × 25` | 4 | Dán **chập đôi 2 tấm** cho mỗi tay ngang, vươn từ vách ngăn (`y = 133 mm`) ra tâm kênh nước (`y = 68 mm`) |
| F20 | **Mặt bích gá HC-SR04** | `50 × 25` | 2 | Khoét **2 lỗ `Ø16 mm`** tâm cách nhau `26 mm` để ấn khít 2 mắt siêu âm hướng thẳng xuống dưới |
| F21 | **Sàn nâng khoang mạch khô** | `490 × 102` | 1 | Đặt ở cao độ `z_inner = 80 mm`, khoét 2–3 lỗ `Ø15 mm` để luồn dây nguồn/bơm xuống gầm giấu dây |
| F22 | **Chân đỡ sàn nâng mạch** | `102 × 75` | 4 | Dán đứng trong khoang khô tại `x = 15, 170, 325, 480 mm` đỡ sàn F21 chịu lực và chia gầm giấu dây |

### 4.2. Mica trong suốt 3mm

| STT | Tên chi tiết | Kích thước cắt (`mm`) | SL | Ghi chú |
| :-: | :--- | :--- | :-: | :--- |
| M1 | **Mặt kính quan sát trước** | `490 × 115` | 1 | Lồng khít vào khe `y: 5..8` giữa khung gờ F6/F7 và nẹp giữ F8 |

### 4.3. Vật tư phụ kiện & Linh kiện bảo vệ mạch

- **Kết dính & Chống thấm:** Keo 502 (3 lọ nhỏ), Keo Silicon Apollo A500 loại trong suốt (1 tuýp + súng bắn keo), giấy nhám mịn (vát mép dốc F12).
- **Thủy lực:** Bơm màng/bơm 365 DC 3–5V, cảm biến lưu lượng YF-S401, ống silicon dẻo `Ø6×8 mm` (~1 m), dây rút mini, ca/bình hứng nước xả 5 lít.
- **Điện tử (bắt buộc theo `WORKLOG.md` & `config.h`):**
  - 4 breadboard 400 lỗ (`82 × 55 mm`), băng keo xốp 2 mặt dán cố định lên sàn nâng F21.
  - **6 LED 5mm (2 Đỏ, 2 Vàng, 2 Xanh) + 6 điện trở 330Ω** cắm thẳng trên 2 cụm breadboard (`GPIO5/18/19` cho cả `node_01` & `node_02`).
  - **Cầu phân áp 1kΩ / 2kΩ** cho chân `ECHO` HC-SR04 (5V → 3.3V) vào `GPIO34` trên cả `node_01` & `node_02`.
  - **Diode 1N4007** mắc ngược song song 2 cực bơm 365 + **tụ 470µF** lọc nguồn 5V.
  - Adapter nguồn 5V-2A/3A + jack DC 5.5×2.1 mm cái (giấu gọn dưới gầm sàn nâng F21).

### 4.4. Sơ đồ bố trí cắt trên 4 tấm Fomex 5mm khổ `40 × 60 cm` (`600 × 400 mm`, chừa khe dao `5 mm`)

> Xem bản vẽ trực quan có thể in ra giấy tại **Tab 3** của [docs/sa-ban-3d-viewer.html](../sa-ban-3d-viewer.html). Toàn bộ tọa độ `(X, Y)` tính từ góc **Trên–Trái (`0, 0`)** của mỗi tấm đặt ngang `600 (ngang) × 400 (cao) mm`.

- **Tấm 1 (`600 × 400 mm`) — Đáy, thành sau & bộ tay vươn HC-SR04:**
  - `F1` (`500×240`): `X: 0..500, Y: 0..240`
  - `F2` (`500×115`): `X: 0..500, Y: 245..360`
  - `F18` ×4 (`85×25`): `X: 505..590`, `Y: 0..25`, `30..55`, `60..85`, `90..115`
  - `F19` ×4 (`80×25`): `X: 505..585`, `Y: 120..145`, `150..175`, `180..205`, `210..235`
  - `F20` ×2 (`50×25`): `X: 505..555`, `Y: 240..265`, `270..295`
- **Tấm 2 (`600 × 400 mm`) — Vách ngăn, sàn nâng, nắp, nẹp Mica & gờ khay bơm:**
  - `F5` (`490×115`): `X: 0..490, Y: 0..115`
  - `F21` (`490×102`): `X: 0..490, Y: 120..222`
  - `F14` (`500×110`): `X: 0..500, Y: 227..337`
  - `F7` (`470×15`): `X: 0..470, Y: 342..357`
  - `F15` ×2 (`480×10`): `X: 0..480, Y: 362..372` và `Y: 377..387`
  - `F6` ×2 (`15×115`): `X: 505..520` & `525..540, Y: 0..115`
  - `F8` ×2 (`10×115`): `X: 545..555` & `560..570, Y: 0..115`
  - `F17` (`100×15` ×2, `110×15` ×1): `X: 505..520` (`Y: 120..220`), `X: 525..540` (`Y: 120..220`), `X: 545..560` (`Y: 120..230`)
- **Tấm 3 (`600 × 400 mm`) — Thành hông, đường, dốc, khay bơm & chân sàn nâng:**
  - `F3` (`230×115`): `X: 0..230, Y: 0..115` | `F4` (`230×115`): `X: 235..465, Y: 0..115` | `F16` (`120×100` xoay ngang): `X: 470..590, Y: 0..100`
  - `F9` (`170×120`): `X: 0..170, Y: 120..240` | `F12` (`135×120`): `X: 175..310, Y: 120..240` | `F10` (`120×55`): `X: 315..435, Y: 120..175` | `F11-1` (`165×55`): `X: 315..480, Y: 180..235`
  - `F11-2` (`165×55`): `X: 0..165, Y: 245..300` | `F13-1` (tam giác `120×55`): `X: 170..290, Y: 245..300` | `F13-2` (tam giác `120×55`): `X: 295..415, Y: 245..300`
  - `F22` ×4 (`102×75`): `X: 0..102`, `107..209`, `214..316`, `321..423`, `Y: 305..380`
- **Tấm 4 (`600 × 400 mm`):** **Dư nguyên tấm 100%** để dự phòng cắt hỏng hoặc làm nắp/chi tiết phụ.

---

## 5. Quy trình Lắp ráp & Kiểm tra Chống thấm (6 bước)

1. **Cắt & ướm khô toàn bộ phôi:** Cắt Fomex theo bảng mục 4 bằng dao rọc giấy sắc và thước thép. Khoan sẵn lỗ `Ø7 mm` trên F4, lỗ `Ø16 mm` trên F20, và các lỗ luồn dây `Ø15 mm` trên sàn nâng F21.
2. **Dựng khung vỏ chính & đường dốc (Keo 502):**
   - Dán thành sau F2, thành trái F3, thành phải F4 và vách ngăn F5 lên đáy F1. Dán khung gờ Mica trước (F6, F7).
   - Lắp sườn F11, vách F10, sườn tam giác F13 rồi dán mặt đường F9 và mặt dốc F12.
3. **Lắp Mica & Bắn Silicon A500 chống thấm:**
   - Đặt Mica M1 vào khe trước, dán nẹp F8 giữ cố định.
   - Miết **Silicon Apollo A500** liền mạch dọc toàn bộ các đường ghép tiếp xúc nước (4 góc đáy kênh, 2 mép dọc Mica, khe quanh mặt đường F9 & mặt dốc F12 chống nước chui xuống gầm).
4. **Lắp sàn nâng khoang khô & khay bơm ngoài:**
   - Dán 4 chân đỡ F22 vào khoang khô rồi đặt/dán sàn nâng F21 lên trên (có thể chỉ kê khít hoặc chấm keo 502 ở 4 góc để dễ tháo khi cần đi lại dây nguồn dưới gầm).
   - Dán khay F16/F17 ở hông phải, luồn ống `Ø6×8 mm` qua lỗ `Ø7 mm` trên F4 và bắn Silicon hai mặt. Đợi **12–24 giờ** cho keo khô hoàn toàn.
5. **Bài test ngâm nước 30 phút (BẮT BUỘC trước khi đặt mạch):**
   - Kê sa bàn lên giấy báo khô, đổ `~4.2 lít` nước (mực hầm `10 cm`, ngập đường trên `4 cm`), để yên 30 phút kiểm tra khô ráo 100% ở khoang mạch và dưới đáy.
6. **Gắn tay vươn HC-SR04, lắp mạch & 3 LED:**
   - Ghép đôi F18, F19 thành 2 tay vươn chữ L, gắn mặt bích F20, tựa chân F18 lên sàn nâng và dán ốp vào sau vách F5 tại `x = 85 mm` và `x = 425 mm`.
   - Dán 2 cụm breadboard `110 × 82 mm` + Relay lên sàn nâng F21, cắm thẳng 3 LED Đỏ/Vàng/Xanh lên breadboard cả `node_01` & `node_02`, luồn dây nguồn xuống gầm sàn nâng, lắp Bơm 365 + YF-S401 lên khay hông phải.

---

## 6. Key Assumptions, Scope & Lưu ý Hiệu chỉnh Firmware

### Key Assumptions to Validate
- [ ] **Độ kín gầm đường trên:** Keo Silicon A500 giữ kín gầm F9/F12 trước lực đẩy nổi khi ngập `4 cm` → kiểm chứng bằng bài test ngâm nước 30 phút.
- [ ] **Độ ổn định siêu âm trong kênh `120 mm`:** Ở khoảng cách khô `160 mm` (`node_01`) và `100 mm` (`node_02`), đường kính vết nón kể cả góc rộng `±15°` là `85.7 mm < 120 mm` → đọc Serial Monitor khi bể khô để xác nhận `node_01 ≈ 16.0 cm` và `node_02 ≈ 10.0 cm`.
- [ ] **Tầm nhìn 3 LED trên sàn nâng `80 mm`:** Đầu LED nằm ở `z_inner ≈ 105–113 mm` ngang sát mép thành `115 mm` → đảm bảo quan sát rõ khi để mở trần khoang mạch.

### MVP Scope & Not Doing (and Why)
- **Trong phạm vi MVP:** Khung `500 × 240 × 120 mm` (< 5 lít nước khi test ngập đường `2–4 cm`), sàn nâng mạch `80 mm` + gầm giấu dây, 4 breadboard ghép cạnh dài, 3 LED cắm thẳng trên breadboard cho cả 2 node, khay bơm ngoài tách ẩm.
- **Không làm (Not Doing):**
  - *Không làm cột 3 LED rời:* giảm chi tiết dễ gãy và tiết kiệm thời gian cắt dán.
  - *Không chỉnh `firmware/include/config.h` lúc này:* chờ cắt & đo sa bàn thật xong mới hiệu chỉnh đồng loạt.

### Ghi chú hiệu chỉnh `firmware/include/config.h` sau khi lắp xong sa bàn thật (dành cho TV1)
Vì thiết kế 2 cao độ chung tay vươn (`z_inner = 160 mm`) nên khi hiệu chỉnh TV1 cần tách riêng theo `#if defined(NODE_ROLE_FULL)` / `#elif defined(NODE_ROLE_SENSOR_ONLY)` trong [firmware/include/config.h](../../firmware/include/config.h):
- **`node_01` (`NODE_ROLE_FULL` — Hầm chui):** `TANK_HEIGHT_CM ≈ 16.0f`, gợi ý ngưỡng `LEVEL_WARNING_CM = 6.0f`, `LEVEL_DANGER_CM = 8.0f`, `PUMP_START_LEVEL_CM = 6.0f`, `PUMP_STOP_LEVEL_CM = 3.0f`, `TANK_CROSS_SECTION_CM2 ≈ 240.0f` (khi chỉ ngập phần hầm `20 × 12 cm`) hoặc `588.0f` (khi ngập toàn kênh `49 × 12 cm`).
- **`node_02` (`NODE_ROLE_SENSOR_ONLY` — Đường trên):** `TANK_HEIGHT_CM ≈ 10.0f`, gợi ý ngưỡng `LEVEL_WARNING_CM = 1.5f`, `LEVEL_DANGER_CM = 3.0f`, `TANK_CROSS_SECTION_CM2 ≈ 588.0f`.
