// The strict RFC 8259 parser: complete text in, storage out (JSON-1 to JSON-13).
//
// The text is first checked as UTF-8 in one separate pass. The parse is then
// iterative: an explicit stack of open containers, bounded by the nesting
// limit, replaces recursion, so no input reaches the call stack's depth.
// Every value is appended to the tape in text order; a container's entry is
// completed with its extent and count when it closes.
#pragma once

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

#include "gyldan/base/number.h"
#include "gyldan/bigint/bigint.h"
#include "gyldan/json/detail/grammar.h"
#include "gyldan/json/detail/storage.h"
#include "gyldan/json/detail/utf8.h"
#include "gyldan/json/errors.h"
#include "gyldan/json/options.h"

namespace gyldan::json::detail {

// An array or object that is open.
struct ParseFrame {
    std::size_t start;     // its tape entry
    std::size_t count;     // elements or members so far
    std::size_t first_key; // its first key in the key list; an object's only
    Entry entry;
};

// A key of an open object: where its decoded text is, and where it began.
struct KeyRecord {
    BufferSpan key;
    std::size_t source_offset;
};

// The code points around surrogates and the UTF-8 encoding of code points.
inline constexpr std::uint32_t high_surrogate_first = 0xD800;
inline constexpr std::uint32_t high_surrogate_last = 0xDBFF;
inline constexpr std::uint32_t low_surrogate_first = 0xDC00;
inline constexpr std::uint32_t low_surrogate_last = 0xDFFF;
inline constexpr std::uint32_t first_supplementary = 0x10000;
inline constexpr unsigned surrogate_bits = 10;

inline constexpr std::uint32_t one_byte_limit = 0x80;
inline constexpr std::uint32_t two_byte_limit = 0x800;
inline constexpr std::uint32_t three_byte_limit = 0x10000;
inline constexpr std::uint32_t continuation_marker = 0x80;
inline constexpr std::uint32_t continuation_payload = 0x3F;
inline constexpr std::uint32_t two_byte_marker = 0xC0;
inline constexpr std::uint32_t three_byte_marker = 0xE0;
inline constexpr std::uint32_t four_byte_marker = 0xF0;
inline constexpr unsigned continuation_bits = 6;

// Exponents are compared only by sign, so they are saturated here.
inline constexpr std::int64_t exponent_saturation = 1'000'000'000'000;

template <StorageTraits Traits> class Parser {
  public:
    static Storage<Traits> parse(std::string_view text, const ParseOptions &options) {
        Parser parser(text, options);
        parser.run();
        return std::move(parser.storage_);
    }

  private:
    enum class Step { value, first_in_container, after_value };

    Parser(std::string_view text, const ParseOptions &options)
        : text_(text), max_depth_(base::NumberAccess::raw(options.max_depth)),
          allow_numbers_(options.allow_numbers) {}

    void run() {
        if (const std::optional<Utf8Failure> failure = find_invalid_utf8(text_)) {
            fail(failure->fault, failure->offset);
        }
        Step step = Step::value;
        for (;;) {
            if (step == Step::value) {
                step = begin_value();
            } else if (step == Step::first_in_container) {
                step = first_in_container();
            } else if (stack_.empty()) {
                skip_whitespace();
                if (!at_end()) {
                    fail(SyntaxFault::trailing_content, at_);
                }
                return;
            } else {
                step = after_element();
            }
        }
    }

    [[noreturn]] void fail(SyntaxFault fault, std::size_t offset) const {
        throw ParseError(fault, position_of(text_, offset));
    }

    bool at_end() const noexcept {
        return at_ == text_.size();
    }

    char current() const noexcept {
        return text_[at_];
    }

    void skip_whitespace() noexcept {
        while (!at_end() && is_whitespace(current())) {
            ++at_;
        }
    }

    // The next byte after whitespace; the text must not end first.
    char next_significant() {
        skip_whitespace();
        if (at_end()) {
            fail(SyntaxFault::unexpected_end, at_);
        }
        return current();
    }

    void push(Entry entry, std::size_t first, std::size_t second) {
        storage_.tape.push_back(TapeEntry{entry, first, second});
    }

    Step begin_value() {
        const char character = next_significant();
        if (character == begin_array) {
            open(Entry::array);
            return Step::first_in_container;
        }
        if (character == begin_object) {
            open(Entry::object);
            return Step::first_in_container;
        }
        if (character == quotation_mark) {
            const BufferSpan span = read_string();
            push(Entry::string, span.offset, span.length);
        } else if (character == minus || is_digit(character)) {
            if (!allow_numbers_) {
                fail(SyntaxFault::number_not_allowed, at_);
            }
            read_number();
        } else if (character == true_word.front()) {
            read_literal(true_word, Entry::true_literal);
        } else if (character == false_word.front()) {
            read_literal(false_word, Entry::false_literal);
        } else if (character == null_word.front()) {
            read_literal(null_word, Entry::null_literal);
        } else {
            fail(SyntaxFault::expected_value, at_);
        }
        return Step::after_value;
    }

    void open(Entry entry) {
        if (stack_.size() >= max_depth_) {
            fail(SyntaxFault::nesting_too_deep, at_);
        }
        const std::size_t start = storage_.tape.size();
        push(entry, start + 1, std::size_t{});
        stack_.push_back(ParseFrame{start, std::size_t{}, keys_.size(), entry});
        ++at_;
    }

    static char closing(Entry entry) noexcept {
        return entry == Entry::array ? end_array : end_object;
    }

    Step first_in_container() {
        const ParseFrame &frame = stack_.back();
        if (next_significant() == closing(frame.entry)) {
            ++at_;
            close();
            return Step::after_value;
        }
        if (frame.entry == Entry::object) {
            read_member_key();
        }
        return Step::value;
    }

    Step after_element() {
        ParseFrame &frame = stack_.back();
        ++frame.count;
        const char character = next_significant();
        if (character == value_separator) {
            const std::size_t separator = at_;
            ++at_;
            skip_whitespace();
            if (!at_end() && current() == closing(frame.entry)) {
                fail(SyntaxFault::trailing_comma, separator);
            }
            if (frame.entry == Entry::object) {
                read_member_key();
            }
            return Step::value;
        }
        if (character == closing(frame.entry)) {
            ++at_;
            close();
            return Step::after_value;
        }
        fail(SyntaxFault::expected_comma_or_end, at_);
    }

    void read_member_key() {
        if (next_significant() != quotation_mark) {
            fail(SyntaxFault::expected_key, at_);
        }
        const std::size_t source_offset = at_;
        const BufferSpan span = read_string();
        push(Entry::string, span.offset, span.length);
        keys_.push_back(KeyRecord{span, source_offset});
        if (next_significant() != name_separator) {
            fail(SyntaxFault::expected_colon, at_);
        }
        ++at_;
    }

    void close() {
        const ParseFrame frame = stack_.back();
        stack_.pop_back();
        TapeEntry &entry = storage_.tape[frame.start];
        entry.first = storage_.tape.size();
        entry.second = frame.count;
        if (frame.entry == Entry::object) {
            check_duplicate_keys(frame.first_key);
            keys_.erase(keys_.begin() + static_cast<std::ptrdiff_t>(frame.first_key), keys_.end());
        }
    }

    // The earliest key in the text that repeats an earlier key of the same
    // object, compared decoded (JSON-11). Sorting keeps hostile objects with
    // many members at n log n.
    void check_duplicate_keys(std::size_t first_key) {
        const auto first = keys_.begin() + static_cast<std::ptrdiff_t>(first_key);
        const auto last = keys_.end();
        if (last - first < 2) {
            return;
        }
        const Storage<Traits> &storage = storage_;
        std::sort(first, last, [&storage](const KeyRecord &left, const KeyRecord &right) {
            const std::string_view left_text = storage.text(left.key);
            const std::string_view right_text = storage.text(right.key);
            if (left_text != right_text) {
                return left_text < right_text;
            }
            return left.source_offset < right.source_offset;
        });
        std::optional<std::size_t> repeat;
        for (auto key = first + 1; key != last; ++key) {
            if (storage.text(key->key) == storage.text((key - 1)->key)) {
                if (!repeat || key->source_offset < *repeat) {
                    repeat = key->source_offset;
                }
            }
        }
        if (repeat) {
            fail(SyntaxFault::duplicate_key, *repeat);
        }
    }

    void read_literal(std::string_view word, Entry entry) {
        const std::string_view rest = text_.substr(at_);
        if (rest.starts_with(word)) {
            at_ += word.size();
            push(entry, std::size_t{}, std::size_t{});
            return;
        }
        if (word.starts_with(rest)) {
            fail(SyntaxFault::unexpected_end, text_.size());
        }
        fail(SyntaxFault::invalid_literal, at_);
    }

    // The decoded string that starts at the quotation mark here, appended
    // to the shared buffer.
    BufferSpan read_string() {
        ++at_;
        const std::size_t offset = storage_.strings.size();
        for (;;) {
            const std::size_t run_start = at_;
            while (!at_end() && is_plain(current())) {
                ++at_;
            }
            storage_.strings.append(text_.data() + run_start, at_ - run_start);
            if (at_end()) {
                fail(SyntaxFault::unexpected_end, at_);
            }
            const char character = current();
            if (character == quotation_mark) {
                ++at_;
                return BufferSpan{offset, storage_.strings.size() - offset};
            }
            if (character != reverse_solidus) {
                fail(SyntaxFault::unescaped_control_character, at_);
            }
            read_escape();
        }
    }

    static bool is_plain(char character) noexcept {
        return character != quotation_mark && character != reverse_solidus &&
               static_cast<unsigned char>(character) >= first_unescaped;
    }

    void read_escape() {
        const std::size_t backslash = at_;
        ++at_;
        if (at_end()) {
            fail(SyntaxFault::unexpected_end, at_);
        }
        const char letter = current();
        ++at_;
        switch (letter) {
        case quotation_mark:
        case reverse_solidus:
        case solidus: {
            storage_.strings.push_back(letter);
            return;
        }
        case escape_backspace: {
            storage_.strings.push_back('\b');
            return;
        }
        case escape_form_feed: {
            storage_.strings.push_back('\f');
            return;
        }
        case escape_line_feed: {
            storage_.strings.push_back('\n');
            return;
        }
        case escape_carriage_return: {
            storage_.strings.push_back('\r');
            return;
        }
        case escape_tab: {
            storage_.strings.push_back('\t');
            return;
        }
        case escape_unicode: {
            read_unicode_escape(backslash);
            return;
        }
        default: {
            fail(SyntaxFault::invalid_escape, backslash);
        }
        }
    }

    // The four hexadecimal digits here, of the \u escape at `backslash`.
    std::uint32_t read_hexadecimal(std::size_t backslash) {
        std::uint32_t value = 0;
        for (std::size_t digit = 0; digit < unicode_escape_digits; ++digit) {
            if (at_end()) {
                fail(SyntaxFault::unexpected_end, at_);
            }
            const std::uint32_t digit_value = hexadecimal_value(current());
            if (digit_value == not_hexadecimal) {
                fail(SyntaxFault::invalid_unicode_escape, backslash);
            }
            constexpr unsigned hexadecimal_bits = 4;
            value = (value << hexadecimal_bits) | digit_value;
            ++at_;
        }
        return value;
    }

    static bool is_high_surrogate(std::uint32_t unit) noexcept {
        return unit >= high_surrogate_first && unit <= high_surrogate_last;
    }

    static bool is_low_surrogate(std::uint32_t unit) noexcept {
        return unit >= low_surrogate_first && unit <= low_surrogate_last;
    }

    void read_unicode_escape(std::size_t backslash) {
        std::uint32_t code_point = read_hexadecimal(backslash);
        if (is_low_surrogate(code_point)) {
            fail(SyntaxFault::unpaired_low_surrogate, backslash);
        }
        if (is_high_surrogate(code_point)) {
            const std::string_view rest = text_.substr(at_);
            constexpr std::string_view unicode_prefix = "\\u";
            if (!rest.starts_with(unicode_prefix)) {
                if (unicode_prefix.starts_with(rest)) {
                    fail(SyntaxFault::unexpected_end, text_.size());
                }
                fail(SyntaxFault::unpaired_high_surrogate, backslash);
            }
            const std::size_t second = at_;
            at_ += unicode_prefix.size();
            const std::uint32_t low = read_hexadecimal(second);
            if (!is_low_surrogate(low)) {
                fail(SyntaxFault::unpaired_high_surrogate, backslash);
            }
            code_point = first_supplementary +
                         ((code_point - high_surrogate_first) << surrogate_bits) +
                         (low - low_surrogate_first);
        }
        append_utf8(code_point);
    }

    void append_byte(std::uint32_t byte) {
        storage_.strings.push_back(static_cast<char>(static_cast<unsigned char>(byte)));
    }

    void append_continuation(std::uint32_t code_point, unsigned shift) {
        append_byte(continuation_marker | ((code_point >> shift) & continuation_payload));
    }

    void append_utf8(std::uint32_t code_point) {
        if (code_point < one_byte_limit) {
            append_byte(code_point);
        } else if (code_point < two_byte_limit) {
            append_byte(two_byte_marker | (code_point >> continuation_bits));
            append_continuation(code_point, 0);
        } else if (code_point < three_byte_limit) {
            append_byte(three_byte_marker | (code_point >> (2 * continuation_bits)));
            append_continuation(code_point, continuation_bits);
            append_continuation(code_point, 0);
        } else {
            append_byte(four_byte_marker | (code_point >> (3 * continuation_bits)));
            append_continuation(code_point, 2 * continuation_bits);
            append_continuation(code_point, continuation_bits);
            append_continuation(code_point, 0);
        }
    }

    void skip_digits() noexcept {
        while (!at_end() && is_digit(current())) {
            ++at_;
        }
    }

    // One or more digits here, for a number whose text is cut or malformed
    // otherwise.
    void require_digits() {
        if (at_end()) {
            fail(SyntaxFault::unexpected_end, at_);
        }
        if (!is_digit(current())) {
            fail(SyntaxFault::invalid_number, at_);
        }
        skip_digits();
    }

    enum class NumberForm { integer, real };

    void read_number() {
        const std::size_t start = at_;
        NumberForm form = NumberForm::integer;
        if (current() == minus) {
            ++at_;
        }
        if (!at_end() && current() == zero_digit) {
            ++at_;
            if (!at_end() && is_digit(current())) {
                fail(SyntaxFault::leading_zero, at_ - 1);
            }
        } else {
            require_digits();
        }
        if (!at_end() && current() == decimal_point) {
            form = NumberForm::real;
            ++at_;
            require_digits();
        }
        if (!at_end() && (current() == exponent_lower || current() == exponent_upper)) {
            form = NumberForm::real;
            ++at_;
            if (!at_end() && (current() == plus || current() == minus)) {
                ++at_;
            }
            require_digits();
        }

        const std::string_view literal = text_.substr(start, at_ - start);
        const BufferSpan span{storage_.strings.size(), literal.size()};
        storage_.strings.append(literal);
        if (form == NumberForm::integer) {
            storage_.integers.push_back(IntegerEntry{bigint::BigInt::parse(literal), span});
            push(Entry::integer, storage_.integers.size() - 1, std::size_t{});
        } else {
            storage_.reals.push_back(RealEntry{real_value(literal, start), span});
            push(Entry::real, storage_.reals.size() - 1, std::size_t{});
        }
    }

    // The correctly rounded double of a real literal (JSON-7). A literal
    // whose magnitude rounds beyond the largest finite double is refused; one
    // that rounds below the smallest subnormal is zero of its sign (JSON-8).
    double real_value(std::string_view literal, std::size_t start) const {
        double value{};
        const char *const end = literal.data() + literal.size();
        const std::from_chars_result result =
            std::from_chars(literal.data(), end, value, std::chars_format::general);
        if (result.ptr == end && result.ec == std::errc{}) {
            return value;
        }
        if (result.ptr == end && result.ec == std::errc::result_out_of_range) {
            if (below_one(literal)) {
                return literal.front() == minus ? -0.0 : 0.0;
            }
            fail(SyntaxFault::real_out_of_range, start);
        }
        fail(SyntaxFault::invalid_number, start);
    }

    // Whether a grammatical real literal's magnitude is below one: whether
    // its first nonzero digit is after the decimal point once the exponent is
    // applied. Only its sign matters, so the exponent saturates.
    static bool below_one(std::string_view literal) noexcept {
        std::size_t at = literal.front() == minus ? 1 : 0;
        std::int64_t leading_position = 0;
        bool found = false;
        for (; at < literal.size() && is_digit(literal[at]); ++at) {
            if (found) {
                leading_position = std::min(leading_position + 1, exponent_saturation);
            } else if (literal[at] != zero_digit) {
                found = true;
                leading_position = 1;
            }
        }
        if (at < literal.size() && literal[at] == decimal_point) {
            ++at;
            for (; at < literal.size() && is_digit(literal[at]); ++at) {
                if (!found) {
                    if (literal[at] != zero_digit) {
                        found = true;
                    } else {
                        leading_position = std::max(leading_position - 1, -exponent_saturation);
                    }
                }
            }
        }
        if (!found) {
            return true;
        }
        std::int64_t exponent = 0;
        bool negative_exponent = false;
        if (at < literal.size()) {
            ++at;
            if (literal[at] == minus || literal[at] == plus) {
                negative_exponent = literal[at] == minus;
                ++at;
            }
            constexpr std::int64_t radix = 10;
            for (; at < literal.size(); ++at) {
                exponent = std::min(exponent * radix + (literal[at] - zero_digit),
                                    exponent_saturation);
            }
        }
        const std::int64_t scaled =
            negative_exponent ? leading_position - exponent : leading_position + exponent;
        return scaled <= 0;
    }

    std::string_view text_;
    std::size_t at_ = 0;
    std::size_t max_depth_;
    bool allow_numbers_;
    Storage<Traits> storage_;
    Vector<Traits, ParseFrame> stack_;
    Vector<Traits, KeyRecord> keys_;
};

} // namespace gyldan::json::detail
