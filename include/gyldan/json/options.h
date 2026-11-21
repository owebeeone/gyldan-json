// How a parse is configured.
#pragma once

#include "gyldan/json/numbers.h"

namespace gyldan::json {

struct ParseOptions {
    // The deepest nesting of arrays and objects accepted (JSON-12).
    NestingDepth max_depth = NestingDepth::default_limit();
};

} // namespace gyldan::json
