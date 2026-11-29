#include "Protocol.h"

#include <cctype>
#include <utility>

namespace protocol {

std::string trimWhitespace(std::string_view value) {
    constexpr std::string_view whitespace = " \t\r\n";
    const std::size_t first = value.find_first_not_of(whitespace);
    if (first == std::string_view::npos) {
        return {};
    }

    const std::size_t last = value.find_last_not_of(whitespace);
    return std::string(value.substr(first, last - first + 1));
}

std::string normalizeUsername(std::string_view username) {
    std::string normalized(username);
    for (char& character : normalized) {
        const auto byte = static_cast<unsigned char>(character);
        character = static_cast<char>(std::tolower(byte));
    }
    return normalized;
}

bool isValidUsername(std::string_view username) {
    if (username.empty() || username.size() > kMaxUsernameLength) {
        return false;
    }

    for (const unsigned char character : username) {
        if (std::iscntrl(character)) {
            return false;
        }
    }
    return true;
}

std::string decodeMessage(std::string_view encoded_message) {
    std::string decoded;
    decoded.reserve(encoded_message.size());

    for (std::size_t i = 0; i < encoded_message.size(); ++i) {
        if (encoded_message[i] == '\\' && i + 1 < encoded_message.size()) {
            const char escaped = encoded_message[i + 1];
            if (escaped == 'n') {
                decoded.push_back('\n');
                ++i;
                continue;
            }
            if (escaped == '\\') {
                decoded.push_back('\\');
                ++i;
                continue;
            }
        }
        decoded.push_back(encoded_message[i]);
    }

    return decoded;
}

bool LineFrameDecoder::append(const char* data, std::size_t size) {
    if (size != 0) {
        pending_.append(data, size);
    }

    std::size_t delimiter = pending_.find('\n');
    while (delimiter != std::string::npos) {
        if (delimiter > kMaxFrameSize) {
            clear();
            return false;
        }

        frames_.push_back(pending_.substr(0, delimiter));
        pending_.erase(0, delimiter + 1);
        delimiter = pending_.find('\n');
    }

    if (pending_.size() > kMaxFrameSize) {
        clear();
        return false;
    }
    return true;
}

bool LineFrameDecoder::hasFrame() const noexcept {
    return !frames_.empty();
}

std::string LineFrameDecoder::takeFrame() {
    if (frames_.empty()) {
        return {};
    }

    std::string frame = std::move(frames_.front());
    frames_.erase(frames_.begin());
    return frame;
}

void LineFrameDecoder::clear() noexcept {
    pending_.clear();
    frames_.clear();
}

}  // namespace protocol
