# Lexer byte-access helpers

The lexer module currently implements four helpers in
[`lexer.c`](../../../../compiler/frontend/lexer/lexer.c), declared by
[`lexer.h`](../../../../compiler/frontend/lexer/lexer.h):

```c
int lexer_peek(const char *source, size_t length, size_t position);
int lexer_advance(const char *source, size_t length, size_t *position);
int lexer_peek_n_ahead(const char *source, size_t length, size_t position, size_t n);
int lexer_match(const char *source, size_t length, size_t *position, unsigned char expected);
```

The header includes `<stddef.h>` for `size_t` and has an include guard. Callers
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
- All four helpers treat embedded zero as a byte, not as the end of input.

Peek, advance and lookahead share this return convention:

| Return value | Meaning |
|---|---|
| 0–255 | Valid unsigned byte |
| `EOF` | Current position is at or beyond `length` |
| `LEXER_INVALID_SOURCE` (`-2`) | Source pointer is null |
| `LEXER_OUT_OF_BOUNDS` (`-3`) | In `lexer_peek_n_ahead`, current position is valid, but `n >= length - position` |
| `LEXER_INVALID_ARGUMENT` (`-4`) | Null position pointer in `lexer_advance` or `lexer_match` |


`lexer_match` returns 1 and advances once when the current byte equals `expected`;
it returns 0 without advancing on mismatch. It returns `EOF` at or beyond the
end, `LEXER_INVALID_SOURCE` for null source, and `LEXER_INVALID_ARGUMENT` for a
null position pointer, leaving the offset unchanged on EOF or error. Callers
should compare with 1 explicitly because negative statuses are also nonzero.

The error constants are defined in `lexer.h`; callers should use their names.
For match, a non-null position must point to a valid writable `size_t`, just
as for advance.

A null source takes precedence over a null position pointer (advance or match),
which takes precedence over EOF, which takes precedence over invalid
lookahead. Non-null invalid pointers cannot be detected by these helpers.

`lexer_peek` delegates to zero-distance lookahead. `lexer_advance` checks its
pointers, calls `lexer_peek`, and increments only after a nonnegative byte result.
The lookahead helper owns the shared buffer checks and byte read.

The helpers cannot check whether a supplied non-null pointer and length describe
a real allocation. They perform no allocation, token classification, Unicode
decoding, file loading, or line/column tracking. Each helper
distinguishes null source from end of input; there is no separate diagnostic object.

The existing validator uses an independent scanner. Connecting it to this module
has not been implemented. RFC 0002 is planned, so these helpers do not settle
Arken's lexical grammar or source-encoding policy.

The [VS Code extension](../../../../tools/vscode/README.md) uses an independent,
provisional TextMate grammar. It does not consume these C helpers, compiler tokens
or source spans. Editor highlighting is not evidence that token emission or
RFC 0002 grammar implementation is complete.

## Verification and traceability

The [55 lexer scenarios](../../../../tests/lexer/README.md) are table-driven:
nine peek, 14 advance, 15 match and 17 lookahead rows. The shared runner discovers
and reports each row separately, grouped by file and function. Checks cover
byte results, match/mismatch, offset changes, EOF and error precedence, null
arguments, embedded zero, unsigned bytes, bounds and overflow-sized offsets.
Sequence rows verify successive reads/matches and repeated EOF calls.
The December 2, 2026 MSVC and WSL/GCC 13.3.0 runs passed all 55 lexer scenarios
and all 67 C runs. Clang was not run. Large valid multi-gigabyte offsets have not
been runtime-tested. Tests use private tables and include the production header
directly; no separate test header is needed.

| Draft requirement | Status and evidence | Dependency / milestone |
|---|---|---|
| AS-CMP-002 | Byte-access groundwork only; inspection and unit tests do not establish complete lexical analysis | RFC 0002 / minimal compiler, milestone 2 |
| AS-CMP-009 | No diagnostics or source line/column tracking in these helpers | Source-position design / milestone 2 |
| AS-VIS-001 | No emitted tokens or source spans yet | Token and span design in RFC 0002 / milestone 2 |
| AS-VER-003 | 55 individually reported scenarios passing under MSVC and WSL/GCC on December 2, 2026 | Shared C test runner / milestone 2 |

These are implementation observations against the draft RFC, not new normative
requirements or conformance approval. See the [test guide](../../../../tests/README.md)
for the verified command, aggregate results, and platform limitations.
