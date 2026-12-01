// Strings: every escape decoded, surrogate pairs combined, lone or
// mismatched surrogates and unescaped control characters refused (JSON-3, JSON-5).
#include <stdexcept>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "gyldan/json/json.h"
#include "support/parse.h"

namespace {

using namespace std::string_view_literals;
using gyldan::json::Document;
using gyldan::json::Kind;
using gyldan::json::KindMismatch;
using gyldan::json::SyntaxFault;
using gyldan::json::testing::fault_of;

std::string decoded(std::string_view text) {
    const Document document = Document::parse(text);
    return std::string(document.root().as_string());
}

TEST(String, PlainTextIsCopiedAsIs) {
    EXPECT_EQ(decoded(R"("")"), "");
    EXPECT_EQ(decoded(R"("hello, world")"), "hello, world");
    EXPECT_EQ(decoded("\"\xe2\x82\xac \xf0\x9d\x84\x9e \xc3\xa9\""), "\xe2\x82\xac \xf0\x9d\x84\x9e \xc3\xa9");
    EXPECT_EQ(decoded("\"\x7f\""), "\x7f");
}

TEST(String, EveryShortEscape) {
    EXPECT_EQ(decoded(R"("\"")"), "\"");
    EXPECT_EQ(decoded(R"("\\")"), "\\");
    EXPECT_EQ(decoded(R"("\/")"), "/");
    EXPECT_EQ(decoded(R"("\b")"), "\b");
    EXPECT_EQ(decoded(R"("\f")"), "\f");
    EXPECT_EQ(decoded(R"("\n")"), "\n");
    EXPECT_EQ(decoded(R"("\r")"), "\r");
    EXPECT_EQ(decoded(R"("\t")"), "\t");
    EXPECT_EQ(decoded(R"("a\"b\\c\/d\be\ff\ng\rh\ti")"), "a\"b\\c/d\be\ff\ng\rh\ti");
}

TEST(String, UnicodeEscapesInEveryLength) {
    EXPECT_EQ(decoded(R"("A")"), "A");
    EXPECT_EQ(decoded(R"("\u007F")"), "\x7f");
    EXPECT_EQ(decoded(R"("\u0080")"), "\xc2\x80");
    EXPECT_EQ(decoded(R"("é")"), "\xc3\xa9");
    EXPECT_EQ(decoded(R"("߿")"), "\xdf\xbf");
    EXPECT_EQ(decoded(R"("ࠀ")"), "\xe0\xa0\x80");
    EXPECT_EQ(decoded(R"("€")"), "\xe2\x82\xac");
    EXPECT_EQ(decoded(R"("퟿")"), "\xed\x9f\xbf");
    EXPECT_EQ(decoded(R"("")"), "\xee\x80\x80");
    EXPECT_EQ(decoded(R"("￿")"), "\xef\xbf\xbf");
    EXPECT_EQ(decoded(R"("ꯍꯍ")"), "\xea\xaf\x8d\xea\xaf\x8d");
}

TEST(String, EscapedNulIsKept) {
    const std::string value = decoded(R"("a\u0000b")");
    EXPECT_EQ(value, "a\0b"sv);
    EXPECT_EQ(value.size(), 3U);
}

TEST(String, QuotingPreservesUtf8AndEscapesControls) {
    const auto text = "\"\\/\b\f\n\r\t\0\x1f\x7f\xc3\xa9\xf0\x9f\x98\x80"sv;
    const auto quoted = gyldan::json::quote_string(text);
    EXPECT_EQ(quoted, "\"\\\"\\\\/\\b\\f\\n\\r\\t\\u0000\\u001f\x7f\xc3\xa9\xf0\x9f\x98\x80\"");
    EXPECT_EQ(decoded(quoted), text);
    EXPECT_THROW(gyldan::json::quote_string("\xc0\xaf"), std::invalid_argument);
}

TEST(String, SurrogatePairsCombine) {
    EXPECT_EQ(decoded(R"("𐀀")"), "\xf0\x90\x80\x80");      // U+10000
    EXPECT_EQ(decoded(R"("𝄞")"), "\xf0\x9d\x84\x9e");      // U+1D11E
    EXPECT_EQ(decoded(R"("😀")"), "\xf0\x9f\x98\x80");      // U+1F600
    EXPECT_EQ(decoded(R"("􏿿")"), "\xf4\x8f\xbf\xbf");      // U+10FFFF
    EXPECT_EQ(decoded(R"("x𐐷y")"), "x\xf0\x90\x90\xb7y");  // U+10437
}

TEST(String, LoneOrMismatchedSurrogatesAreRefused) {
    EXPECT_EQ(fault_of(R"("\uD800")"), SyntaxFault::unpaired_high_surrogate);
    EXPECT_EQ(fault_of(R"("\uDBFFx")"), SyntaxFault::unpaired_high_surrogate);
    EXPECT_EQ(fault_of(R"("\uD800\n")"), SyntaxFault::unpaired_high_surrogate);
    EXPECT_EQ(fault_of(R"("\uD800A")"), SyntaxFault::unpaired_high_surrogate);
    EXPECT_EQ(fault_of(R"("\uD800\uD800")"), SyntaxFault::unpaired_high_surrogate);
    EXPECT_EQ(fault_of(R"("\uDC00")"), SyntaxFault::unpaired_low_surrogate);
    EXPECT_EQ(fault_of(R"("\uDFFF\uD800")"), SyntaxFault::unpaired_low_surrogate);
    EXPECT_EQ(fault_of(R"("𐀀\uDC00")"), SyntaxFault::unpaired_low_surrogate);
    // A text that ends inside the pair is cut short, not unpaired.
    EXPECT_EQ(fault_of(R"("\uD800)"), SyntaxFault::unexpected_end);
    EXPECT_EQ(fault_of(R"("\uD800\)"), SyntaxFault::unexpected_end);
    EXPECT_EQ(fault_of(R"("\uD800\uDC)"), SyntaxFault::unexpected_end);
}

TEST(String, MalformedEscapesAreRefused) {
    EXPECT_EQ(fault_of(R"("\a")"), SyntaxFault::invalid_escape);
    EXPECT_EQ(fault_of(R"("\x41")"), SyntaxFault::invalid_escape);
    EXPECT_EQ(fault_of(R"("\U0041")"), SyntaxFault::invalid_escape);
    EXPECT_EQ(fault_of(R"("\'")"), SyntaxFault::invalid_escape);
    EXPECT_EQ(fault_of(R"("\0")"), SyntaxFault::invalid_escape);
    EXPECT_EQ(fault_of(R"("\u12")"), SyntaxFault::invalid_unicode_escape);
    EXPECT_EQ(fault_of(R"("\u12G4")"), SyntaxFault::invalid_unicode_escape);
    EXPECT_EQ(fault_of(R"("\u-123")"), SyntaxFault::invalid_unicode_escape);
    EXPECT_EQ(fault_of(R"("\u 123")"), SyntaxFault::invalid_unicode_escape);
    EXPECT_EQ(fault_of(R"("\u12)"), SyntaxFault::unexpected_end);
    EXPECT_EQ(fault_of(R"("\)"), SyntaxFault::unexpected_end);
}

TEST(String, EveryUnescapedControlCharacterIsRefused) {
    for (int code = 0; code < 0x20; ++code) {
        std::string text = "\"a";
        text.push_back(static_cast<char>(code));
        text.append("b\"");
        SCOPED_TRACE(code);
        EXPECT_EQ(fault_of(text), SyntaxFault::unescaped_control_character);
    }
    EXPECT_NO_THROW(static_cast<void>(Document::parse("\" \"")));
}

TEST(String, UnterminatedIsCutShort) {
    EXPECT_EQ(fault_of(R"(")"), SyntaxFault::unexpected_end);
    EXPECT_EQ(fault_of(R"("abc)"), SyntaxFault::unexpected_end);
    EXPECT_EQ(fault_of(R"("abc\")"), SyntaxFault::unexpected_end);
}

TEST(String, KeysAreDecodedToo) {
    const Document document = Document::parse(R"({"A\n": 1, "𝄞": 2})");
    const auto object = document.root().as_object();
    auto member = object.begin();
    EXPECT_EQ((*member).key(), "A\n");
    ++member;
    EXPECT_EQ((*member).key(), "\xf0\x9d\x84\x9e");
    EXPECT_TRUE(object.find("A\n").has_value());
    EXPECT_FALSE(object.find("\\u0041\\n").has_value());
}

TEST(String, IsNotAnotherKind) {
    const Document document = Document::parse(R"("1")");
    EXPECT_EQ(document.root().kind(), Kind::string);
    EXPECT_THROW(static_cast<void>(document.root().as_integer()), KindMismatch);
    EXPECT_THROW(static_cast<void>(document.root().as_bool()), KindMismatch);
}

} // namespace
