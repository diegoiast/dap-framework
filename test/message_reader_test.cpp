#include "dap/message_reader.h"
#include "test.h"

using dap::MessageReader;

namespace {

std::string frame(const std::string &contents) {
    return "Content-Length: " + std::to_string(contents.size()) + "\r\n\r\n" + contents;
}

// All the messages, separated by "|"
std::string readAll(MessageReader &reader) {
    auto result = std::string();
    while (auto message = reader.next()) {
        result += *message + "|";
    }
    return result;
}

std::string read(const std::string &bytes) {
    auto reader = MessageReader();
    reader.append(bytes);
    return readAll(reader);
}

} // namespace

TEST(oneMessage) { CHECK_EQUAL(read(frame("{}")), "{}|"); }

TEST(severalMessagesInOneRead) {
    CHECK_EQUAL(read(frame("one") + frame("two") + frame("three")), "one|two|three|");
}

TEST(emptyMessage) { CHECK_EQUAL(read(frame("") + frame("next")), "|next|"); }

TEST(everySplitGivesTheSameResult) {
    auto bytes = "starting...\n" + frame("one") + "noise" + frame("two");
    for (auto size = std::size_t(1); size <= bytes.size(); size++) {
        auto reader = MessageReader();
        auto messages = std::string();
        auto skipped = std::string();
        for (auto i = std::size_t(0); i < bytes.size(); i += size) {
            reader.append(std::string_view(bytes).substr(i, size));
            messages += readAll(reader);
            skipped += reader.takeSkippedText();
        }
        CHECK_EQUAL(messages, "one|two|");
        CHECK_EQUAL(skipped, "starting...\nnoise");
    }
}

TEST(lengthIsInBytes) {
    auto text = std::string("\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D"); // 4 letters, 8 bytes
    CHECK_EQUAL(read("Content-Length: 8\r\n\r\n" + text + frame("next")), text + "|next|");
}

TEST(textBeforeTheHeader) {
    CHECK_EQUAL(read("Running from kit...\r\n" + frame("one")), "one|");
    CHECK_EQUAL(read("Running from kit...\n" + frame("one")), "one|");
    CHECK_EQUAL(read("Running from kit..." + frame("one")), "one|");
    CHECK_EQUAL(read("Time: 10:20\r\n\r\n" + frame("one")), "one|");
}

TEST(otherHeaders) {
    CHECK_EQUAL(read("Content-Length: 3\r\nContent-Type: x\r\n\r\none"), "one|");
    CHECK_EQUAL(read("Content-Type: x\r\nContent-Length: 3\r\n\r\none"), "one|");
}

TEST(spacesAroundTheLength) {
    CHECK_EQUAL(read("Content-Length:3\r\n\r\none"), "one|");
    CHECK_EQUAL(read("Content-Length: \t3 \r\n\r\none"), "one|");
}

TEST(continuesAfterABrokenHeader) {
    for (auto length : {"", "abc", "-5", "3x", "99999999999999999999999999"}) {
        auto broken = std::string("Content-Length: ") + length + "\r\n";
        CHECK_EQUAL(read(broken + "\r\n{}" + frame("next")), "next|");
        CHECK_EQUAL(read(broken + frame("next")), "next|");
    }
}

TEST(continuesAfterAHeaderWhichDoesNotEnd) {
    auto reader = MessageReader();
    reader.append("Content-Length: 5" + std::string(10000, 'x'));
    CHECK_EQUAL(readAll(reader), "");
    CHECK_EQUAL(reader.takeSkippedText().size(), std::size_t(10017));
    reader.append(frame("next"));
    CHECK_EQUAL(readAll(reader), "next|");
}

TEST(continuesAfterAMessageWhichIsTooBig) {
    auto reader = MessageReader(10);
    reader.append(frame("12345678901") + frame("1234567890"));
    CHECK_EQUAL(readAll(reader), "1234567890|");
}

TEST(skippedTextIsReturnedOnce) {
    auto reader = MessageReader();
    reader.append("gdb: error\n");
    CHECK(!reader.next());
    CHECK_EQUAL(reader.takeSkippedText(), "gdb: error\n");
    CHECK_EQUAL(reader.takeSkippedText(), "");
}

TEST_MAIN()
