// Allocation failure at every allocation a parse makes, through a storage
// binding whose allocator fails on demand (coding standard rule 5).
//
// Each parse is run with its first allocation failing, then its second, and
// so on until it succeeds. Every failure is std::bad_alloc and leaves no
// bytes allocated; the parse that succeeds gives the same document.
#include <cstdint>
#include <new>
#include <string>
#include <string_view>
#include <type_traits>

#include <gtest/gtest.h>

#include "gyldan/base/byte_quantity.h"
#include "gyldan/base/number.h"
#include "gyldan/json/json.h"
#include "gyldan/testing/allocation.h"

namespace {

namespace detail = gyldan::json::detail;
namespace gt = gyldan::testing;

// Faults the elements the parser stores, and nothing a standard library
// allocates for its own bookkeeping.
struct ParserElements {
    template <class T>
    static constexpr bool injectable =
        std::is_same_v<T, char> || std::is_same_v<T, detail::TapeEntry> ||
        std::is_same_v<T, detail::IntegerEntry> || std::is_same_v<T, detail::RealEntry> ||
        std::is_same_v<T, detail::ParseFrame> || std::is_same_v<T, detail::KeyRecord>;
};

struct ControlledTraits {
    template <class T> using allocator = gt::ControlledAllocator<T, ParserElements>;
};

using ControlledDocument = gyldan::json::BasicDocument<ControlledTraits>;

std::uint64_t live_bytes() {
    return gyldan::base::NumberAccess::raw(gt::AllocationControl::current().live_bytes());
}

// Fails each allocation in turn; returns how many failures there were.
std::uint64_t fail_each_allocation(std::string_view text) {
    gt::AllocationControl &control = gt::AllocationControl::current();
    const std::uint64_t before = live_bytes();
    for (std::uint64_t successes = 0;; ++successes) {
        control.fail_after(gt::AttemptCount::of(successes));
        try {
            const ControlledDocument document = ControlledDocument::parse(text);
            control.disarm();
            EXPECT_EQ(document.root().kind(), gyldan::json::Kind::object);
            const auto list = document.root().as_object().find("list");
            EXPECT_TRUE(list.has_value());
            return successes;
        } catch (const std::bad_alloc &) {
            control.disarm();
            EXPECT_EQ(live_bytes(), before) << "after failing allocation " << successes;
        }
    }
}

TEST(Allocation, EveryAllocationCanFailCleanly) {
    const std::string text = R"({"name": "a longer string than any small-string buffer holds",
        "list": [1, -2, 3.5, 123456789012345678901234567890, true, null, "x\n"],
        "nested": {"a": {"b": [[], {}, [1e5, "é"]]}}})";
    const std::uint64_t failures = fail_each_allocation(text);
    EXPECT_GT(failures, 5U);
}

TEST(Allocation, AFailedDuplicateCheckLeavesNothing) {
    const std::uint64_t before = live_bytes();
    EXPECT_THROW(static_cast<void>(ControlledDocument::parse(R"({"list": [], "a": 1, "a": 2})")),
                 gyldan::json::ParseError);
    EXPECT_EQ(live_bytes(), before);
}

} // namespace
