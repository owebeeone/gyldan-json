// Numbers: every integer literal is a BigInt; every other literal is a
// correctly rounded double with its text retained (JSON-6 to JSON-8).
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "gyldan/bigint/bigint.h"
#include "gyldan/json/json.h"
#include "support/parse.h"

namespace {

using gyldan::bigint::BigInt;
using gyldan::bigint::Sign;
using gyldan::json::Document;
using gyldan::json::Kind;
using gyldan::json::KindMismatch;
using gyldan::json::SyntaxFault;
using gyldan::json::testing::fault_of;

TEST(Integer, EverySizeIsABigInt) {
    const char *const literals[] = {
        "0",
        "7",
        "-7",
        "9223372036854775807",
        "9223372036854775808",
        "-9223372036854775808",
        "-9223372036854775809",
        "18446744073709551615",
        "18446744073709551616",
        "340282366920938463463374607431768211456",
        "-1606938044258990275541962092341162602522202993782792835301376",
    };
    for (const char *literal : literals) {
        SCOPED_TRACE(literal);
        const Document document = Document::parse(literal);
        ASSERT_EQ(document.root().kind(), Kind::integer);
        EXPECT_EQ(document.root().as_integer(), BigInt::parse(literal));
        EXPECT_EQ(document.root().as_integer().to_string(), literal);
        EXPECT_EQ(document.root().integer_text(), literal);
    }
}

TEST(Integer, FarBeyondSixtyFourBits) {
    std::string digits = "-";
    digits.append(std::string(2000, '9'));
    const Document document = Document::parse("[" + digits + "]");
    const auto value = (*document.root().as_array().begin()).as_integer();
    EXPECT_EQ(value.to_string(), digits);
    EXPECT_EQ(value.sign(), Sign::negative);
    EXPECT_FALSE(value.to_int64().has_value());
    EXPECT_EQ(value.negated().to_string(), digits.substr(1));
}

TEST(Integer, CallersConvertExplicitly) {
    const Document fits = Document::parse("-9223372036854775808");
    EXPECT_EQ(fits.root().as_integer().to_int64(), std::numeric_limits<std::int64_t>::min());
    const Document does_not_fit = Document::parse("9223372036854775808");
    EXPECT_FALSE(does_not_fit.root().as_integer().to_int64().has_value());
}

TEST(Integer, NegativeZeroIsZeroWithItsText) {
    const Document document = Document::parse("-0");
    ASSERT_EQ(document.root().kind(), Kind::integer);
    EXPECT_TRUE(document.root().as_integer().is_zero());
    EXPECT_EQ(document.root().as_integer(), BigInt());
    EXPECT_EQ(document.root().integer_text(), "-0");
    EXPECT_EQ(Document::parse("0").root().integer_text(), "0");
}

TEST(Integer, IsNotAReal) {
    const Document document = Document::parse("12");
    EXPECT_THROW(static_cast<void>(document.root().as_real()), KindMismatch);
    const Document real = Document::parse("12.0");
    EXPECT_THROW(static_cast<void>(real.root().as_integer()), KindMismatch);
    EXPECT_THROW(static_cast<void>(real.root().integer_text()), KindMismatch);
}

TEST(Real, FractionOrExponentMakesAReal) {
    struct Case {
        const char *text;
        double value;
    };
    const Case cases[] = {
        {"1.0", 1.0},       {"-0.5", -0.5},       {"1e3", 1000.0},  {"1E3", 1000.0},
        {"1e+3", 1000.0},   {"1e-3", 0.001},      {"20e1", 200.0},  {"0e0", 0.0},
        {"123.456e78", 123.456e78}, {"-1.0e+28", -1.0e+28}, {"0.1", 0.1}, {"2.50", 2.5},
    };
    for (const Case &item : cases) {
        SCOPED_TRACE(item.text);
        const Document document = Document::parse(item.text);
        ASSERT_EQ(document.root().kind(), Kind::real);
        EXPECT_EQ(document.root().as_real().value(), item.value);
        EXPECT_EQ(document.root().as_real().text(), item.text);
    }
}

TEST(Real, TextIsRetainedExactly) {
    const Document document =
        Document::parse(R"([1.000, 1E+00, 0.30000000000000000000000000000000001, -0.0])");
    const auto array = document.root().as_array();
    auto element = array.begin();
    EXPECT_EQ((*element).as_real().text(), "1.000");
    EXPECT_EQ((*element).as_real().value(), 1.0);
    ++element;
    EXPECT_EQ((*element).as_real().text(), "1E+00");
    ++element;
    EXPECT_EQ((*element).as_real().text(), "0.30000000000000000000000000000000001");
    EXPECT_EQ((*element).as_real().value(), 0.3);
    ++element;
    EXPECT_EQ((*element).as_real().text(), "-0.0");
    EXPECT_TRUE(std::signbit((*element).as_real().value()));
}

TEST(Real, CorrectlyRounded) {
    // Halfway and near-halfway cases that a naive conversion gets wrong.
    EXPECT_EQ(Document::parse("9007199254740993.0").root().as_real().value(), 9007199254740992.0);
    EXPECT_EQ(Document::parse("9007199254740993.00000000001").root().as_real().value(),
              9007199254740994.0);
    EXPECT_EQ(Document::parse("2.2250738585072011e-308").root().as_real().value(),
              2.2250738585072011e-308);
    EXPECT_EQ(Document::parse("1.7976931348623157e308").root().as_real().value(),
              std::numeric_limits<double>::max());
    EXPECT_EQ(Document::parse("4.9406564584124654e-324").root().as_real().value(),
              std::numeric_limits<double>::denorm_min());
    EXPECT_EQ(Document::parse("2.2250738585072014e-308").root().as_real().value(),
              std::numeric_limits<double>::min());
}

TEST(Real, OverflowIsRefused) {
    EXPECT_EQ(fault_of("1e309"), SyntaxFault::real_out_of_range);
    EXPECT_EQ(fault_of("-1e309"), SyntaxFault::real_out_of_range);
    EXPECT_EQ(fault_of("1.7976931348623159e308"), SyntaxFault::real_out_of_range);
    EXPECT_EQ(fault_of("[1e99999999999999999999999999]"), SyntaxFault::real_out_of_range);
    EXPECT_EQ(fault_of("0.000001e400"), SyntaxFault::real_out_of_range);
    // The largest double's text with more digits still rounds to it.
    EXPECT_EQ(Document::parse("1.7976931348623158e308").root().as_real().value(),
              std::numeric_limits<double>::max());
}

TEST(Real, UnderflowIsZeroOfItsSign) {
    const char *const positives[] = {"1e-400", "0.0000001e-330", "123e-10000000",
                                     "1e-99999999999999999999999"};
    for (const char *text : positives) {
        SCOPED_TRACE(text);
        const double value = Document::parse(text).root().as_real().value();
        EXPECT_EQ(value, 0.0);
        EXPECT_FALSE(std::signbit(value));
    }
    const double negative = Document::parse("-2e-400").root().as_real().value();
    EXPECT_EQ(negative, 0.0);
    EXPECT_TRUE(std::signbit(negative));
    // Large digits with a large negative exponent are not overflow.
    EXPECT_EQ(Document::parse("100000000000000e-500").root().as_real().value(), 0.0);
}

TEST(Real, ZeroWithAnyExponentIsZero) {
    EXPECT_EQ(Document::parse("0e99999").root().as_real().value(), 0.0);
    EXPECT_EQ(Document::parse("0.000e-99999").root().as_real().value(), 0.0);
}

TEST(Number, GrammarRefusals) {
    EXPECT_EQ(fault_of("01"), SyntaxFault::leading_zero);
    EXPECT_EQ(fault_of("-00"), SyntaxFault::leading_zero);
    EXPECT_EQ(fault_of("00.5"), SyntaxFault::leading_zero);
    EXPECT_EQ(fault_of("1."), SyntaxFault::unexpected_end);
    EXPECT_EQ(fault_of("1.e5"), SyntaxFault::invalid_number);
    EXPECT_EQ(fault_of("1e"), SyntaxFault::unexpected_end);
    EXPECT_EQ(fault_of("1e+"), SyntaxFault::unexpected_end);
    EXPECT_EQ(fault_of("-"), SyntaxFault::unexpected_end);
    EXPECT_EQ(fault_of("+1"), SyntaxFault::expected_value);
    EXPECT_EQ(fault_of(".5"), SyntaxFault::expected_value);
    EXPECT_EQ(fault_of("1.5.3"), SyntaxFault::trailing_content);
    EXPECT_EQ(fault_of("NaN"), SyntaxFault::expected_value);
    EXPECT_EQ(fault_of("Infinity"), SyntaxFault::expected_value);
    EXPECT_EQ(fault_of("-Infinity"), SyntaxFault::invalid_number);
    EXPECT_EQ(fault_of("0x10"), SyntaxFault::trailing_content);
}

} // namespace
