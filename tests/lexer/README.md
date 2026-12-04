# Lexer byte-access tests

`test_lexer.c` uses separate tables for peek, advance, match, lookahead and whitespace skipping.
A shared executor checks explicit expected results and positions. Cases are private
to the source. There is no separate test header or exported test-function API.
The tests include `compiler/frontend/lexer/lexer.h` directly for the four
byte-access declarations plus `lexer_skip_whitespace`. Adding a scenario requires a table row, not a header edit.

## Coverage

| Helper | Individually reported scenarios | Coverage |
|---|---:|---|
| `lexer_peek` | 9 | Valid/final bytes, EOF, maximum offset, empty/null input, error precedence, embedded zero, unsigned byte |
| `lexer_advance` | 14 | Valid/final bytes, EOF, beyond-end/maximum offsets, empty/null input, null position, error precedence, embedded zero, unsigned byte, sequential reads and repeated EOF |
| `lexer_match` | 15 | Match/mismatch, final byte, EOF, beyond-end/maximum offsets, empty/null input, null position, error precedence, embedded zero, unsigned byte, mismatch followed by matches and repeated EOF |
| `lexer_peek_n_ahead` | 17 | Zero/one/multiple distances, final byte, exact/past-end targets, invalid positions, empty/null input, precedence, overflow-sized distance, embedded zero, unsigned byte |
| `lexer_skip_whitespace` | 37 | Null arguments and precedence, six ASCII whitespace bytes, mixed/trailing whitespace, nonzero offsets, EOF, maximum offset, explicit length limits, adjacent control bytes, embedded zero and unsigned bytes |

Mutation scenarios specify expected offsets explicitly. Sequence rows retain the
same offset across calls and check every intermediate result and position.
Checks remain active under `NDEBUG`; failures identify the case, step, expected
result/offset and actual result/offset. Byte fixtures use explicit buffer lengths.

The old `advance_out_of_bounds` duplicate now uses an offset greater than length.
The former `lexer.peek_n_ahead_boundaries` aggregate is replaced by 17 selectable
rows. Its cross-helper boundary checks are covered by the peek and advance tables.
Existing peek and advance case names remain selectable.

## Running and selecting cases

From the repository root in Bash with a C11 compiler:

```bash
bash tests/run-tests.sh
# MSVC from a Visual Studio developer environment:
CC=cl bash tests/run-tests.sh
```

The runner discovers all 92 rows through `--list`. Each row runs in its own
process, receives its own log and PASS/FAIL line, and counts separately in the
summary. Results remain grouped by file and production function. A failing row
does not stop the shell runner from executing subsequent rows.

From the temporary build directory printed by the runner:

```bash
./lexer_tests.exe --list
./lexer_tests.exe lexer.match_mismatch
./lexer_tests.exe lexer.peek_n_ahead_overflowing_distance
./lexer_tests.exe lexer.skip_whitespace_spaces_before_zero
./lexer_tests.exe
```

No arguments executes every row, stopping at the first failure. Unknown names or
extra arguments print usage and return failure. Adding a row to a table adds it
to discovery and execution without a separate registry entry.

## Verification and limits

On December 4, 2026, `CC=cl bash tests/run-tests.sh` passed all 92 lexer
scenarios and all 104 C test runs with `/std:c11 /W4 /WX /TC`, including the
37 whitespace cases. Each checks the return value and final offset;
null-position cases pass NULL without dereferencing it. Explicit lengths keep
embedded zero bytes in the input. No production behavior was changed for these tests.
`lexer_is_whitespace` is exercised indirectly by these cases; it has no separate
direct test group. The expanded suite has not been verified locally under GCC
or Clang. CI is configured for GCC/Ubuntu and MSVC/Windows; configuration alone
does not establish a passing remote run.

On December 2, 2026, `CC=cl bash tests/run-tests.sh` passed all 55 lexer scenarios
and all 67 C test runs with `/std:c11 /W4 /WX /TC`. List, individual-selection,
run-all and invalid-argument modes were also checked. On the same date, direct
execution of `./run-tests.sh` from `tests/` in WSL passed all 67 runs using
GCC 13.3.0 with `-std=c11 -Wall -Wextra -Werror -pedantic`. Shell scripts use
LF endings as specified in `.gitattributes`; see the shared guide for WSL setup.
Clang was not run.

This supports draft AS-VER-003 and byte-access groundwork for AS-CMP-002.
It does not establish tokenization, source spans, language conformance or safety
soundness. Large valid multi-gigabyte offsets remain untested. See the
[API guide](../../docs/compiler/frontend/lexer/README.md) and
[shared test guide](../README.md).
