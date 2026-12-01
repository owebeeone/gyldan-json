// Refusals go through gyldan-base's shared error, with the JSON reason and
// the byte offset, line and column where they were found (JSON-16).
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>

#include <gtest/gtest.h>

#include "gyldan/base/error.h"
#include "gyldan/json/json.h"
#include "support/parse.h"

namespace {

using namespace std::string_view_literals;
using gyldan::base::Damage;
using gyldan::base::Damaged;
using gyldan::json::Document;
using gyldan::json::NestingDepth;
using gyldan::json::ParseError;
using gyldan::json::ParseOptions;
using gyldan::json::SyntaxFault;
using gyldan::json::testing::Refusal;
using gyldan::json::testing::refusal_of;

static_assert(std::is_base_of_v<Damaged, ParseError>);
static_assert(std::is_base_of_v<std::runtime_error, ParseError>);

TEST(ParseOptions, RawNumbersCanBeRefusedBeforeConversion) {
    const ParseOptions options{.allow_numbers = false};
    for (auto token : {"1", "-2", "3.4", "5e6"}) {
        const auto error = refusal_of(token, options);
        ASSERT_TRUE(error);
        EXPECT_EQ(error->fault, SyntaxFault::number_not_allowed);
    }
    const auto document = Document::parse(R"({"data":"123","ok":true})", options);
    EXPECT_EQ(document.root().as_object().find("data")->as_string(), "123");
}

struct Located {
    const char *name;
    std::string_view text;
    Refusal expected;
};

constexpr Located located[] = {
    {"empty text", ""sv, {SyntaxFault::unexpected_end, Damage::cut_short, 0, 1, 1}},
    {"only whitespace", "  \n "sv, {SyntaxFault::unexpected_end, Damage::cut_short, 4, 2, 2}},
    {"trailing comma at the comma", "[1,]"sv,
     {SyntaxFault::trailing_comma, Damage::invalid_value, 2, 1, 3}},
    {"fourth line", "[\n  1,\n  2\n  x]"sv,
     {SyntaxFault::expected_comma_or_end, Damage::invalid_value, 13, 4, 3}},
    {"carriage return and line feed", "{\r\n\"a\": tru}"sv,
     {SyntaxFault::invalid_literal, Damage::invalid_value, 8, 2, 6}},
    {"columns count bytes", "[\"\xc3\xa9\", \xff]"sv,
     {SyntaxFault::utf8_invalid_byte, Damage::invalid_value, 7, 1, 8}},
    {"trailing content", "1 2"sv, {SyntaxFault::trailing_content, Damage::trailing_bytes, 2, 1, 3}},
    {"no value", "x"sv, {SyntaxFault::expected_value, Damage::unknown_kind, 0, 1, 1}},
    {"unterminated string at the end", "\"abc"sv,
     {SyntaxFault::unexpected_end, Damage::cut_short, 4, 1, 5}},
    {"cut literal at the end", "tru"sv, {SyntaxFault::unexpected_end, Damage::cut_short, 3, 1, 4}},
    {"leading zero at the zero", "[-01]"sv,
     {SyntaxFault::leading_zero, Damage::invalid_value, 2, 1, 3}},
    {"missing digit at the byte", "[-a]"sv,
     {SyntaxFault::invalid_number, Damage::invalid_value, 2, 1, 3}},
    {"real out of range at its start", "[ 1e999]"sv,
     {SyntaxFault::real_out_of_range, Damage::invalid_value, 2, 1, 3}},
    {"escape at the backslash", "\"a\\qb\""sv,
     {SyntaxFault::invalid_escape, Damage::invalid_value, 2, 1, 3}},
    {"unicode escape at its backslash", "\"ab\\u12x4\""sv,
     {SyntaxFault::invalid_unicode_escape, Damage::invalid_value, 3, 1, 4}},
    {"unpaired high surrogate at its escape", "\"\\uD800x\""sv,
     {SyntaxFault::unpaired_high_surrogate, Damage::invalid_value, 1, 1, 2}},
    {"mismatched pair at the high escape", "\"x\\uD800\\u0041\""sv,
     {SyntaxFault::unpaired_high_surrogate, Damage::invalid_value, 2, 1, 3}},
    {"unpaired low surrogate at its escape", "\"\\u0041\\uDC00\""sv,
     {SyntaxFault::unpaired_low_surrogate, Damage::invalid_value, 7, 1, 8}},
    {"control character at the byte", "\"a\tb\""sv,
     {SyntaxFault::unescaped_control_character, Damage::invalid_value, 2, 1, 3}},
    {"key expected", "{1:2}"sv, {SyntaxFault::expected_key, Damage::invalid_value, 1, 1, 2}},
    {"colon expected", "{\"a\" 1}"sv, {SyntaxFault::expected_colon, Damage::invalid_value, 5, 1, 6}},
    {"duplicate key at the repeat", "{\n\"a\": 1,\n\"a\": 2\n}"sv,
     {SyntaxFault::duplicate_key, Damage::invalid_value, 10, 3, 1}},
    {"utf-8 at the start of the sequence", "\n\n  \"\xe2\x82\""sv,
     {SyntaxFault::utf8_truncated, Damage::invalid_value, 5, 3, 4}},
    {"overlong", "[\xc0\x80]"sv, {SyntaxFault::utf8_overlong, Damage::invalid_value, 1, 1, 2}},
};

TEST(Error, FaultDamageAndPosition) {
    for (const Located &item : located) {
        SCOPED_TRACE(item.name);
        EXPECT_EQ(refusal_of(item.text), std::optional<Refusal>(item.expected));
    }
}

TEST(Error, NestingTooDeepAtTheOpeningBracket) {
    const ParseOptions options{NestingDepth::levels(2)};
    EXPECT_EQ(refusal_of("[\n [\n  [1]]]", options),
              std::optional<Refusal>(
                  Refusal{SyntaxFault::nesting_too_deep, Damage::invalid_value, 7, 3, 3}));
}

TEST(Error, CaughtAsTheSharedError) {
    try {
        static_cast<void>(Document::parse("[1,\n2,\n"));
        FAIL() << "accepted";
    } catch (const Damaged &error) {
        EXPECT_EQ(error.reason(), Damage::cut_short);
        const std::string message = error.what();
        EXPECT_NE(message.find("ends before"), std::string::npos) << message;
        EXPECT_NE(message.find("byte 7, line 3, column 1"), std::string::npos) << message;
    }
}

TEST(Error, EveryFaultIsDescribed) {
    for (int fault = static_cast<int>(SyntaxFault::unexpected_end);
         fault <= static_cast<int>(SyntaxFault::number_not_allowed); ++fault) {
        const SyntaxFault value = static_cast<SyntaxFault>(fault);
        EXPECT_NE(std::string_view(gyldan::json::describe(value)),
                  "the text is not strict JSON")
            << fault;
        const ParseError error(value, gyldan::json::detail::position_of("x", 0));
        EXPECT_EQ(error.fault(), value);
        EXPECT_EQ(error.reason(), gyldan::json::damage_of(value));
    }
}

} // namespace
