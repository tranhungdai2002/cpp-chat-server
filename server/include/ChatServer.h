#pragma once

// Khai báo giao diện của phòng chat và TCP server. Header này mô tả trạng thái
// và các hàm mà phần triển khai trong ChatServer.cpp cung cấp.

#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace protocol {
class LineFrameDecoder;
}

class ChatRoom {
public:
    // Thêm client vào phòng; trả false nếu username đã được dùng (không phân biệt hoa thường).
    bool addClient(int client_fd, const std::string& username);
    // Xóa client theo socket descriptor khi phiên kết thúc.
    void removeClient(int client_fd);
    // Gửi message tới mọi client trừ sender_fd; giá trị mặc định gửi cho tất cả.
    void broadcast(const std::string& message, int sender_fd = -1) const;

    // Trả snapshot danh sách tên để caller không giữ mutex khi sử dụng kết quả.
    std::vector<std::string> getUsernames() const;
    // Tìm socket theo username đã chuẩn hóa; -1 nghĩa là không tìm thấy.
    int findClientByUsername(const std::string& username) const;
    // Trả username gắn với socket; trả chuỗi rỗng nếu socket không tồn tại.
    std::string getUsername(int client_fd) const;
    // Kiểm tra socket có đang được quản lý trong phòng hay không.
    bool contains(int client_fd) const;

private:
    // Bảo vệ clients_ vì nhiều thread phiên client cùng đọc/ghi danh sách này.
    mutable std::mutex mutex_;
    // Ánh xạ socket của mỗi kết nối tới username đã đăng ký.
    std::unordered_map<int, std::string> clients_;
};

class ChatServer {
public:
    // Khởi tạo cấu hình cổng TCP và độ dài hàng đợi kết nối đang chờ.
    explicit ChatServer(uint16_t port = 8080, int backlog = 5);
    // Dừng server khi object bị hủy.
    ~ChatServer();

    ChatServer(const ChatServer&) = delete;
    ChatServer& operator=(const ChatServer&) = delete;

    // Tạo socket, bind/listen và khởi chạy luồng accept.
    void start();
    // Đóng socket lắng nghe và chờ luồng accept kết thúc.
    void stop();

private:
    // Kết quả đọc một frame: sẵn sàng, kết nối đóng hoặc frame vượt giới hạn.
    enum class FrameReadStatus {
        Ready,
        Closed,
        TooLarge
    };

    // Chờ kết nối mới và tạo worker thread xử lý từng client.
    void acceptLoop();
    // Thực hiện đăng ký, nhận command/message và dọn phiên của một client.
    void handleClient(int client_fd);
    // Chuyển tiếp message tới ChatRoom để phát cho các client liên quan.
    void broadcastMessage(const std::string& message, int sender_fd = -1);
    // Gỡ client khỏi trạng thái server/phòng chat.
    void removeClient(int client_fd);
    // Đọc TCP byte stream cho tới khi có một frame newline hoàn chỉnh.
    FrameReadStatus readFrame(
        int client_fd,
        protocol::LineFrameDecoder& decoder,
        std::string& frame);
    // Nhận diện và thực thi command; true nghĩa là message đã được xử lý như command.
    bool handleCommand(int client_fd, const std::string& message, std::string& response);

    // Socket lắng nghe; -1 biểu thị chưa mở hoặc đã đóng.
    int server_fd_;
    // Cổng TCP và backlog được truyền vào constructor.
    uint16_t port_;
    int backlog_;
    // Cờ điều khiển vòng lặp accept/client (hiện chưa atomic).
    bool running_;

    // Mutex riêng hiện được dùng ở lớp server khi gỡ client.
    std::mutex clients_mutex_;
    // Quản lý danh sách socket và username của phòng chat.
    ChatRoom chat_room_;
    // Thread duy nhất chuyên nhận kết nối mới.
    std::thread accept_thread_;
};
