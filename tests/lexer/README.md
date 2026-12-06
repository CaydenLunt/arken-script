# Lexer byte-access tests

The 30 `lexer.next_token_*` scenarios cover character-byte values,
source IDs and full spans, all initialized token fields, skipped whitespace, embedded zero,
high-bit bytes, explicit lengths, EOF/repeated EOF, maximum offsets and null
argument precedence with unchanged state on errors. Coordinate tests cover LF,
CRLF, tabs, standalone CR, trailing newlines and overflow with rollback after
partial whitespace consumption. Positions beyond length are errors rather than
EOF. The runner discovers 122 lexer scenarios. Four token sequence rows retain
state across calls and check every token and resulting lexer state.

`test_lexer.c` uses separate tables for peek, advance, match, lookahead and whitespace skipping.
A shared executor checks explicit expected results and positions. Cases are private
to the source. There is no separate test header or exported test-function API.
The tests include `compiler/frontend/lexer/lexer.h` directly for the four
byte-access declarations plus `lexer_skip_whitespace`. Adding a scenario requires a table row, not a header edit.

The two shared-source scenarios check distinct equal-content buffers with IDs
0 and UINT32_MAX, EOF identity, and a multi-line covering span with exact byte
slicing. All token cases check both endpoints and ID; failure sentinels cover
every span field. The [shared contract](../../docs/compiler/frontend/common/README.md)
documents identity lifetimes and the C API migration.

## Coverage

| Helper | Individually reported scenarios | Coverage |
|---|---:|---|
| `lexer_peek` | 9 | Valid/final bytes, EOF, maximum offset, empty/null input, error precedence, embedded zero, unsigned byte |
| `lexer_advance` | 14 | Valid/final bytes, EOF, beyond-end/maximum offsets, empty/null input, null position, error precedence, embedded zero, unsigned byte, sequential reads and repeated EOF |
| `lexer_match` | 15 | Match/mismatch, final byte, EOF, beyond-end/maximum offsets, empty/null input, null position, error precedence, embedded zero, unsigned byte, mismatch followed by matches and repeated EOF |
| `lexer_peek_n_ahead` | 17 | Zero/one/multiple distances, final byte, exact/past-end targets, invalid positions, empty/null input, precedence, overflow-sized distance, embedded zero, unsigned byte |
| `lexer_skip_whitespace` | 37 | Null arguments and precedence, six ASCII whitespace bytes, mixed/trailing whitespace, nonzero offsets, EOF, maximum offset, explicit length limits, adjacent control bytes, embedded zero and unsigned bytes |
| `lexer_next_token` | 30 | Argument checks, bounds, byte values/spans, sequential tokens, whitespace, coordinates, EOF and overflow rollback |

### Next-token checklist

Selectable names use `lexer.next_token_<scenario>`. Several requirements share
a scenario because every successful call checks all token and lexer fields.
The following names omit only the common `lexer.next_token_` prefix.

| Requested behavior | Scenario | Checks |
|---|---|---|
| Null lexer | `null_lexer` | `LEXER_INVALID_ARGUMENT` |
| Null source | `null_source` | `LEXER_INVALID_SOURCE` |
| Null token | `null_token` | `LEXER_INVALID_ARGUMENT`, unchanged state |
| Invalid position | `one_past_end`, `past_end` | `LEXER_OUT_OF_BOUNDS`, including maximum offset |
| Empty source | `empty` | EOF status and token |
| Whitespace only | `whitespace_only` | All six whitespace bytes consumed before EOF |
| Single character | `single_character` | Character type, value and length |
| Multiple characters | `multiple_characters` | Three consecutive character tokens |
| Leading whitespace | `whitespace` | Token starts after skipped bytes |
| Trailing whitespace | `trailing_whitespace_sequence` | Character followed by trailing whitespace and EOF |
| Intermediate whitespace | `intermediate_whitespace` | Spaces, tab and LF between tokens |
| Span start offset | `intermediate_whitespace` | Exact source offsets for each token and EOF |
| Token length | `multiple_characters` | One for characters, zero for EOF |
| Token value | `multiple_characters` | Explicit expected values for each byte |
| Position advancement | `multiple_characters` | Exact offset after each call |
| Column advancement | `multiple_characters` | Exact column after each character |
| Newline handling | `newline_handling` | Line increments; token starts at column 1 |
| Multiline whitespace | `multiline_whitespace` | Token starts at line 3, column 3 |
| Token coordinates | `multiline_whitespace` | Start column 3 differs from final lexer column 4 |
| Error propagation | `line_overflow_after_space`, `column_overflow_after_space` | Stateful advancement errors propagate with full rollback |
| End of buffer | `end` | Position equal to length is EOF |
| Repeated EOF | `multiple_characters`, `trailing_whitespace_sequence` | Repeated EOF preserves position and coordinates |
| Unsigned character | `unsigned_byte`, `non_null_terminated_source` | `0x80` and `0xFF` are character values, not statuses |
| Non-null-terminated source | `non_null_terminated_source` | Exact four-byte array, embedded zero, final byte and repeated EOF |

`lexer_next_token` does not call `lexer_skip_whitespace`; error propagation is
tested through its actual stateful advancement path. The fixed-size byte fixture
exercises the length boundary but is not memory-instrumented evidence of absence
of all out-of-bounds reads.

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

The runner discovers all 122 scenarios through `--list`. Each row runs in its own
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

On December 5, 2026, the shared-span integration passed all 122 lexer scenarios
and 134 C runs under MSVC (C11, /W4 /WX). The existing 28 token cases were
migrated and two span scenarios added. No GCC/Clang or memory instrumentation
was run for this change. Historical counts below apply to their dated runs.

On December 4, 2026, the expanded checklist passed all 120 lexer scenarios and
132 C runs under MSVC (`CC=cl bash tests/run-tests.sh`, `/std:c11 /W4 /WX /TC`).
All 28 next-token scenarios were discovered and selected individually, including
the four sequences. No production changes were needed for this expansion.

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
It does not establish complete token classification, language conformance or safety
soundness. Large valid multi-gigabyte offsets remain untested. See the
[API guide](../../docs/compiler/frontend/lexer/README.md) and
[shared test guide](../README.md).
