// A parsed JSON document and the views that read it (JSON-14, JSON-17).
//
// A document owns its tape, its string buffer and its numbers. A view is a
// pointer to that storage and a tape index: it is cheap to copy, never
// allocates, and stays valid while the document lives, including after the
// document is moved, because a move transfers the storage without moving it.
#pragma once

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include "gyldan/bigint/bigint.h"
#include "gyldan/json/detail/parser.h"
#include "gyldan/json/detail/storage.h"
#include "gyldan/json/errors.h"
#include "gyldan/json/kind.h"
#include "gyldan/json/numbers.h"
#include "gyldan/json/options.h"

namespace gyldan::json {

template <detail::StorageTraits Traits> class BasicValue;
template <detail::StorageTraits Traits> class BasicArray;
template <detail::StorageTraits Traits> class BasicObject;
template <detail::StorageTraits Traits> class BasicMember;
template <detail::StorageTraits Traits> class BasicDocument;

// A real: the correctly rounded double, and the literal exactly as written
// (JSON-7).
class Real {
  public:
    double value() const noexcept {
        return value_;
    }

    std::string_view text() const noexcept {
        return text_;
    }

  private:
    template <detail::StorageTraits Traits> friend class BasicValue;

    Real(double value, std::string_view text) noexcept : value_(value), text_(text) {}

    double value_;
    std::string_view text_;
};

// One value of a document.
template <detail::StorageTraits Traits> class BasicValue {
  public:
    Kind kind() const noexcept {
        switch (entry().entry) {
        case detail::Entry::null_literal: {
            return Kind::null;
        }
        case detail::Entry::true_literal:
        case detail::Entry::false_literal: {
            return Kind::boolean;
        }
        case detail::Entry::string: {
            return Kind::string;
        }
        case detail::Entry::integer: {
            return Kind::integer;
        }
        case detail::Entry::real: {
            return Kind::real;
        }
        case detail::Entry::array: {
            return Kind::array;
        }
        case detail::Entry::object: {
            return Kind::object;
        }
        }
        return Kind::null;
    }

    // Each reader below throws KindMismatch when the value is another kind.

    bool as_bool() const {
        require(Kind::boolean);
        return entry().entry == detail::Entry::true_literal;
    }

    // The decoded string, which may contain U+0000.
    std::string_view as_string() const {
        require(Kind::string);
        return storage_->text(detail::BufferSpan{entry().first, entry().second});
    }

    // Every integer literal, of any size (JSON-6). The caller chooses any
    // narrower type, for example with to_int64().
    const bigint::BigInt &as_integer() const {
        require(Kind::integer);
        return storage_->integers[entry().first].value;
    }

    // The integer literal exactly as written: "-0" for negative zero, whose
    // BigInt is zero.
    std::string_view integer_text() const {
        require(Kind::integer);
        return storage_->text(storage_->integers[entry().first].text);
    }

    Real as_real() const {
        require(Kind::real);
        const detail::RealEntry &real = storage_->reals[entry().first];
        return Real(real.value, storage_->text(real.text));
    }

    BasicArray<Traits> as_array() const {
        require(Kind::array);
        return BasicArray<Traits>(storage_, index_);
    }

    BasicObject<Traits> as_object() const {
        require(Kind::object);
        return BasicObject<Traits>(storage_, index_);
    }

  private:
    template <detail::StorageTraits> friend class BasicArray;
    template <detail::StorageTraits> friend class BasicObject;
    template <detail::StorageTraits> friend class BasicMember;
    template <detail::StorageTraits> friend class BasicDocument;

    BasicValue(const detail::Storage<Traits> *storage, std::size_t index) noexcept
        : storage_(storage), index_(index) {}

    const detail::TapeEntry &entry() const noexcept {
        return storage_->tape[index_];
    }

    void require(Kind expected) const {
        const Kind actual = kind();
        if (actual != expected) {
            throw KindMismatch(expected, actual);
        }
    }

    const detail::Storage<Traits> *storage_;
    std::size_t index_;
};

// The elements of an array, in text order.
template <detail::StorageTraits Traits> class BasicArray {
  public:
    class iterator {
      public:
        using value_type = BasicValue<Traits>;
        using difference_type = std::ptrdiff_t;
        using iterator_concept = std::forward_iterator_tag;

        iterator() noexcept = default;

        value_type operator*() const noexcept {
            return value_type(storage_, index_);
        }

        // Skips the element and everything inside it in one step.
        iterator &operator++() noexcept {
            index_ = storage_->next(index_);
            return *this;
        }

        iterator operator++(int) noexcept {
            iterator before = *this;
            ++*this;
            return before;
        }

        friend bool operator==(const iterator &, const iterator &) noexcept = default;

      private:
        friend class BasicArray;

        iterator(const detail::Storage<Traits> *storage, std::size_t index) noexcept
            : storage_(storage), index_(index) {}

        const detail::Storage<Traits> *storage_ = nullptr;
        std::size_t index_ = 0;
    };

    iterator begin() const noexcept {
        return iterator(storage_, index_ + 1);
    }

    iterator end() const noexcept {
        return iterator(storage_, storage_->tape[index_].first);
    }

    ElementCount size() const noexcept {
        return ElementCount::elements(static_cast<std::uint64_t>(storage_->tape[index_].second));
    }

    bool empty() const noexcept {
        return size().is_zero();
    }

  private:
    template <detail::StorageTraits> friend class BasicValue;

    BasicArray(const detail::Storage<Traits> *storage, std::size_t index) noexcept
        : storage_(storage), index_(index) {}

    const detail::Storage<Traits> *storage_;
    std::size_t index_;
};

// One member of an object: its decoded key and its value.
template <detail::StorageTraits Traits> class BasicMember {
  public:
    std::string_view key() const noexcept {
        const detail::TapeEntry &entry = storage_->tape[index_];
        return storage_->text(detail::BufferSpan{entry.first, entry.second});
    }

    BasicValue<Traits> value() const noexcept {
        return BasicValue<Traits>(storage_, index_ + 1);
    }

  private:
    template <detail::StorageTraits> friend class BasicObject;

    BasicMember(const detail::Storage<Traits> *storage, std::size_t index) noexcept
        : storage_(storage), index_(index) {}

    const detail::Storage<Traits> *storage_;
    std::size_t index_; // the key's tape entry; the value's follows it
};

// The members of an object, in text order (JSON-10).
template <detail::StorageTraits Traits> class BasicObject {
  public:
    class iterator {
      public:
        using value_type = BasicMember<Traits>;
        using difference_type = std::ptrdiff_t;
        using iterator_concept = std::forward_iterator_tag;

        iterator() noexcept = default;

        value_type operator*() const noexcept {
            return value_type(storage_, index_);
        }

        // Skips the key, the value and everything inside the value.
        iterator &operator++() noexcept {
            index_ = storage_->next(index_ + 1);
            return *this;
        }

        iterator operator++(int) noexcept {
            iterator before = *this;
            ++*this;
            return before;
        }

        friend bool operator==(const iterator &, const iterator &) noexcept = default;

      private:
        friend class BasicObject;

        iterator(const detail::Storage<Traits> *storage, std::size_t index) noexcept
            : storage_(storage), index_(index) {}

        const detail::Storage<Traits> *storage_ = nullptr;
        std::size_t index_ = 0;
    };

    iterator begin() const noexcept {
        return iterator(storage_, index_ + 1);
    }

    iterator end() const noexcept {
        return iterator(storage_, storage_->tape[index_].first);
    }

    MemberCount size() const noexcept {
        return MemberCount::members(static_cast<std::uint64_t>(storage_->tape[index_].second));
    }

    bool empty() const noexcept {
        return size().is_zero();
    }

    // The value of the member with this decoded key. Keys are unique
    // (JSON-11), so there is at most one. Linear in the members.
    std::optional<BasicValue<Traits>> find(std::string_view key) const noexcept {
        for (const BasicMember<Traits> member : *this) {
            if (member.key() == key) {
                return member.value();
            }
        }
        return std::nullopt;
    }

  private:
    template <detail::StorageTraits> friend class BasicValue;

    BasicObject(const detail::Storage<Traits> *storage, std::size_t index) noexcept
        : storage_(storage), index_(index) {}

    const detail::Storage<Traits> *storage_;
    std::size_t index_;
};

// A complete JSON text, parsed (JSON-1). Move-only; a move is a pointer
// transfer, and views taken before it remain valid.
template <detail::StorageTraits Traits> class BasicDocument {
  public:
    // Parses complete JSON text. Throws ParseError, a gyldan::base::Damaged,
    // for text that is not strict RFC 8259 JSON, and std::bad_alloc when
    // memory runs out; either way nothing is kept.
    static BasicDocument parse(std::string_view text, const ParseOptions &options = {}) {
        auto storage = std::make_unique<detail::Storage<Traits>>(
            detail::Parser<Traits>::parse(text, options));
        return BasicDocument(std::move(storage));
    }

    BasicDocument(BasicDocument &&) noexcept = default;
    BasicDocument &operator=(BasicDocument &&) noexcept = default;
    BasicDocument(const BasicDocument &) = delete;
    BasicDocument &operator=(const BasicDocument &) = delete;
    ~BasicDocument() = default;

    // The top-level value. Not to be called on a moved-from document.
    BasicValue<Traits> root() const noexcept {
        return BasicValue<Traits>(storage_.get(), std::size_t{});
    }

  private:
    explicit BasicDocument(std::unique_ptr<detail::Storage<Traits>> storage) noexcept
        : storage_(std::move(storage)) {}

    std::unique_ptr<const detail::Storage<Traits>> storage_;
};

using Document = BasicDocument<detail::StandardTraits>;
using Value = BasicValue<detail::StandardTraits>;
using Array = BasicArray<detail::StandardTraits>;
using Object = BasicObject<detail::StandardTraits>;
using Member = BasicMember<detail::StandardTraits>;

} // namespace gyldan::json
