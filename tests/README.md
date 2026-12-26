# C test suite

## Driver verification

`bash tests/run-tests.sh` builds the production driver and runs
[test-driver.sh](test-driver.sh) in the temporary build directory.

For #33–35, run `bash tests/target/probe.sh` on Linux x86-64 with GCC.
The [target probe](../docs/rfc/ARK-RFC-0005.md#5-reproduction-and-evidence)
uses C fixtures. The portable suite includes [IR graph tests](test_ir.c)
and `driver.ir` for verified output and rejection. On 2026-12-24 WSL GCC
passed 556/556 normally and 556/556 with `SANITIZE=1`. These tests verify
the [IR subset](../docs/compiler/ir.md).

The portable runner also needs Node.js 18+ on PATH for driver.json.
[JSON assertions](driver-json.js) parse stderr records and verify the
[driver contract](../README.md#structured-diagnostics) alongside the existing
text cases (AS-CMP-009, #83).

## Hello World compile test

For [#40](https://github.com/CaydenLunt/arken-script/issues/40) and AS-CMP-008,
run these commands from a clean checkout on Linux x86-64 with Bash, GCC,
glibc, binutils, GNU coreutils, tar and gzip.

```sh
work=$(mktemp -d)
HELLO_ARCHIVE="$work/hello.tar.gz" bash tests/target/hello.sh
tar -xzf "$work/hello.tar.gz" -C "$work"
(cd "$work/demo" && sha256sum -c SHA256SUMS && ./hello)
```

The [compile test](target/hello.sh) builds a fresh driver and invokes
`bash compiler/link.sh "$build/demo/hello" examples/hello.ark`. It runs
the ELF64 x86-64 executable directly and compares stdout byte for byte
against an independent fixture. Success requires exit status 0 and exactly
`48 65 6c 6c 6f 2c 20 57 6f 72 6c 64 21 0a` in hexadecimal.

On pushes and pull requests the [workflow](../.github/workflows/tests.yml)
publishes `hello-linux-x86_64` after success. Its tarball contains the
executable, source, raw stdout, exit status, ELF header, toolchain versions
and checksums. Omit `HELLO_ARCHIVE` to test without retaining artifacts.

The [example](../examples/hello.ark) uses one parameterless int32 entry
function, a return statement and the private literal-only output binding.
Execution requires a compatible Linux dynamic loader and libc. It needs no
Arken compiler at runtime. This milestone leaves general string handling,
standard library I/O, portability and static linking open.

## Native programs

From a clean checkout on Linux x86-64 with Bash, GCC, binutils, libc and
standard GNU command-line tools, run `bash tests/target/program.sh`.
The [CI job](../.github/workflows/tests.yml) runs this command in a fresh
checkout and uploads `native-program-log` with tool versions and diagnostics.
The [script](target/program.sh) builds its own compiler in a temporary
directory and overrides `ARKEN`. No installed driver or prior objects are used.

| Scope | Acceptance evidence |
|---|---|
| #37, AS-CMP-008/010/011/014 | Two-file calls in both orders return 298 (observed 42). Reject invalid startup, duplicate and missing names, malformed files, type errors and a missing library. Confirm failed builds preserve the prior executable and produce none of its output. |
| #38, AS-INT-001, AS-CMP-011 | Compare empty, 14-byte greeting, cross-file and escaped binary output with status 0. Require status 1 on Linux `/dev/full`. Reject invalid argument types and counts. |
| #39, AS-VER-003/004/006 | Rebuild from source, run both sets and fail the job on any mismatch. |

The private helper covers literal output only. See [RFC 0005](../docs/rfc/ARK-RFC-0005.md)
for buffer lifetime and status rules. General foreign calls remain open.

## Native objects

For #36 and AS-CMP-008 run `bash tests/target/native.sh` on Linux x86-64
with GCC and binutils. The [script](target/native.sh) builds the driver,
compiles [Arken functions](target/native.ark), checks ELF64 REL, x86-64,
DWARF section presence and exported symbols, then links a separate
[C harness](target/native.c). It checks a seven-argument weighted sum of
140, calls, branch outcomes, loops, short-circuiting, integer boundaries
and five fatal cases in child processes. Invalid input and unsupported
float and string programs must fail without creating an object.

The [emitter](../compiler/backend/c11.c) accepts verified integer and
boolean functions, including void returns. It uses fixed-width C integers,
`_Bool`, and temporary `ark_fn_` symbol prefixes for the harness. Floating
point, strings, characters and Result values are unsupported. Conversion
metadata has no driver syntax and is outside this execution test.
Debug info describes generated C. Public ABI, Arken source mapping and
standalone executable startup remain open.

The Backend and frontend runners share [report.sh](report.sh). Each prints
per-case results and elapsed milliseconds, failure logs and separate totals.
Backend runs the native cases individually so one failed assertion leaves
the other cases runnable. A failed build prevents dependent checks from
running and fails the stage.

On 2026-12-25 WSL Linux x86-64 with GCC 13.3.0 passed the native script
and all 556 runs in `bash tests/run-tests.sh`.

## Frontend verification history

On 2026-12-24 the WSL GCC suite passed 525/525 normally and 525/525 with
`SANITIZE=1` (ASan and UBSan). The [semantic test matrix](../docs/compiler/frontend/semantics.md#verification-and-limits)
maps #30–32 to the frontend checks. The driver case `driver.check` verifies
accepted input, type mismatch and missing return locations across three files.
This run includes no runtime or native code generation checks.

| Issues and requirements | Evidence |
|---|---|
| #22, AS-VIS-001, AS-LEX-001 through 010 | [Lexer matrix](../docs/compiler/frontend/lexer/README.md#verification-and-traceability), including source identity, multiline spans, classified tokens and error rollback |
| #25, AS-CMP-014 | `driver.valid` checks empty and ordinary input. `driver.growth` rejects a NUL after 4096 bytes. `driver.distinct` preserves failure across a later success. |
| #21, AS-CMP-009 | `driver.distinct` compares both filenames at the same CRLF/tab location and the message. `driver.missing` and `driver.usage` verify failures without source coordinates. |

On December 21, 2026, `wsl.exe -e bash tests/run-tests.sh` passed 355 runs
with zero failures, including all five driver cases.
Those cases covered lexical and invocation failures. For #26–27,
`driver.parse` and `driver.parse_errors` check whole files, lexical and
syntax diagnostics. For #29, `driver.resolve`, `driver.shadow` and
`driver.shadow_error` verify default suppression, warnings, related
locations and fatal promotion. [Resolver fixtures](parser/test_resolver.c)
exercise lookup and metadata across immutable file snapshots.

On December 22, 2026, WSL passed all 423 runs with `bash tests/run-tests.sh`
and again with `SANITIZE=1 bash tests/run-tests.sh` (AddressSanitizer and
UndefinedBehaviorSanitizer). `bash format-c.sh --check` passed with clang-format
18.1.3. This local run covers #27 and #29. [RFC 0003](../docs/rfc/ARK-RFC-0003.md)
is a design draft for #28 and has no semantic test results.

## Run all checks on Windows

From the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests/run-all.ps1
```

[run-all.ps1](run-all.ps1) runs five stages covering the C frontend, Backend, Node formatter tests,
offline VSIX packaging, and installation/formatting in an isolated VS Code profile.
It resolves repository paths from its own location, so an absolute script path
also works from another directory. The command launches a child PowerShell
process so Visual Studio environment initialization does not affect your shell.

Backend runs through `wsl.exe` in the default Linux x86-64 distribution
and requires Bash, GCC, C development headers and binutils.
Other prerequisites include Git for Windows, a C11 compiler (MSVC by default), Node.js/npm,
the locked VSCE packager installed with `npm ci` in tools/vscode, and VS Code with `code.cmd` on PATH. The runner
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
or skipped stage causes exit code 1. All five passing causes exit code 0.
Individual suites retain their existing logs and artifact locations.

### Generate a ticket attachment

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests/run-all.ps1 --gen-artifact
```

The runner prints paths to `artifacts/arken-backend-<UTC timestamp>.html`
and `artifacts/arken-verification-<UTC timestamp>.html`. The first covers
Backend alone. The second includes all five stages. Open either Git-ignored
file in any browser, including offline. Use
`-GenArtifact` when calling the script directly from a PowerShell prompt.

In the local report, click **Copy artifact title** and paste into GitHub's
**Artifact title** field. Then click **Copy HTML source** and paste into
**HTML source**. The copied report includes the full log and excludes the
buttons and script. If clipboard access is blocked, the report selects the
text for manual copying with Ctrl+C or Command+C.

The self-contained report includes the commit, working tree state at
startup, environment, timestamps and stage results. The embedded log
captures command output and failure or skip reasons. Review the log
for local paths before sharing. The report excludes build products and
separate checks run outside this script. Failed runs still generate evidence
and return exit code 1. Omit the flag to skip artifact generation.

Verified locally on November 30, 2026: all four stages passed, including 26 C
runs and six formatter groups. The current CI workflow runs the C shell suite
and Node formatter tests in separate jobs; this combined command also verifies
packaging and installed VS Code behavior locally.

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

No external test framework is required. The runner compiles six executables in
a temporary directory with C11 and warnings treated as errors. It resolves source
paths relative to the script, so the caller's working directory does not affect
fixture lookup. Successful runs remove their temporary build directory by default.
Build or test failures retain it and print its path. To inspect binaries and logs
after a successful run, use `bash tests/run-tests.sh --keep-artifacts`.

Run `bash tests/test-artifacts.sh` to verify cleanup and retention for #7
(ARK-REV-006). It runs the suite twice and simulates a compiler failure.

### Linux/WSL and line endings

With Bash and a C11 compiler installed, run `bash tests/run-tests.sh` from the
repository root, or `./run-tests.sh` from `tests/`. The runner resolves fixture
paths independently of the current directory.

Shell scripts must retain LF endings. The repository `.gitattributes` sets
`*.sh text eol=lf`, including Windows checkouts with `core.autocrlf=true`.
An error mentioning `bash\r` means CRLF reached the shebang. For an existing
copy with that problem, from the repository root in WSL:

```bash
sed -i 's/\r$//' tests/run-tests.sh
bash tests/run-tests.sh
```

Invoking Bash explicitly alone does not remove CR characters in the script body.

## Seeded validator checks

The normal C suite runs `validator.random_functions` (seed 20) and
`validator.random_delimiters` (seed 21). Each group uses xorshift32 to
generate 100,000 fixed-size 96-byte records and validates each twice.
Failures print the zero-based case number and input in hex.

Generated valid and malformed examples check expected acceptance or the
exact error and byte position. Cases include unexpected slashes, missing
semicolons, embedded NUL, nested delimiters, mismatches and delimiters
inside comments and quotes. Arbitrary inputs check repeatability and
diagnostic bounds, including EOF. These AS-VER-003 tests use standard C
and require no Git history.

## Latest C verification

On December 11, 2026, `CC=cl bash tests/run-tests.sh` passed all 278 runs
under MSVC with `/std:c11 /W4 /WX /TC`. The 266-scenario lexer suite also passed
with `/fsanitize=address /Zi` and `/link /INCREMENTAL:NO`, with no findings.
This includes shared escape decoding, quoted literals, exhaustive raw/escaped
byte matrices, exact failure spans, long literals and truncated prefixes.
RFC 0002 lexical requirements were reviewed against implementation and tests;
parser conformance and driver rendering remain pending. GCC/Clang, remote CI
and editor checks were not run for this change. See the lexer test guide for
traceability, retained artifacts and limits.

On December 10, 2026, `CC=cl bash tests/run-tests.sh` passed all 258 runs
under MSVC with `/std:c11 /W4 /WX /TC`. The lexer-only executable also passed
all 246 scenarios with `/fsanitize=address /Zi` and `/link /INCREMENTAL:NO`,
including exact-allocation truncation and randomized-input checks. No sanitizer
findings were reported. GCC/Clang, remote CI and editor checks were not run
for this lexer change. This is partial lexical verification, not parser or
full-language conformance.

## Reporting

| Group | Reported runs | Coverage |
|---|---:|---|
| Linked-list adapter | 9 | Individually selected list cases |
| Linked-list direct API | 1 | Multiple direct API assertions |
| Function validator | 1 | Example file, valid/invalid syntax, diagnostics |
| Validator buffering | 1 | Capacity boundaries and embedded NUL, plus stream errors on glibc |
| Validator allocation | 1 | Initial buffer, buffer growth, first and nested stack nodes |
| Delimiter validator | 1 | Example file, delimiters, comments, literals |
| Lexer | 266 | 92 raw-helper scenarios and 174 token/decoder scenarios |
| Driver | 10 | Lexing, syntax, resolution and warning severity |
| Parser and AST | 108 | 68 cursor, storage and expression cases plus 40 source cases including fault injection |
| Resolver | 23 | 10 scope cases and 13 module cases |
| Seeded validators | 2 | 100,000 generated inputs each for functions and delimiters |
| Total | 423 | Reported runs, not number of assertions |

The validator groups write explicit byte lengths, including embedded NUL,
and check the first diagnostic code and byte position (ARK-REV-005).
The delimiter group combines nested openers, escaped quotes, comments and
CRLF. The buffering group exercises null arguments, diagnostic reuse and
an 8192-byte function name with both a valid body and premature EOF.
The isolated `validator.allocation` executable includes the validator and
linked-list sources with test-only allocator substitutions. It assumes
4096-byte initial capacity and verifies that cleanup preserves the first
allocation error. The parser checks propagation of a
multiline comment byte error without replacing the current token (AS-LEX-002).

[Parser tests](parser/test_parser.c) construct parser state directly. They
check token access, advancement, EOF, lexical diagnostics and invalid state
(AS-VER-003, AS-VER-009). The [parser](../docs/compiler/frontend/parser/README.md)
cases check spelling spans, snapshot IDs, priming, first errors and cleanup. Expression tests also check tree shape, argument order across growth, nesting boundaries and rollback. Binary fixtures check caller-owned delimiters and 1,024 chained uses of each of the 13 operators.
[AST allocation tests](parser/test_ast_allocation.c) replace only the AST
allocator in a separate executable to fail growth after one successful allocation.

The shell runner discovers every suite's case names through `--list` and runs
each in its own process. A failed case does not prevent later cases from running.
The function validator executable also reports `validator.buffering`.
It checks lengths 0, 1 and both sides of the 4096 and 8192 byte boundaries,
including exact fits. On glibc, non-seekable `fopencookie` streams inject
I/O errors before data, inside comments and literals, after an opener or
complete function, and during partial reads. Both APIs must report the
first missing byte without retrying the failed read. Other platforms run
the portable boundary checks only. The function syntax group checks all
keyword spellings and standalone slash diagnostics.

Each executable links [test_runner.c](test_runner.c) for its entry point.
Include [test_runner.h](test_runner.h) in the suite and define `test_suite`
with an enumeration function and a flag indicating whether a fixture path is
required. Keep typed case tables and assertions private to the suite. For each
row, call `test_case` with a name prefix, suffix, callback and row index.
The callback receives the index, complete name and optional fixture path.
Return on success or exit with failure after printing an assertion diagnostic.

Use `--list` alone for discovery. For execution, pass an optional case name
followed by the fixture path if required. Omitting the name runs the entire
suite in one process and stops at the first failed assertion.

Lexer results are grouped by test file, then by production function
(`lexer_peek`, `lexer_advance`, `lexer_match`, `lexer_peek_n_ahead`,
`lexer_skip_whitespace`, or `lexer_next_token`), with each test listed beneath its function.
Subsequent function groups within the file have a preceding blank line.
Keep lexer cases in their function's table and use the naming pattern
`lexer.<function suffix>_<scenario>`, such as `lexer.advance_valid_position`.

Successful test output is saved in per-case logs; the terminal displays a `[PASS]`
line for each run. Failures display `[FAIL]`, the exit status, and the captured
output. The final summary counts successful and failed runs. Compilation failure
stops execution and displays the build log. Either compilation or test failure
produces a nonzero runner exit status.

## Verification status

On December 5, 2026, the shared source-span integration passed all 134 runs
(122 lexer scenarios, including 30 next-token scenarios) with
`CC=cl bash tests/run-tests.sh` and `/std:c11 /W4 /WX /TC`. Existing token
fixtures now check source IDs, both endpoints and unchanged error state; new
fixtures cover distinct source buffers and a multi-line covering span. See
[the source contract](../docs/compiler/frontend/common/README.md) for scope.
GCC/Clang, sanitizers and remote CI were not run for this change.

On December 4, 2026, the expanded next-token checklist passed all 132 runs
(120 lexer scenarios, including 28 next-token scenarios) with
`CC=cl bash tests/run-tests.sh` and `/std:c11 /W4 /WX /TC`. The runner selected
each case individually through discovery. No production code changed for this
test expansion; GCC, Clang and memory instrumentation were not run.

On December 4, 2026, the follow-up state and coordinate fixes passed all 124
runs (112 lexer scenarios) with `CC=cl bash tests/run-tests.sh` and
`/std:c11 /W4 /WX /TC`. This includes 20 next-token cases checking byte
coordinates, invalid positions, error preservation and coordinate overflow.
This revision was not run under GCC or Clang.

On December 4, 2026, after the `lexer_next_token` repair,
`CC=cl bash tests/run-tests.sh` passed all 117 runs (105 lexer scenarios),
using `/std:c11 /W4 /WX /TC`. The 13 new cases exercise the byte-token API;
they do not establish full lexical analysis or tracked source coordinates.

On December 4, 2026, `CC=cl bash tests/run-tests.sh` in the Visual Studio x64
developer environment passed all 104 runs with `/std:c11 /W4 /WX /TC`.
This includes 37 individually reported `lexer_skip_whitespace` scenarios.

On December 2, 2026, `CC=cl bash tests/run-tests.sh` in the Visual Studio x64
developer environment passed all 67 runs with `/std:c11 /W4 /WX /TC`.
All 55 lexer table rows are discovered, selected, logged and counted separately.
Sequence rows check each intermediate result and offset, including repeated EOF.
The executable's list, individual-selection, run-all and invalid-argument modes
were also checked.

Also on December 2, 2026, `./run-tests.sh` from `tests/` in WSL passed all
67 runs after the script was converted to LF. The default `cc` resolves to
GCC 13.3.0 (Ubuntu 13.3.0-6ubuntu2~24.04.1); builds used
`-std=c11 -Wall -Wextra -Werror -pedantic`. Artifacts were retained at
`/tmp/arken-list-tests.lnAwzp` in WSL. These results do not establish remote
CI status or language conformance.

### Historical runs

On December 1, 2026, `CC=cl bash tests/run-tests.sh` in the Visual Studio x64
developer environment passed all 27 runs with `/std:c11 /W4 /WX /TC`.
At that revision, the added `lexer.peek_n_ahead_boundaries` run checked 17 scenarios, including
arbitrary lookahead, zero distance, EOF boundaries, invalid positions, null and
empty input, overflow-sized distances, embedded zero, and unsigned bytes.
Lookahead error checks used `LEXER_INVALID_SOURCE` and `LEXER_OUT_OF_BOUNDS`
from `lexer.h` and verified null-source, EOF, and lookahead-error precedence.
Zero-distance fixtures also verified the peek/advance contract and unchanged offsets
on failure. Advance tests checked `LEXER_INVALID_ARGUMENT` for a null position
pointer and source/argument/EOF precedence.
No multi-gigabyte buffer was allocated; large valid offsets were not runtime-tested.

On November 30, 2026, `CC=cl bash tests/run-tests.sh` in the Visual Studio x64
developer environment compiled with `/std:c11 /W4 /WX /TC` and reported
**26 passed, 0 failed**, including 14 separate lexer results. The advance case
named `out_of_bounds` then duplicated the exact-end case. The December 2
refactor replaced it with a beyond-end fixture; see the
[lexer test guide](lexer/README.md) for current coverage.

The GitHub Actions workflow runs the same script in independent GCC/Ubuntu and
MSVC/Windows jobs on pushes and pull requests. The Windows job initializes the
Visual Studio x64 developer environment and invokes Git Bash with `CC=cl`.
Neither job cancels the other on failure. Local results do not establish the remote CI result.
Clang has not been run locally. These are prototype
tests, not proof of language conformance or ownership-model soundness.

See [lexer tests](lexer/README.md), [linked-list tests](linked_list/README.md), and
[validator documentation](../docs/compiler/frontend/validator/README.md) for scope.

## Separate VS Code extension checks

The 134 current runs above cover the C frontend only. The editor extension has its own
checks in [tools/vscode/tests](../tools/vscode/tests), independent of the shell
runner. From the repository root:

```sh
cd tools/vscode
npm ci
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

The [current CI workflow](../.github/workflows/tests.yml) runs the C suite with
GCC on Ubuntu and MSVC on Windows, plus formatter tests with Node 24 in a separate
Ubuntu job. CI packages the VSIX and runs native snippets. Installed VS Code checks remain local. The recorded editor
results are local evidence; workflow configuration alone does not establish a
passing remote run or compiler/language conformance.
