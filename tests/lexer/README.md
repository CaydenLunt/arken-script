# Lexer tests

The runner discovers 266 lexer scenarios from private tables in `test_lexer.c`:
92 raw-byte helper cases and 174 token/decoder cases. Tests include the
production header directly; there is no separate test header or framework.

## Coverage

| Area | Coverage |
|---|---|
| Raw helpers (unchanged) | Nine peek, 14 advance, 15 match, 17 lookahead and 37 whitespace scenarios; explicit lengths, nulls, bounds, NUL/high-bit preservation |
| Token API | Argument precedence, coordinate overflow, rollback, exact spans, source IDs, EOF/repeated EOF and non-terminated buffers |
| Names | All 24 active keywords, both inactive reservations, complete identifiers, case sensitivity, underscores/digits and keyword prefixes |
| Numbers | Decimal/leading-zero integers, large spellings without conversion, fractions, exponents, malformed suffixes, missing exponent digits and dot boundaries |
| Operators | Every approved operator/punctuation, longest match, forbidden adjacent signs, separated signs and arrow decomposition |
| Trivia | Adjacent/empty comments, LF/EOF line termination, standalone CR, CRLF, non-nesting blocks, quotes/operators in comments, token boundaries and exact multiline spans |
| Errors | Exact kind, identity and both endpoints; unchanged token/cursor on repeated errors and when diagnostic output is NULL |
| Invalid-byte matrix | Every prohibited source byte in code and both comment forms; invalid bytes are never treated as EOF |
| Bounded inputs | Every prefix of representative token/comment spellings and 2,048 deterministic random byte buffers, allocated to exact length, checked for bounds and progress |
| Literals and escapes | All seven exact decoded values; every byte raw/escaped in both quote forms; empty strings, character cardinality, inert syntax, adjacent tokens and NUL followed by content |
| Literal diagnostics | Unknown/dangling escapes, raw/escaped controls and newlines, unclosed quotes, malformed character lengths, first-error precedence, source IDs and rollback |
| Literal bounds | Long exact-length strings, 257-character rejection, coordinate overflow, and truncated escaped-literal prefixes |

Cases use Arrange/Act/Assert and explicit expected token kinds, offsets and
coordinates. Success sequences retain state across calls. Error rows repeat
under source IDs 7 and UINT32_MAX, checking diagnostic spans, rollback and
optional output. The diagnostic-preservation group checks that success, EOF and
API errors do not overwrite the diagnostic. Scanner-overflow tests force failure
at successive consumption points. Checks remain active under NDEBUG.

The original byte-emitter cases were deliberately migrated for classification:
`abc` is one identifier; NUL and high-bit bytes fail at the language layer.
Raw helpers still expose all byte values. The old `next_token_byte` and
`next_token_multiple_characters` names became `next_token_identifier` and
`next_token_complete_identifier`; other relevant original cases remain selectable.

## Running

From Bash at the repository root:

```bash
bash tests/run-tests.sh --keep-artifacts
# Git Bash with the Visual Studio developer environment loaded:
CC=cl bash tests/run-tests.sh --keep-artifacts
```

From the build directory printed by the runner:

```bash
./lexer_tests.exe --list
./lexer_tests.exe lexer.next_token_comment_identifier_boundary
./lexer_tests.exe lexer.next_token_error_number_exponent_sign
./lexer_tests.exe lexer.next_token_bounded_inputs
./lexer_tests.exe
```

The shared runner executes each discovered name in its own process and reports
all failures. No arguments to the executable runs all cases, stopping at the
first failure. Unknown names or extra arguments fail with usage text.

For the lexer-only AddressSanitizer run, use a Visual Studio developer shell,
choose a temporary build directory, and compile `tests/test_runner.c`,
`tests/lexer/test_lexer.c` and `compiler/frontend/lexer/lexer.c` with
`cl /std:c11 /W4 /WX /TC /fsanitize=address /Zi` and `/link /INCREMENTAL:NO`.
Run the resulting executable without arguments. This uses the installed compiler
instrumentation and adds no project dependency.

## Verification record and limits

On December 11, 2026, all 266 lexer scenarios passed in the full 278-run C
suite (`CC=cl bash tests/run-tests.sh`, MSVC C11 `/W4 /WX /TC`). All 266 also
passed with `/fsanitize=address /Zi` and `/link /INCREMENTAL:NO`; no findings
were reported. Artifacts: `%TEMP%/arken-list-tests.S7l0iF` (Git Bash `/tmp`)
and `%TEMP%/arken-literal-asan-911cf5637cb54268a07e6f965e7578e7`.

AS-LEX-008 coverage maps section 2.4 to `escape_decoder` (exact values and
rejection of all other bytes), `literal_bytes` (raw/escaped ASCII and controls
in both delimiters), `literal_sequences` (empty strings, inert syntax, adjacent
literals and NUL followed by content), `long_literals` (length boundaries), and
the `error_string_*`, `error_character_*`, `error_literal_*` and `error_escaped_lf`
fixtures (section 5 precedence and exact spans). The byte matrix includes every
non-ASCII byte and forbidden source control for AS-LEX-001/002. Existing tests
continue to cover AS-LEX-003–007/009–011; the lexer guide records the full review.

On December 10, 2026, the lexer suite passed under MSVC AddressSanitizer with
C11 and warnings treated as errors. No sanitizer findings were reported for
these inputs. See the shared test guide for the final full-suite result.

Historical evidence: the December 5 shared-span byte emitter passed 122 lexer
scenarios and 134 C runs under MSVC; the December 4 byte-emitter checklist passed
120/132. Before byte emission, the December 4 raw helpers passed 92/104. The
December 2 suite passed 55/67 under MSVC and WSL/GCC 13.3.0. Those results apply
to their original artifacts, not this classifier.

Parser behavior and driver diagnostic rendering remain unimplemented here.
The malformed-input exercises and sanitizer run provide bounded evidence for
AS-LEX-011, not a memory-safety proof. Large multi-gigabyte source buffers and
other compiler/platform configurations were not verified for this change.
See the [lexer guide](../../docs/compiler/frontend/lexer/README.md) for requirement
traceability and the [shared test guide](../README.md) for execution details.
