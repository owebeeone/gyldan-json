// The characters of the RFC 8259 grammar, by name, and where an offset is.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "gyldan/base/byte_quantity.h"
#include "gyldan/json/errors.h"
#include "gyldan/json/numbers.h"

namespace gyldan::json::detail {

inline constexpr char begin_array = '[';
inline constexpr char end_array = ']';
inline constexpr char begin_object = '{';
inline constexpr char end_object = '}';
inline constexpr char name_separator = ':';
inline constexpr char value_separator = ',';
inline constexpr char quotation_mark = '"';
inline constexpr char reverse_solidus = '\\';
inline constexpr char solidus = '/';
inline constexpr char minus = '-';
inline constexpr char plus = '+';
inline constexpr char decimal_point = '.';
inline constexpr char exponent_lower = 'e';
inline constexpr char exponent_upper = 'E';
inline constexpr char zero_digit = '0';
inline constexpr char one_digit = '1';
inline constexpr char nine_digit = '9';

inline constexpr char space = ' ';
inline constexpr char horizontal_tab = '\t';
inline constexpr char line_feed = '\n';
inline constexpr char carriage_return = '\r';

// The letters after a reverse solidus.
inline constexpr char escape_backspace = 'b';
inline constexpr char escape_form_feed = 'f';
inline constexpr char escape_line_feed = 'n';
inline constexpr char escape_carriage_return = 'r';
inline constexpr char escape_tab = 't';
inline constexpr char escape_unicode = 'u';

inline constexpr std::string_view true_word = "true";
inline constexpr std::string_view false_word = "false";
inline constexpr std::string_view null_word = "null";

// Bytes below this must be escaped in a string.
inline constexpr unsigned char first_unescaped = 0x20;

// The hexadecimal digits of a \u escape.
inline constexpr std::size_t unicode_escape_digits = 4;

constexpr bool is_whitespace(char character) noexcept {
    return character == space || character == horizontal_tab || character == line_feed ||
           character == carriage_return;
}

constexpr bool is_digit(char character) noexcept {
    return character >= zero_digit && character <= nine_digit;
}

// The value of a hexadecimal digit, or nothing.
inline constexpr std::uint32_t not_hexadecimal = 0xFFFFFFFF;

constexpr std::uint32_t hexadecimal_value(char character) noexcept {
    constexpr std::uint32_t ten = 10;
    if (is_digit(character)) {
        return static_cast<std::uint32_t>(character - zero_digit);
    }
    if (character >= 'a' && character <= 'f') {
        return static_cast<std::uint32_t>(character - 'a') + ten;
    }
    if (character >= 'A' && character <= 'F') {
        return static_cast<std::uint32_t>(character - 'A') + ten;
    }
    return not_hexadecimal;
}

// The line and column of an offset in the text. Counted only when an error
// is raised, so the parse itself keeps no line count.
inline TextPosition position_of(std::string_view text, std::size_t offset) noexcept {
    std::uint64_t line = 1;
    std::size_t line_start = 0;
    for (std::size_t at = 0; at < offset && at < text.size(); ++at) {
        if (text[at] == line_feed) {
            ++line;
            line_start = at + 1;
        }
    }
    return TextPosition(base::ByteOffset::at(static_cast<std::uint64_t>(offset)),
                        LineNumber::line(line),
                        ColumnNumber::column(static_cast<std::uint64_t>(offset - line_start) + 1));
}

} // namespace gyldan::json::detail
