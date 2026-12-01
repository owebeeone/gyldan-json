// gyldan::json: a strict RFC 8259 parser of complete JSON text into an owned
// document, read through lightweight views.
//
//     using namespace gyldan::json;
//     const Document document = Document::parse(R"({"id": 123456789012345678901234567890})");
//     const Value id = *document.root().as_object().find("id");
//     id.as_integer().to_string();   // "123456789012345678901234567890", exactly
//
// Header-only. Production dependencies: the C++ standard library,
// gyldan-base and gyldan-bigint.
#pragma once

#include "gyldan/json/document.h"
#include "gyldan/json/errors.h"
#include "gyldan/json/kind.h"
#include "gyldan/json/numbers.h"
#include "gyldan/json/options.h"
#include "gyldan/json/write.h"
