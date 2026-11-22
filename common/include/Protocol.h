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
    bool isValidUserName(std::string_view username);
    std::string decodeMessage(std::string_view encoded_message);
    
} 
