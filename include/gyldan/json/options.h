// How a parse is configured.
#pragma once

#include "gyldan/json/numbers.h"

namespace gyldan::json {

struct ParseOptions {
    // The deepest nesting of arrays and objects accepted (JSON-12).
    NestingDepth max_depth = NestingDepth::default_limit();
    // Reject number tokens before converting them. Useful for formats whose
    // numeric values have their own typed representation.
    bool allow_numbers = true;
};

} // namespace gyldan::json
