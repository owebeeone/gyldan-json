// The parsed form of a document: one flat tape, one shared string buffer and
// the number tables (JSON-17).
//
// Not an interface. Every container is a template over a traits class that
// names its allocator, so a test binding can account for and fail every
// allocation a parse makes (coding standard rules 3 and 5).
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gyldan/bigint/bigint.h"

namespace gyldan::json::detail {

// What a storage binding supplies: an allocator for each element type.
template <class Traits>
concept StorageTraits = requires { typename Traits::template allocator<char>; };

// The production binding.
struct StandardTraits {
    template <class T> using allocator = std::allocator<T>;
};

// What one tape entry is. A boolean is two entries so that no field holds a
// truth value as a number.
enum class Entry : std::uint8_t {
    null_literal,
    true_literal,
    false_literal,
    string,  // first: buffer offset, second: length in bytes
    integer, // first: index into the integer table
    real,    // first: index into the real table
    array,   // first: index past the last descendant, second: element count
    object,  // first: index past the last descendant, second: member count
};

// One tape entry. A container's entry is followed by its descendants in text
// order, and records where they end, so it is skipped in one step. An
// object's members are a string entry for the key, then the value.
struct TapeEntry {
    Entry entry;
    std::size_t first;
    std::size_t second;
};

// Where a piece of text is in the shared buffer.
struct BufferSpan {
    std::size_t offset;
    std::size_t length;
};

struct IntegerEntry {
    bigint::BigInt value;
    BufferSpan text;
};

struct RealEntry {
    double value;
    BufferSpan text;
};

template <StorageTraits Traits, class T>
using Vector = std::vector<T, typename Traits::template allocator<T>>;

template <StorageTraits Traits>
using Buffer =
    std::basic_string<char, std::char_traits<char>, typename Traits::template allocator<char>>;

template <StorageTraits Traits> struct Storage {
    Vector<Traits, TapeEntry> tape;
    Buffer<Traits> strings;
    Vector<Traits, IntegerEntry> integers;
    Vector<Traits, RealEntry> reals;

    std::string_view text(BufferSpan span) const noexcept {
        return std::string_view(strings.data() + span.offset, span.length);
    }

    // The entry after `index` and everything it contains.
    std::size_t next(std::size_t index) const noexcept {
        const TapeEntry &entry = tape[index];
        if (entry.entry == Entry::array || entry.entry == Entry::object) {
            return entry.first;
        }
        return index + 1;
    }
};

} // namespace gyldan::json::detail
