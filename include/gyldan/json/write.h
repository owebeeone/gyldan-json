#pragma once

#include <stdexcept>
#include <string>
#include <string_view>

#include "gyldan/json/detail/grammar.h"
#include "gyldan/json/detail/utf8.h"

namespace gyldan::json {

// Encode a UTF-8 string as one JSON value, including the quotation marks.
inline std::string quote_string(std::string_view text) {
    if (detail::find_invalid_utf8(text)) {
        throw std::invalid_argument("JSON string is not valid UTF-8");
    }
    constexpr std::string_view hex = "0123456789abcdef";
    std::string result;
    result.reserve(text.size());
    result += '"';
    for (char character : text) {
        switch (character) {
        case '"': {
            result += "\\\"";
            break;
        }
        case '\\': {
            result += "\\\\";
            break;
        }
        case '\b': {
            result += "\\b";
            break;
        }
        case '\f': {
            result += "\\f";
            break;
        }
        case '\n': {
            result += "\\n";
            break;
        }
        case '\r': {
            result += "\\r";
            break;
        }
        case '\t': {
            result += "\\t";
            break;
        }
        default: {
            const auto byte = static_cast<unsigned char>(character);
            if (byte < detail::first_unescaped) {
                result += "\\u00";
                result += hex[byte >> 4U];
                result += hex[byte & 0x0fU];
            } else {
                result += character;
            }
            break;
        }
        }
    }
    result += '"';
    return result;
}

} // namespace gyldan::json
