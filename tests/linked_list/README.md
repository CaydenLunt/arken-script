# Linked-list TDD tests

The original nine cases are connected to
`compiler/frontend/validator/linked_list.c` through `list_test_adapter.c`.
No test framework or project build system is introduced. The production files
are unchanged. Only three fixture lines in the original test file changed:
integer extremes became CHAR_MIN/CHAR_MAX, and growth values now fit in char.

The production API stores delimiter characters and source positions and exposes
head push/pop, peek, empty, and clear operations. The adapter traverses the real
nodes and passes the address of the appropriate head/next link to production
push/pop. It does not allocate, free, or relink nodes itself. Its only separate
allocation is a wrapper holding the head pointer.

Indexed access, size calculation, invalid-index rejection, and preserving output
arguments are adapter behavior, not production API guarantees. Thus case 6 tests
adapter bounds handling; positional cases exercise production operations on
sublists. No indexed production API or generic integer payload is implied.
`test_linked_list_api.c` additionally checks the production API directly: LIFO
order, source metadata, borrowed pointer identity, empty/null rejection, and reuse.

## Cases

| Case | Behavior |
|---|---|
| 1 | Creation produces an empty list |
| 2 | Insertion into empty list, at head, tail, and middle preserves order |
| 3 | Head, middle, and tail removal returns the removed value and preserves survivors |
| 4 | Removing the sole element leaves a reusable empty list |
| 5 | Duplicate values, zero, CHAR_MIN, and CHAR_MAX are retained correctly |
| 6 | Invalid read, removal, and insertion preserve state, including extreme indices |
| 7 | Clear empties the list, is repeatable, and permits reuse |
| 8 | Mutating and destroying one list does not affect another |
| 9 | Repeated growth and alternating head/tail removal preserve all remaining values |

Every content check verifies size, ordered indexed reads, and rejection of the
first out-of-range read. Checks remain active with `NDEBUG` defined. Each case
runs in its own process and exits nonzero on failure.

The table numbers above are explanatory only. Executable cases use descriptive
names such as `linked_list.empty_list` and `linked_list.clear_and_reuse` in both
selection and output. Run `linked_list_tests.exe --list` to list names, or
`linked_list_tests.exe linked_list.clear_and_reuse` to run one case. The shell
runner discovers these names automatically. Other suites report
`linked_list.direct_api`, `validator.function_syntax`, and `validator.delimiters`.
The lexer exposes 92 individually selected table rows: nine peek, 14 advance,
15 match, 17 lookahead and 37 whitespace-skipping scenarios. See the [shared test guide](../README.md) for all 104
reported runs and current results.

## Running

From a Bash shell at the repository root:

```bash
bash tests/run-tests.sh
```

The runner compiles both linked-list executables with C11 and warnings treated as errors,
runs each of the nine cases in a separate process, then runs the direct API checks.
It also builds and runs the validator and lexer suites. It exits nonzero on
compilation or test failure and prints the temporary build
directory. Paths are resolved relative to the script, so it also works from other
working directories. The compiler defaults to `cc`; select another executable
with `CC=gcc` or `CC=clang`. For MSVC, use `CC=cl` in Git Bash with the Visual
Studio developer environment loaded. MSVC and WSL/GCC 13.3.0 passed the complete
suite on December 2, 2026; Clang has not been verified.

For TDD, add or select a behavior that fails, observe its failure, implement the
smallest production change that passes, then refactor and rerun the suite.
The supplied implementation already passes these checks; this establishes a
green baseline, not evidence of an earlier behavioral red phase. Missing headers
or linker errors are setup failures, not behavioral red evidence.

## Scope and verification status

This suite supports the draft AS-VER-003 unit-test objective; it does not establish
conformance to language ownership or memory-safety requirements. No requirement
IDs or normative RFC text are changed. The proposed list behavior has no existing
linked-list requirement ID in RFC 0001.

Verified with Visual Studio 2026 MSVC, using its x64 developer environment and
`CC=cl bash tests/run-tests.sh`:
both executables compiled with `/std:c11 /W4 /WX /TC`; all nine cases and direct
API checks passed. No implementation fixes were made to obtain this result.
On December 2, 2026, direct execution of `./run-tests.sh` from `tests/` in
WSL also passed both linked-list executables using GCC 13.3.0 with
`-std=c11 -Wall -Wextra -Werror -pedantic`. See the shared guide for LF line
endings and the complete verification record.
Allocation failure injection and leak instrumentation are not included.
Destruction is exercised, but leak freedom is not established by these checks.
