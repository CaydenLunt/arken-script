# Lexer: classified tokens and raw byte helpers

The lexer implements identifiers, all active and inactive reserved keywords,
decimal integers/floats, operators/punctuation, whitespace and comments from
approved [RFC 0002](../../../rfc/ARK-RFC-0002.md). It remains a partial tokenizer:
quoted strings and character literals are not implemented. The validator still
uses its independent experimental scanner; no parser integration is claimed.

## Stateful token API

```c
struct lexer lexer = {source, length, source_id, {0, 1, 1}};
struct token token;
struct lexer_diagnostic diagnostic;
int status = lexer_next_token(&lexer, &token, &diagnostic);
```

The third argument is new; callers that do not need diagnostic details pass
`NULL`. No driver, filename registry or diagnostic renderer is introduced.

| Result | Meaning and outputs |
|---|---|
| 0 | One classified token; lexer cursor advances |
| EOF | TOKEN_EOF with an empty span at length after trivia |
| LEXER_LEXICAL_ERROR | Diagnostic kind and exact offending span; lexer/token unchanged |
| LEXER_UNSUPPORTED | Opening quote encountered; diagnostic marks unsupported literal scanning, not invalid language syntax |
| LEXER_INVALID_ARGUMENT | Null lexer/token or zero line/column |
| LEXER_INVALID_SOURCE | Null source |
| LEXER_OUT_OF_BOUNDS | Offset beyond length or coordinate overflow |

Diagnostic output is optional and changes only for LEXICAL_ERROR or UNSUPPORTED.
Other returns preserve it. Check the status before reading a diagnostic. Stop on
failure: unchanged cursor state means retrying repeats the same error. Argument
precedence is null lexer, null source, null token, offset bounds, then coordinates.
All non-null pointers must be valid and outputs must not alias source or one another.

Token kinds distinguish each keyword and operator; class/import have separate
inactive-reservation kinds. TOKEN_STRING and TOKEN_CHARACTER remain reserved
for future literal scanning, and TOKEN_UNKNOWN is not emitted on success.
`token.value` is the first spelling byte (zero for EOF), not a parsed numeric
or decoded literal value. Retrieve the complete spelling from its source span.
No numeric range checking or runtime type inference occurs here.

The [shared source contract](../common/README.md) defines borrowed source buffers,
caller-assigned IDs and half-open endpoints. LF increments line and resets column
to one; all other bytes increment column once. Token spans exclude trivia.
Repeated EOF is stable. Stateful scanning uses a working copy; even a failure
after multiple comments or partial token scanning preserves caller state.

Source validation rejects non-ASCII and prohibited controls in code and comments.
It is incremental, not a global pre-scan. Invalid bytes after a completed token
are diagnosed on the next call. Error precedence follows the first encountered
failure: an invalid byte where exponent digits are required is a byte error;
a malformed identifier suffix is reported before a later invalid byte.
Quoted-literal validation is still deferred, including invalid bytes inside it.

## Internal helpers

These ten functions are private implementation details, exercised through the
public token API; they do not expand the raw byte-helper API.

| Helper | Responsibility |
|---|---|
| lexer_is_valid_source_byte | ASCII/source-control classification |
| lexer_report_error | Store kind, identity and exact endpoints |
| lexer_skip_comments | Consume one line/block comment, or leave a non-opener untouched |
| lexer_skip_trivia | Repeat whitespace and comment handling |
| lexer_is_identifier_start | ASCII letter or underscore |
| lexer_is_identifier_continue | Start characters plus decimal digits |
| lexer_classify_keyword | Match complete, case-sensitive spellings |
| lexer_scan_identifier | Consume and classify one complete name |
| lexer_scan_number | Decimal/fraction/exponent scanning and malformed-number spans |
| lexer_scan_operator_or_punctuation | Approved longest match and adjacent-sign rejection |

Internal support functions handle bounded lookahead, coordinate advancement,
digit runs and one-byte diagnostics. No allocation or new dependency is needed.

## Raw byte-helper behavior

- `source` points to caller-owned source bytes. For a non-null source, the caller
  supplies a valid readable buffer of at least `length` bytes.
- `length` is the byte count, not a length computed by the helper. A trailing
  string terminator is normally excluded. No null terminator is required.
- For `lexer_peek`, `position` is a zero-based byte offset. It does not advance it or modify
  the source.
- `lexer_peek` returns `LEXER_INVALID_SOURCE` for a null source or `EOF` for
  `position >= length` without reading the buffer.
- Otherwise `lexer_peek` returns `(unsigned char)source[position]` as an `int`.
  In the tested environment, byte `0xFF` returns 255 rather than EOF. An embedded
  zero byte is returned as zero; it does not terminate the buffer.

- `lexer_advance` takes a pointer to the caller's offset. A non-null `position`
  must point to a valid writable `size_t`. It returns the byte at the original
  offset and increments that offset by one.
- A null source returns `LEXER_INVALID_SOURCE`; a null position pointer returns
  `LEXER_INVALID_ARGUMENT`. A position at or beyond the end makes
  `lexer_advance` return `EOF`. Every error and EOF leaves the caller's offset unchanged.
- `lexer_peek_n_ahead` reads the byte at `position + n`; zero distance reads
  the current byte. It checks for a null source, then the current position,
  then the lookahead distance, using the return values below.
  It checks bounds before addition to avoid overflow and
  uses `size_t` throughout. It has no output pointer and changes no caller state.
- All buffer helpers treat embedded zero as a byte, not as the end of input.
- `lexer_is_whitespace` returns true only for ASCII space (`0x20`) and the
  bytes `0x09` through `0x0D` (tab, LF, vertical tab, form feed and CR).
  Other integers, including EOF, zero and `0xA0`, return false. It does not
  consult the locale or decode Unicode.
- `lexer_skip_whitespace` validates source and position, then advances over
  consecutive whitespace bytes within `length`. It returns the first remaining
  unsigned byte without consuming it, or EOF if it reaches the end. A non-null
  position must point to a valid writable `size_t`. Null-argument errors leave
  state unchanged. An initial offset at or beyond the end is unchanged; skipping
  trailing whitespace can advance the offset to `length` while returning EOF.

Peek, advance, lookahead and whitespace skipping share this return convention:

| Return value | Meaning |
|---|---|
| 0–255 | Valid unsigned byte |
| `EOF` | Current position is at or beyond `length` |
| `LEXER_INVALID_SOURCE` (`-2`) | Source pointer is null |
| `LEXER_OUT_OF_BOUNDS` (`-3`) | In `lexer_peek_n_ahead`, current position is valid, but `n >= length - position` |
| `LEXER_INVALID_ARGUMENT` (`-4`) | Null position pointer in `lexer_advance`, `lexer_match` or `lexer_skip_whitespace` |


`lexer_match` returns 1 and advances once when the current byte equals `expected`;
it returns 0 without advancing on mismatch. It returns `EOF` at or beyond the
end, `LEXER_INVALID_SOURCE` for null source, and `LEXER_INVALID_ARGUMENT` for a
null position pointer, leaving the offset unchanged on EOF or error. Callers
should compare with 1 explicitly because negative statuses are also nonzero.

The error constants are defined in `lexer.h`; callers should use their names.
For match, a non-null position must point to a valid writable `size_t`, just
as for advance.

A null source takes precedence over a null position pointer (advance, match or skip),
which takes precedence over EOF, which takes precedence over invalid
lookahead. Non-null invalid pointers cannot be detected by these helpers.

`lexer_peek` delegates to zero-distance lookahead. `lexer_advance` checks its
pointers, calls `lexer_peek`, and increments only after a nonnegative byte result.
The lookahead helper owns the shared buffer checks and byte read.
The private `static inline lexer_validate_arguments` helper shares source-first
null checks between advance, match and whitespace skipping. It returns zero on
valid pointers or the applicable negative error; it does not check bounds.
`lexer_match` propagates negative peek results directly, without an error map.

The raw helpers cannot check whether a supplied non-null pointer and length describe
a real allocation. They perform no allocation, token classification, Unicode
decoding, file loading, or line/column tracking. Each buffer helper
distinguishes null source from end of input; there is no separate diagnostic object.

The [VS Code extension](../../../../tools/vscode/README.md) remains independent.
Editor highlighting does not establish frontend conformance.

## Verification and traceability

The December 10, 2026 implementation has 246 discoverable lexer scenarios:
92 unchanged raw-helper scenarios and 154 classified-token scenarios. The old
byte-emitter expectations were deliberately migrated: identifiers consume their
complete spelling, and embedded NUL/non-ASCII now fail at the language layer.
Historical December 5 results (122 lexer scenarios, 134 C runs) apply to the old
byte emitter, not this implementation. See the [lexer test guide](../../../../tests/lexer/README.md).

| Requirement | Implemented scope and verification | Remaining work |
|---|---|---|
| AS-LEX-001/002 | Exhaustive invalid-byte matrix in code and both comment forms | Quoted-literal contexts |
| AS-LEX-003/005 | Whitespace, LF/CRLF, line EOF, non-nesting blocks, trivia boundaries and unterminated-comment spans | Full parser integration |
| AS-LEX-004 | All 24 active keywords, two inactive reservations, complete names and case sensitivity | Parser rejection of inactive keywords |
| AS-LEX-006 | Entire operator inventory, longest match, forbidden adjacent signs and comment boundaries | Literal contexts |
| AS-LEX-007 | Decimal/fraction/exponent fixtures, malformed suffixes and dot boundaries | Numeric semantics belong to RFC 0003 |
| AS-LEX-009/010; AS-VIS-001 | Exact token/error endpoints, IDs, multiline trivia, EOF, rollback | Literal spans; driver filename rendering under AS-CMP-009 |
| AS-LEX-011 | Bounded lookahead/progress review, exact-length truncation and randomized inputs under MSVC AddressSanitizer | Not a proof; other platforms and large allocations unverified |
| AS-LEX-008 | Explicit unsupported-literal result | Entire quoted-literal scanner |

No parser, runtime, native-code or full RFC-conformance claim follows from these
lexer tests. Requirement text and language semantics are unchanged.
