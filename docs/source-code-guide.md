# Hướng dẫn đọc source dự án

Tài liệu này mô tả source hiện có theo đúng luồng thực thi. Các ghi chú tiếng
Việt cũng được đặt ngay trước file, hàm hoặc khối xử lý tương ứng trong code.

## 1. Cấu trúc thư mục

| Thư mục/file | Vai trò |
|---|---|
| `server/include/` | Khai báo class và API của server/phòng chat. |
| `server/src/` | Khởi chạy server và triển khai xử lý socket, client, command. |
| `client/src/` | Chương trình terminal kết nối và tương tác với server. |
| `common/include/`, `common/src/` | Giao thức, validator và TCP frame decoder dùng chung. |
| `tests/` | Unit test cho logic protocol, không cần chạy server thật. |
| `docs/` | Tài liệu học tập, test plan, roadmap và ví dụ cũ không thuộc build chính. |
| `bin/` | Executable được tạo bởi Makefile; không phải source. |
| `.gitignore` | Khai báo các artifact hoặc file cá nhân Git không cần theo dõi. |
| `.vscode/c_cpp_properties.json` | Include path và chế độ compiler cho IntelliSense. |
| `.vscode/launch.json` | Cấu hình chạy/debug executable trong VS Code. |
| `.vscode/settings.json` | Tùy chọn editor ở cấp workspace. |
| `Makefile` | Quy tắc biên dịch và các lệnh tiện ích. |
| `README.md` | Mô tả cách build, tính năng và protocol ở mức người dùng. |
| `AI_support_Project.md` | Nhật ký trao đổi và các quyết định liên quan dự án. |

## 2. Chương trình chạy thực tế

### `server/src/main.cpp`

Đây là entry point của server. `main()` tạo `ChatServer` với cổng `8080` và
backlog `10`, gọi `start()`, sau đó chờ người vận hành nhập `exit`. Khối
`try/catch` bắt exception khởi tạo để in lỗi thay vì để chương trình kết thúc
không có thông báo.

### `server/include/ChatServer.h`

- `ChatRoom` là vùng quản lý thành viên: socket descriptor được ánh xạ sang
  username; mutex bảo vệ mapping.
- `ChatServer` sở hữu socket nghe, cấu hình cổng/backlog, room và accept thread.
- `FrameReadStatus` biểu diễn ba kết quả đọc: có frame, peer đóng hoặc frame quá
  lớn.
- Các hàm private tách nhiệm vụ nhận kết nối, xử lý phiên, đọc frame, command,
  broadcast và cleanup.

### `server/src/ChatServer.cpp`

1. Hàm nội bộ `sendAll()` lặp `send()` để gửi đủ byte; `EINTR` được thử lại và
   `MSG_NOSIGNAL` tránh signal khi peer đã đóng.
2. Các hàm `ChatRoom` khóa mutex khi thêm/xóa/tra cứu/list client. `addClient()`
   vừa kiểm tra username trùng không phân biệt hoa thường vừa thêm trong một vùng
   khóa.
3. `start()` tạo IPv4 TCP socket, bật `SO_REUSEADDR`, bind `INADDR_ANY`, gọi
   `listen()` và khởi chạy `acceptLoop()`.
4. `acceptLoop()` chặn tại `accept()`, sau mỗi kết nối tạo thread gọi
   `handleClient()`. Hiện thread client bị `detach()`.
5. `readFrame()` gọi `recv()` nhiều lần khi cần và đưa bytes vào
   `LineFrameDecoder`, chỉ trả frame sau khi thấy newline.
6. `handleCommand()` xử lý `/help`, `/who`, `/msg`; command không nhận diện được
   vẫn trả thông báo unknown command.
7. `handleClient()` yêu cầu username, validate, thêm vào room, thông báo join;
   sau đó đọc frame liên tục. Command được xử lý riêng, message thường được
   gắn `[username]:` và broadcast. Cuối phiên client bị xóa, có thông báo leave
   và socket được đóng.
8. `stop()` đóng socket nghe và join accept thread. Hiện nó chưa chủ động đánh
   thức các thread client đang chờ dữ liệu.

### `client/src/client.cpp`

- `sendAll()` bảo đảm gửi hết chuỗi qua socket.
- `encodeDraftLine()` escape backslash để phân biệt backslash literal với mã
  newline của protocol.
- `receiveLine()` đọc từng byte tới newline; được dùng trong handshake ban đầu.
- `main()` tạo socket TCP, chuyển IP bằng `inet_pton()`, kết nối bằng
  `connect()`, rồi đăng ký username theo mã trạng thái server.
- Sau đăng ký, receiver thread liên tục đọc và in dữ liệu từ server, còn main
  thread nhận input người dùng.
- Input được gom thành draft. `.` gửi draft thành frame; `/cancel` xóa draft;
  newline bên trong draft được encode thành hai ký tự `\n`.

### `common/include/Protocol.h` và `common/src/Protocol.cpp`

- `kMaxUsernameLength` và `kMaxFrameSize` định nghĩa giới hạn chung.
- `trimWhitespace()` cắt whitespace đầu/cuối username.
- `normalizeUsername()` đổi chuỗi sang chữ thường để so sánh.
- `isValidUsername()` từ chối tên rỗng, dài quá giới hạn hoặc có control byte.
- `decodeMessage()` đổi escape `\n` thành newline và `\\` thành backslash.
- `LineFrameDecoder::append()` ghép bytes vào phần đang chờ, tách mọi đoạn kết
  thúc bằng `\n`, từ chối frame vượt giới hạn và giữ lại phần cuối chưa đủ.
- `hasFrame()` và `takeFrame()` cho phép server tiêu thụ lần lượt các frame đã
  tách; `clear()` xóa trạng thái decoder.

### `tests/protocol_tests.cpp`

`main()` gọi các test nhỏ cho frame phân mảnh, nhiều frame trên một lần nhận,
giới hạn frame, kiểm tra username và escape multiline. `expect()` dừng chương
trình ngay khi assertion sai. Đây là test protocol; hiện chưa phải integration
test cho nhiều client hoặc server shutdown.

### `Makefile`

- `all`: build `bin/chat_server` và `bin/chat_client`.
- `test`: build rồi chạy `bin/protocol_tests`.
- `run-server`, `run-client`: build nếu cần rồi chạy chương trình tương ứng.
- `clean`: xóa thư mục `bin/`.
- Compiler flags dùng C++17, warning flags và pthread.

## 3. Tài liệu và ví dụ

- `README.md`: hướng dẫn nhanh và mô tả tính năng ở mức tổng quan.
- `AI_support_Project.md`: lịch sử yêu cầu và các ghi chú phát triển.
- `docs/protocol-test-plan.md`: các kịch bản test thủ công/đề xuất; không tự
  động chạy bởi Makefile.
- `docs/mentor-roadmap.md`: lộ trình học socket, thread, mutex và OOP.
- `docs/interview-script-junior-cpp.md`: câu trả lời phỏng vấn tham khảo.
- `docs/server.cpp`: ví dụ server procedural đời đầu; không phải server chính.
- `docs/thread_demo.cpp`: ví dụ độc lập về mutex và hai worker thread.
- `.vscode/c_cpp_properties.json`, `launch.json`, `settings.json`: cấu hình
  editor/debugger; không tham gia logic runtime.

## 4. Luồng dữ liệu chính

```text
client socket/connect
  -> server accept
  -> worker handleClient
  -> username frame -> validate -> ChatRoom
  -> message frame -> decode -> command hoặc broadcast
  -> client receiver thread in dữ liệu
```

Protocol là newline-delimited vì TCP không bảo toàn ranh giới message. Mỗi
connection phía server có decoder riêng để bytes của các client không trộn lẫn.
