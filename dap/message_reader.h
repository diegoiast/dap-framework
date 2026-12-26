#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace dap {

/**
 * Splits a stream of bytes into messages.
 *
 * A message is a `Content-Length: N` header, an empty line, and N bytes of JSON. The bytes
 * can be appended in any split. Anything which is not a message is skipped, so text printed
 * by a script before it starts the adapter, or a broken message, do not end the session.
 */
class MessageReader {
  public:
    static constexpr std::size_t defaultMaxMessageSize = 64 * 1024 * 1024;

    explicit MessageReader(std::size_t maxMessageSize = defaultMaxMessageSize);

    void append(std::string_view bytes);

    /// The contents of the next message, without its header. Empty if there is none yet.
    std::optional<std::string> next();

    /// Returns the text which was skipped since the last call.
    std::string takeSkippedText();

  private:
    void skip(std::size_t count);
    void consume(std::size_t count);
    std::string_view unread() const;

    std::string buffer;
    std::size_t position = 0;
    std::string skippedText;
    std::size_t maxMessageSize;
};

} // namespace dap
