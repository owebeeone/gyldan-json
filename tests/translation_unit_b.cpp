// The second of two translation units that include the public header.
#include "gyldan/json/json.h"

#include <gtest/gtest.h>

#include "translation_units.h"

namespace gyldan::json::testing {
namespace {

TEST(HeaderOnly, DocumentsCrossTranslationUnits) {
    const Document there = document_from_unit_a();
    const Document here =
        Document::parse(R"({"unit": "b", "value": 18446744073709551616, "real": 0.25})");
    const Object a = there.root().as_object();
    const Object b = here.root().as_object();
    EXPECT_EQ(a.find("unit")->as_string(), "a");
    EXPECT_EQ(b.find("unit")->as_string(), "b");
    EXPECT_EQ(a.find("value")->as_integer(), b.find("value")->as_integer());
    EXPECT_EQ(a.find("real")->as_real().value(), b.find("real")->as_real().value());
}

} // namespace
} // namespace gyldan::json::testing
