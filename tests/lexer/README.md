# Lexer peek and advance tests

`test_lexer.c` tests both production helpers in
`compiler/frontend/lexer/lexer.c`. The local `lexer.h` declares the test functions;
the test source also includes the production header explicitly. Distinct source
basenames prevent MSVC from generating two conflicting `lexer.obj` files.

## Cases

| Executable case name | Acceptance criterion |
|---|---|
| `lexer.peek_valid_position` | Offset 7 of `Hello, World!` returns `W` |
| `lexer.peek_last_byte` | Offset 12 with length 13 returns `!` |
| `lexer.peek_end_of_source` | Position equal to length returns `EOF` |
| `lexer.peek_out_of_bounds` | Position `(size_t)-1` with length 3 returns `EOF` |
| `lexer.peek_empty_source` | Length zero at position zero returns `EOF` |
| `lexer.peek_null_source` | Null pointer with length 1 and position zero returns `EOF` |
| `lexer.peek_unsigned_byte` | Single byte `0xFF` returns 255 |
| `lexer.advance_valid_position` | Offset 0 returns `H` and becomes 1 |
| `lexer.advance_last_byte` | Final byte returns `!` and offset becomes length |
| `lexer.advance_out_of_bounds` | Offset equal to length returns `EOF` and stays unchanged; currently duplicates the exact-end case |
| `lexer.advance_null_position` | Null position pointer returns `EOF` |
| `lexer.advance_null_source` | Null source returns `EOF` and leaves offset 0 unchanged |
| `lexer.advance_end_of_source` | Offset equal to length returns `EOF` and stays unchanged |
| `lexer.advance_multiple` | Three successive calls return `a`, `b`, `c` and leave offset 3 |

Each test reports its own function name using `__func__`. Checks print a diagnostic and
exit with `EXIT_FAILURE` on failure; they remain active when `NDEBUG` is defined.
The unsigned-byte fixture has no null terminator, exercising explicit-length input.

The `advance_out_of_bounds` name does not establish beyond-end coverage: its
fixture uses `position == length`. Advance coverage still lacks a greater-than-length
offset, empty input, unsigned bytes, embedded zero, and repeated calls after EOF.
Peek also lacks a dedicated embedded-zero test.

## Running and selecting cases

Run the [shared test runner](../README.md) from the repository root:

```bash
bash tests/run-tests.sh
```

It builds and discovers all 14 cases, reporting each separately and counting
each in the total. Results appear under `test_lexer.c`, grouped by `lexer_peek`
and `lexer_advance`, with a blank line before subsequent function groups.
The runner saves each function's own messages in its case log and displays
short scenario labels in the terminal. After building, change to the temporary directory printed by
the runner to use the executable directly:

```bash
./lexer_tests.exe --list
./lexer_tests.exe lexer.peek_end_of_source
./lexer_tests.exe lexer.advance_valid_position
./lexer_tests.exe
```

`--list` prints case names without executing them. A case name selects one test.
No arguments runs all 14 in order, stopping at the first failure. Unknown
names or extra arguments print usage and return failure.

The November 30, 2026 local MSVC suite run passed all 14 lexer cases and all 26 reported
runs overall. These tests support draft AS-VER-003 and provide groundwork for
AS-CMP-002; they do not test tokenization, source spans, or a finalized grammar.
See the [API documentation](../../docs/compiler/frontend/lexer/README.md) for
implemented behavior and remaining limitations.
