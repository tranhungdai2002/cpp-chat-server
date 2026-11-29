#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace protocol {

constexpr std::size_t kMaxUsernameLength = 32;
constexpr std::size_t kMaxFrameSize = 4096;

std::string trimWhitespace(std::string_view value);
std::string normalizeUsername(std::string_view username);
bool isValidUsername(std::string_view username);

std::string decodeMessage(std::string_view encoded_message);

// Incrementally splits a newline-delimited TCP byte stream. A frame excludes
// its trailing newline. The decoder retains incomplete bytes for the next recv.
class LineFrameDecoder {
public:
    bool append(const char* data, std::size_t size);
    bool hasFrame() const noexcept;
    std::string takeFrame();
    void clear() noexcept;

private:
    std::string pending_;
    std::vector<std::string> frames_;
};

}  // namespace protocol
