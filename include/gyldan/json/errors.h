// gyldan::json refusals, each with a named reason.
//
// Text that is not strict JSON raises ParseError, a gyldan::base::Damaged
// (JSON-16): a caller that handles gyldan's shared error handles it, and
// reason() gives the shared Damage. fault() gives the JSON reason and
// position() where in the text it was found. A caller never parses a message.
#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>

#include "gyldan/base/byte_quantity.h"
#include "gyldan/base/error.h"
#include "gyldan/base/number.h"
#include "gyldan/json/kind.h"
#include "gyldan/json/numbers.h"

namespace gyldan::json {

// Why text was refused (JSON-16).
enum class SyntaxFault {
    // Structure.
    unexpected_end,         // the text ends before the value does
    expected_value,         // a byte that begins no value, where a value is required
    expected_key,           // an object member that does not start with a string
    expected_colon,         // a member key not followed by a colon
    expected_comma_or_end,  // an element or member followed by neither a comma nor the close
    trailing_comma,         // a comma directly before the close of an array or object
    trailing_content,       // anything but whitespace after the top-level value
    duplicate_key,          // a key that an earlier member of the same object has
    nesting_too_deep,       // a container deeper than the limit (JSON-12)
    invalid_literal,        // a word that is not true, false or null
    // Numbers.
    leading_zero,           // an integer part that starts with zero and has more digits
    invalid_number,         // a sign, point or exponent not followed by a digit
    real_out_of_range,      // a real whose magnitude is beyond the largest finite double
    // Strings.
    unescaped_control_character, // a byte below U+0020 inside a string
    invalid_escape,              // a backslash followed by none of the escape letters
    invalid_unicode_escape,      // \u not followed by four hexadecimal digits
    unpaired_high_surrogate,     // \uD800 to \uDBFF not followed by \uDC00 to \uDFFF
    unpaired_low_surrogate,      // \uDC00 to \uDFFF not preceded by a high surrogate
    // UTF-8 (JSON-4), checked over the whole text before anything else.
    utf8_invalid_byte,  // C0, C1, F5 to FF, or a continuation byte that continues nothing
    utf8_overlong,      // a longer encoding of a code point than its shortest
    utf8_surrogate,     // an encoded U+D800 to U+DFFF
    utf8_above_maximum, // an encoded code point above U+10FFFF
    utf8_truncated,     // a sequence with fewer continuation bytes than its lead promises
    number_not_allowed, // the caller disabled number tokens
};

constexpr const char *describe(SyntaxFault fault) noexcept {
    switch (fault) {
    case SyntaxFault::unexpected_end: {
        return "the JSON text ends before its value does";
    }
    case SyntaxFault::expected_value: {
        return "a JSON value is required here";
    }
    case SyntaxFault::expected_key: {
        return "an object member starts with a string key";
    }
    case SyntaxFault::expected_colon: {
        return "an object member key is followed by a colon";
    }
    case SyntaxFault::expected_comma_or_end: {
        return "a comma or the end of the array or object is required here";
    }
    case SyntaxFault::trailing_comma: {
        return "a comma is not allowed before the end of an array or object";
    }
    case SyntaxFault::trailing_content: {
        return "only whitespace may follow the top-level JSON value";
    }
    case SyntaxFault::duplicate_key: {
        return "an object has this key already";
    }
    case SyntaxFault::nesting_too_deep: {
        return "arrays and objects are nested deeper than the limit";
    }
    case SyntaxFault::invalid_literal: {
        return "a JSON literal is true, false or null";
    }
    case SyntaxFault::leading_zero: {
        return "a JSON number has no leading zero";
    }
    case SyntaxFault::invalid_number: {
        return "a JSON number needs a digit here";
    }
    case SyntaxFault::real_out_of_range: {
        return "a JSON number is beyond the range of a double";
    }
    case SyntaxFault::number_not_allowed: {
        return "JSON numbers are disabled for this document";
    }
    case SyntaxFault::unescaped_control_character: {
        return "a control character in a JSON string is escaped";
    }
    case SyntaxFault::invalid_escape: {
        return "a JSON string escape is one of \\\" \\\\ \\/ \\b \\f \\n \\r \\t \\u";
    }
    case SyntaxFault::invalid_unicode_escape: {
        return "\\u is followed by four hexadecimal digits";
    }
    case SyntaxFault::unpaired_high_surrogate: {
        return "a high surrogate escape is followed by a low surrogate escape";
    }
    case SyntaxFault::unpaired_low_surrogate: {
        return "a low surrogate escape follows a high surrogate escape";
    }
    case SyntaxFault::utf8_invalid_byte: {
        return "the byte does not occur in UTF-8 here";
    }
    case SyntaxFault::utf8_overlong: {
        return "UTF-8 uses the shortest encoding of a code point";
    }
    case SyntaxFault::utf8_surrogate: {
        return "UTF-8 does not encode surrogate code points";
    }
    case SyntaxFault::utf8_above_maximum: {
        return "UTF-8 encodes no code point above U+10FFFF";
    }
    case SyntaxFault::utf8_truncated: {
        return "a UTF-8 sequence is missing continuation bytes";
    }
    }
    return "the text is not strict JSON";
}

// The shared reason each fault is reported under (JSON-16).
constexpr base::Damage damage_of(SyntaxFault fault) noexcept {
    switch (fault) {
    case SyntaxFault::unexpected_end: {
        return base::Damage::cut_short;
    }
    case SyntaxFault::trailing_content: {
        return base::Damage::trailing_bytes;
    }
    case SyntaxFault::expected_value: {
        return base::Damage::unknown_kind;
    }
    default: {
        return base::Damage::invalid_value;
    }
    }
}

// Where in the text something was found: a byte offset from the start, and
// the line and column of that byte. The offset of the end of the text is its
// length.
class TextPosition {
  public:
    constexpr TextPosition(base::ByteOffset offset, LineNumber line, ColumnNumber column) noexcept
        : offset_(offset), line_(line), column_(column) {}

    constexpr base::ByteOffset offset() const noexcept {
        return offset_;
    }

    constexpr LineNumber line() const noexcept {
        return line_;
    }

    constexpr ColumnNumber column() const noexcept {
        return column_;
    }

    friend constexpr bool operator==(const TextPosition &, const TextPosition &) noexcept = default;

  private:
    base::ByteOffset offset_;
    LineNumber line_;
    ColumnNumber column_;
};

namespace detail {

inline std::string located(SyntaxFault fault, const TextPosition &position) {
    std::string text(describe(fault));
    text.append(" (byte ");
    text.append(std::to_string(base::NumberAccess::raw(position.offset())));
    text.append(", line ");
    text.append(std::to_string(base::NumberAccess::raw(position.line())));
    text.append(", column ");
    text.append(std::to_string(base::NumberAccess::raw(position.column())));
    text.append(")");
    return text;
}

} // namespace detail

// Text that is not strict JSON (JSON-16).
class ParseError : public base::Damaged {
  public:
    ParseError(SyntaxFault fault, TextPosition position)
        : base::Damaged(damage_of(fault), detail::located(fault, position)), fault_(fault),
          position_(position) {}

    SyntaxFault fault() const noexcept {
        return fault_;
    }

    TextPosition position() const noexcept {
        return position_;
    }

  private:
    SyntaxFault fault_;
    TextPosition position_;
};

// A value read as a kind it is not (JSON-14).
class KindMismatch : public std::logic_error {
  public:
    KindMismatch(Kind expected, Kind actual)
        : std::logic_error(describe(expected, actual)), expected_(expected), actual_(actual) {}

    Kind expected() const noexcept {
        return expected_;
    }

    Kind actual() const noexcept {
        return actual_;
    }

  private:
    static std::string describe(Kind expected, Kind actual) {
        std::string text("a JSON ");
        text.append(name_of(actual));
        text.append(" was read as ");
        text.append(name_of(expected));
        return text;
    }

    Kind expected_;
    Kind actual_;
};

} // namespace gyldan::json
