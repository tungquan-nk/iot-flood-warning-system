# Khung Báo Cáo LaTeX Song Song — Nhóm 5 (Phương án B)

## Problem Statement
Làm thế nào để 4 thành viên Nhóm 5 có thể viết báo cáo môn IoT hoàn toàn song song, không chờ đợi và không xung đột file, trong khi vẫn đảm bảo toàn bộ báo cáo liên kết chặt chẽ qua kiến trúc và hợp đồng dữ liệu chung?

## Recommended Direction
Tái cấu trúc `IoT_He_thong_canh_bao_ngap_lut` theo mô hình **Vertical Ownership (Sở hữu Dọc)** kết hợp **Contract-First** và **% TODO theo tiến độ Tuần 11**:

- **Phần chung (Đầu & Cuối):**
  - `Bia.tex`, `0_1_De_tai_TN.tex` (đổi sang thông tin Đề tài môn IoT & bảng 4 thành viên)
  - `0_2_Loi_cam_on.tex`, `0_3_Tom_tat_noi_dung.tex`, `0_4_Tom_tat_noi_dung_English.tex`
  - `Chuong/1_Gioi_thieu_Khao_sat.tex` (Đặt vấn đề, mục tiêu, khảo sát, yêu cầu hệ thống & bảng phân công 4 thành viên)
  - `Chuong/2_Kien_truc_Hop_dong_Du_lieu.tex` (Kiến trúc tổng thể 4 lớp + `data_contract`: MQTT topics, JSON payload, schema DB, API/WebSocket)
  - `Chuong/7_Tich_hop_Ket_luan.tex` (Kịch bản kiểm thử liên thông End-to-End cả sa bàn, đánh giá chung, kết luận & hướng phát triển)
  - `Chuong/Phu_luc_B.tex` (giữ khung Đặc tả Use Case nếu nhóm cần bổ sung)
- **Phần độc lập (4 file cho 4 thành viên — mỗi người tự chủ từ Công nghệ → Thiết kế → Triển khai → Kiểm thử riêng):**
  - `Chuong/3_TV1_CamBien_Bom.tex` — Thành viên 1: Firmware Cảm biến & Bơm
  - `Chuong/4_TV2_Mang_MQTT.tex` — Thành viên 2: Firmware Mạng & MQTT
  - `Chuong/5_TV3_Backend_Flask.tex` — Thành viên 3: Backend Flask
  - `Chuong/6_TV4_Dashboard_App.tex` — Thành viên 4: Dashboard & App

Trong mỗi file `3_TV1`..`6_TV4`, chia sẵn dàn ý 4 mục chuẩn (`Công nghệ sử dụng` → `Thiết kế chi tiết` → `Triển khai` → `Kiểm thử phân hệ`) kèm thẻ `% TODO [TVx][Cốt lõi]` và `% TODO [TVx][Mở rộng/Khi xong mạch]` dựa trên trạng thái Tuần 11.

## Key Assumptions to Validate
- `DoAn.tex` biên dịch sạch PDF với các `\subfile` mới.
- Không trùng lặp nội dung lý thuyết lớn giữa TV1 và TV2 (phần tổng quan ESP32 chỉ giới thiệu chung ở Chương 2; TV1 tập trung đọc cảm biến/Kalman/bơm, TV2 tập trung WiFi/MQTT/WS2812).

## MVP Scope
- Cập nhật `DoAn.tex`, `Bia.tex`, `0_1_De_tai_TN.tex` phù hợp báo cáo nhóm 4 người.
- Tạo đủ 7 file chương mới (`1_...` đến `7_...`) với dàn ý + hướng dẫn `% TODO` rõ ràng.
- Gỡ bỏ liên kết tới các file hướng dẫn thừa của ĐATN (`7_Luu_y_tai_lieu_tham_khao.tex`, `Phu_luc_A.tex`) khỏi `DoAn.tex`.

## Not Doing (and Why)
- Không viết sẵn văn xuôi kỹ thuật hay bịa số liệu đo — giữ đúng yêu cầu để từng thành viên tự viết phần của mình.
- Không xóa file cũ ngay nếu không cần — ngắt khỏi `DoAn.tex` để tránh mất tham khảo cú pháp LaTeX.
- Không tách nhỏ thành quá nhiều file con lồng nhau — mỗi thành viên đúng 1 file `.tex` duy nhất.
