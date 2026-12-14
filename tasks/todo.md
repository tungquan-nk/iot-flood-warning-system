# Todo Checklist: Tái cấu trúc Báo cáo LaTeX Nhóm 5

## Phase 1: Foundation
- [x] **Task 1:** Cài đặt và đọc skill `latex-formatting` (`~/.agents/skills/latex-formatting/SKILL.md`)
  - Acceptance: Skill được cài thành công và đọc đầy đủ quy tắc
- [x] **Task 2:** Khởi tạo `tasks/plan.md` và `tasks/todo.md`
  - Acceptance: Lưu đầy đủ kế hoạch và checklist có acceptance criteria

### Checkpoint 1
- [x] Đọc xong `latex-formatting` và hoàn tất plan/todo

## Phase 2: Cover, Front Matter, Appendix B & Master `DoAn.tex`
- [x] **Task 3:** Cập nhật `Bia.tex`, `0_1_De_tai_TN.tex`, `0_2_Loi_cam_on.tex`, `0_3_Tom_tat_noi_dung.tex`, `0_4_Tom_tat_noi_dung_English.tex`, `Phu_luc_B.tex`
  - Acceptance: Sửa lỗi ngoặc ở `Bia.tex`; đổi thành báo cáo môn IoT Nhóm 5 (4 thành viên); bỏ `\pagenumbering` lạc chỗ ở preamble subfiles; cập nhật `Phu_luc_B.tex` theo Use Case dự án thật
- [x] **Task 4:** Cập nhật `DoAn.tex`
  - Acceptance: Sửa `\graphicspath` (`Hinhve/`), thay `\include{lstlisting}` bằng `\lstset`, cập nhật `\title`/`\author`, khai báo 7 chương Phương án B và chỉ giữ `Phu_luc_B` ở phần Phụ lục

### Checkpoint 2
- [x] Kiểm tra khớp đường dẫn subfile và không còn mục thừa của ĐATN trong `DoAn.tex`

## Phase 3: Shared & Member Chapters
- [x] **Task 5:** Tạo 3 chương dùng chung: `1_Gioi_thieu_Khao_sat.tex`, `2_Kien_truc_Hop_dong_Du_lieu.tex`, `7_Tich_hop_Ket_luan.tex`
  - Acceptance: Đúng cấu trúc `\subfile`, chỉ chứa dàn ý + `% TODO [Chung]` + khung bảng/hình mẫu, lấy `docs/data_contract.md` làm trung tâm ở Chương 2
- [x] **Task 6:** Tạo 4 chương thành viên (`3_TV1_CamBien_Bom.tex`, `4_TV2_Mang_MQTT.tex`, `5_TV3_Backend_Flask.tex`, `6_TV4_Dashboard_App.tex`) + `HUONG_DAN_NHOM_5.md`
  - Acceptance: Mỗi file có 4 mục chuẩn (`Công nghệ` -> `Thiết kế` -> `Triển khai` -> `Kiểm thử`), phân tầng `% TODO [TVx][Cốt lõi]` và `% TODO [TVx][Mở rộng/Khi xong mạch]` sát tiến độ Tuần 11 và codebase

### Checkpoint 3
- [x] Toàn bộ 7 file chương không chứa văn xuôi bịa đặt hay số liệu giả; các file mẫu ĐATN cũ vẫn được giữ lại làm tham khảo

## Phase 4: Verification & Final Audit
- [x] **Task 7:** Chạy script kiểm tra tĩnh LaTeX (`validate_latex.py`) trên toàn bộ file active
  - Acceptance: 0 lỗi cân bằng `{}`, 0 lỗi `\begin`/`\end`, 0 lỗi unescaped `_`/`&`/`#`, 100% `\subfile` & `\ref`/`\label` hợp lệ, 0 tàn dư text ĐATN cũ
