# Lexer byte-peek helper

The lexer module currently implements one helper in
[`lexer.c`](../../../../compiler/frontend/lexer/lexer.c), declared by
[`lexer.h`](../../../../compiler/frontend/lexer/lexer.h):

```c
int lexer_peek(const char *source, size_t length, size_t position);
```

The header includes `<stddef.h>` for `size_t` and has an include guard. Callers
comparing the result with `EOF` also include `<stdio.h>`. Compile and link
`lexer.c` with the caller; include its header, not the implementation file.

## Current behavior

- `source` points to caller-owned source bytes. For a non-null source, the caller
  supplies a valid readable buffer of at least `length` bytes.
- `length` is the byte count, not a length computed by the helper. A trailing
  string terminator is normally excluded. No null terminator is required.
- `position` is a zero-based byte offset. The helper does not advance it or modify
  the source.
- A null source or `position >= length` returns `EOF` without reading the buffer.
- Otherwise the helper returns `(unsigned char)source[position]` as an `int`.
  In the tested environment, byte `0xFF` returns 255 rather than EOF. An embedded
  zero byte is returned as zero; it does not terminate the buffer.

The helper cannot check whether a supplied non-null pointer and length describe
a real allocation. It performs no allocation, token classification, Unicode
decoding, file loading, or line/column tracking. Null source and end of input
share the same return value; there is no separate diagnostic object.

The existing validator uses an independent scanner. Connecting it to this module
has not been implemented. RFC 0002 is planned, so this helper does not settle
Arken's lexical grammar or source-encoding policy.

## Verification and traceability

The [seven lexer tests](../../../../tests/lexer/README.md) check valid and final
bytes, exact end, an extreme out-of-range position, empty input, null input, and
unsigned-byte conversion. The shared runner lists and counts each case separately.
Embedded-zero behavior follows from source inspection but has no dedicated test.

| Draft requirement | Status and evidence | Dependency / milestone |
|---|---|---|
| AS-CMP-002 | Byte-access groundwork only; inspection and unit tests do not establish complete lexical analysis | RFC 0002 / minimal compiler, milestone 2 |
| AS-CMP-009 | No diagnostics or source line/column tracking in this helper | Source-position design / milestone 2 |
| AS-VIS-001 | No emitted tokens or source spans yet | Token and span design in RFC 0002 / milestone 2 |
| AS-VER-003 | Seven automated unit cases implemented and passing under MSVC | Shared C test runner / milestone 2 |

These are implementation observations against the draft RFC, not new normative
requirements or conformance approval. See the [test guide](../../../../tests/README.md)
for the verified command, aggregate results, and platform limitations.
