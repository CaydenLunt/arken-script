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
  for identifiers, literals, groups, calls, member access, indexing, unary and binary expressions with source spans.
- A function-syntax validator for a small experimental grammar.
- A delimiter validator backed by a linked-list stack.

The parser and both validator checks use the shared lexer.
The [driver](compiler/driver.c) checks lexical validity only. Ownership checking,
native code generation, concurrency, watchdogs, and WireForge integration remain
design work. Backend and other unresolved architectural choices remain open.

## Check source files

From the repository root with a C11 compiler, run

```sh
cc -std=c11 compiler/driver.c compiler/frontend/lexer/lexer.c -o arken
./arken source.ark another.ark
```

Each argument receives a zero-based source ID for this invocation. The driver
borrows paths from the argument list, reads each file in binary mode and owns
its immutable snapshot until the strict lexer finishes. It frees the buffer
before processing the next path. Empty files reach EOF successfully.
Success means all inputs passed lexical checks. Parsing and code generation
are outside this command's current scope.

The driver resolves the first lexical error per file by its span ID and prints
`path:line:column: error: message` to stderr using one-based byte coordinates.
File and resource failures use `path: error: message` without invented coordinates.
Missing arguments produce usage alone. Any failure yields a nonzero exit status,
even if later files succeed.

## Run all checks on Windows

From the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests/run-all.ps1
```

The [combined runner](tests/run-all.ps1) runs C tests, formatter tests, VSIX
packaging and isolated VS Code integration checks, then prints a stage summary.
See the [test guide](tests/README.md#run-all-checks-on-windows) for prerequisites,
options and failure behavior.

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

The runner reports 350 test runs across nine linked-list cases, one linked-list API
group, six validator groups, 266 lexer runs and 68 parser and AST cases.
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

## Documentation

- [Draft RFCs and planned specifications](docs/rfc/README.md)
- [Shared source positions, spans and identity](docs/compiler/frontend/common/README.md)
- [Lexer helper API and implementation status](docs/compiler/frontend/lexer/README.md)
- [Validator grammar, diagnostics, and limitations](docs/compiler/frontend/validator/README.md)
- [Lexer test cases](tests/lexer/README.md)
- [Linked-list tests and adapter behavior](tests/linked_list/README.md)

## VS Code extension

[Arken Script Language Support 0.2.1](tools/vscode/README.md) provides `.ark`
recognition, provisional TextMate highlighting, snippets, an icon, and conservative
indentation formatting. Source is in `tools/vscode/`. The guide covers packaging,
installation, editor settings, and development. No compiler diagnostics are
integrated; highlighted syntax does not imply compiler support or approval.

From `tools/vscode/`:

```sh
npm test
npm run package
code --install-extension arken-script-0.2.1.vsix
```

Packaging needs Node.js/npm and a cached official VSCE packager; see the guide
for setup. The generated VSIX is ignored by Git. Six formatter test groups and
installation/formatting checks in VS Code 1.148.0 passed on November 30, 2026.
These are separate from the C test totals. CI runs the formatter tests; VSIX
packaging and installed-extension checks remain local. See
the [verification record](tools/vscode/tests/VERIFICATION.md) for exact commands,
artifact identity, and limits, including unverified visual appearance.
