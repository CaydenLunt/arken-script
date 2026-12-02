# C test suite

## Run all checks on Windows

From the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests/run-all.ps1
```

[run-all.ps1](run-all.ps1) runs four stages: the C suite, Node formatter tests,
offline VSIX packaging, and installation/formatting in an isolated VS Code profile.
It resolves repository paths from its own location, so an absolute script path
also works from another directory. The command launches a child PowerShell
process so Visual Studio environment initialization does not affect your shell.

Prerequisites: Git for Windows, a C11 compiler (MSVC by default), Node.js/npm,
the cached official VSCE packager, and VS Code with `code.cmd` on PATH. The runner
finds Git Bash in standard Git locations and initializes installed Visual Studio
C++ tools if `cl` is not on PATH. It does not install missing tools or download
packages. See the [extension guide](../tools/vscode/README.md#packaging-and-installation)
for preparing the packager cache.

Optional parameters:

- `-BashPath 'C:\Program Files\Git\bin\bash.exe'`: choose Git Bash explicitly.
- `-Compiler gcc` (or `clang`): choose a compiler available to Git Bash. By default
  the runner honors an existing `CC` value, otherwise it uses `cl`.
- `-CodeCommand 'C:\path\to\VS Code\bin\code.cmd'`: choose the VS Code CLI.

Independent stages continue after a failure. If packaging fails, VS Code checks
are marked SKIPPED so an old VSIX cannot produce a misleading pass. Any failed
or skipped stage causes exit code 1; all four passing causes exit code 0.
Individual suites retain their existing logs and artifact locations.

Verified locally on November 30, 2026: all four stages passed, including 26 C
runs and six formatter groups. The CI workflow still runs only the C shell
runner; this combined command is a Windows developer entry point.

## Running

Use Bash and a C11 compiler. From the repository root:

```bash
bash tests/run-tests.sh
```

The script defaults to `cc`; select another compiler with `CC=gcc` or `CC=clang`.
For MSVC, launch Git Bash from a Visual Studio x64 developer environment, then run:

```bash
CC=cl bash tests/run-tests.sh
```

An ordinary shell without compiler tools on its PATH will fail to build. The
WindowsApps `bash.exe` is not necessarily Git Bash; use the Git for Windows Bash
installation for the MSVC route. The runner uses `cygpath` for MSVC source paths.

No external test framework is required. The runner compiles five executables in
a temporary directory with C11 and warnings treated as errors. It resolves source
paths relative to the script, so the caller's working directory does not affect
fixture lookup. The temporary directory is printed on exit and retained for review.

## Reporting

| Group | Reported runs | Coverage |
|---|---:|---|
| Linked-list adapter | 9 | Individually selected list cases |
| Linked-list direct API | 1 | Multiple direct API assertions |
| Function validator | 1 | Example file, valid/invalid syntax, diagnostics |
| Delimiter validator | 1 | Example file, delimiters, comments, literals |
| Lexer | 15 | Seven peek cases, seven advance cases, and one lookahead group (17 scenarios) |
| Total | 27 | Reported runs, not number of assertions |

The runner discovers linked-list and lexer case names through `--list` and runs
each in its own process. A failed case does not prevent later cases from running.
The validator and direct API executables each remain one reported group.

Lexer results are grouped by test file, then by production function
(`lexer_peek`, `lexer_advance`, or `lexer_peek_n_ahead`), with each test listed beneath its function.
Subsequent function groups within the file have a preceding blank line.
Keep lexer cases together by function in the registry and use the naming pattern
`lexer.<function suffix>_<scenario>`, such as `lexer.advance_valid_position`.

Successful test output is saved in per-case logs; the terminal displays a `[PASS]`
line for each run. Failures display `[FAIL]`, the exit status, and the captured
output. The final summary counts successful and failed runs. Compilation failure
stops execution and displays the build log. Either compilation or test failure
produces a nonzero runner exit status.

## Verification status

On December 1, 2026, `CC=cl bash tests/run-tests.sh` in the Visual Studio x64
developer environment passed all 27 runs with `/std:c11 /W4 /WX /TC`.
The added `lexer.peek_n_ahead_boundaries` run checks 17 scenarios, including
arbitrary lookahead, zero distance, EOF boundaries, invalid positions, null and
empty input, overflow-sized distances, embedded zero, and unsigned bytes.
Lookahead error checks use `LEXER_INVALID_SOURCE` and `LEXER_OUT_OF_BOUNDS`
from `lexer.h` and verify null-source, EOF, and lookahead-error precedence.
Zero-distance fixtures also verify the peek/advance contract and unchanged offsets
on failure. Advance tests check `LEXER_INVALID_ARGUMENT` for a null position
pointer and source/argument/EOF precedence.
No multi-gigabyte buffer was allocated; large valid offsets were not runtime-tested.

On November 30, 2026, `CC=cl bash tests/run-tests.sh` in the Visual Studio x64
developer environment compiled with `/std:c11 /W4 /WX /TC` and reported
**26 passed, 0 failed**, including 14 separate lexer results. The advance case
named `out_of_bounds` currently duplicates the exact-end case; see the
[lexer test guide](lexer/README.md) for coverage gaps.

The GitHub Actions workflow is configured to run the same script with GCC on
Ubuntu. This local result does not establish the current remote CI result.
GCC and Clang were not run locally during the lexer work. These are prototype
tests, not proof of language conformance or ownership-model soundness.

See [lexer tests](lexer/README.md), [linked-list tests](linked_list/README.md), and
[validator documentation](../docs/compiler/frontend/validator/README.md) for scope.

## Separate VS Code extension checks

The 27 current runs above cover the C frontend only. The editor extension has its own
checks in [tools/vscode/tests](../tools/vscode/tests), independent of the shell
runner. From the repository root:

```sh
cd tools/vscode
npm test
npm run package
```

Then, on Windows with VS Code's `code.cmd` on PATH, run from that directory:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests/test-vscode.ps1
```

The extension guide documents [packager prerequisites and installation](../tools/vscode/README.md#packaging-and-installation).
Node's built-in runner checks formatting without launching VS Code. The PowerShell
runner installs the built VSIX into a fresh isolated profile and runs checks in
VS Code's actual extension host against the installed files. It retains logs,
a formatted fixture and `passed.json` under `tools/vscode/.test-vscode/`.

On November 30, 2026, all six formatter test groups and the installed-extension
checks passed on Windows with VS Code 1.148.0. See the
[verification record](../tools/vscode/tests/VERIFICATION.md) for evidence and limits.
Highlighting appearance, completion-menu snippet insertion and icon rendering
were not manually verified; the minimum declared VS Code version was not tested.

The [current CI workflow](../.github/workflows/tests.yml) runs only the C suite.
It does not package the extension or run Node/VS Code checks. Editor test results
are local evidence and do not extend compiler or language conformance claims.
