# Lexer peek tests

`test_lexer.c` tests the production helper in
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

Each function has a short descriptive comment. Checks print a diagnostic and
exit with `EXIT_FAILURE` on failure; they remain active when `NDEBUG` is defined.
The unsigned-byte fixture has no null terminator, exercising explicit-length input.

## Running and selecting cases

Run the [shared test runner](../README.md) from the repository root:

```bash
bash tests/run-tests.sh
```

It builds and discovers all seven cases, reporting each separately and counting
each in the total. After building, change to the temporary directory printed by
the runner to use the executable directly:

```bash
./lexer_tests.exe --list
./lexer_tests.exe lexer.peek_end_of_source
./lexer_tests.exe
```

`--list` prints case names without executing them. A case name selects one test.
No arguments runs all seven in order, stopping at the first failure. Unknown
names or extra arguments print usage and return failure.

The latest local MSVC suite run passed all seven lexer cases and all 19 reported
runs overall. These tests support draft AS-VER-003 and provide groundwork for
AS-CMP-002; they do not test tokenization, source spans, or a finalized grammar.
See the [API documentation](../../docs/compiler/frontend/lexer/README.md) for
implemented behavior and remaining limitations.
