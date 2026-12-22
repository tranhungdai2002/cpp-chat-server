// Unit tests mức protocol: kiểm tra framing TCP, giới hạn dữ liệu, username
// và quy tắc escape mà không cần mở socket thật.
#include "Protocol.h"

#include <cstdlib>
#include <iostream>
#include <string>

namespace {

// Dừng test ngay khi điều kiện sai để kết quả chỉ ra assertion đầu tiên thất bại.
void expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

// Mô phỏng một frame bị chia thành hai lần recv; decoder phải giữ phần đầu.
void testFragmentedFrame() {
    protocol::LineFrameDecoder decoder;
    expect(decoder.append("hello ", 6), "first fragment is accepted");
    expect(!decoder.hasFrame(), "incomplete frame is not emitted");
    expect(decoder.append("world\n", 6), "second fragment is accepted");
    expect(decoder.hasFrame(), "complete frame is emitted");
    expect(decoder.takeFrame() == "hello world", "fragmented frame is reconstructed");
}

// Mô phỏng một lần recv chứa nhiều frame; từng frame phải giữ đúng thứ tự.
void testMultipleFrames() {
    protocol::LineFrameDecoder decoder;
    expect(decoder.append("first\nsecond\n", 13), "multiple frames are accepted");
    expect(decoder.takeFrame() == "first", "first frame remains separate");
    expect(decoder.takeFrame() == "second", "second frame remains separate");
    expect(!decoder.hasFrame(), "all queued frames are consumed");
}

// Xác nhận frame chưa kết thúc nhưng đã dài quá giới hạn bị từ chối.
void testFrameLimit() {
    protocol::LineFrameDecoder decoder;
    const std::string too_large(protocol::kMaxFrameSize + 1, 'a');
    expect(!decoder.append(too_large.data(), too_large.size()), "oversized incomplete frame is rejected");
}
// kiem tra frame dung tai gioi han
void testFrameAtLimit() {
    protocol::LineFrameDecoder decoder;
    const std::string payload(protocol::kMaxFrameSize, 'a');
    const std::string input = payload + "\n";
    const bool accepted = decoder.append(input.data(), input.size());
    expect(accepted, "frame at maximun size is accpeted");
    expect(decoder.hasFrame(), "frame at maximum size is complete");
    const std::string frame = decoder.takeFrame();
    expect(frame == payload, "frame content matches payload");
}
// kiem tra phia con lai cua ranh gioi
void testCompleteFrameOverLimit() {
    protocol::LineFrameDecoder decoder;
    const std::string payload(protocol::kMaxFrameSize + 1, 'a');
    const std::string input = payload + "\n";
    const bool accepted = decoder.append(input.data(), input.size());
    expect(!accepted, "frame over maximum size is rejected");
}
// Kiểm tra tên rỗng, quá dài, ký tự điều khiển và chuẩn hóa hoa/thường.
void testUsernameValidation() {
    expect(protocol::isValidUsername("Alice"), "normal username is valid");
    expect(!protocol::isValidUsername(""), "empty username is rejected");
    expect(!protocol::isValidUsername(std::string(protocol::kMaxUsernameLength + 1, 'a')),
           "oversized username is rejected");
    expect(!protocol::isValidUsername("Alice\tBob"), "control characters are rejected");
    expect(protocol::normalizeUsername("ALIce") == "alice", "username normalization is case-insensitive");
}

// Kiểm tra giải mã newline và backslash trong payload nhiều dòng.
void testMultilineEscaping() {
    expect(protocol::decodeMessage("one\\ntwo\\\\three") == "one\ntwo\\three",
           "escaped newline and backslash are decoded");
}

}  // namespace

int main() {
    // Chạy toàn bộ kiểm tra; bất kỳ lỗi nào sẽ kết thúc chương trình với mã khác 0.
    testFragmentedFrame();
    testMultipleFrames();
    testFrameLimit();
    testFrameAtLimit();
    testCompleteFrameOverLimit();
    testUsernameValidation();
    testMultilineEscaping();
    std::cout << "Protocol tests passed.\n";
}
