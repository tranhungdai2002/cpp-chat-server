CXX := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -pthread -Iserver/include -Icommon/include
BIN_DIR := bin
SERVER_BIN := $(BIN_DIR)/chat_server
CLIENT_BIN := $(BIN_DIR)/chat_client
TEST_BIN := $(BIN_DIR)/protocol_tests
PROTOCOL_SRC := common/src/Protocol.cpp

all: $(SERVER_BIN) $(CLIENT_BIN)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

$(SERVER_BIN): server/src/main.cpp server/src/ChatServer.cpp server/include/ChatServer.h common/include/Protocol.h $(PROTOCOL_SRC) | $(BIN_DIR)
	$(CXX) $(CXXFLAGS) server/src/main.cpp server/src/ChatServer.cpp $(PROTOCOL_SRC) -o $(SERVER_BIN)

$(CLIENT_BIN): client/src/client.cpp | $(BIN_DIR)
	$(CXX) $(CXXFLAGS) client/src/client.cpp -o $(CLIENT_BIN)

$(TEST_BIN): tests/protocol_tests.cpp common/include/Protocol.h $(PROTOCOL_SRC) | $(BIN_DIR)
	$(CXX) $(CXXFLAGS) tests/protocol_tests.cpp $(PROTOCOL_SRC) -o $(TEST_BIN)

run-server: $(SERVER_BIN)
	./$(SERVER_BIN)

run-client: $(CLIENT_BIN)
	./$(CLIENT_BIN)

test: $(TEST_BIN)
	./$(TEST_BIN)

clean:
	rm -rf $(BIN_DIR)

.PHONY: all clean run-server run-client test
