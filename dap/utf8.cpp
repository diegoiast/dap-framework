#include "dap/utf8.h"

#include <cstddef>

namespace dap {

namespace {

// The size of the character at the start of the text, or 0 if it is not valid
std::size_t characterSize(std::string_view text) {
    auto byte = [&](std::size_t i) { return static_cast<unsigned char>(text[i]); };
    auto first = byte(0);
    if (first < 0x80) {
        return 1;
    }

    auto size = std::size_t(0);
    if (first >= 0xC2 && first <= 0xDF) {
        size = 2;
    } else if (first >= 0xE0 && first <= 0xEF) {
        size = 3;
    } else if (first >= 0xF0 && first <= 0xF4) {
        size = 4;
    }
    if (size == 0 || text.size() < size) {
        return 0;
    }
    for (auto i = std::size_t(1); i < size; i++) {
        if ((byte(i) & 0xC0) != 0x80) {
            return 0;
        }
    }

    auto second = byte(1);
    auto overlong = (first == 0xE0 && second < 0xA0) || (first == 0xF0 && second < 0x90);
    auto surrogate = first == 0xED && second > 0x9F;
    auto tooBig = first == 0xF4 && second > 0x8F;
    return overlong || surrogate || tooBig ? 0 : size;
}

} // namespace

std::string toValidUtf8(std::string_view text) {
    auto result = std::string();
    result.reserve(text.size());
    while (!text.empty()) {
        auto size = characterSize(text);
        if (size == 0) {
            result += "\xEF\xBF\xBD";
            size = 1;
        } else {
            result += text.substr(0, size);
        }
        text.remove_prefix(size);
    }
    return result;
}

} // namespace dap
