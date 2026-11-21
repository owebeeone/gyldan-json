// The table-driven UTF-8 validation pass, on its own and through the parser
// (JSON-4).
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "gyldan/json/detail/utf8.h"
#include "gyldan/json/json.h"
#include "support/parse.h"

namespace {

using namespace std::string_view_literals;
using gyldan::json::SyntaxFault;
using gyldan::json::detail::find_invalid_utf8;
using gyldan::json::detail::Utf8Failure;
using gyldan::json::testing::fault_of;

std::optional<SyntaxFault> fault_in(std::string_view text) {
    const std::optional<Utf8Failure> failure = find_invalid_utf8(text);
    if (!failure) {
        return std::nullopt;
    }
    return failure->fault;
}

std::optional<std::size_t> offset_in(std::string_view text) {
    const std::optional<Utf8Failure> failure = find_invalid_utf8(text);
    if (!failure) {
        return std::nullopt;
    }
    return failure->offset;
}

// The UTF-8 encoding of a code point, written independently of the parser.
std::string encoded(std::uint32_t code_point) {
    std::string bytes;
    if (code_point < 0x80) {
        bytes.push_back(static_cast<char>(code_point));
    } else if (code_point < 0x800) {
        bytes.push_back(static_cast<char>(0xC0 | (code_point >> 6)));
        bytes.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
    } else if (code_point < 0x10000) {
        bytes.push_back(static_cast<char>(0xE0 | (code_point >> 12)));
        bytes.push_back(static_cast<char>(0x80 | ((code_point >> 6) & 0x3F)));
        bytes.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
    } else {
        bytes.push_back(static_cast<char>(0xF0 | (code_point >> 18)));
        bytes.push_back(static_cast<char>(0x80 | ((code_point >> 12) & 0x3F)));
        bytes.push_back(static_cast<char>(0x80 | ((code_point >> 6) & 0x3F)));
        bytes.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
    }
    return bytes;
}

TEST(Utf8, TheTablesAreComputedAtCompileTime) {
    static_assert(!find_invalid_utf8("plain ASCII"sv).has_value());
    static_assert(find_invalid_utf8("\xc0\x80"sv)->fault == SyntaxFault::utf8_overlong);
    SUCCEED();
}

TEST(Utf8, EveryScalarValueIsAccepted) {
    for (std::uint32_t code_point = 0; code_point <= 0x10FFFF; ++code_point) {
        if (code_point >= 0xD800 && code_point <= 0xDFFF) {
            continue;
        }
        const std::string bytes = encoded(code_point);
        if (fault_in(bytes).has_value()) {
            ADD_FAILURE() << "U+" << std::hex << code_point << " refused";
            return;
        }
    }
}

TEST(Utf8, BoundariesOfEachLength) {
    EXPECT_FALSE(fault_in("\x7f"sv));
    EXPECT_FALSE(fault_in("\xc2\x80"sv));
    EXPECT_FALSE(fault_in("\xdf\xbf"sv));
    EXPECT_FALSE(fault_in("\xe0\xa0\x80"sv));
    EXPECT_FALSE(fault_in("\xed\x9f\xbf"sv));
    EXPECT_FALSE(fault_in("\xee\x80\x80"sv));
    EXPECT_FALSE(fault_in("\xef\xbf\xbf"sv));
    EXPECT_FALSE(fault_in("\xf0\x90\x80\x80"sv));
    EXPECT_FALSE(fault_in("\xf4\x8f\xbf\xbf"sv));
    EXPECT_FALSE(fault_in("\x00"sv));
}

TEST(Utf8, OverlongEncodingsAreRefused) {
    EXPECT_EQ(fault_in("\xc0\x80"sv), SyntaxFault::utf8_overlong);         // U+0000
    EXPECT_EQ(fault_in("\xc0\xaf"sv), SyntaxFault::utf8_overlong);         // '/'
    EXPECT_EQ(fault_in("\xc1\xbf"sv), SyntaxFault::utf8_overlong);         // U+007F
    EXPECT_EQ(fault_in("\xe0\x80\x80"sv), SyntaxFault::utf8_overlong);     // U+0000
    EXPECT_EQ(fault_in("\xe0\x9f\xbf"sv), SyntaxFault::utf8_overlong);     // U+07FF
    EXPECT_EQ(fault_in("\xf0\x80\x80\x80"sv), SyntaxFault::utf8_overlong); // U+0000
    EXPECT_EQ(fault_in("\xf0\x8f\xbf\xbf"sv), SyntaxFault::utf8_overlong); // U+FFFF
}

TEST(Utf8, SurrogateCodePointsAreRefused) {
    EXPECT_EQ(fault_in("\xed\xa0\x80"sv), SyntaxFault::utf8_surrogate); // U+D800
    EXPECT_EQ(fault_in("\xed\xaf\xbf"sv), SyntaxFault::utf8_surrogate); // U+DBFF
    EXPECT_EQ(fault_in("\xed\xb0\x80"sv), SyntaxFault::utf8_surrogate); // U+DC00
    EXPECT_EQ(fault_in("\xed\xbf\xbf"sv), SyntaxFault::utf8_surrogate); // U+DFFF
    // CESU-8 style pair for U+10000.
    EXPECT_EQ(fault_in("\xed\xa0\x80\xed\xb0\x80"sv), SyntaxFault::utf8_surrogate);
}

TEST(Utf8, ValuesAboveTheMaximumAreRefused) {
    EXPECT_EQ(fault_in("\xf4\x90\x80\x80"sv), SyntaxFault::utf8_above_maximum); // U+110000
    EXPECT_EQ(fault_in("\xf4\xbf\xbf\xbf"sv), SyntaxFault::utf8_above_maximum);
    EXPECT_EQ(fault_in("\xf5\x80\x80\x80"sv), SyntaxFault::utf8_invalid_byte);
    EXPECT_EQ(fault_in("\xf7\xbf\xbf\xbf"sv), SyntaxFault::utf8_invalid_byte);
    EXPECT_EQ(fault_in("\xf8\x88\x80\x80\x80"sv), SyntaxFault::utf8_invalid_byte);
    EXPECT_EQ(fault_in("\xfc\x84\x80\x80\x80\x80"sv), SyntaxFault::utf8_invalid_byte);
}

TEST(Utf8, BytesThatNeverOccurAreRefused) {
    for (int byte = 0xF5; byte <= 0xFF; ++byte) {
        const std::string text(1, static_cast<char>(byte));
        EXPECT_EQ(fault_in(text), SyntaxFault::utf8_invalid_byte) << byte;
    }
    for (int byte = 0x80; byte <= 0xBF; ++byte) {
        const std::string text = std::string("a") + static_cast<char>(byte);
        EXPECT_EQ(fault_in(text), SyntaxFault::utf8_invalid_byte) << byte;
    }
}

TEST(Utf8, TruncatedSequencesAreRefused) {
    EXPECT_EQ(fault_in("\xc3"sv), SyntaxFault::utf8_truncated);
    EXPECT_EQ(fault_in("\xe2\x82"sv), SyntaxFault::utf8_truncated);
    EXPECT_EQ(fault_in("\xf0\x9d\x84"sv), SyntaxFault::utf8_truncated);
    EXPECT_EQ(fault_in("\xc3x"sv), SyntaxFault::utf8_truncated);
    EXPECT_EQ(fault_in("\xe2\x82x"sv), SyntaxFault::utf8_truncated);
    EXPECT_EQ(fault_in("\xf0\x9d\x84x"sv), SyntaxFault::utf8_truncated);
    EXPECT_EQ(fault_in("\xe2\xc3\xa9"sv), SyntaxFault::utf8_truncated);
    EXPECT_EQ(fault_in("\xe0\xff"sv), SyntaxFault::utf8_truncated);
    EXPECT_EQ(fault_in("\xed"sv), SyntaxFault::utf8_truncated);
    EXPECT_EQ(fault_in("\xf4"sv), SyntaxFault::utf8_truncated);
}

TEST(Utf8, TheOffsetIsTheStartOfTheSequence) {
    EXPECT_EQ(offset_in("abc\xc3"sv), 3U);
    EXPECT_EQ(offset_in("ab\xe2\x82x"sv), 2U);
    EXPECT_EQ(offset_in("\xc3\xa9\xed\xa0\x80"sv), 2U);
    EXPECT_EQ(offset_in("\xc3\xa9\x80"sv), 2U);
    EXPECT_EQ(offset_in("\xe2\x82\xac\xf4\x90\x80\x80"sv), 3U);
}

TEST(Utf8, IsCheckedEverywhereInTheText) {
    // Outside strings, and ahead of any structural fault later in the text.
    EXPECT_EQ(fault_of("[1, \xc0\x80]"sv), SyntaxFault::utf8_overlong);
    EXPECT_EQ(fault_of("{\"a\" 1} \xff"sv), SyntaxFault::utf8_invalid_byte);
    EXPECT_EQ(fault_of("\"ok\" \xed\xa0\x80"sv), SyntaxFault::utf8_surrogate);
    // Valid UTF-8 outside a string is still not JSON.
    EXPECT_EQ(fault_of("\xc3\xa9"sv), SyntaxFault::expected_value);
}

} // namespace
