# arken-script
Arken Script is a proposed native-compiled, verification-oriented systems programming
language with class-based encapsulation and explicit composition, combining Java-inspired syntax with Rust-inspired safety and planned
WireForge networking. The language design remains a draft.

## Current implementation

The repository contains C frontend prototypes, a shell test runner, and a
VS Code extension. It does not yet contain a complete compiler or runtime.
The implemented frontend components are:

- Raw lexer byte access and whitespace helpers, plus classified identifiers,
  keywords, decimal numbers, operators/punctuation, comments and exact token/error
  spans under approved RFC 0002, including strings, characters and shared escape
  decoding. The suite contains 266 lexer scenarios.
- An in-memory [parser and AST owner](docs/compiler/frontend/parser/README.md)
  for complete RFC 0002 files, functions, statements and expressions with spans.
- [Name resolution](docs/compiler/frontend/resolution.md) for functions, nested
  scopes and explicit module metadata.
- [Semantic checks](docs/compiler/frontend/semantics.md) for primitive types,
  calls, control flow and initialization, plus host APIs for results and classes.
- A function-syntax validator for a small experimental grammar.
- A delimiter validator backed by a linked-list stack.

The parser and both validator checks use the shared lexer.
The [driver](compiler/driver.c) defaults to lexical checks. Ownership checking,
concurrency, watchdogs, and WireForge integration remain design work.
The [initial backend](docs/rfc/ARK-RFC-0005.md) generates Linux x86-64
System V objects and executables through C11 and GCC for integer and boolean functions.

## Check source files

From the repository root with a C11 compiler, run

```sh
cc -std=c11 compiler/driver.c compiler/frontend/lexer/lexer.c \
   compiler/frontend/ast/ast.c compiler/frontend/parser/parser.c \
   compiler/frontend/resolver.c compiler/frontend/semantic.c \
   compiler/ir/lower.c compiler/ir/verify.c compiler/ir/dump.c \
   compiler/backend/c11.c -o arken
./arken source.ark another.ark
./arken --parse source.ark
./arken --resolve source.ark
./arken --check source.ark
./arken --dump-ir source.ark
./arken -Wshadow source.ark
./arken -Werror=shadow source.ark
```

On Linux x86-64 with GCC, run `bash compiler/emit-object.sh source.ark output.o`
after building the driver. Set `ARKEN` to override `./arken`. Inspect the
generated C with `./arken --emit-c source.ark`. Both commands take one source.
Only use the object after exit status zero. Failures leave any prior output
in place. See [native limits and tests](tests/README.md#native-objects).

Each argument receives a zero-based source ID for this invocation. The driver
borrows paths from the argument list, reads each file in binary mode and owns
its immutable snapshot through the selected checks. It frees the buffer
before processing the next path. Empty files reach EOF successfully.
Without flags the driver checks tokens. `--parse` checks complete syntax.
`--resolve` adds single-file name resolution. Each shadow flag implies
resolution. `-Wshadow` warns and `-Werror=shadow` fails on shadowing even
if both flags appear. Put options before paths and use `--` to end options.
Files are independent. Multi-file imports use the C resolver API.
`--check` includes resolution and checks primitive types, calls, return paths,
loop exits and initialization. `--dump-ir` also lowers and verifies the
[typed intermediate representation](docs/compiler/ir.md) and prints it to
stdout.

## Structured diagnostics

Use `./arken --diagnostics=json --check source.ark` for editor checks (#83,
AS-CMP-009). Place options before files. Without the flag the driver keeps
its existing text diagnostics. With the flag stderr is newline-delimited
JSON, one version 1 object per finding, including related notes. A clean
check emits nothing. Exit 0 means success (warnings allowed), 1 means
failure, including invalid usage or file access. Generated IR and C go
only to stdout. Discard generated output on failure.

```json
{"version":1,"severity":"error","message":"type mismatch","sourceId":0,"path":"bad.ark","range":{"start":{"offset":19,"line":2,"column":8},"end":{"offset":23,"line":2,"column":12}}}
```

- Required fields are integer `version`, string `message` and `severity` equal
  to `error`, `warning` or `note`. Related notes immediately follow their
  finding. Use `-Wshadow` for warnings or `-Werror=shadow` for errors.
- File findings include `sourceId`, the zero-based file argument index,
  and `path`, the original argument with each byte mapped to U+0000 through
  U+00FF. Use the index for editor identity. To recover a non-ASCII path,
  decode those bytes using the host argument encoding. Invocation errors
  omit both fields.
- Optional `range` is half-open. Both positions have zero-based byte
  `offset` and one-based byte `line` and `column`. LF starts a new line.
  CR and tab each count as one byte. EOF can have an empty range. File
  open errors have no range. Convert byte positions before using UTF-16 APIs.
- `--check` treats files independently. For cross-file calls use
  `./arken --diagnostics=json --emit-program main.ark lib.ark > program.c`.
  Program diagnostics map back to the original files. The JSON contract
  covers the driver only. GCC and linker output from shell scripts is separate.

## Compile Hello World

From the repository root on Linux x86-64, run `bash tests/target/hello.sh`
to build a fresh compiler and verify [Hello World](examples/hello.ark).
With the driver built above, keep and run the executable with
`bash compiler/link.sh --run ./hello examples/hello.ark`.
See the [CI artifact and verification guide](tests/README.md#hello-world-compile-test).

## Link and run a native program

After building the driver above, use Linux x86-64 and GCC from the repository root.

```sh
printf '%s\n' 'int32 main(){return greet();}' > main.ark
printf '%s\n' 'int32 greet(){return write_stdout("Hello, World!\n");}' > greet.ark
bash compiler/link.sh --run ./hello main.ark greet.ark
```

Omit `--run` to build only. The script uses `ARKEN` or `./arken` and
publishes the executable only after a successful link. A failed build leaves
any previous executable untouched and skips execution. With `--run`, the
script returns the program status after a successful build.

In this mode only, `--emit-program` checks independent source snapshots
together as one function namespace. Supply exactly one `int32 main()`.
GCC compiles a separate object per source, plus startup and the private
output helper. See [startup and ABI](docs/rfc/ARK-RFC-0005.md#1-approved-scope)
and [clean verification](tests/README.md#native-programs).

The driver resolves the first lexical or syntax error per file by its span ID and prints
`path:line:column: error: message` to stderr using one-based byte coordinates.
File and resource failures use `path: error: message` without invented coordinates.
Missing arguments produce usage alone. Any failure yields a nonzero exit status,
even if later files succeed.

## Run all checks on Windows

From the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests/run-all.ps1
```

The [combined runner](tests/run-all.ps1) runs frontend tests, Backend in WSL, formatter tests, VSIX
packaging and isolated VS Code integration checks, then prints a stage summary.
See the [test guide](tests/README.md#run-all-checks-on-windows) for prerequisites,
options and failure behavior.

## Backend

Run `bash tests/target/native.sh` on Linux x86-64 with GCC and binutils.
The [Backend report](tests/README.md#native-objects) lists individual
checks, timings, failures and totals. On Windows, pass `--gen-artifact`
to the combined runner for separate Backend and combined HTML reports.

## C formatting

Use **clang-format 18** for C sources and headers. CI uses Ubuntu 24.04
and the `clang-format-18` package. The script looks up `clang-format` on
your PATH. From the repository root, verify the major version and run the
read-only check before pushing.

```bash
clang-format --version
bash ./format-c.sh --check
```

Omit `--check` to apply formatting in place.

Enable the pre-commit hook once per clone with `git config --local core.hooksPath .githooks`.
It runs `bash ./format-c.sh --check` on a copy of the staged tree before each
commit. If the check fails, run `bash ./format-c.sh`, review the changes and
stage the fixes. Git for Windows falls back to WSL when clang-format is
missing from PATH.

## C frontend tests

From a Bash shell at the repository root, with a C compiler available:

```bash
bash tests/run-tests.sh
```

The compiler defaults to `cc`. On Windows, use Git Bash with the Visual Studio
developer environment loaded:

```bash
CC=cl bash tests/run-tests.sh
```

The runner covers driver checks, linked lists, validators, the lexer,
parser, AST, resolver and semantic analysis.
The earlier 278 runs passed locally under
MSVC on December 11, 2026; the 266 lexer scenarios also passed under MSVC
AddressSanitizer. The earlier December 4, 2026 local MSVC
run passed all 104. The December 2 WSL/GCC 13.3.0 run covered the earlier 67-run
suite. CI runs the C suite independently with GCC on Ubuntu and MSVC on Windows
on pushes and pull requests; remote results have not been verified here.
Lexer results are grouped by
test file and then by production function. See the
[test guide](tests/README.md) for setup, reporting, and verification limits. Shell scripts retain LF endings
through `.gitattributes` so direct execution also works in WSL.

## Compiler benchmarks

Run the [standalone frontend benchmarks](benchmarks/README.md) with Python 3
and an optimizing C11 compiler. See the [initial measurements](benchmarks/BASELINE.md)
for scaling results and limitations. Benchmarks run separately from CI.

## Documentation

- [Draft RFCs and planned specifications](docs/rfc/README.md)
- [Shared source positions, spans and identity](docs/compiler/frontend/common/README.md)
- [Lexer helper API and implementation status](docs/compiler/frontend/lexer/README.md)
- [Validator grammar, diagnostics, and limitations](docs/compiler/frontend/validator/README.md)
- [Lexer test cases](tests/lexer/README.md)
- [Linked-list tests and adapter behavior](tests/linked_list/README.md)

## VS Code extension

[Arken Script Language Support 0.3.0](tools/vscode/README.md) provides `.ark`
recognition, provisional TextMate highlighting, snippets, an icon, and conservative
indentation formatting. Source is in `tools/vscode/`. The guide covers packaging,
installation, editor settings, and development. No compiler diagnostics are
integrated; highlighted syntax does not imply compiler support or approval.

From `tools/vscode/`:

```sh
npm ci
npm test
npm run package
code --install-extension arken-script-0.3.0.vsix
```

Node 24 and npm install the locked packager. CI runs editor tests, compiles
the snippet defaults and inspects the VSIX. See the [verification record](tools/vscode/tests/VERIFICATION.md)
for local host checks and limitations.
