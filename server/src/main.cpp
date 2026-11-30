// Điểm bắt đầu của chương trình server: tạo ChatServer, chờ lệnh thoát từ stdin
// và chuyển các lỗi khởi tạo socket thành thông báo dễ đọc.
#include "ChatServer.h"

#include <iostream>

int main() {
    try {
        // Khởi chạy server trên mọi interface của máy, cổng 8080, backlog 10.
        ChatServer server(8080, 10);    // tạo server trên port 8080 với số lượng đang chờ xử lí là 10 
        server.start();   // tạo socket, bind, listen, khởi động accept loop

        std::cout << "Press Ctrl+C to stop the server." << std::endl;
        // Server tiếp tục chạy cho tới khi người vận hành nhập "exit" hoặc stdin đóng.
        // Chương trình chưa cài signal handler để Ctrl+C gọi stop() một cách tường minh.
        std::string line;
        while (std::getline(std::cin, line)) {
            if (line == "exit") {
                break;
            }
        }

        // Dừng accept loop và giải phóng socket lắng nghe.
        server.stop();   // dừng server 1 cách an toàn 
    } catch (const std::exception& e) {   // bắt exception từ socket/server
        // Các lỗi nghiêm trọng khi tạo/cấu hình socket được báo tại đây.
        std::cerr << "Server error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
