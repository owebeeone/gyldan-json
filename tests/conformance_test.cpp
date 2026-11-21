// The categories of the public JSONTestSuite (must accept, must reject,
// implementation-defined), with hand-written cases named after the suite's
// files. Nothing is downloaded; the cases are written here (JSON-19).
#include <array>
#include <cmath>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "gyldan/json/json.h"
#include "support/parse.h"

namespace {

using namespace std::string_view_literals;
using gyldan::json::Document;
using gyldan::json::Kind;
using gyldan::json::SyntaxFault;
using gyldan::json::testing::fault_of;

struct Accepted {
    const char *name;
    std::string_view text;
};

struct Refused {
    const char *name;
    std::string_view text;
    SyntaxFault fault;
};

// y_: RFC 8259 requires these to be accepted.
constexpr std::array accepted{
    Accepted{"y_array_arraysWithSpaces", "[[]   ]"sv},
    Accepted{"y_array_empty", "[]"sv},
    Accepted{"y_array_empty-string", R"([""])"sv},
    Accepted{"y_array_false", "[false]"sv},
    Accepted{"y_array_heterogeneous", R"([null, 1, "1", {}])"sv},
    Accepted{"y_array_null", "[null]"sv},
    Accepted{"y_array_with_1_and_newline", "[1\n]"sv},
    Accepted{"y_array_with_leading_space", " [1]"sv},
    Accepted{"y_array_with_several_null", "[1,null,null,null,2]"sv},
    Accepted{"y_array_with_trailing_space", "[2] "sv},
    Accepted{"y_number", "[123e65]"sv},
    Accepted{"y_number_0e+1", "[0e+1]"sv},
    Accepted{"y_number_0e1", "[0e1]"sv},
    Accepted{"y_number_after_space", "[ 4]"sv},
    Accepted{"y_number_double_close_to_zero",
             "[-0.000000000000000000000000000000000000000000000000000000000000000000000000000001]"sv},
    Accepted{"y_number_int_with_exp", "[20e1]"sv},
    Accepted{"y_number_minus_zero", "[-0]"sv},
    Accepted{"y_number_negative_int", "[-123]"sv},
    Accepted{"y_number_negative_one", "[-1]"sv},
    Accepted{"y_number_negative_zero", "[-0]"sv},
    Accepted{"y_number_real_capital_e", "[1E22]"sv},
    Accepted{"y_number_real_capital_e_neg_exp", "[1E-2]"sv},
    Accepted{"y_number_real_capital_e_pos_exp", "[1E+2]"sv},
    Accepted{"y_number_real_exponent", "[123e45]"sv},
    Accepted{"y_number_real_fraction_exponent", "[123.456e78]"sv},
    Accepted{"y_number_real_neg_exp", "[1e-2]"sv},
    Accepted{"y_number_real_pos_exponent", "[1e+2]"sv},
    Accepted{"y_number_simple_int", "[123]"sv},
    Accepted{"y_number_simple_real", "[123.456789]"sv},
    Accepted{"y_object", R"({"asd":"sdf", "dfg":"fgh"})"sv},
    Accepted{"y_object_basic", R"({"asd":"sdf"})"sv},
    Accepted{"y_object_empty", "{}"sv},
    Accepted{"y_object_empty_key", R"({"":0})"sv},
    Accepted{"y_object_escaped_null_in_key", R"({"foo\u0000bar": 42})"sv},
    Accepted{"y_object_extreme_numbers", R"({ "min": -1.0e+28, "max": 1.0e+28 })"sv},
    Accepted{"y_object_long_strings",
             R"({"x":[{"id": "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"}], "id": "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"})"sv},
    Accepted{"y_object_simple", R"({"a":[]})"sv},
    Accepted{"y_object_string_unicode", R"({"title":"\u041f\u043e\u043b\u0442\u043e\u0440\u0430"})"sv},
    Accepted{"y_object_with_newlines", "{\n\"a\": \"b\"\n}"sv},
    Accepted{"y_string_1_2_3_bytes_UTF-8_sequences", R"(["\u0060\u012a\u12AB"])"sv},
    Accepted{"y_string_accepted_surrogate_pair", R"(["\uD801\udc37"])"sv},
    Accepted{"y_string_allowed_escapes", R"(["\"\\\/\b\f\n\r\t"])"sv},
    Accepted{"y_string_backslash_and_u_escaped_zero", R"(["\\u0000"])"sv},
    Accepted{"y_string_comments", R"(["a/*b*/c/*d//e"])"sv},
    Accepted{"y_string_escaped_control_character", R"(["\u0012"])"sv},
    Accepted{"y_string_in_array", R"(["asd"])"sv},
    Accepted{"y_string_last_surrogates_1_and_2", R"(["\uDBFF\uDFFF"])"sv},
    Accepted{"y_string_nonCharacterInUTF-8_U+FFFF", "[\"\xef\xbf\xbf\"]"sv},
    Accepted{"y_string_null_escape", R"(["\u0000"])"sv},
    Accepted{"y_string_space", R"(" ")"sv},
    Accepted{"y_string_two-byte-utf-8", R"(["\u0123"])"sv},
    Accepted{"y_string_uEscape", R"(["\u0061\u30af\u30EA\u30b9"])"sv},
    Accepted{"y_string_unescaped_char_delete", "[\"\x7f\"]"sv},
    Accepted{"y_string_unicode_U+10FFFE_nonchar", R"(["\uDBFF\uDFFE"])"sv},
    Accepted{"y_string_utf8", "[\"\xe2\x82\xac\xf0\x9d\x84\x9e\"]"sv},
    Accepted{"y_structure_lonely_false", "false"sv},
    Accepted{"y_structure_lonely_int", "42"sv},
    Accepted{"y_structure_lonely_negative_real", "-0.1"sv},
    Accepted{"y_structure_lonely_null", "null"sv},
    Accepted{"y_structure_lonely_string", R"("asd")"sv},
    Accepted{"y_structure_lonely_true", "true"sv},
    Accepted{"y_structure_string_empty", R"("")"sv},
    Accepted{"y_structure_trailing_newline", "[\"a\"]\n"sv},
    Accepted{"y_structure_true_in_array", "[true]"sv},
    Accepted{"y_structure_whitespace_array", " [] "sv},
    Accepted{"all_four_whitespace_characters", " \t\r\n[ \t\r\n1 \t\r\n] \t\r\n"sv},
};

// n_: RFC 8259 requires these to be refused. Each is refused with the named
// fault. UTF-8 is checked over the whole text first, so a UTF-8 fault wins
// over any structural one.
constexpr std::array refused{
    Refused{"n_array_1_true_without_comma", "[1 true]"sv, SyntaxFault::expected_comma_or_end},
    Refused{"n_array_a_invalid_utf8", "[a\xe5]"sv, SyntaxFault::utf8_truncated},
    Refused{"n_array_colon_instead_of_comma", R"(["": 1])"sv, SyntaxFault::expected_comma_or_end},
    Refused{"n_array_comma_after_close", R"([""],)"sv, SyntaxFault::trailing_content},
    Refused{"n_array_comma_and_number", "[,1]"sv, SyntaxFault::expected_value},
    Refused{"n_array_double_comma", "[1,,2]"sv, SyntaxFault::expected_value},
    Refused{"n_array_extra_close", R"(["x"]])"sv, SyntaxFault::trailing_content},
    Refused{"n_array_extra_comma", R"(["",])"sv, SyntaxFault::trailing_comma},
    Refused{"n_array_incomplete", R"(["x")"sv, SyntaxFault::unexpected_end},
    Refused{"n_array_incomplete_invalid_value", "[x"sv, SyntaxFault::expected_value},
    Refused{"n_array_inner_array_no_comma", "[3[4]]"sv, SyntaxFault::expected_comma_or_end},
    Refused{"n_array_items_separated_by_semicolon", "[1:2]"sv,
            SyntaxFault::expected_comma_or_end},
    Refused{"n_array_just_comma", "[,]"sv, SyntaxFault::expected_value},
    Refused{"n_array_just_minus", "[-]"sv, SyntaxFault::invalid_number},
    Refused{"n_array_missing_value", R"([   , ""])"sv, SyntaxFault::expected_value},
    Refused{"n_array_newlines_unclosed", "[\"a\",\n4\n,1,"sv, SyntaxFault::unexpected_end},
    Refused{"n_array_number_and_comma", "[1,]"sv, SyntaxFault::trailing_comma},
    Refused{"n_array_number_and_several_commas", "[1,,]"sv, SyntaxFault::expected_value},
    Refused{"n_array_star_inside", "[*]"sv, SyntaxFault::expected_value},
    Refused{"n_array_unclosed", R"([""])"sv.substr(0, 3), SyntaxFault::unexpected_end},
    Refused{"n_array_unclosed_trailing_comma", "[1,"sv, SyntaxFault::unexpected_end},
    Refused{"n_array_unclosed_with_object_inside", "[{}"sv, SyntaxFault::unexpected_end},
    Refused{"n_incomplete_false", "[fals]"sv, SyntaxFault::invalid_literal},
    Refused{"n_incomplete_null", "[nul]"sv, SyntaxFault::invalid_literal},
    Refused{"n_incomplete_true", "[tru]"sv, SyntaxFault::invalid_literal},
    Refused{"n_number_++", "[++1234]"sv, SyntaxFault::expected_value},
    Refused{"n_number_+1", "[+1]"sv, SyntaxFault::expected_value},
    Refused{"n_number_+Inf", "[+Inf]"sv, SyntaxFault::expected_value},
    Refused{"n_number_-01", "[-01]"sv, SyntaxFault::leading_zero},
    Refused{"n_number_-1.0.", "[-1.0.]"sv, SyntaxFault::expected_comma_or_end},
    Refused{"n_number_-2.", "[-2.]"sv, SyntaxFault::invalid_number},
    Refused{"n_number_-NaN", "[-NaN]"sv, SyntaxFault::invalid_number},
    Refused{"n_number_.-1", "[.-1]"sv, SyntaxFault::expected_value},
    Refused{"n_number_.2e-3", "[.2e-3]"sv, SyntaxFault::expected_value},
    Refused{"n_number_0.1.2", "[0.1.2]"sv, SyntaxFault::expected_comma_or_end},
    Refused{"n_number_0.3e+", "[0.3e+]"sv, SyntaxFault::invalid_number},
    Refused{"n_number_0.3e", "[0.3e]"sv, SyntaxFault::invalid_number},
    Refused{"n_number_0.e1", "[0.e1]"sv, SyntaxFault::invalid_number},
    Refused{"n_number_0_capital_E+", "[0E+]"sv, SyntaxFault::invalid_number},
    Refused{"n_number_0_capital_E", "[0E]"sv, SyntaxFault::invalid_number},
    Refused{"n_number_1.0e-", "[1.0e-]"sv, SyntaxFault::invalid_number},
    Refused{"n_number_1_000", "[1 000.0]"sv, SyntaxFault::expected_comma_or_end},
    Refused{"n_number_1eE2", "[1eE2]"sv, SyntaxFault::invalid_number},
    Refused{"n_number_2.e+3", "[2.e+3]"sv, SyntaxFault::invalid_number},
    Refused{"n_number_9.e+", "[9.e+]"sv, SyntaxFault::invalid_number},
    Refused{"n_number_Inf", "[Inf]"sv, SyntaxFault::expected_value},
    Refused{"n_number_NaN", "[NaN]"sv, SyntaxFault::expected_value},
    Refused{"n_number_U+FF11_fullwidth_digit_one", "[\xef\xbc\x91]"sv,
            SyntaxFault::expected_value},
    Refused{"n_number_expression", "[1+2]"sv, SyntaxFault::expected_comma_or_end},
    Refused{"n_number_hex_1_digit", "[0x1]"sv, SyntaxFault::expected_comma_or_end},
    Refused{"n_number_infinity", "[Infinity]"sv, SyntaxFault::expected_value},
    Refused{"n_number_invalid-utf-8-in-exponent", "[1e1\xe5]"sv, SyntaxFault::utf8_truncated},
    Refused{"n_number_minus_infinity", "[-Infinity]"sv, SyntaxFault::invalid_number},
    Refused{"n_number_minus_sign_with_trailing_garbage", "[-foo]"sv,
            SyntaxFault::invalid_number},
    Refused{"n_number_neg_int_starting_with_zero", "[-012]"sv, SyntaxFault::leading_zero},
    Refused{"n_number_neg_real_without_int_part", "[-.123]"sv, SyntaxFault::invalid_number},
    Refused{"n_number_real_without_fractional_part", "[1.]"sv, SyntaxFault::invalid_number},
    Refused{"n_number_starting_with_dot", "[.123]"sv, SyntaxFault::expected_value},
    Refused{"n_number_with_leading_zero", "[012]"sv, SyntaxFault::leading_zero},
    Refused{"n_object_bad_value", R"(["x", truth])"sv, SyntaxFault::invalid_literal},
    Refused{"n_object_comma_instead_of_colon", R"({"x", null})"sv, SyntaxFault::expected_colon},
    Refused{"n_object_double_colon", R"({"x"::"b"})"sv, SyntaxFault::expected_value},
    Refused{"n_object_garbage_at_end", R"({"a":"a" 123})"sv, SyntaxFault::expected_comma_or_end},
    Refused{"n_object_key_with_single_quotes", "{key: 'value'}"sv, SyntaxFault::expected_key},
    Refused{"n_object_lone_continuation_byte_in_key_and_trailing_comma",
            "{\"\xb9\":\"0\",}"sv, SyntaxFault::utf8_invalid_byte},
    Refused{"n_object_missing_colon", R"({"a" b})"sv, SyntaxFault::expected_colon},
    Refused{"n_object_missing_key", R"({:"b"})"sv, SyntaxFault::expected_key},
    Refused{"n_object_missing_semicolon", R"({"a" "b"})"sv, SyntaxFault::expected_colon},
    Refused{"n_object_missing_value", R"({"a":)"sv, SyntaxFault::unexpected_end},
    Refused{"n_object_no-colon", R"({"a")"sv, SyntaxFault::unexpected_end},
    Refused{"n_object_non_string_key", "{1:1}"sv, SyntaxFault::expected_key},
    Refused{"n_object_repeated_null_null", "{null:null,null:null}"sv, SyntaxFault::expected_key},
    Refused{"n_object_several_trailing_commas", R"({"id":0,,,,,})"sv, SyntaxFault::expected_key},
    Refused{"n_object_single_quote", "{'a':0}"sv, SyntaxFault::expected_key},
    Refused{"n_object_trailing_comma", R"({"id":0,})"sv, SyntaxFault::trailing_comma},
    Refused{"n_object_trailing_comment", R"({"a":"b"}/**/)"sv, SyntaxFault::trailing_content},
    Refused{"n_object_trailing_comment_slash_open", R"({"a":"b"}//)"sv,
            SyntaxFault::trailing_content},
    Refused{"n_object_two_commas_in_a_row", R"({"a":"b",,"c":"d"})"sv, SyntaxFault::expected_key},
    Refused{"n_object_unquoted_key", R"({a: "b"})"sv, SyntaxFault::expected_key},
    Refused{"n_object_unterminated-value", R"({"a":"a)"sv, SyntaxFault::unexpected_end},
    Refused{"n_object_with_trailing_garbage", R"({"a": true} "x")"sv,
            SyntaxFault::trailing_content},
    Refused{"n_single_space", " "sv, SyntaxFault::unexpected_end},
    Refused{"n_string_1_surrogate_then_escape", R"(["\uD800\"])"sv,
            SyntaxFault::unpaired_high_surrogate},
    Refused{"n_string_1_surrogate_then_escape_u", R"(["\uD800\u"])"sv,
            SyntaxFault::invalid_unicode_escape},
    Refused{"n_string_1_surrogate_then_escape_u1", R"(["\uD800\u1"])"sv,
            SyntaxFault::invalid_unicode_escape},
    Refused{"n_string_1_surrogate_then_escape_u1x", R"(["\uD800\u1x"])"sv,
            SyntaxFault::invalid_unicode_escape},
    Refused{"n_string_accentuated_char_no_quotes", "[\xc3\xa9]"sv, SyntaxFault::expected_value},
    Refused{"n_string_backslash_00", "[\"\\\x00\"]"sv, SyntaxFault::invalid_escape},
    Refused{"n_string_escape_x", R"(["\x00"])"sv, SyntaxFault::invalid_escape},
    Refused{"n_string_escaped_backslash_bad", R"(["\\\"])"sv, SyntaxFault::unexpected_end},
    Refused{"n_string_escaped_ctrl_char_tab", "[\"\\\t\"]"sv, SyntaxFault::invalid_escape},
    Refused{"n_string_escaped_emoji", "[\"\\\xf0\x9f\x8c\x80\"]"sv, SyntaxFault::invalid_escape},
    Refused{"n_string_incomplete_escape", R"(["\"])"sv, SyntaxFault::unexpected_end},
    Refused{"n_string_incomplete_escaped_character", R"(["\u00A"])"sv,
            SyntaxFault::invalid_unicode_escape},
    Refused{"n_string_incomplete_surrogate", R"(["\uD834\uDd"])"sv,
            SyntaxFault::invalid_unicode_escape},
    Refused{"n_string_incomplete_surrogate_escape_invalid", R"(["\uD800\uD800\x"])"sv,
            SyntaxFault::unpaired_high_surrogate},
    Refused{"n_string_invalid-utf-8-in-escape", "[\"\\u\xe5\"]"sv, SyntaxFault::utf8_truncated},
    Refused{"n_string_invalid_backslash_esc", R"(["\a"])"sv, SyntaxFault::invalid_escape},
    Refused{"n_string_invalid_unicode_escape", R"(["\uqqqq"])"sv,
            SyntaxFault::invalid_unicode_escape},
    Refused{"n_string_invalid_utf8_after_escape", "[\"\\\xe5\"]"sv, SyntaxFault::utf8_truncated},
    Refused{"n_string_leading_uescaped_thinspace", R"([\u0020"asd"])"sv,
            SyntaxFault::expected_value},
    Refused{"n_string_lone_utf8_continuation_byte", "[\"\x81\"]"sv,
            SyntaxFault::utf8_invalid_byte},
    Refused{"n_string_no_quotes_with_bad_escape", R"([\n])"sv, SyntaxFault::expected_value},
    Refused{"n_string_single_doublequote", "\""sv, SyntaxFault::unexpected_end},
    Refused{"n_string_single_quote", "['single quote']"sv, SyntaxFault::expected_value},
    Refused{"n_string_single_string_no_double_quotes", "abc"sv, SyntaxFault::expected_value},
    Refused{"n_string_start_escape_unclosed", R"(["\)"sv, SyntaxFault::unexpected_end},
    Refused{"n_string_unescaped_ctrl_char", "[\"a\x00"
                                            "a\"]"sv,
            SyntaxFault::unescaped_control_character},
    Refused{"n_string_unescaped_newline", "[\"new\nline\"]"sv,
            SyntaxFault::unescaped_control_character},
    Refused{"n_string_unescaped_tab", "[\"\t\"]"sv, SyntaxFault::unescaped_control_character},
    Refused{"n_string_unicode_CapitalU", R"("\UA66D")"sv, SyntaxFault::invalid_escape},
    Refused{"n_string_with_trailing_garbage", R"(""x)"sv, SyntaxFault::trailing_content},
    Refused{"n_structure_angle_bracket_.", "<.>"sv, SyntaxFault::expected_value},
    Refused{"n_structure_angle_bracket_null", "[<null>]"sv, SyntaxFault::expected_value},
    Refused{"n_structure_array_trailing_garbage", "[1]x"sv, SyntaxFault::trailing_content},
    Refused{"n_structure_array_with_extra_array_close", "[1]]"sv, SyntaxFault::trailing_content},
    Refused{"n_structure_array_with_unclosed_string", R"(["asd])"sv, SyntaxFault::unexpected_end},
    Refused{"n_structure_ascii-unicode-identifier", "a\xc3\xa5"sv, SyntaxFault::expected_value},
    Refused{"n_structure_capitalized_True", "[True]"sv, SyntaxFault::expected_value},
    Refused{"n_structure_close_unopened_array", "1]"sv, SyntaxFault::trailing_content},
    Refused{"n_structure_comma_instead_of_closing_brace", R"({"x": true,)"sv,
            SyntaxFault::unexpected_end},
    Refused{"n_structure_double_array", "[][]"sv, SyntaxFault::trailing_content},
    Refused{"n_structure_end_array", "]"sv, SyntaxFault::expected_value},
    Refused{"n_structure_incomplete_UTF8_BOM", "\xef\xbb{}"sv, SyntaxFault::utf8_truncated},
    Refused{"n_structure_lone-invalid-utf-8", "\xe5"sv, SyntaxFault::utf8_truncated},
    Refused{"n_structure_lone-open-bracket", "["sv, SyntaxFault::unexpected_end},
    Refused{"n_structure_no_data", ""sv, SyntaxFault::unexpected_end},
    Refused{"n_structure_null-byte-outside-string", "[\x00]"sv, SyntaxFault::expected_value},
    Refused{"n_multidigit_number_then_00", "123\x00"sv, SyntaxFault::trailing_content},
    Refused{"n_structure_number_with_trailing_garbage", "2@"sv, SyntaxFault::trailing_content},
    Refused{"n_structure_object_followed_by_closing_object", "{}}"sv,
            SyntaxFault::trailing_content},
    Refused{"n_structure_object_unclosed_no_value", R"({"":)"sv, SyntaxFault::unexpected_end},
    Refused{"n_structure_object_with_comment", R"({"a":/*comment*/"b"})"sv,
            SyntaxFault::expected_value},
    Refused{"n_structure_object_with_trailing_garbage", R"({"a": true} "x")"sv,
            SyntaxFault::trailing_content},
    Refused{"n_structure_open_array_apostrophe", "['"sv, SyntaxFault::expected_value},
    Refused{"n_structure_open_object", "{"sv, SyntaxFault::unexpected_end},
    Refused{"n_structure_open_object_close_array", "{]"sv, SyntaxFault::expected_key},
    Refused{"n_structure_open_array_close_object", "[}"sv, SyntaxFault::expected_value},
    Refused{"n_structure_single_star", "*"sv, SyntaxFault::expected_value},
    Refused{"n_structure_trailing_#", R"({"a":"b"}#{})"sv, SyntaxFault::trailing_content},
    Refused{"n_structure_U+2060_word_joined", "[\xe2\x81\xa0]"sv, SyntaxFault::expected_value},
    Refused{"n_structure_uescaped_LF_before_string", R"([\u000A""])"sv,
            SyntaxFault::expected_value},
    Refused{"n_structure_unclosed_array_partial_null", "[ false, nul"sv,
            SyntaxFault::unexpected_end},
    Refused{"n_structure_unclosed_array_unfinished_false", "[ true, fals"sv,
            SyntaxFault::unexpected_end},
    Refused{"n_structure_unicode-identifier", "\xc3\xa5"sv, SyntaxFault::expected_value},
    Refused{"n_structure_whitespace_formfeed", "[\x0c]"sv, SyntaxFault::expected_value},
    Refused{"n_structure_whitespace_U+2060_word_joiner", "[\xe2\x81\xa0]"sv,
            SyntaxFault::expected_value},
    Refused{"n_structure_UTF8_BOM_no_data", "\xef\xbb\xbf"sv, SyntaxFault::expected_value},
    Refused{"n_comment_line", "[1] // comment"sv, SyntaxFault::trailing_content},
    Refused{"n_comment_block_inside_array", "[1 /* two */]"sv,
            SyntaxFault::expected_comma_or_end},
    Refused{"n_literal_uppercase_null", "NULL"sv, SyntaxFault::expected_value},
    Refused{"n_literal_nan_lowercase", "nan"sv, SyntaxFault::invalid_literal},
};

// i_: RFC 8259 leaves these to the implementation. Each outcome here is this
// parser's documented choice (dev-docs/REQUIREMENTS.md).
constexpr std::array implementation_accepted{
    Accepted{"i_number_double_huge_neg_exp", "[123.456e-789]"sv},
    Accepted{"i_number_real_underflow", "[123e-10000000]"sv},
    Accepted{"i_number_too_big_neg_int", "[-123123123123123123123123123123]"sv},
    Accepted{"i_number_too_big_pos_int", "[100000000000000000000]"sv},
    Accepted{"i_number_very_big_negative_int",
             "[-237462374673276894279832749832423479823246327846]"sv},
};

constexpr std::array implementation_refused{
    Refused{"i_number_huge_exp",
            "[0.4e0066999999999999999999999999999999999999999999999999999999999999999999999999"
            "99999999999999999999999999999999999999999999999999999969999999006]"sv,
            SyntaxFault::real_out_of_range},
    Refused{"i_number_neg_int_huge_exp", "[-1e+9999]"sv, SyntaxFault::real_out_of_range},
    Refused{"i_number_pos_double_huge_exp", "[1.5e+9999]"sv, SyntaxFault::real_out_of_range},
    Refused{"i_number_real_neg_overflow", "[-123123e100000]"sv, SyntaxFault::real_out_of_range},
    Refused{"i_number_real_pos_overflow", "[123123e100000]"sv, SyntaxFault::real_out_of_range},
    Refused{"i_object_key_lone_2nd_surrogate", R"({"\uDFAA":0})"sv,
            SyntaxFault::unpaired_low_surrogate},
    Refused{"i_string_1st_surrogate_but_2nd_missing", R"(["\uDADA"])"sv,
            SyntaxFault::unpaired_high_surrogate},
    Refused{"i_string_1st_valid_surrogate_2nd_invalid", R"(["\uD888\u1234"])"sv,
            SyntaxFault::unpaired_high_surrogate},
    Refused{"i_string_UTF-16LE_with_BOM", "\xff\xfe[\x00\"\x00\xe9\x00\"\x00]\x00"sv,
            SyntaxFault::utf8_invalid_byte},
    Refused{"i_string_UTF-8_invalid_sequence", "[\"\xe6\x97\xa5\xd1\x88\xfa\"]"sv,
            SyntaxFault::utf8_invalid_byte},
    Refused{"i_string_UTF8_surrogate_U+D800", "[\"\xed\xa0\x80\"]"sv,
            SyntaxFault::utf8_surrogate},
    Refused{"i_string_incomplete_surrogate_and_escape_valid", R"(["\uD800\n"])"sv,
            SyntaxFault::unpaired_high_surrogate},
    Refused{"i_string_incomplete_surrogate_pair", R"(["\uDd1ea"])"sv,
            SyntaxFault::unpaired_low_surrogate},
    Refused{"i_string_incomplete_surrogates_escape_valid", R"(["\uD800\uD800\n"])"sv,
            SyntaxFault::unpaired_high_surrogate},
    Refused{"i_string_invalid_lonely_surrogate", R"(["\ud800"])"sv,
            SyntaxFault::unpaired_high_surrogate},
    Refused{"i_string_invalid_surrogate", R"(["\ud800abc"])"sv,
            SyntaxFault::unpaired_high_surrogate},
    Refused{"i_string_invalid_utf-8", "[\"\xff\"]"sv, SyntaxFault::utf8_invalid_byte},
    Refused{"i_string_inverted_surrogates_U+1D11E", R"(["\uDd1e\uD834"])"sv,
            SyntaxFault::unpaired_low_surrogate},
    Refused{"i_string_iso_latin_1", "[\"\xe9\"]"sv, SyntaxFault::utf8_truncated},
    Refused{"i_string_lone_second_surrogate", R"(["\uDFAA"])"sv,
            SyntaxFault::unpaired_low_surrogate},
    Refused{"i_string_lone_utf8_continuation_byte", "[\"\x81\"]"sv,
            SyntaxFault::utf8_invalid_byte},
    Refused{"i_string_not_in_unicode_range", "[\"\xf4\xbf\xbf\xbf\"]"sv,
            SyntaxFault::utf8_above_maximum},
    Refused{"i_string_overlong_sequence_2_bytes", "[\"\xc0\xaf\"]"sv, SyntaxFault::utf8_overlong},
    Refused{"i_string_overlong_sequence_6_bytes", "[\"\xfc\x83\xbf\xbf\xbf\xbf\"]"sv,
            SyntaxFault::utf8_invalid_byte},
    Refused{"i_string_overlong_sequence_6_bytes_null", "[\"\xfc\x80\x80\x80\x80\x80\"]"sv,
            SyntaxFault::utf8_invalid_byte},
    Refused{"i_string_truncated-utf-8", "[\"\xe0\xff\"]"sv, SyntaxFault::utf8_truncated},
    Refused{"i_structure_UTF-8_BOM_empty_object", "\xef\xbb\xbf{}"sv,
            SyntaxFault::expected_value},
};

// Cases the suite files as must-accept that this parser refuses by
// requirement: RFC 8259 says names SHOULD be unique, and this parser makes
// that a MUST (JSON-11).
constexpr std::array refused_by_requirement{
    Refused{"y_object_duplicated_key", R"({"a":"b","a":"c"})"sv, SyntaxFault::duplicate_key},
    Refused{"y_object_duplicated_key_and_value", R"({"a":"b","a":"b"})"sv,
            SyntaxFault::duplicate_key},
};

TEST(Conformance, MustAccept) {
    for (const Accepted &item : accepted) {
        SCOPED_TRACE(item.name);
        EXPECT_NO_THROW(static_cast<void>(Document::parse(item.text)));
    }
}

TEST(Conformance, MustReject) {
    for (const Refused &item : refused) {
        SCOPED_TRACE(item.name);
        EXPECT_EQ(fault_of(item.text), item.fault);
    }
}

TEST(Conformance, ImplementationDefinedAccepted) {
    for (const Accepted &item : implementation_accepted) {
        SCOPED_TRACE(item.name);
        EXPECT_NO_THROW(static_cast<void>(Document::parse(item.text)));
    }
}

TEST(Conformance, ImplementationDefinedRefused) {
    for (const Refused &item : implementation_refused) {
        SCOPED_TRACE(item.name);
        EXPECT_EQ(fault_of(item.text), item.fault);
    }
}

TEST(Conformance, DuplicateKeysRefusedByRequirement) {
    for (const Refused &item : refused_by_requirement) {
        SCOPED_TRACE(item.name);
        EXPECT_EQ(fault_of(item.text), item.fault);
    }
}

TEST(Conformance, ImplementationDefinedValues) {
    const Document underflow = Document::parse("[123.456e-789]");
    const auto real = (*underflow.root().as_array().begin()).as_real();
    EXPECT_EQ(real.value(), 0.0);
    EXPECT_FALSE(std::signbit(real.value()));
    EXPECT_EQ(real.text(), "123.456e-789");

    const Document negative_underflow = Document::parse("-1e-400");
    EXPECT_EQ(negative_underflow.root().as_real().value(), 0.0);
    EXPECT_TRUE(std::signbit(negative_underflow.root().as_real().value()));

    const Document big = Document::parse("[-237462374673276894279832749832423479823246327846]");
    EXPECT_EQ((*big.root().as_array().begin()).as_integer().to_string(),
              "-237462374673276894279832749832423479823246327846");
}

// i_structure_500_nested_arrays, and the n_ cases of 100,000 opening arrays
// and of open arrays and objects, against the default limit of 1024.
TEST(Conformance, NestingAgainstTheDefaultLimit) {
    const std::string five_hundred = std::string(500, '[') + std::string(500, ']');
    const Document document = Document::parse(five_hundred);
    EXPECT_EQ(document.root().kind(), Kind::array);

    EXPECT_EQ(fault_of(std::string(100000, '[')), SyntaxFault::nesting_too_deep);

    std::string open_objects;
    for (int level = 0; level < 50000; ++level) {
        open_objects.append(R"([{"":)");
    }
    EXPECT_EQ(fault_of(open_objects), SyntaxFault::nesting_too_deep);
}

} // namespace
