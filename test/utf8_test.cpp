#include "dap/utf8.h"
#include "test.h"

using dap::toValidUtf8;

#define BAD "\xEF\xBF\xBD"

TEST(validTextDoesNotChange) {
    for (auto text : {"", "abc", "\xD7\xA9", "\xE2\x82\xAC", "\xF0\x9F\x98\x80", "\xED\x9F\xBF",
                      "\xF4\x8F\xBF\xBF", "\xE0\xA0\x80"}) {
        CHECK_EQUAL(toValidUtf8(text), text);
    }
}

TEST(badBytesAreReplaced) {
    CHECK_EQUAL(toValidUtf8("a\xFF"
                            "b"),
                "a" BAD "b");
    CHECK_EQUAL(toValidUtf8("a\x80"
                            "b"),
                "a" BAD "b");
    CHECK_EQUAL(toValidUtf8("\xD7"
                            "b"),
                BAD "b");
    CHECK_EQUAL(toValidUtf8("\xE2\x82"), BAD BAD);
}

TEST(forbiddenSequencesAreReplaced) {
    CHECK_EQUAL(toValidUtf8("\xC0\x80"), BAD BAD);                 // overlong
    CHECK_EQUAL(toValidUtf8("\xE0\x80\x80"), BAD BAD BAD);         // overlong
    CHECK_EQUAL(toValidUtf8("\xED\xA0\x80"), BAD BAD BAD);         // surrogate
    CHECK_EQUAL(toValidUtf8("\xF4\x90\x80\x80"), BAD BAD BAD BAD); // above U+10FFFF
}

TEST_MAIN()
