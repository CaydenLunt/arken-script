# Lexer: classified tokens and raw byte helpers

The lexer implements identifiers, all active and inactive reserved keywords,
decimal integers/floats, quoted strings/characters, operators/punctuation,
whitespace and comments from approved [RFC 0002](../../../rfc/ARK-RFC-0002.md).
The parser uses strict `lexer_next_token`. Both experimental validators use
the same implementation via `lexer_next_in_mode`. Their compatibility modes
share trivia, identifier, keyword, punctuation and span handling. They consume
digits and unsupported bytes as individual unknown tokens, reject raw NUL,
and tolerate other arbitrary bytes in comments. Only delimiter mode scans
opaque quoted text. These modes cannot establish RFC lexical conformance.

Raw byte helpers expose 0x00 and 0xFF as bytes distinct from EOF.
`lexer_next_token` rejects both as `LEXER_ERROR_INVALID_BYTE` even in
comments and escapes. The permitted literal escape `\0` decodes to zero.

## Host portability

The C lexer requires 8-bit bytes (`CHAR_BIT == 8`). Converting a source byte
through `unsigned char` gives an `int` result in 0–255, even on hosts with
signed `char`. Raw byte access preserves NUL and 0xFF so the strict scanner
can diagnose them under AS-LEX-002 and AS-LEX-001 respectively.

C guarantees a negative `EOF`, but its value can differ from `-1`. Keep
results in `int` and compare with `EOF` from `<stdio.h>`. The C11 static
assertions in `lexer.c` reject other byte widths and any collision between
`EOF` and `LEXER_INVALID_SOURCE` (-2), `LEXER_OUT_OF_BOUNDS` (-3),
`LEXER_INVALID_ARGUMENT` (-4), `LEXER_LEXICAL_ERROR` (-5) or the legacy
`LEXER_UNSUPPORTED` (-6). Other negative values of `EOF` are supported.

## Stateful token API

```c
struct lexer lexer = {source, length, source_id, {0, 1, 1}};
struct token token;
struct lexer_diagnostic diagnostic;
int status = lexer_next_token(&lexer, &token, &diagnostic);
```

The third argument is new; callers that do not need diagnostic details pass
`NULL`. The [driver](../../../../README.md#check-source-files) handles filename resolution and rendering.

| Result | Meaning and outputs |
|---|---|
| 0 | One classified token; lexer cursor advances |
| EOF | TOKEN_EOF with an empty span at length after trivia |
| LEXER_LEXICAL_ERROR | Diagnostic kind and exact offending span; lexer/token unchanged |
| LEXER_INVALID_ARGUMENT | Null lexer/token or zero line/column |
| LEXER_INVALID_SOURCE | Null source |
| LEXER_OUT_OF_BOUNDS | Offset beyond length or coordinate overflow |

Diagnostic output is optional and changes only for LEXICAL_ERROR.
Other returns preserve it. Check the status before reading a diagnostic. Stop on
failure: unchanged cursor state means retrying repeats the same error. Argument
precedence is null lexer, null source, null token, offset bounds, then coordinates.
All non-null pointers must be valid and outputs must not alias source or one another.

Token kinds distinguish each keyword and operator; class/import have separate
inactive-reservation kinds. Quoted literals emit TOKEN_STRING or TOKEN_CHARACTER;
TOKEN_UNKNOWN is not emitted on success.
`token.value` is the first spelling byte (zero for EOF), not a parsed numeric
or decoded literal value. Retrieve the complete spelling from its source span.
No numeric range checking or runtime type inference occurs here.

The [shared source contract](../common/README.md) defines borrowed source buffers,
caller-assigned IDs and half-open endpoints. LF increments line and resets column
to one; all other bytes increment column once. Token spans exclude trivia.
Repeated EOF is stable. Stateful scanning uses a working copy; even a failure
after multiple comments or partial token scanning preserves caller state.

Source validation rejects non-ASCII and prohibited controls in every lexical context.
It is incremental, not a global pre-scan. Invalid bytes after a completed token
are diagnosed on the next call. Error precedence follows the first encountered
failure: an invalid byte where exponent digits are required is a byte error;
a malformed identifier suffix is reported before a later invalid byte.
Quoted literals use a shared scanner and `lexer_decode_escape(int)`. The decoder
returns the decoded ASCII byte, including zero, or LEXER_LEXICAL_ERROR for any
integer outside the seven approved escape spellings. It performs no allocation.
Consumers can use it on escape bytes in a validated token's source spelling;
tokens themselves retain the existing first-spelling-byte value contract.

Literal diagnostics distinguish unknown escapes (backslash plus following byte),
dangling escapes (backslash at EOF), prohibited literal controls (one byte),
unterminated literals (opener to EOF or before raw CR/LF), and invalid character
length (entire closed literal). Invalid source bytes take precedence at the same
byte. Decoded NUL is data, and escaped quotes, comments and operators are never
rescanned. Character counts saturate at two, avoiding counter overflow on long
literals. LEXER_UNSUPPORTED and LEXER_ERROR_UNSUPPORTED_LITERAL are retained as
legacy constants but are no longer emitted.

## Internal helpers

These functions are private implementation details, exercised through the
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
| lexer_scan_literal | Shared string/character validation, escape decoding and exact failure spans |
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
  On supported hosts, byte `0xFF` returns 255. An embedded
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

The December 11, 2026 implementation has 266 discoverable lexer scenarios:
92 unchanged raw-helper scenarios and 174 token/decoder scenarios. The old
byte-emitter expectations were deliberately migrated: identifiers consume their
complete spelling, and embedded NUL/non-ASCII now fail at the language layer.
Historical December 5 results (122 lexer scenarios, 134 C runs) apply to the old
byte emitter, not this implementation. See the [lexer test guide](../../../../tests/lexer/README.md).

### Lexical compliance matrix

Baseline: RFC 0002 v1.0.0, sections 2, 5 and 6.1. Implementation symbols below
refer to [lexer.c](../../../../compiler/frontend/lexer/lexer.c) and its public
contract in [lexer.h](../../../../compiler/frontend/lexer/lexer.h). Test names
refer to [test_lexer.c](../../../../tests/lexer/test_lexer.c); named checks and
fixture groups are discoverable through `--list`. Dependencies and milestone 2
remain as specified in RFC 0002 section 5; this matrix does not redefine them.

Evidence E1: December 11, 2026, `CC=cl bash tests/run-tests.sh`, MSVC C11
`/W4 /WX /TC`: 278 passed, 0 failed, including 266 lexer scenarios.
Evidence E2: the same 266 lexer scenarios passed with MSVC AddressSanitizer,
`/fsanitize=address /Zi /link /INCREMENTAL:NO`, with no reported findings.
See the [verification record](../../../../tests/lexer/README.md#verification-record-and-limits)
for retained artifact locations. These are executed results from this change,
not fresh test executions during the acceptance documentation update.

| Requirement | Implementation | Verification / acceptance evidence | Status and limits |
|---|---|---|---|
| AS-LEX-001 | `lexer_is_valid_source_byte`, comment/literal scanners, `lexer_next_token` | E1/E2: `invalid_byte_matrix`, `literal_bytes`, BOM failures; every high-bit byte rejected in code, comments and raw/escaped literals | Locally verified |
| AS-LEX-002 | Same validation paths | E1/E2: same byte matrices, embedded-NUL cases; excluded controls rejected without early EOF | Locally verified |
| AS-LEX-003 | `lexer_is_whitespace`, `lexer_skip_trivia`, `lexer_advance_state` | E1/E2: whitespace helper cases, CRLF, standalone CR, newline and final EOF fixtures | Locally verified |
| AS-LEX-004 | `lexer_scan_identifier`, `lexer_classify_keyword` | E1/E2: keyword/reserved/identifier fixtures; 24 active and two inactive keywords, complete names and case sensitivity | Lexical classification locally verified; parser rejection of inactive keywords pending |
| AS-LEX-005 | `lexer_skip_comments`, `lexer_skip_trivia` | E1/E2: comment fixtures; first closer, non-nesting, LF/EOF termination, boundaries and unclosed-comment spans | Locally verified; parser integration pending |
| AS-LEX-006 | `lexer_scan_operator_or_punctuation`, trivia and literal scanners | E1/E2: operator/punctuation inventory, `operators_longest_match`, comment boundaries, increment/decrement failures, `literal_sequences` | Locally verified; arrow rejection in parsing belongs to AS-GRM-003 |
| AS-LEX-007 | `lexer_scan_number` | E1/E2: integer/float fixtures, `dot_boundaries`, malformed-number failures; exact token and diagnostic spans | Locally verified; numeric value/type semantics outside scope |
| AS-LEX-008 | `lexer_decode_escape`, `lexer_scan_literal` | E1/E2: `escape_decoder`, `literal_bytes`, `literal_sequences`, `long_literals`, literal failure fixtures; exact mappings, cardinality, controls, EOF and precedence | Locally verified; runtime string representation outside scope |
| AS-LEX-009 | `lexer_next_token`, `lexer_advance_state`, shared source spans | E1/E2: token sequences, `source_identity`, `multiline_span`, literal spans, stable EOF and rollback | Locally verified; also supplies AS-VIS-001 metadata |
| AS-LEX-010 | `lexer_report_error`, `lexer_byte_error`, scanner error paths | E1/E2: failure table checks exact kind, both endpoints and IDs 7/UINT32_MAX; `literal_bytes`, `diagnostic_preservation` | Lexical diagnostics and [driver rendering](../../../../tests/README.md#driver-verification) tested. Syntax integration pending |
| AS-LEX-011 | Bounded byte helpers, checked coordinate increments, iterative scanners | Inspection/analysis below; E1/E2: `bounded_inputs`, `scanner_overflow`, `long_literals`, helper bounds tests | Bounded local evidence; no safety proof, multi-gigabyte allocation test or cross-platform verification |

Bounds/progress inspection: each literal loop consumes a byte or escape pair,
returns a token, or terminates with an error. All reads use length-checked helpers;
coordinate increments are checked, and decoding performs no allocation or rescan.
Exact-allocation truncated prefixes, random buffers and long literals exercise
these paths. See the test guides for executed results and instrumentation limits.

No parser, runtime, native-code or full RFC-conformance claim follows from these
lexer tests. Requirement text and language semantics are unchanged.

### Owner acceptance and completion checklist

**Accepted by:** Cayden Lunt, project owner.

**Date:** December 11, 2026.

**Authorization:** Owner requested recording acceptance and completing the
pre-commit documentation in the implementation conversation.

Accepted: RFC 0002 v1.0.0 lexer implementation within the lexical scope and
verification limits in the matrix above. Local MSVC and AddressSanitizer
verification passed. Parser conformance, driver diagnostic rendering and
cross-platform verification remain outside this acceptance. This records
implementation acceptance, not a normative RFC revision or full-language
conformance certification. RFC 0002's approval-time status table remains historical.

- [x] Implement a shared escape sequence decoder: `lexer_decode_escape`.
- [x] Implement string literal scanning: `lexer_scan_literal`, TOKEN_STRING.
- [x] Implement character literal scanning: `lexer_scan_literal`, TOKEN_CHARACTER.
- [x] Handle malformed literals and precise diagnostic spans: literal error paths and failure fixtures.
- [x] Add tests covering AS-LEX-008: decoder, byte matrix, sequence, length and failure tests mapped above.
- [x] Verify the completed lexer against RFC 0002: lexical review and E1/E2, subject to the recorded limits.

Pre-commit review inspected the source/header/test diff for the fixed escape set,
diagnostic precedence, borrowed token storage, rollback, bounded progress and
counter/coordinate overflow. No consequential language changes were identified.
This checklist is the repository completion record; it does not claim that an
external issue was updated or closed. The commit containing this record identifies
the accepted source, tests and documentation together; later changes require
appropriate review and verification.
