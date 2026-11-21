# gyldan-json design

Status: 22 November 2026. Implementation design for
[REQUIREMENTS.md](REQUIREMENTS.md). Validation is recorded in
[VALIDATION.md](VALIDATION.md).

## Responsibility and scope

This repository owns strict parsing of complete JSON text into an owned,
read-only document and the views that read it. It does not write JSON. Exact
integers belong to gyldan-bigint; the shared error and typed numbers belong to
gyldan-base.

## Modules

| Header | Contents |
| --- | --- |
| `json.h` | Includes the public headers. |
| `document.h` | `BasicDocument`, `BasicValue`, `BasicArray`, `BasicObject`, `BasicMember`, `Real`, and the aliases `Document`, `Value`, `Array`, `Object`, `Member`. |
| `errors.h` | `SyntaxFault`, `describe`, `damage_of`, `TextPosition`, `ParseError`, `KindMismatch`. |
| `kind.h` | `Kind` and `name_of`. |
| `numbers.h` | The typed numbers `LineNumber`, `ColumnNumber`, `NestingDepth`, `ElementCount`, `MemberCount`. |
| `options.h` | `ParseOptions`. |
| `detail/storage.h` | The storage binding (`StorageTraits`, `StandardTraits`), the tape entry and the number tables. |
| `detail/utf8.h` | The byte-class and transition tables, and the validation pass. |
| `detail/grammar.h` | Named grammar characters and offset-to-line/column. |
| `detail/parser.h` | The iterative parser. |

## Representation

Borrowed from simdjson's tape, but scalar and portable. A `Storage` holds:

- `tape`: one `TapeEntry` per value and per object key, in text order. An
  entry is a private `Entry` tag and two `size_t` fields. A string entry's
  fields are its offset and length in the buffer. A number entry's first field
  indexes its table. A container entry's fields are the index just past its
  last descendant and its element or member count. True and false are
  separate tags, so no field holds a truth value as a number.
- `strings`: one buffer holding every decoded string and key, and the literal
  text of every number.
- `integers`: `BigInt` and the span of its literal text.
- `reals`: the `double` and the span of its literal text.

An object's members are a key string entry followed by the value's entries.
The next sibling of entry `i` is `tape[i].first` for a container, otherwise
`i + 1`, so iteration skips nested containers in one step.

A `Document` owns its `Storage` through a `std::unique_ptr`, so it is the
size of one pointer, a move is a pointer transfer, and views (a storage
pointer and a tape index) stay valid across moves. A document is move-only.

Every container is a template over a traits class naming the allocator
(coding standards rules 3 and 5). `StandardTraits` uses `std::allocator`; the
allocation test uses gyldan-testing's `ControlledAllocator` to fail each
allocation in turn.

## Parsing

1. **UTF-8.** `find_invalid_utf8` runs over the whole text first. Each byte is
   given one of 13 classes by a 256-entry table. An 8-state by 13-class
   transition table gives the next state or the fault: invalid byte,
   overlong, surrogate, above maximum or truncated. The reported offset is
   the start of the faulty sequence. Both tables are built at compile time.
   Because this pass is first, a UTF-8 fault is reported before any
   structural fault elsewhere in the text.
2. **Structure.** A loop with three steps (value, first in container, after
   element) and an explicit stack of open containers replaces recursion.
   Opening a container beyond `max_depth` is refused at its bracket. Closing
   one fills in its extent and count.
3. **Strings.** Runs of plain bytes are appended in one step. UTF-8 was
   already validated, so only `"`, `\` and bytes below U+0020 stop a run.
   Escapes are decoded; a high surrogate requires a following `\u` low
   surrogate.
4. **Numbers.** The grammar is checked by hand. The literal text is appended
   to the buffer. An integer goes to `BigInt::parse`. A real goes to
   `std::from_chars` with `chars_format::general`. On `result_out_of_range`,
   the literal's decimal magnitude (the position of its first nonzero digit
   plus its exponent, saturated) separates underflow, which becomes signed
   zero, from overflow, which is refused.
5. **Duplicate keys.** Each open object's keys are recorded, as buffer span
   and source offset, on one shared key list. When the object closes, its
   keys are sorted by decoded text, then source offset, and the earliest
   repeating key in the text is reported. Sorting keeps hostile objects at
   O(n log n). A consequence is that a duplicate is reported when its object
   closes, after any other fault inside that object.

Line and column are computed only when an error is raised, by scanning the
text up to the offset. The parse itself keeps no line count.

## Errors

`ParseError` derives from `gyldan::base::Damaged`. Its `reason()` is the
shared `Damage`, and `fault()` gives the JSON reason:

| Fault | Damage |
| --- | --- |
| `unexpected_end` | `cut_short` |
| `trailing_content` | `trailing_bytes` |
| `expected_value` | `unknown_kind` |
| every other fault | `invalid_value` |

The message is the `Damage` description, the fault description and
`(byte N, line L, column C)`. Callers use `reason()`, `fault()` and
`position()`, never the message.

Reading a view as the wrong kind is a caller error, not damage. It throws
`KindMismatch`, a `std::logic_error`, naming the expected and actual kinds.

## Costs

- Parse: linear in the text, except number conversion and duplicate checking.
  `BigInt::parse` is quadratic in the digit count, so a hostile integer of
  millions of digits is slow. Duplicate checking is O(n log n) per object.
- Memory: 24 bytes per tape entry on 64-bit targets, the decoded string
  bytes, and one table entry per number. The parse stack holds one frame per
  open container.
- `Object::find` is linear in the object's members.

## Choices left open by the brief

- Overflowing reals are refused and underflowing reals are zero of their sign.
- The default nesting limit is 1024.
- Line feed ends a line; a column counts bytes from one.
- A UTF-8 byte order mark is refused.
- Integer literal text is retained as well as real text, so `-0` stays
  observable after it becomes a zero `BigInt`.
- Wrong-kind reads throw `KindMismatch` rather than returning an optional.
