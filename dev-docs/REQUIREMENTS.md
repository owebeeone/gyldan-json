# gyldan-json: requirements

Status: 22 November 2026. Requirements, with the interface, for the first
version: a parser only.

## Purpose

gyldan-json reads complete JSON text, strictly as RFC 8259 defines it, into
an owned document, and gives lightweight views to read it. Integers are never
narrowed: every integer literal is a `gyldan::bigint::BigInt`.

## Where it sits

- **Uses:** the C++ standard library,
  [gyldan-base](../../gyldan-base/dev-docs/REQUIREMENTS.md) (the shared error
  and typed numbers) and
  [gyldan-bigint](../../gyldan-bigint/dev-docs/REQUIREMENTS.md). Tests also
  use [gyldan-testing](../../gyldan-testing/README.md) and GoogleTest.
- **Used by:** nothing yet.
- **Rules for the code:**
  [C++ coding standards](../../dev-docs/CPP_CODING_STANDARDS.md) and the
  [environments and layout standard](../../dev-docs/CPP_ENVIRONMENTS_AND_REPO_LAYOUT_STANDARD.md).

## Requirements

- **JSON-1.** A parse takes complete JSON text and gives a document that owns
  everything it holds, or refuses the text. Any JSON value may be the
  top-level value.
- **JSON-2.** The grammar is strict RFC 8259: no comments, no trailing commas,
  no `NaN` or `Infinity`, no leading zeros, no leading `+`, no single quotes,
  and nothing after the top-level value but JSON whitespace (space, tab, line
  feed, carriage return). A byte order mark is not whitespace and is refused.
- **JSON-3.** A string refuses an unescaped byte below U+0020, and decodes
  every escape: `\" \\ \/ \b \f \n \r \t \uXXXX`. Any other escape is refused.
- **JSON-4.** The whole text must be UTF-8. Overlong encodings, encoded
  surrogates, code points above U+10FFFF, bytes that never occur in UTF-8 and
  truncated sequences are refused. Validation is a separate, table-driven,
  scalar pass over the whole text, before anything else is read.
- **JSON-5.** A `\u` high surrogate must be followed by a `\u` low surrogate,
  and the pair decodes to one code point. A lone or mismatched surrogate, high
  or low, is refused. `\u0000` decodes to U+0000 in the string.
- **JSON-6.** Every integer literal (no fraction, no exponent), whatever its
  size, is a `BigInt`. No integer width is chosen; a caller converts
  explicitly. `-0` is zero, and the literal text `-0` remains readable.
- **JSON-7.** A literal with a fraction or an exponent is a real: the
  correctly rounded `double` (by `std::from_chars`) and the exact literal text.
- **JSON-8.** A real whose magnitude rounds beyond the largest finite double
  is refused. A real whose magnitude rounds below the smallest subnormal is
  zero with the literal's sign; its text is kept.
- **JSON-9.** An array gives its elements in text order and its element count.
- **JSON-10.** An object gives its members in text order and its member count.
- **JSON-11.** Two members of one object with the same key, compared after
  decoding, are refused. RFC 8259 says names SHOULD be unique; here they must.
- **JSON-12.** The nesting of arrays and objects has a configurable limit,
  1024 by default. A container beyond it is refused. Parsing does not recurse,
  so no input can exhaust the call stack.
- **JSON-13.** A refused parse keeps nothing; there is no partial document.
- **JSON-14.** A value view gives its kind and reads it as a boolean, string,
  `BigInt` (and its literal text), real, array or object. Reading a value as
  another kind throws `KindMismatch`, naming both kinds.
- **JSON-15.** An object finds a member's value by decoded key.
- **JSON-16.** A refusal is a `ParseError`, which is a `gyldan::base::Damaged`
  carrying a shared `Damage` reason, plus a JSON `SyntaxFault` and the byte
  offset, line and column where the fault was found. Lines and columns count
  from one; a line ends at a line feed; a column counts bytes.
- **JSON-17.** The document is a flat tape of values in text order, with all
  decoded strings and literal texts in one shared buffer, not a tree of
  separately allocated nodes. A container records where its contents end, so
  it is skipped in one step. A document is cheap to move, and views taken
  before a move stay valid.
- **JSON-18.** Header-only. Production dependencies are the standard library,
  gyldan-base and gyldan-bigint only: no other third-party code, no operating
  system calls, no SIMD intrinsics.
- **JSON-19.** Tests cover the JSONTestSuite categories (must accept, must
  reject, implementation-defined) with hand-written cases.
- **JSON-20.** No bare integer in the interface: positions, counts and the
  nesting limit are typed numbers.

## Interface

Namespace `gyldan::json`. Include `gyldan/json/json.h`.

```cpp
enum class Kind { null, boolean, string, integer, real, array, object };
enum class SyntaxFault { unexpected_end, expected_value, ..., utf8_truncated };

class LineNumber, ColumnNumber, NestingDepth, ElementCount, MemberCount;   // typed numbers
class TextPosition { base::ByteOffset offset(); LineNumber line(); ColumnNumber column(); };
class ParseError : public base::Damaged { SyntaxFault fault(); TextPosition position(); };
class KindMismatch : public std::logic_error { Kind expected(); Kind actual(); };

struct ParseOptions { NestingDepth max_depth = NestingDepth::default_limit(); };

class Document {                                   // BasicDocument<StandardTraits>
public:
    static Document parse(std::string_view text, const ParseOptions& = {});
    Value root() const noexcept;                   // move-only
};

class Value {
public:
    Kind kind() const noexcept;
    bool as_bool() const;
    std::string_view as_string() const;
    const bigint::BigInt& as_integer() const;
    std::string_view integer_text() const;
    Real as_real() const;                          // value() and text()
    Array as_array() const;                        // forward range of Value; size()
    Object as_object() const;                      // forward range of Member; size(), find(key)
};
```

## Implementation-defined choices

| Input | Outcome |
| --- | --- |
| Integer beyond 64 bits | Accepted as an exact `BigInt` |
| Real that overflows a double | Refused, `real_out_of_range` |
| Real that underflows a double | Accepted as zero of its sign, text kept |
| Lone or mismatched `\u` surrogate | Refused |
| Invalid UTF-8 anywhere | Refused |
| UTF-8 byte order mark | Refused |
| UTF-16 or UTF-32 text | Refused (not UTF-8) |
| Duplicate keys | Refused, although JSONTestSuite files them as must-accept |
| Nesting | Refused beyond the configured limit (default 1024) |

## Out of scope

- Writing or serializing JSON.
- Streaming or incremental parsing, and JSON Lines.
- Comments, trailing commas, or any other extension.
- An index for key lookup: `find` is linear in the object's members.

## Open decisions

None.
