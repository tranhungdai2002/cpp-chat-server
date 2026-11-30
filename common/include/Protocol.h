#pragma once

// Khai báo quy ước dữ liệu giữa client và server: username, giới hạn frame,
// escape message nhiều dòng và bộ tách frame cho TCP stream.

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace protocol {

// Giới hạn username và kích thước tối đa của một frame trước newline.
constexpr std::size_t kMaxUsernameLength = 32;
constexpr std::size_t kMaxFrameSize = 4096;

// Xóa các ký tự space/tab/CR/LF ở hai đầu chuỗi, không sửa phần giữa.
std::string trimWhitespace(std::string_view value);
// Chuẩn hóa tên để so sánh không phân biệt chữ hoa/thường.
std::string normalizeUsername(std::string_view username);
// Username hợp lệ phải có độ dài cho phép và không chứa control character.
bool isValidUsername(std::string_view username);

// Khôi phục newline/backslash đã được client escape trong payload chat.
std::string decodeMessage(std::string_view encoded_message);

// Bộ giải mã tách TCP byte stream theo newline. Frame không chứa newline cuối;
// bytes chưa đủ frame được giữ lại cho lần recv tiếp theo.
class LineFrameDecoder {
public:
    // Nối bytes mới vào stream; tách các frame kết thúc bằng '\n'.
    // false báo có frame vượt kMaxFrameSize và decoder bị xóa trạng thái.
    bool append(const char* data, std::size_t size);
    // Cho biết đã có frame hoàn chỉnh để lấy hay chưa.
    bool hasFrame() const noexcept;
    // Lấy frame đầu tiên theo thứ tự; trả chuỗi rỗng nếu hàng đợi đang rỗng.
    std::string takeFrame();
    // Xóa cả dữ liệu đang chờ và các frame đã tách.
    void clear() noexcept;

private:
    // Phần bytes cuối stream chưa có newline kết thúc.
    std::string pending_;
    // Các frame hoàn chỉnh đã tách, chờ caller xử lý.
    std::vector<std::string> frames_;
};

}  // namespace protocol
