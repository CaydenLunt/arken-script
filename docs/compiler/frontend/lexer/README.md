# Lexer byte-access, whitespace and character-token helpers

`lexer_next_token(struct lexer *, struct token *)` skips ASCII whitespace and
emits one `TOKEN_CHARACTER` per remaining byte, returning 0. The token contains
`type`, `span`, and `unsigned char value`; embedded zero and high-bit bytes are
retained. This is byte emission, not identifier, integer, string or punctuation
recognition and not a character-literal grammar.

The [shared source contract](../common/README.md) defines source identity,
ownership, lifetimes, and inclusive-start/exclusive-end spans. The lexer retains
borrowed `source`, `length`, caller-assigned `source_id`, and a `source_position`
cursor. Each token stores the ID and both endpoints without a redundant pointer,
length or separate coordinates. Initialize the cursor to `{0, 1, 1}`.
LF increments line and resets column to 1; all other bytes increment column.
Coordinates are byte-based, not Unicode/display columns. Source encoding remains
subject to RFC 0002; this contract preserves the existing tracking convention.

EOF returns `EOF`, initializes `TOKEN_EOF` with value zero, and has equal span
endpoints at source length after trailing whitespace. Repeated EOF calls produce
the same token. Offset beyond length returns `LEXER_OUT_OF_BOUNDS`. Validation
checks null lexer, null source, then null token before bounds. Coordinate overflow
also returns `LEXER_OUT_OF_BOUNDS`; errors preserve both objects, including
all span fields and identity after tentative whitespace consumption.

The private advancement helper delegates byte consumption to `lexer_advance`.
The public byte helpers still use offsets only. Full source spans implement
AS-VIS-001 for currently emitted byte/EOF tokens; compiler-driver diagnostics
under AS-CMP-009 remain deferred. See the shared guide for API migration details.

The lexer module currently implements six public helpers in
[`lexer.c`](../../../../compiler/frontend/lexer/lexer.c), declared by
[`lexer.h`](../../../../compiler/frontend/lexer/lexer.h):

```c
int lexer_peek(const char *source, size_t length, size_t position);
int lexer_advance(const char *source, size_t length, size_t *position);
int lexer_peek_n_ahead(const char *source, size_t length, size_t position, size_t n);
int lexer_match(const char *source, size_t length, size_t *position, unsigned char expected);
bool lexer_is_whitespace(int character);
int lexer_skip_whitespace(const char *source, size_t length, size_t *position);
```

The header includes `<stddef.h>` for `size_t`, `<stdbool.h>` for `bool`, and has an include guard. Callers
comparing the result with `EOF` also include `<stdio.h>`. Compile and link
`lexer.c` with the caller; include its header, not the implementation file.

## Current behavior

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

The helpers cannot check whether a supplied non-null pointer and length describe
a real allocation. They perform no allocation, token classification, Unicode
decoding, file loading, or line/column tracking. Each buffer helper
distinguishes null source from end of input; there is no separate diagnostic object.

The existing validator uses an independent scanner. Connecting it to this module
has not been implemented. RFC 0002 is planned, so these helpers do not settle
Arken's lexical grammar or source-encoding policy.

The [VS Code extension](../../../../tools/vscode/README.md) uses an independent,
provisional TextMate grammar. It does not consume these C helpers, compiler tokens
or source spans. Editor highlighting is not evidence that token emission or
RFC 0002 grammar implementation is complete.

## Verification and traceability

The shared-span integration passed all 134 C runs under MSVC on December 5,
2026, including 122 lexer scenarios (30 next-token scenarios). See the
[shared source guide](../common/README.md#verification-and-traceability) for
current acceptance evidence; older results below describe earlier revisions.

The original [92 byte-helper scenarios](../../../../tests/lexer/README.md) are table-driven:
nine peek, 14 advance, 15 match, 17 lookahead and 37 whitespace-skipping rows. The shared runner discovers
and reports each row separately, grouped by file and function. Checks cover
byte results, match/mismatch, offset changes, EOF and error precedence, null
arguments, embedded zero, unsigned bytes, bounds and overflow-sized offsets.
Sequence rows verify successive reads/matches and repeated EOF calls.
Whitespace cases cover all six recognized bytes, mixed and trailing whitespace,
length limits, nonzero offsets, adjacent control bytes and unsigned bytes.
The classifier is exercised through skipping; there is no separate direct
classifier test group. On December 4, 2026, MSVC passed all 92 lexer scenarios
and all 104 C runs. The expanded suite has not been verified locally with GCC.
The December 2, 2026 MSVC and WSL/GCC 13.3.0 runs passed all 55 lexer scenarios
and all 67 C runs. Clang was not run. Large valid multi-gigabyte offsets have not
been runtime-tested. Tests use private tables and include the production header
directly; no separate test header is needed.

| Draft requirement | Status and evidence | Dependency / milestone |
|---|---|---|
| AS-CMP-002 | Byte-access groundwork only; inspection and unit tests do not establish complete lexical analysis | RFC 0002 / minimal compiler, milestone 2 |
| AS-CMP-009 | Shared source IDs and coordinates available; diagnostic rendering remains deferred to the driver | RFC 0005 / milestone 2 |
| AS-VIS-001 | Caller-assigned source ID and stored start/end positions for every emitted byte/EOF token; exact span and identity fixtures pass | AS-CMP-002 / milestone 2 |
| AS-VER-003 | 92 individually reported scenarios passed under MSVC on December 4, 2026; earlier 55 passed under MSVC and WSL/GCC on December 2 | Shared C test runner / milestone 2 |

These are implementation observations against the draft RFC, not new normative
requirements or conformance approval. See the [test guide](../../../../tests/README.md)
for the verified command, aggregate results, and platform limitations.
