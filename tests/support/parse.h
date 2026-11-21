// Test helpers: what a parse refuses, and where.
#pragma once

#include <cstdint>
#include <optional>
#include <ostream>
#include <source_location>
#include <string_view>

#include <gtest/gtest.h>

#include "gyldan/base/number.h"
#include "gyldan/json/json.h"
#include "gyldan/testing/reason.h"

namespace gyldan::json::testing {

// The fault a parse of the text refuses it with; a nonfatal failure and
// nothing when it is accepted.
inline std::optional<SyntaxFault>
fault_of(std::string_view text, const ParseOptions &options = {},
         const std::source_location location = std::source_location::current()) {
    return gyldan::testing::reason_of(
        &ParseError::fault, [&] { static_cast<void>(Document::parse(text, options)); }, location);
}

// A refusal with its position as plain numbers, for comparison in tests.
struct Refusal {
    SyntaxFault fault;
    base::Damage damage;
    std::uint64_t offset;
    std::uint64_t line;
    std::uint64_t column;

    friend bool operator==(const Refusal &, const Refusal &) = default;
};

inline std::ostream &operator<<(std::ostream &stream, const Refusal &refusal) {
    return stream << "{fault " << static_cast<int>(refusal.fault) << ", damage "
                  << static_cast<int>(refusal.damage) << ", offset " << refusal.offset
                  << ", line " << refusal.line << ", column " << refusal.column << "}";
}

inline std::optional<Refusal> refusal_of(std::string_view text, const ParseOptions &options = {}) {
    try {
        static_cast<void>(Document::parse(text, options));
    } catch (const ParseError &error) {
        const TextPosition position = error.position();
        return Refusal{error.fault(), error.reason(), base::NumberAccess::raw(position.offset()),
                       base::NumberAccess::raw(position.line()),
                       base::NumberAccess::raw(position.column())};
    }
    return std::nullopt;
}

inline std::uint64_t raw(ElementCount count) noexcept {
    return base::NumberAccess::raw(count);
}

inline std::uint64_t raw(MemberCount count) noexcept {
    return base::NumberAccess::raw(count);
}

} // namespace gyldan::json::testing
