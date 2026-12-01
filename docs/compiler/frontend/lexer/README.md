# Lexer byte-access helpers

The lexer module currently implements two helpers in
[`lexer.c`](../../../../compiler/frontend/lexer/lexer.c), declared by
[`lexer.h`](../../../../compiler/frontend/lexer/lexer.h):

```c
int lexer_peek(const char *source, size_t length, size_t position);
int lexer_advance(const char *source, size_t length, size_t *position);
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
- `lexer_peek` returns `EOF` for a null source or `position >= length` without reading the buffer.
- Otherwise `lexer_peek` returns `(unsigned char)source[position]` as an `int`.
  In the tested environment, byte `0xFF` returns 255 rather than EOF. An embedded
  zero byte is returned as zero; it does not terminate the buffer.

- `lexer_advance` takes a pointer to the caller's offset. A non-null `position`
  must point to a valid writable `size_t`. It returns the byte at the original
  offset and increments that offset by one.
- A null source, null position pointer, or `*position >= length` makes
  `lexer_advance` return `EOF` without changing the caller's offset.
- Both helpers treat embedded zero as a byte, not as the end of input.

The helpers cannot check whether a supplied non-null pointer and length describe
a real allocation. They perform no allocation, token classification, Unicode
decoding, file loading, or line/column tracking. Null source and end of input
share the same return value; there is no separate diagnostic object.

The existing validator uses an independent scanner. Connecting it to this module
has not been implemented. RFC 0002 is planned, so these helpers do not settle
Arken's lexical grammar or source-encoding policy.

The [VS Code extension](../../../../tools/vscode/README.md) uses an independent,
provisional TextMate grammar. It does not consume these C helpers, compiler tokens
or source spans. Editor highlighting is not evidence that token emission or
RFC 0002 grammar implementation is complete.

## Verification and traceability

The [14 lexer tests](../../../../tests/lexer/README.md) include seven peek cases
and seven advance cases. Peek tests cover valid and final bytes, exact end, an
extreme out-of-range position, empty input, null input, and unsigned-byte conversion.
Advance tests cover valid and final bytes, exact end, null pointers, and successive
reads. The case named `advance_out_of_bounds` currently duplicates the exact-end
case; it does not exercise an offset greater than length.

The shared runner lists and counts each case separately, grouped by file and
function. Embedded-zero behavior has no dedicated test. Advance tests also do
not yet cover empty input, unsigned bytes, offsets greater than length, or repeated
calls after EOF. Implementation inspection alone is not test evidence for these cases.

| Draft requirement | Status and evidence | Dependency / milestone |
|---|---|---|
| AS-CMP-002 | Byte-access groundwork only; inspection and unit tests do not establish complete lexical analysis | RFC 0002 / minimal compiler, milestone 2 |
| AS-CMP-009 | No diagnostics or source line/column tracking in these helpers | Source-position design / milestone 2 |
| AS-VIS-001 | No emitted tokens or source spans yet | Token and span design in RFC 0002 / milestone 2 |
| AS-VER-003 | 14 automated unit cases implemented and passing under MSVC | Shared C test runner / milestone 2 |

These are implementation observations against the draft RFC, not new normative
requirements or conformance approval. See the [test guide](../../../../tests/README.md)
for the verified command, aggregate results, and platform limitations.
