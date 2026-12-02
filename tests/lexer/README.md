# Lexer byte-access tests

`test_lexer.c` tests all three production helpers in
`compiler/frontend/lexer/lexer.c`. The local `lexer.h` declares the peek and advance tests;
the lookahead test is private to the test source.
The test source also includes the production header explicitly. Distinct source
basenames prevent MSVC from generating two conflicting `lexer.obj` files.

## Cases

| Executable case name | Acceptance criterion |
|---|---|
| `lexer.peek_valid_position` | Offset 7 of `Hello, World!` returns `W` |
| `lexer.peek_last_byte` | Offset 12 with length 13 returns `!` |
| `lexer.peek_end_of_source` | Position equal to length returns `EOF` |
| `lexer.peek_out_of_bounds` | Position `(size_t)-1` with length 3 returns `EOF` |
| `lexer.peek_empty_source` | Length zero at position zero returns `EOF` |
| `lexer.peek_null_source` | Null pointer with length 1 and position zero returns `LEXER_INVALID_SOURCE` |
| `lexer.peek_unsigned_byte` | Single byte `0xFF` returns 255 |
| `lexer.advance_valid_position` | Offset 0 returns `H` and becomes 1 |
| `lexer.advance_last_byte` | Final byte returns `!` and offset becomes length |
| `lexer.advance_out_of_bounds` | Offset equal to length returns `EOF` and stays unchanged; currently duplicates the exact-end case |
| `lexer.advance_null_position` | Null position pointer returns `LEXER_INVALID_ARGUMENT`; checks source/argument/EOF precedence |
| `lexer.advance_null_source` | Null source returns `LEXER_INVALID_SOURCE` and leaves offset 0 unchanged |
| `lexer.advance_end_of_source` | Offset equal to length returns `EOF` and stays unchanged |
| `lexer.advance_multiple` | Three successive calls return `a`, `b`, `c` and leave offset 3 |
| `lexer.peek_n_ahead_boundaries` | 17 scenarios verify byte results, EOF, named error constants, and check precedence |

The lookahead group covers zero, one, and multiple-byte distances; the final byte;
targets at and beyond the end; current positions at and beyond the end; empty and
null input; maximum-size offsets and distances; embedded zero; and unsigned bytes.
Null sources return `LEXER_INVALID_SOURCE`, invalid current positions return `EOF`,
and invalid target positions return `LEXER_OUT_OF_BOUNDS`. Two scenarios verify
that null source takes precedence over EOF and EOF over invalid lookahead.
Tests use the constants defined in the production `lexer.h`.
Zero-distance fixtures also verify peek and advance against the same expected
return value and check unchanged offsets on errors and EOF. The null-position
test additionally checks `LEXER_INVALID_ARGUMENT` and source/argument/EOF precedence.

Each test reports its own function name using `__func__`. Checks print a diagnostic and
exit with `EXIT_FAILURE` on failure; they remain active when `NDEBUG` is defined.
The unsigned-byte fixture has no null terminator, exercising explicit-length input.

The `advance_out_of_bounds` name does not establish beyond-end coverage: its
fixture uses `position == length`. Advance coverage still lacks a greater-than-length
offset in its standalone cases, unsigned bytes, embedded zero, and repeated calls after EOF.
Shared-contract fixtures cover greater-than-length offsets and empty input.
Peek also lacks a dedicated embedded-zero test.

## Running and selecting cases

Run the [shared test runner](../README.md) from the repository root:

```bash
bash tests/run-tests.sh
```

It builds and discovers all 15 cases, reporting each separately and counting
each in the total. Results appear under `test_lexer.c`, grouped by `lexer_peek`,
`lexer_advance`, and `lexer_peek_n_ahead`, with a blank line before subsequent function groups.
The runner saves each function's own messages in its case log and displays
short scenario labels in the terminal. After building, change to the temporary directory printed by
the runner to use the executable directly:

```bash
./lexer_tests.exe --list
./lexer_tests.exe lexer.peek_end_of_source
./lexer_tests.exe lexer.advance_valid_position
./lexer_tests.exe lexer.peek_n_ahead_boundaries
./lexer_tests.exe
```

`--list` prints case names without executing them. A case name selects one test.
No arguments runs all 15 in order, stopping at the first failure. Unknown
names or extra arguments print usage and return failure.

The December 1, 2026 local MSVC suite run passed all 15 lexer cases and all 27 reported
runs overall. These tests support draft AS-VER-003 and provide groundwork for
AS-CMP-002; they do not test tokenization, source spans, or a finalized grammar.
See the [API documentation](../../docs/compiler/frontend/lexer/README.md) for
implemented behavior and remaining limitations.
