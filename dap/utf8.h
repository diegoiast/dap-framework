#pragma once

#include <string>
#include <string_view>

namespace dap {

/// Replaces every byte which is not valid UTF-8 with U+FFFD. JSON must be UTF-8, but a debugged
/// program can print anything.
std::string toValidUtf8(std::string_view text);

} // namespace dap
