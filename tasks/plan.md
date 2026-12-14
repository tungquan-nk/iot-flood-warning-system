# Implementation Plan: Tái cấu trúc Báo cáo LaTeX Nhóm 5 (Phương án B — Vertical Ownership)

Source spec: `docs/ideas/latex-report-structure-plan.md` & `docs/intent/latex-report-structure.md`

## Overview
Tái cấu trúc bộ template LaTeX ĐATN tại `e:\HUST\20261_IoT\IoT_He_thong_canh_bao_ngap_lut` thành khung báo cáo đồ án môn IoT cho Nhóm 5 (4 thành viên), sử dụng mô hình **Vertical Ownership (Sở hữu Dọc)** kết hợp **Contract-First** (`docs/data_contract.md`) và thẻ hướng dẫn `% TODO [TVx]` theo tiến độ Tuần 11. Chỉ tạo dàn ý mục lục, comment hướng dẫn và khung bảng/hình mẫu — không viết sẵn văn xuôi chi tiết hay bịa số liệu thực nghiệm.

## Architecture Decisions
- **Phương án B (Vertical Ownership):** Chương 1, 2, 7 và Phụ lục B là phần dùng chung; Chương 3, 4, 5, 6 thuộc quyền sở hữu độc lập của TV1, TV2, TV3, TV4.
- **Giữ chuẩn trình bày HUST:** Giữ `a4paper`, `twoside`, `13pt`, lề `geometry` (`top=2cm, bottom=2cm, left=3.5cm, right=2.5cm`), `vietnam`, `times`, `biblatex` (`biber`, `ieee`), `subfiles`.
- **Sửa lỗi template sẵn có:** Sửa lỗi ngoặc nhọn lệch trong `Bia.tex`, sửa `\graphicspath` trỏ vào `Hinhve/`, thay `\include{lstlisting}` lỗi bằng `\lstset{...}` hợp lệ, gỡ bỏ `7_Luu_y_tai_lieu_tham_khao.tex` và `Phu_luc_A.tex` khỏi `DoAn.tex` (giữ nguyên file cũ trên ổ đĩa để tham khảo).

## Task List

### Phase 1: Skill & Planning Foundation
- [x] Task 1: Cài `latex-formatting` skill và đọc quy chuẩn định dạng LaTeX
- [ ] Task 2: Tạo `tasks/plan.md` và `tasks/todo.md`

### Checkpoint: Foundation
- [ ] Đã đọc `latex-formatting` và chốt checklist

### Phase 2: Master Document, Cover & Front Matter
- [ ] Task 3: Cập nhật `Bia.tex`, `0_1_De_tai_TN.tex`, `0_2_Loi_cam_on.tex`, `0_3_Tom_tat_noi_dung.tex`, `0_4_Tom_tat_noi_dung_English.tex`, `Phu_luc_B.tex`
- [ ] Task 4: Cập nhật `DoAn.tex` (fix bugs + khai báo 7 chương Phương án B + bỏ hướng dẫn ĐATN)

### Checkpoint: Master & Cover
- [ ] `DoAn.tex` trỏ đúng các file phần đầu và Phụ lục B, không còn tham chiếu file thừa

### Phase 3: Shared Chapters & Independent Member Chapters
- [ ] Task 5: Tạo 3 chương dùng chung (`1_Gioi_thieu_Khao_sat.tex`, `2_Kien_truc_Hop_dong_Du_lieu.tex`, `7_Tich_hop_Ket_luan.tex`)
- [ ] Task 6: Tạo 4 chương thành viên (`3_TV1_CamBien_Bom.tex`, `4_TV2_Mang_MQTT.tex`, `5_TV3_Backend_Flask.tex`, `6_TV4_Dashboard_App.tex`) và hướng dẫn nhóm `HUONG_DAN_NHOM_5.md`

### Checkpoint: Content Scope & Structure
- [ ] Toàn bộ 7 chương đúng dàn ý + `% TODO` bám sát codebase & tiến độ Tuần 11, không bịa số liệu/văn xuôi

### Phase 4: Verification & Audit
- [ ] Task 7: Chạy bộ kiểm tra cú pháp LaTeX tự động (ngoặc, `\begin`/`\end`, escape `_`, `\label`/`\ref`, `\subfile`) và rà soát toàn bộ file

## Risks and Mitigations
| Risk | Impact | Mitigation |
|---|---|---|
| Ký tự `_` trong tên biến/API/file không escape (`\_`) gây lỗi biên dịch LaTeX | High | Kiểm tra tự động bằng script Python trên toàn bộ file `.tex` đang dùng |
| Không có `pdflatex`/`xelatex` cài sẵn trên máy | Med | Chạy static validator kiểm tra chặt ngoặc, môi trường, đường dẫn subfile, label/ref, ký tự đặc biệt |
| Trùng lặp lý thuyết ESP32 giữa TV1 và TV2 | Low | Gom tổng quan ESP32 về Chương 2 và ghi chú rõ phạm vi trong đầu file Chương 3 & 4 |
