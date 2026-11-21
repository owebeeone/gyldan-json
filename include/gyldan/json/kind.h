// The kinds of JSON value.
#pragma once

namespace gyldan::json {

// What a value is (JSON-14). An integer is a number literal with neither a
// fraction nor an exponent; a real is any other number literal (JSON-6, JSON-7).
enum class Kind {
    null,
    boolean,
    string,
    integer,
    real,
    array,
    object,
};

constexpr const char *name_of(Kind kind) noexcept {
    switch (kind) {
    case Kind::null: {
        return "null";
    }
    case Kind::boolean: {
        return "boolean";
    }
    case Kind::string: {
        return "string";
    }
    case Kind::integer: {
        return "integer";
    }
    case Kind::real: {
        return "real";
    }
    case Kind::array: {
        return "array";
    }
    case Kind::object: {
        return "object";
    }
    }
    return "value";
}

} // namespace gyldan::json
