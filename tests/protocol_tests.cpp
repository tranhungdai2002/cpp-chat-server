#include "Protocol.h"

#include <cstdlib>
#include <iostream>
#include <string>

namespace {

void expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

void testFragmentedFrame() {
    protocol::LineFrameDecoder decoder;
    expect(decoder.append("hello ", 6), "first fragment is accepted");
    expect(!decoder.hasFrame(), "incomplete frame is not emitted");
    expect(decoder.append("world\n", 6), "second fragment is accepted");
    expect(decoder.hasFrame(), "complete frame is emitted");
    expect(decoder.takeFrame() == "hello world", "fragmented frame is reconstructed");
}

void testMultipleFrames() {
    protocol::LineFrameDecoder decoder;
    expect(decoder.append("first\nsecond\n", 13), "multiple frames are accepted");
    expect(decoder.takeFrame() == "first", "first frame remains separate");
    expect(decoder.takeFrame() == "second", "second frame remains separate");
    expect(!decoder.hasFrame(), "all queued frames are consumed");
}

void testFrameLimit() {
    protocol::LineFrameDecoder decoder;
    const std::string too_large(protocol::kMaxFrameSize + 1, 'a');
    expect(!decoder.append(too_large.data(), too_large.size()), "oversized incomplete frame is rejected");
}

void testUsernameValidation() {
    expect(protocol::isValidUsername("Alice"), "normal username is valid");
    expect(!protocol::isValidUsername(""), "empty username is rejected");
    expect(!protocol::isValidUsername(std::string(protocol::kMaxUsernameLength + 1, 'a')),
           "oversized username is rejected");
    expect(!protocol::isValidUsername("Alice\tBob"), "control characters are rejected");
    expect(protocol::normalizeUsername("ALIce") == "alice", "username normalization is case-insensitive");
}

void testMultilineEscaping() {
    expect(protocol::decodeMessage("one\\ntwo\\\\three") == "one\ntwo\\three",
           "escaped newline and backslash are decoded");
}

}  // namespace

int main() {
    testFragmentedFrame();
    testMultipleFrames();
    testFrameLimit();
    testUsernameValidation();
    testMultilineEscaping();
    std::cout << "Protocol tests passed.\n";
}
