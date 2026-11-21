// The document and its views: kinds, iteration, member order, key lookup,
// duplicate keys, the nesting limit and moves (JSON-9 to JSON-15, JSON-17).
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "gyldan/json/json.h"
#include "support/parse.h"

namespace {

using gyldan::json::Array;
using gyldan::json::Document;
using gyldan::json::ElementCount;
using gyldan::json::Kind;
using gyldan::json::KindMismatch;
using gyldan::json::Member;
using gyldan::json::MemberCount;
using gyldan::json::NestingDepth;
using gyldan::json::Object;
using gyldan::json::ParseOptions;
using gyldan::json::SyntaxFault;
using gyldan::json::Value;
using gyldan::json::testing::fault_of;
using gyldan::json::testing::raw;
using gyldan::json::testing::refusal_of;

static_assert(std::forward_iterator<Array::iterator>);
static_assert(std::forward_iterator<Object::iterator>);
static_assert(std::ranges::forward_range<Array>);
static_assert(std::ranges::forward_range<Object>);
static_assert(std::is_nothrow_move_constructible_v<Document>);
static_assert(std::is_nothrow_move_assignable_v<Document>);
static_assert(!std::is_copy_constructible_v<Document>);
static_assert(std::is_trivially_copyable_v<Value>);
static_assert(sizeof(Document) == sizeof(void *));

std::vector<Kind> kinds_of(const Array &array) {
    std::vector<Kind> kinds;
    for (const Value element : array) {
        kinds.push_back(element.kind());
    }
    return kinds;
}

TEST(Document, EveryKindAtTheTopLevel) {
    EXPECT_EQ(Document::parse("null").root().kind(), Kind::null);
    EXPECT_EQ(Document::parse("true").root().kind(), Kind::boolean);
    EXPECT_EQ(Document::parse("false").root().kind(), Kind::boolean);
    EXPECT_EQ(Document::parse(R"("s")").root().kind(), Kind::string);
    EXPECT_EQ(Document::parse("1").root().kind(), Kind::integer);
    EXPECT_EQ(Document::parse("1.5").root().kind(), Kind::real);
    EXPECT_EQ(Document::parse("[]").root().kind(), Kind::array);
    EXPECT_EQ(Document::parse("{}").root().kind(), Kind::object);
    EXPECT_TRUE(Document::parse(" true ").root().as_bool());
    EXPECT_FALSE(Document::parse("false").root().as_bool());
}

TEST(Document, ReadingTheWrongKindNamesBoth) {
    const Document document = Document::parse("null");
    try {
        static_cast<void>(document.root().as_array());
        FAIL() << "a null was read as an array";
    } catch (const KindMismatch &error) {
        EXPECT_EQ(error.expected(), Kind::array);
        EXPECT_EQ(error.actual(), Kind::null);
    }
    EXPECT_THROW(static_cast<void>(document.root().as_object()), KindMismatch);
    EXPECT_THROW(static_cast<void>(document.root().as_string()), KindMismatch);
    EXPECT_THROW(static_cast<void>(document.root().as_bool()), KindMismatch);
}

TEST(Document, ArrayElementsInOrder) {
    const Document document = Document::parse(R"([null, true, "x", 1, 1.5, [], {}])");
    const Array array = document.root().as_array();
    EXPECT_EQ(array.size(), ElementCount::elements(7));
    EXPECT_FALSE(array.empty());
    EXPECT_EQ(kinds_of(array), (std::vector<Kind>{Kind::null, Kind::boolean, Kind::string,
                                                  Kind::integer, Kind::real, Kind::array,
                                                  Kind::object}));
    EXPECT_EQ(std::ranges::distance(array), 7);
}

TEST(Document, EmptyContainers) {
    const Document document = Document::parse(R"([[], {}, [ ], { }])");
    const Array array = document.root().as_array();
    EXPECT_EQ(raw(array.size()), 4U);
    for (const Value element : array) {
        if (element.kind() == Kind::array) {
            EXPECT_TRUE(element.as_array().empty());
            EXPECT_EQ(element.as_array().begin(), element.as_array().end());
        } else {
            EXPECT_TRUE(element.as_object().empty());
            EXPECT_EQ(element.as_object().size(), MemberCount::none());
            EXPECT_EQ(element.as_object().begin(), element.as_object().end());
        }
    }
}

TEST(Document, IterationSkipsWholeContainers) {
    const Document document =
        Document::parse(R"([[1, [2, [3, [4]]], {"a": [5, 6]}], 7, {"b": {"c": [8]}}, 9])");
    const Array array = document.root().as_array();
    EXPECT_EQ(raw(array.size()), 4U);
    auto element = array.begin();
    EXPECT_EQ((*element).kind(), Kind::array);
    EXPECT_EQ(raw((*element).as_array().size()), 3U);
    ++element;
    EXPECT_EQ((*element).as_integer().to_string(), "7");
    element++;
    EXPECT_EQ((*element).kind(), Kind::object);
    ++element;
    EXPECT_EQ((*element).as_integer().to_string(), "9");
    ++element;
    EXPECT_EQ(element, array.end());
}

TEST(Document, ObjectMembersKeepTheirOrder) {
    const Document document = Document::parse(R"({"z": 1, "a": 2, "m": 3, "": 4, "b": [5]})");
    const Object object = document.root().as_object();
    EXPECT_EQ(object.size(), MemberCount::members(5));
    std::vector<std::string> keys;
    std::vector<std::string> values;
    for (const Member member : object) {
        keys.emplace_back(member.key());
        if (member.value().kind() == Kind::integer) {
            values.push_back(member.value().as_integer().to_string());
        }
    }
    EXPECT_EQ(keys, (std::vector<std::string>{"z", "a", "m", "", "b"}));
    EXPECT_EQ(values, (std::vector<std::string>{"1", "2", "3", "4"}));
}

TEST(Document, KeyLookup) {
    const Document document =
        Document::parse(R"({"name": "gyldan", "tags": ["a", "b"], "nested": {"deep": true}})");
    const Object object = document.root().as_object();
    const std::optional<Value> name = object.find("name");
    ASSERT_TRUE(name.has_value());
    EXPECT_EQ(name->as_string(), "gyldan");
    const std::optional<Value> tags = object.find("tags");
    ASSERT_TRUE(tags.has_value());
    EXPECT_EQ(raw(tags->as_array().size()), 2U);
    const std::optional<Value> nested = object.find("nested");
    ASSERT_TRUE(nested.has_value());
    EXPECT_TRUE(nested->as_object().find("deep")->as_bool());
    EXPECT_FALSE(object.find("deep").has_value());
    EXPECT_FALSE(object.find("Name").has_value());
    EXPECT_FALSE(object.find("").has_value());
}

TEST(Document, DuplicateKeysAreRefused) {
    EXPECT_EQ(fault_of(R"({"a": 1, "a": 2})"), SyntaxFault::duplicate_key);
    EXPECT_EQ(fault_of(R"({"a": 1, "b": 2, "a": 1})"), SyntaxFault::duplicate_key);
    EXPECT_EQ(fault_of(R"({"": 1, "": 2})"), SyntaxFault::duplicate_key);
    // Compared decoded: an escape spells the same key.
    EXPECT_EQ(fault_of(R"({"a": 1, "a": 2})"), SyntaxFault::duplicate_key);
    EXPECT_EQ(fault_of("{\"\\uD834\\uDD1E\": 1, \"\xf0\x9d\x84\x9e\": 2}"),
              SyntaxFault::duplicate_key);
    // Nested objects have their own keys.
    EXPECT_EQ(fault_of(R"({"a": {"b": 1, "b": 2}})"), SyntaxFault::duplicate_key);
    EXPECT_NO_THROW(static_cast<void>(Document::parse(R"({"a": {"a": {"a": 1}}, "b": {"a": 2}})")));
    EXPECT_NO_THROW(static_cast<void>(Document::parse(R"([{"a": 1}, {"a": 2}])")));
    // Keys that differ only in a byte past a NUL are different keys.
    EXPECT_NO_THROW(static_cast<void>(Document::parse(R"({"a\u0000b": 1, "a\u0000c": 2})")));
}

TEST(Document, ADuplicateKeyIsReportedWhereItRepeats) {
    // The second "k" is at byte 16; the third, later, is not reported.
    const auto refusal = refusal_of(R"({"k": 1, "x": 2,"k": 3, "k": 4})");
    ASSERT_TRUE(refusal.has_value());
    EXPECT_EQ(refusal->fault, SyntaxFault::duplicate_key);
    EXPECT_EQ(refusal->offset, 16U);
    // The earliest repeat in the text wins, whatever the keys sort as.
    const auto earliest = refusal_of(R"({"b": 1, "a": 2, "b": 3, "a": 4})");
    ASSERT_TRUE(earliest.has_value());
    EXPECT_EQ(earliest->offset, 17U);
}

TEST(Document, ManyMembersWithOneDuplicateAtTheEnd) {
    std::string text = "{";
    for (int member = 0; member < 20000; ++member) {
        text += "\"key" + std::to_string(member) + "\": " + std::to_string(member) + ",";
    }
    text += "\"key0\": 0}";
    EXPECT_EQ(fault_of(text), SyntaxFault::duplicate_key);
    text.replace(text.size() - 9, 4, "kez0");
    const Document document = Document::parse(text);
    EXPECT_EQ(raw(document.root().as_object().size()), 20001U);
}

std::string nested_arrays(std::size_t depth) {
    return std::string(depth, '[') + std::string(depth, ']');
}

std::string nested_objects(std::size_t depth) {
    std::string text;
    for (std::size_t level = 0; level < depth; ++level) {
        text += R"({"k":)";
    }
    text += "0";
    text += std::string(depth, '}');
    return text;
}

TEST(Document, NestingAtAndPastTheLimit) {
    const ParseOptions options{NestingDepth::levels(16)};
    EXPECT_NO_THROW(static_cast<void>(Document::parse(nested_arrays(16), options)));
    EXPECT_EQ(fault_of(nested_arrays(17), options), SyntaxFault::nesting_too_deep);
    EXPECT_NO_THROW(static_cast<void>(Document::parse(nested_objects(16), options)));
    EXPECT_EQ(fault_of(nested_objects(17), options), SyntaxFault::nesting_too_deep);

    // Depth counts enclosing containers, not siblings.
    std::string siblings = "[";
    for (int sibling = 0; sibling < 100; ++sibling) {
        siblings += sibling == 0 ? "" : ",";
        siblings += nested_arrays(15);
    }
    siblings += "]";
    EXPECT_NO_THROW(static_cast<void>(Document::parse(siblings, options)));
}

TEST(Document, TheDefaultLimit) {
    EXPECT_EQ(ParseOptions{}.max_depth, NestingDepth::default_limit());
    EXPECT_EQ(NestingDepth::default_limit(), NestingDepth::levels(1024));
    EXPECT_NO_THROW(static_cast<void>(Document::parse(nested_arrays(1024))));
    EXPECT_EQ(fault_of(nested_arrays(1025)), SyntaxFault::nesting_too_deep);
}

TEST(Document, AZeroLimitAcceptsOnlyScalars) {
    const ParseOptions options{NestingDepth::scalars_only()};
    EXPECT_NO_THROW(static_cast<void>(Document::parse("1", options)));
    EXPECT_NO_THROW(static_cast<void>(Document::parse(R"("x")", options)));
    EXPECT_EQ(fault_of("[]", options), SyntaxFault::nesting_too_deep);
    EXPECT_EQ(fault_of("{}", options), SyntaxFault::nesting_too_deep);
}

TEST(Document, HostileDepthNeedsNoStack) {
    // Far deeper than any call stack would allow, with a limit to match.
    const std::size_t depth = 1'000'000;
    const ParseOptions options{NestingDepth::levels(static_cast<std::uint32_t>(depth))};
    const Document document = Document::parse(nested_arrays(depth), options);
    Value value = document.root();
    std::size_t levels = 0;
    while (value.kind() == Kind::array && !value.as_array().empty()) {
        value = *value.as_array().begin();
        ++levels;
    }
    EXPECT_EQ(levels, depth - 1);
}

TEST(Document, ViewsSurviveAMove) {
    Document first = Document::parse(R"({"text": "kept", "list": [1, 2, 3]})");
    const Object object = first.root().as_object();
    const std::string_view text = object.find("text")->as_string();

    Document second = std::move(first);
    EXPECT_EQ(text, "kept");
    EXPECT_EQ(raw(object.find("list")->as_array().size()), 3U);
    EXPECT_EQ(second.root().as_object().find("text")->as_string(), "kept");

    Document third = Document::parse("0");
    third = std::move(second);
    EXPECT_EQ(object.find("text")->as_string(), "kept");
    EXPECT_EQ(third.root().kind(), Kind::object);
}

TEST(Document, DocumentsAreIndependent) {
    const Document a = Document::parse(R"(["a"])");
    const Document b = Document::parse(R"(["b"])");
    EXPECT_EQ((*a.root().as_array().begin()).as_string(), "a");
    EXPECT_EQ((*b.root().as_array().begin()).as_string(), "b");
}

} // namespace
