# gyldan-json

A strict RFC 8259 JSON parser. It reads complete JSON text into an owned
document and gives lightweight views to read it. It is header-only C++23,
over the standard library, [gyldan-base](../gyldan-base/README.md) and
[gyldan-bigint](../gyldan-bigint/README.md). See
[the requirements](dev-docs/REQUIREMENTS.md), [the design](dev-docs/DESIGN.md)
and [the validation](dev-docs/VALIDATION.md).

```cpp
#include "gyldan/json/json.h"

using namespace gyldan::json;

const Document document = Document::parse(R"({"id": 123456789012345678901234567890, "ratio": 2.50})");
const Object root = document.root().as_object();
root.find("id")->as_integer().to_string();   // "123456789012345678901234567890", exactly
root.find("id")->as_integer().to_int64();    // std::nullopt: the caller chooses widths
root.find("ratio")->as_real().value();       // 2.5
root.find("ratio")->as_real().text();        // "2.50", as written
for (const Member member : root) { /* "id", then "ratio" */ }
```

- **Strict.** No comments, trailing commas, `NaN`/`Infinity`, leading zeros
  or byte order mark. Only whitespace may follow the top-level value, and any
  value may be top-level.
- **UTF-8.** The whole text is validated first in one table-driven pass.
  Every escape is decoded, including surrogate pairs. Lone surrogates and
  unescaped control characters are refused.
- **Numbers.** Every integer literal, of any size, is a
  `gyldan::bigint::BigInt`. Every other literal is a correctly rounded
  `double` with its exact text. An overflowing real is refused; an
  underflowing one is zero of its sign.
- **Objects.** Member order is kept. A duplicate key is refused.
- **Nesting.** It is limited (`ParseOptions::max_depth`, 1024 by default). The
  parser does not recurse.
- **Errors.** A `ParseError` is a `gyldan::base::Damaged`. It carries
  `reason()` (the shared `Damage`), `fault()` (a `SyntaxFault`) and
  `position()` (byte offset, line, column).
- **Representation.** A flat tape plus one shared string buffer, as in
  simdjson but scalar and portable. Containers record their extent, so
  skipping one takes one step. A `Document` is one pointer, and moving it
  keeps views valid.

| Call | Result |
| --- | --- |
| `Document::parse(text, options)` | The document, or `ParseError` / `std::bad_alloc` with nothing kept. |
| `document.root()` | The top-level `Value`. |
| `value.kind()` | `Kind::null`, `boolean`, `string`, `integer`, `real`, `array` or `object`. |
| `as_bool()`, `as_string()` | The boolean; the decoded string as a `std::string_view`. |
| `as_integer()`, `integer_text()` | The `BigInt`; the literal as written (`"-0"` stays readable). |
| `as_real()` | A `Real`: `value()` (double) and `text()` (literal). |
| `as_array()` | A forward range of `Value`, with `size()` (`ElementCount`) and `empty()`. |
| `as_object()` | A forward range of `Member` (`key()`, `value()`), with `size()` (`MemberCount`), `empty()` and `find(key)`. |
| `quote_string(text)` | A quoted JSON string with control characters escaped and UTF-8 preserved. Invalid UTF-8 throws `std::invalid_argument`. |

Set `ParseOptions::allow_numbers` to `false` for a format that carries numbers
as typed strings. The parser then refuses raw number tokens before conversion.

Reading a value as another kind throws `KindMismatch` (a `std::logic_error`).
Positions, counts and the depth limit are gyldan-base typed numbers; read
them with `gyldan::base::NumberAccess::raw`.

## Layout

| Path | What it holds |
| --- | --- |
| `include/gyldan/json/json.h` | Include this. |
| `include/gyldan/json/document.h` | The document and views. |
| `include/gyldan/json/errors.h`, `kind.h`, `numbers.h`, `options.h` | Faults and errors, kinds, typed numbers, options. |
| `include/gyldan/json/detail/` | Storage, UTF-8 tables, grammar and parser. Not an interface. |
| `tests/` | GoogleTest suites through gyldan-testing, and the consumer project. |

## Build and test

CMake 3.25 or later and a C++23 compiler with floating-point
`std::from_chars` (GCC 11, MSVC 19.24, libc++ 20 or later). gyldan-base,
gyldan-bigint and, for tests, gyldan-testing are found as installed packages
or as siblings of this repository (`GYLDAN_DEPENDENCY_ROOT`, by default the
parent directory).

```sh
cmake --workflow --preset debug
cmake --workflow --preset release
cmake --workflow --preset sanitize      # Linux and macOS: Debug with ASan and UBSan
```

Each preset configures into `build/<preset>-<host system>`. GoogleTest comes
through gyldan-testing. The presets let it fetch the pinned release when no
installed package is found. To build offline from a local copy of that
release, add
`-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=<path> -DFETCHCONTENT_FULLY_DISCONNECTED=ON`
to `cmake --preset`.

The suite includes `SourceRules` (braced control flow, no preprocessor
conditionals), a compile of every header on its own, and `Consumer.package`
and `Consumer.subdirectory`. Those build `tests/consumer` from the installed
package and through `add_subdirectory`, without test dependencies.

## Install and use

```sh
cmake --install build/release-Windows --config Release --prefix C:/path/to/prefix
```

```cmake
find_package(gyldan-json 0.1 CONFIG REQUIRED)    # or add_subdirectory(gyldan-json)
target_link_libraries(your_target PRIVATE gyldan::json)
```

The installed package also installs gyldan-base and gyldan-bigint and finds
them. Tests and install rules are on only when this is the top-level project
(`GYLDAN_JSON_BUILD_TESTS`, `GYLDAN_JSON_INSTALL`).
