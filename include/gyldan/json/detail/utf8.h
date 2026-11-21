// UTF-8 validation: one table-driven scalar pass over the whole text (JSON-4).
//
// Each byte has a class, and a transition table maps the current state and
// the byte's class to the next state or to the fault found. The pass knows
// nothing of JSON; the parser runs it before reading any structure.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "gyldan/json/errors.h"

namespace gyldan::json::detail {

// What a byte can be in UTF-8.
enum class ByteClass : std::uint8_t {
    ascii,             // 00..7F
    continuation_low,  // 80..8F
    continuation_mid,  // 90..9F
    continuation_high, // A0..BF
    overlong_lead,     // C0, C1: always an overlong two-byte sequence
    lead_two,          // C2..DF
    lead_three_e0,     // E0: second byte A0..BF
    lead_three,        // E1..EC, EE, EF
    lead_three_ed,     // ED: second byte 80..9F
    lead_four_f0,      // F0: second byte 90..BF
    lead_four,         // F1..F3
    lead_four_f4,      // F4: second byte 80..8F
    never,             // F5..FF
};

inline constexpr std::size_t byte_class_count = 13;

// Where a decoder is between bytes.
enum class DecodeState : std::uint8_t {
    start,          // between sequences
    need_one,       // one continuation byte to go
    need_two,       // two to go
    need_two_e0,    // two to go, the next A0..BF
    need_two_ed,    // two to go, the next 80..9F
    need_three,     // three to go
    need_three_f0,  // three to go, the next 90..BF
    need_three_f4,  // three to go, the next 80..8F
};

inline constexpr std::size_t decode_state_count = 8;

// What a byte does in a state: moves to a state, or is a fault.
enum class Outcome : std::uint8_t {
    proceed,
    invalid_byte,
    overlong,
    surrogate,
    above_maximum,
    truncated,
};

struct Transition {
    DecodeState next;
    Outcome outcome;
};

inline constexpr std::size_t byte_values = 256;

constexpr std::size_t index_of(ByteClass value) noexcept {
    return static_cast<std::size_t>(value);
}

constexpr std::size_t index_of(DecodeState value) noexcept {
    return static_cast<std::size_t>(value);
}

inline constexpr std::array<ByteClass, byte_values> byte_classes = [] {
    struct Range {
        std::size_t first;
        std::size_t last;
        ByteClass value;
    };
    constexpr std::array<Range, 13> ranges{{
        {0x00, 0x7F, ByteClass::ascii},
        {0x80, 0x8F, ByteClass::continuation_low},
        {0x90, 0x9F, ByteClass::continuation_mid},
        {0xA0, 0xBF, ByteClass::continuation_high},
        {0xC0, 0xC1, ByteClass::overlong_lead},
        {0xC2, 0xDF, ByteClass::lead_two},
        {0xE0, 0xE0, ByteClass::lead_three_e0},
        {0xE1, 0xEC, ByteClass::lead_three},
        {0xED, 0xED, ByteClass::lead_three_ed},
        {0xEE, 0xEF, ByteClass::lead_three},
        {0xF0, 0xF0, ByteClass::lead_four_f0},
        {0xF1, 0xF3, ByteClass::lead_four},
        {0xF4, 0xF4, ByteClass::lead_four_f4},
    }};
    std::array<ByteClass, byte_values> classes{};
    classes.fill(ByteClass::never);
    for (const Range &range : ranges) {
        for (std::size_t byte = range.first; byte <= range.last; ++byte) {
            classes[byte] = range.value;
        }
    }
    return classes;
}();

using TransitionRow = std::array<Transition, byte_class_count>;

inline constexpr std::array<TransitionRow, decode_state_count> transitions = [] {
    constexpr Transition truncated{DecodeState::start, Outcome::truncated};
    std::array<TransitionRow, decode_state_count> table{};
    for (TransitionRow &row : table) {
        row.fill(truncated);
    }

    // Between sequences: a lead byte or ASCII.
    TransitionRow &start = table[index_of(DecodeState::start)];
    start.fill(Transition{DecodeState::start, Outcome::invalid_byte});
    start[index_of(ByteClass::ascii)] = {DecodeState::start, Outcome::proceed};
    start[index_of(ByteClass::overlong_lead)] = {DecodeState::start, Outcome::overlong};
    start[index_of(ByteClass::lead_two)] = {DecodeState::need_one, Outcome::proceed};
    start[index_of(ByteClass::lead_three_e0)] = {DecodeState::need_two_e0, Outcome::proceed};
    start[index_of(ByteClass::lead_three)] = {DecodeState::need_two, Outcome::proceed};
    start[index_of(ByteClass::lead_three_ed)] = {DecodeState::need_two_ed, Outcome::proceed};
    start[index_of(ByteClass::lead_four_f0)] = {DecodeState::need_three_f0, Outcome::proceed};
    start[index_of(ByteClass::lead_four)] = {DecodeState::need_three, Outcome::proceed};
    start[index_of(ByteClass::lead_four_f4)] = {DecodeState::need_three_f4, Outcome::proceed};

    // Any continuation byte moves one state on.
    constexpr std::array<ByteClass, 3> continuations{
        ByteClass::continuation_low, ByteClass::continuation_mid, ByteClass::continuation_high};
    for (const ByteClass continuation : continuations) {
        table[index_of(DecodeState::need_one)][index_of(continuation)] = {DecodeState::start,
                                                                          Outcome::proceed};
        table[index_of(DecodeState::need_two)][index_of(continuation)] = {DecodeState::need_one,
                                                                          Outcome::proceed};
        table[index_of(DecodeState::need_three)][index_of(continuation)] = {DecodeState::need_two,
                                                                            Outcome::proceed};
    }

    // E0 80..9F would encode below U+0800.
    TransitionRow &after_e0 = table[index_of(DecodeState::need_two_e0)];
    after_e0[index_of(ByteClass::continuation_low)] = {DecodeState::start, Outcome::overlong};
    after_e0[index_of(ByteClass::continuation_mid)] = {DecodeState::start, Outcome::overlong};
    after_e0[index_of(ByteClass::continuation_high)] = {DecodeState::need_one, Outcome::proceed};

    // ED A0..BF would encode U+D800..U+DFFF.
    TransitionRow &after_ed = table[index_of(DecodeState::need_two_ed)];
    after_ed[index_of(ByteClass::continuation_low)] = {DecodeState::need_one, Outcome::proceed};
    after_ed[index_of(ByteClass::continuation_mid)] = {DecodeState::need_one, Outcome::proceed};
    after_ed[index_of(ByteClass::continuation_high)] = {DecodeState::start, Outcome::surrogate};

    // F0 80..8F would encode below U+10000.
    TransitionRow &after_f0 = table[index_of(DecodeState::need_three_f0)];
    after_f0[index_of(ByteClass::continuation_low)] = {DecodeState::start, Outcome::overlong};
    after_f0[index_of(ByteClass::continuation_mid)] = {DecodeState::need_two, Outcome::proceed};
    after_f0[index_of(ByteClass::continuation_high)] = {DecodeState::need_two, Outcome::proceed};

    // F4 90..BF would encode above U+10FFFF.
    TransitionRow &after_f4 = table[index_of(DecodeState::need_three_f4)];
    after_f4[index_of(ByteClass::continuation_low)] = {DecodeState::need_two, Outcome::proceed};
    after_f4[index_of(ByteClass::continuation_mid)] = {DecodeState::start, Outcome::above_maximum};
    after_f4[index_of(ByteClass::continuation_high)] = {DecodeState::start,
                                                        Outcome::above_maximum};
    return table;
}();

constexpr SyntaxFault fault_of(Outcome outcome) noexcept {
    switch (outcome) {
    case Outcome::overlong: {
        return SyntaxFault::utf8_overlong;
    }
    case Outcome::surrogate: {
        return SyntaxFault::utf8_surrogate;
    }
    case Outcome::above_maximum: {
        return SyntaxFault::utf8_above_maximum;
    }
    case Outcome::truncated: {
        return SyntaxFault::utf8_truncated;
    }
    case Outcome::invalid_byte:
    case Outcome::proceed: {
        return SyntaxFault::utf8_invalid_byte;
    }
    }
    return SyntaxFault::utf8_invalid_byte;
}

// The first fault in the text and the offset of the sequence it is in.
struct Utf8Failure {
    SyntaxFault fault;
    std::size_t offset;
};

// The first place the text is not UTF-8, if any.
constexpr std::optional<Utf8Failure> find_invalid_utf8(std::string_view text) noexcept {
    DecodeState state = DecodeState::start;
    std::size_t sequence_start = 0;
    for (std::size_t offset = 0; offset < text.size(); ++offset) {
        if (state == DecodeState::start) {
            sequence_start = offset;
        }
        const ByteClass byte_class = byte_classes[static_cast<unsigned char>(text[offset])];
        const Transition step = transitions[index_of(state)][index_of(byte_class)];
        if (step.outcome != Outcome::proceed) {
            return Utf8Failure{fault_of(step.outcome), sequence_start};
        }
        state = step.next;
    }
    if (state != DecodeState::start) {
        return Utf8Failure{SyntaxFault::utf8_truncated, sequence_start};
    }
    return std::nullopt;
}

} // namespace gyldan::json::detail
