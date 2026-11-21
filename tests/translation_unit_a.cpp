// The first of two translation units that include the public header.
#include "gyldan/json/json.h"

#include "translation_units.h"

namespace gyldan::json::testing {

Document document_from_unit_a() {
    return Document::parse(R"({"unit": "a", "value": 18446744073709551616, "real": 0.25})");
}

} // namespace gyldan::json::testing
