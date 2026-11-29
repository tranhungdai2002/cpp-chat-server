# Build targets cho server, terminal client và bộ unit test protocol.
# CXXFLAGS bật C++17, cảnh báo, pthread và đường dẫn tới các header dự án.
CXX := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -pthread -Iserver/include -Icommon/include
BIN_DIR := bin
SERVER_BIN := $(BIN_DIR)/chat_server
CLIENT_BIN := $(BIN_DIR)/chat_client
TEST_BIN := $(BIN_DIR)/protocol_tests
PROTOCOL_SRC := common/src/Protocol.cpp

# Mặc định build hai chương trình có thể chạy trực tiếp.
all: $(SERVER_BIN) $(CLIENT_BIN)

# Tạo thư mục đầu ra trước khi compiler ghi executable vào đó.
$(BIN_DIR):
	mkdir -p $(BIN_DIR)

# Server cần main, lớp ChatServer và implementation protocol dùng chung.
$(SERVER_BIN): server/src/main.cpp server/src/ChatServer.cpp server/include/ChatServer.h common/include/Protocol.h $(PROTOCOL_SRC) | $(BIN_DIR)
	$(CXX) $(CXXFLAGS) server/src/main.cpp server/src/ChatServer.cpp $(PROTOCOL_SRC) -o $(SERVER_BIN)

# Client hiện là một file độc lập; protocol framing phía gửi được tạo trong client.cpp.
$(CLIENT_BIN): client/src/client.cpp | $(BIN_DIR)
	$(CXX) $(CXXFLAGS) client/src/client.cpp -o $(CLIENT_BIN)

# Bộ test link cùng implementation protocol để kiểm tra decoder/validator.
$(TEST_BIN): tests/protocol_tests.cpp common/include/Protocol.h $(PROTOCOL_SRC) | $(BIN_DIR)
	$(CXX) $(CXXFLAGS) tests/protocol_tests.cpp $(PROTOCOL_SRC) -o $(TEST_BIN)

run-server: $(SERVER_BIN)
	./$(SERVER_BIN)

run-client: $(CLIENT_BIN)
	./$(CLIENT_BIN)

# Chạy bộ protocol_tests; không tự chạy trong target all.
test: $(TEST_BIN)
	./$(TEST_BIN)

# Dọn các executable được tạo trong bin/.
clean:
	rm -rf $(BIN_DIR)

# Khai báo các target tiện ích không tương ứng với tên file trên đĩa.
.PHONY: all clean run-server run-client test
