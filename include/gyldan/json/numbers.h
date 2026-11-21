// The typed numbers of gyldan::json's interface (JSON-20).
//
// Each is a gyldan::base::TypedNumber: it compares only with its own type and
// its representation is reached through gyldan::base::NumberAccess alone. A
// byte offset is gyldan::base::ByteOffset.
#pragma once

#include <cstdint>

#include "gyldan/base/number.h"

namespace gyldan::json {

// A line of the text, counted from one. A line ends at each line feed.
class LineNumber : public base::TypedNumber<LineNumber, std::uint64_t> {
  public:
    static constexpr LineNumber first() noexcept {
        return LineNumber(first_line);
    }

    // The one way to make a line number from an integer.
    static constexpr LineNumber line(std::uint64_t counted_from_one) noexcept {
        return LineNumber(counted_from_one);
    }

  private:
    friend struct base::NumberAccess;

    static constexpr std::uint64_t first_line = 1;

    constexpr explicit LineNumber(std::uint64_t value) noexcept : TypedNumber(value) {}

    static constexpr LineNumber from_representation(std::uint64_t value) noexcept {
        return LineNumber(value);
    }
};

// A column of a line, counted in bytes from one.
class ColumnNumber : public base::TypedNumber<ColumnNumber, std::uint64_t> {
  public:
    static constexpr ColumnNumber first() noexcept {
        return ColumnNumber(first_column);
    }

    // The one way to make a column number from an integer.
    static constexpr ColumnNumber column(std::uint64_t counted_from_one) noexcept {
        return ColumnNumber(counted_from_one);
    }

  private:
    friend struct base::NumberAccess;

    static constexpr std::uint64_t first_column = 1;

    constexpr explicit ColumnNumber(std::uint64_t value) noexcept : TypedNumber(value) {}

    static constexpr ColumnNumber from_representation(std::uint64_t value) noexcept {
        return ColumnNumber(value);
    }
};

// How many arrays and objects may enclose one another (JSON-12). A scalar
// at the top level is at depth zero; the outermost container is at depth one.
class NestingDepth : public base::TypedNumber<NestingDepth, std::uint32_t> {
  public:
    // The limit a parse uses unless it is given another.
    static constexpr NestingDepth default_limit() noexcept {
        return NestingDepth(default_levels);
    }

    // No container at all: only a scalar is accepted.
    static constexpr NestingDepth scalars_only() noexcept {
        return NestingDepth(std::uint32_t{});
    }

    // The one way to make a depth from an integer.
    static constexpr NestingDepth levels(std::uint32_t count) noexcept {
        return NestingDepth(count);
    }

  private:
    friend struct base::NumberAccess;

    static constexpr std::uint32_t default_levels = 1024;

    constexpr explicit NestingDepth(std::uint32_t value) noexcept : TypedNumber(value) {}

    static constexpr NestingDepth from_representation(std::uint32_t value) noexcept {
        return NestingDepth(value);
    }
};

// How many elements an array holds.
class ElementCount : public base::TypedNumber<ElementCount, std::uint64_t> {
  public:
    static constexpr ElementCount none() noexcept {
        return ElementCount(std::uint64_t{});
    }

    // The one way to make a count from an integer.
    static constexpr ElementCount elements(std::uint64_t count) noexcept {
        return ElementCount(count);
    }

    constexpr bool is_zero() const noexcept {
        return raw() == std::uint64_t{};
    }

  private:
    friend struct base::NumberAccess;

    constexpr explicit ElementCount(std::uint64_t value) noexcept : TypedNumber(value) {}

    static constexpr ElementCount from_representation(std::uint64_t value) noexcept {
        return ElementCount(value);
    }
};

// How many members an object holds.
class MemberCount : public base::TypedNumber<MemberCount, std::uint64_t> {
  public:
    static constexpr MemberCount none() noexcept {
        return MemberCount(std::uint64_t{});
    }

    // The one way to make a count from an integer.
    static constexpr MemberCount members(std::uint64_t count) noexcept {
        return MemberCount(count);
    }

    constexpr bool is_zero() const noexcept {
        return raw() == std::uint64_t{};
    }

  private:
    friend struct base::NumberAccess;

    constexpr explicit MemberCount(std::uint64_t value) noexcept : TypedNumber(value) {}

    static constexpr MemberCount from_representation(std::uint64_t value) noexcept {
        return MemberCount(value);
    }
};

} // namespace gyldan::json
