#include "dap/message_reader.h"

#include <algorithm>
#include <charconv>
#include <utility>

namespace dap {

namespace {

constexpr std::string_view lengthField = "Content-Length:";
constexpr std::string_view endOfHeader = "\r\n\r\n";
constexpr std::size_t maxHeaderSize = 8 * 1024;

// How many bytes at the end of the text may be the start of a header, which was not fully read
std::size_t partialFieldSize(std::string_view text) {
    auto size = std::min(text.size(), lengthField.size() - 1);
    while (size > 0 && !text.ends_with(lengthField.substr(0, size))) {
        size--;
    }
    return size;
}

// Gets everything after "Content-Length:", up to the empty line
std::optional<std::size_t> parseLength(std::string_view header) {
    auto value = header.substr(0, header.find("\r\n"));
    while (value.starts_with(' ') || value.starts_with('\t')) {
        value.remove_prefix(1);
    }
    while (value.ends_with(' ') || value.ends_with('\t')) {
        value.remove_suffix(1);
    }

    auto length = std::size_t(0);
    auto end = value.data() + value.size();
    auto [last, error] = std::from_chars(value.data(), end, length);
    if (error != std::errc() || last != end) {
        return {};
    }
    return length;
}

} // namespace

MessageReader::MessageReader(std::size_t maxMessageSize) : maxMessageSize(maxMessageSize) {}

void MessageReader::append(std::string_view bytes) {
    buffer.erase(0, position);
    position = 0;
    buffer.append(bytes);
}

std::optional<std::string> MessageReader::next() {
    while (true) {
        auto start = unread().find(lengthField);
        if (start == std::string_view::npos) {
            skip(unread().size() - partialFieldSize(unread()));
            return {};
        }
        skip(start);

        auto headerEnd = unread().find(endOfHeader);
        auto header = unread().substr(0, headerEnd);

        // The first header was broken, and this is the header of the message after it
        auto another = header.find(lengthField, lengthField.size());
        if (another != std::string_view::npos) {
            skip(another);
            continue;
        }

        if (headerEnd == std::string_view::npos) {
            if (header.size() <= maxHeaderSize) {
                return {};
            }
            skip(lengthField.size());
            continue;
        }

        auto length = parseLength(header.substr(lengthField.size()));
        if (!length || *length > maxMessageSize) {
            skip(headerEnd + endOfHeader.size());
            continue;
        }

        auto contents = unread().substr(headerEnd + endOfHeader.size());
        if (contents.size() < *length) {
            return {};
        }
        auto message = std::string(contents.substr(0, *length));
        consume(headerEnd + endOfHeader.size() + *length);
        return message;
    }
}

std::string MessageReader::takeSkippedText() { return std::exchange(skippedText, {}); }

void MessageReader::skip(std::size_t count) {
    skippedText.append(unread().substr(0, count));
    consume(count);
}

void MessageReader::consume(std::size_t count) { position += count; }

std::string_view MessageReader::unread() const {
    return std::string_view(buffer).substr(position);
}

} // namespace dap
