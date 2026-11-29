// Triển khai ChatRoom và ChatServer: quản lý socket TCP, phiên client,
// đăng ký username, command và phân phối message.
#include "ChatServer.h"
#include "Protocol.h"

#include <cerrno>
#include <iostream>
#include <netinet/in.h>
#include <sstream>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

namespace {
// send() có thể gửi thiếu bytes; hàm lặp cho tới khi gửi hết hoặc socket lỗi.
bool sendAll(int socket_fd, const std::string& data) {
        std::size_t total_sent = 0;     // số byte đã gửi thành công 

        while (total_sent < data.size()) {     // tiếp tục cho đến khi toàn bộ data dc gửi
            const ssize_t bytes_sent = send(
                socket_fd,                       // file descreptor cuar socket
                data.data() + total_sent,       // vị trí du lieu chua gui
                data.size() - total_sent,       // so byte con lai
                MSG_NOSIGNAL                    // tranh SIGIPE khi socket da dong
            );

            // send() tra ve so byte da gui
            // Gia tri <= 0 nghia la co loi or ket noi da dong
            if (bytes_sent < 0 && errno == EINTR) {
                continue;
            }
            if(bytes_sent <= 0) {
                return false;
            }
            // cong so byte vua gui vao tong so byte da gui.
            total_sent += static_cast<std::size_t>(bytes_sent);;
        }
        return true;     // toan bo chuoi dc gui thanh cong
    }

}  // namespace

bool ChatRoom::addClient(int client_fd, const std::string& username) {
    // Kiểm tra trùng và chèn dưới cùng một lock để hai đăng ký đồng thời
    // không thể cùng chiếm một username.
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& [existing_fd, existing_username] : clients_) {
        (void)existing_fd;
        if (protocol::normalizeUsername(existing_username) == protocol::normalizeUsername(username)) {
            return false;
        }
    }

    clients_[client_fd] = username;
    return true;
}

void ChatRoom::removeClient(int client_fd) {
    // Xóa mapping socket -> username một cách an toàn khi nhiều worker hoạt động.
    std::lock_guard<std::mutex> lock(mutex_);
    clients_.erase(client_fd);
}

void ChatRoom::broadcast(const std::string& message, int sender_fd) const {
    // Gửi cùng nội dung cho các thành viên trong phòng, bỏ qua người gửi nếu được chỉ định.
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& [fd, username] : clients_) {
        (void)username;
        if (fd == sender_fd) {
            continue;
        }

        // if (send(fd, message.c_str(), static_cast<int>(message.size()), 0) < 0) {
        //     perror("send");
        // }
        // giai quyet broadcast message dai khong bi gui thieu
        if(!sendAll(fd, message)) {
            perror("send");
        }
    }
}

std::vector<std::string> ChatRoom::getUsernames() const {
    // Tạo bản sao danh sách tên trong vùng khóa rồi trả về để caller không giữ lock.
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> usernames;
    usernames.reserve(clients_.size());
    for (const auto& [fd, username] : clients_) {
        (void)fd;
        usernames.push_back(username);
    }
    return usernames;
}

int ChatRoom::findClientByUsername(const std::string& username) const {
    // Duyệt danh sách theo username đã chuẩn hóa và trả socket descriptor tương ứng.
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& [fd, name] : clients_) {
        if (protocol::normalizeUsername(name) == protocol::normalizeUsername(username)) {
            return fd;
        }
    }
    return -1;
}

std::string ChatRoom::getUsername(int client_fd) const {
    // Tra username theo socket; chuỗi rỗng báo rằng mapping không còn tồn tại.
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = clients_.find(client_fd);
    if (it == clients_.end()) {
        return "";
    }
    return it->second;
}

bool ChatRoom::contains(int client_fd) const {
    // Kiểm tra membership theo socket descriptor.
    std::lock_guard<std::mutex> lock(mutex_);
    return clients_.find(client_fd) != clients_.end();
}

ChatServer::ChatServer(uint16_t port, int backlog)
    // Chưa tạo socket cho tới khi start() được gọi; trạng thái ban đầu là dừng.
    : server_fd_(-1), port_(port), backlog_(backlog), running_(false) {}

ChatServer::~ChatServer() {
    // RAII: object bị hủy thì yêu cầu server dừng.
    stop();
}

void ChatServer::start() {
    // Mở socket IPv4/TCP, cho phép tái sử dụng địa chỉ, bind mọi interface,
    // bắt đầu listen rồi chạy accept loop trên thread riêng.
    if (running_) {
        return;
    }

    server_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd_ == -1) {
        perror("socket");
        throw std::runtime_error("Failed to create server socket");
    }

    int opt = 1;
    if (setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        perror("setsockopt");
        close(server_fd_);
        server_fd_ = -1;
        throw std::runtime_error("Failed to configure socket options");
    }

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port_);
    server_addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(server_fd_, reinterpret_cast<sockaddr*>(&server_addr), sizeof(server_addr)) == -1) {
        perror("bind");
        close(server_fd_);
        server_fd_ = -1;
        throw std::runtime_error("Failed to bind server socket");
    }

    if (listen(server_fd_, backlog_) == -1) {
        perror("listen");
        close(server_fd_);
        server_fd_ = -1;
        throw std::runtime_error("Failed to listen on socket");
    }

    running_ = true;
    accept_thread_ = std::thread(&ChatServer::acceptLoop, this);
    std::cout << "Chat server is listening on port " << port_ << std::endl;
}

void ChatServer::stop() {
    // Hạ cờ chạy, đóng socket nghe để đánh thức accept(), sau đó join accept thread.
    if (!running_) {
        return;
    }

    running_ = false;

    if (server_fd_ != -1) {
        shutdown(server_fd_, SHUT_RDWR);
        close(server_fd_);
        server_fd_ = -1;
    }

    if (accept_thread_.joinable()) {
        accept_thread_.join();
    }
}

void ChatServer::acceptLoop() {
    // Mỗi accept thành công tạo một socket phiên và một worker detached.
    while (running_) {
        int client_fd = accept(server_fd_, nullptr, nullptr);
        if (!running_) {
            break;
        }

        if (client_fd == -1) {
            perror("accept");
            continue;
        }

        std::cout << "New client connected with fd = " << client_fd << std::endl;
        std::thread client_thread(&ChatServer::handleClient, this, client_fd);
        client_thread.detach();
    }
}

void ChatServer::broadcastMessage(const std::string& message, int sender_fd) {
    // Lớp server ủy quyền gửi tới ChatRoom; lớp này sở hữu danh sách thành viên.
    chat_room_.broadcast(message, sender_fd);
}

ChatServer::FrameReadStatus ChatServer::readFrame(
    int client_fd,
    protocol::LineFrameDecoder& decoder,
    std::string& frame) {
    // recv() chỉ nhận một đoạn bất kỳ của TCP stream; tiếp tục đọc tới khi decoder
    // có frame hoàn chỉnh, peer đóng hoặc dữ liệu vượt giới hạn.
    while (!decoder.hasFrame()) {
        char buffer[4096];
        const ssize_t bytes_read = recv(client_fd, buffer, sizeof(buffer), 0);
        if (bytes_read < 0 && errno == EINTR) {
            continue;
        }
        if (bytes_read <= 0) {
            return FrameReadStatus::Closed;
        }
        if (!decoder.append(buffer, static_cast<std::size_t>(bytes_read))) {
            return FrameReadStatus::TooLarge;
        }
    }

    frame = decoder.takeFrame();
    return FrameReadStatus::Ready;
}

bool ChatServer::handleCommand(int client_fd, const std::string& message, std::string& response) {
    // Các chuỗi bắt đầu bằng '/' là command; response được trả về caller để gửi
    // riêng cho client hiện tại. Command đã nhận diện trả true.
    if (message.empty() || message.front() != '/') {
        return false;
    }

    if (message == "/help") {
        // Trả danh sách command hiện có.
        response = "Available commands: /help, /who, /msg <username> <message>";
        return true;
    }

    if (message == "/who") {
        // Lấy snapshot username online và ghép thành một dòng phản hồi.
        const auto users = chat_room_.getUsernames();
        if (users.empty()) {
            response = "No users online.";
            return true;
        }

        std::ostringstream oss;
        oss << "Online users: ";
        for (size_t i = 0; i < users.size(); ++i) {
            if (i > 0) {
                oss << ", ";
            }
            oss << users[i];
        }
        response = oss.str();
        return true;
    }

    if (message.rfind("/msg ", 0) == 0) {
        // Tách username đích khỏi phần message, tra socket rồi gửi riêng cho
        // người nhận và xác nhận ở phía người gửi.
        std::string payload = message.substr(5);
        const size_t space_pos = payload.find(' ');
        if (space_pos == std::string::npos) {
            response = "Usage: /msg <username> <message>";
            return true;
        }

        const std::string target_name = payload.substr(0, space_pos);
        const std::string target_message = payload.substr(space_pos + 1);
        const int target_fd = chat_room_.findClientByUsername(target_name);
        if (target_fd == -1) {
            response = "User not found.";
            return true;
        }

        const std::string sender_name = chat_room_.getUsername(client_fd);
        const std::string private_message = "[" + sender_name + " -> " + target_name + "]: " + target_message + "\n";
//        send(target_fd, private_message.c_str(), private_message.size(), 0);
        if (!sendAll(target_fd, private_message)) {
            perror("send");
        }
        if (client_fd != target_fd) {
            const std::string self_message = "[you -> " + target_name + "]: " + target_message + "\n";
//            send(client_fd, self_message.c_str(), self_message.size(), 0);
          if(!sendAll(client_fd, self_message)) {
            perror("send");
          }
}

        response = "";
        return true;
    }

    response = "Unknown command. Try /help.";
    return true;
}

void ChatServer::handleClient(int client_fd) {
    // Vòng đời của một kết nối: hỏi/kiểm tra username, xử lý frame và command,
    // rồi gỡ thành viên, phát thông báo rời phòng và đóng socket.
    std::string username;
    protocol::LineFrameDecoder decoder;
    while (true) {
        // Có thể yêu cầu nhập username lại nếu tên không hợp lệ hoặc đã được dùng.
        if (!sendAll(client_fd, "Enter your name:\n")) {
            close(client_fd);
            return;
        }

        std::string username_frame;
        const auto frame_status = readFrame(client_fd, decoder, username_frame);
        if (frame_status != FrameReadStatus::Ready) {
            if (frame_status == FrameReadStatus::TooLarge) {
                sendAll(client_fd, "USERNAME_INVALID\n");
            }
            close(client_fd);
            return;
        }

        username = protocol::trimWhitespace(username_frame);
        if (!protocol::isValidUsername(username)) {
            if (!sendAll(client_fd, "USERNAME_INVALID\n")) {
                perror("send");
                close(client_fd);
                return;
            }
            continue;
        }

        if (chat_room_.addClient(client_fd, username)) {
            if (!sendAll(client_fd, "USERNAME_OK\n")) {
                perror("send");
                chat_room_.removeClient(client_fd);
                close(client_fd);
                return;
            }
            break;
        }

        if (!sendAll(client_fd, "USERNAME_TAKEN\n")) {
            perror("send");
            close(client_fd);
            return;
        }
    }

    broadcastMessage(username + " joined the room\n");

    // Mỗi vòng đọc đúng một frame; nội dung bắt đầu bằng '/' đi vào command
    // handler, nội dung thường được gắn username rồi broadcast.
    while (running_) {
        std::string encoded_message;
        const auto frame_status = readFrame(client_fd, decoder, encoded_message);
        if (frame_status == FrameReadStatus::Closed) {
            std::cout << username << " disconnected" << std::endl;
            break;
        }
        if (frame_status == FrameReadStatus::TooLarge) {
            sendAll(client_fd, "ERROR frame too large\n");
            break;
        }

        const std::string message = protocol::decodeMessage(encoded_message);
        std::string command_response;
        if (handleCommand(client_fd, message, command_response)) {
            if (!command_response.empty()) {
                const std::string response = command_response + "\n";
                if (!sendAll(client_fd, response)) {
                    perror("send");
                    break;
                }
            }
        } else if (!message.empty()) {
            const std::string formatted_message = "[" + username + "]: " + message + "\n";
            std::cout << formatted_message ;
            broadcastMessage(formatted_message, client_fd);
        }
    }

    removeClient(client_fd);
    broadcastMessage(username + " left the room\n");
    close(client_fd);
}

void ChatServer::removeClient(int client_fd) {
    // Đồng bộ phần cleanup ở cấp ChatServer rồi yêu cầu ChatRoom xóa mapping.
    std::lock_guard<std::mutex> lock(clients_mutex_);
    chat_room_.removeClient(client_fd);
}
