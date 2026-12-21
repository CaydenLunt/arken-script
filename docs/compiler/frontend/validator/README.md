# Function syntax validator prototype

This implements syntax checking for the forms in `compiler/example_files/braces.ark`.
It is an experimental subset, not a finalized Arken grammar or a complete compiler.
RFC 0001 remains a draft. RFC 0002 v1.0.0 is approved.

## Supported input

```text
source    = function*
function  = (identifier | "void") identifier "(" parameters? ")" "{" statement* "}"
parameters = identifier identifier ("," identifier identifier)*
statement = "return" ";"
identifier = [A-Za-z_][A-Za-z_0-9]*, excluding "return" and "void"
```

Whitespace, `//` comments, and non-nesting `/* ... */` comments are accepted between
tokens. An empty or comment-only file is accepted. Identifiers are case-sensitive.
Positions use one-based byte columns, with LF starting a new line; CRLF is accepted
as whitespace, and tabs count as one byte. Other keyword reservations, Unicode
identifiers, and comment nesting remain outside this prototype's grammar.

The parser rejects unsupported constructs rather than silently skipping them.
Expressions, return values, local declarations, nested blocks, classes, imports,
strings, and character literals are not implemented. It does not resolve types,
check duplicate functions, or require a value when returning from a non-void
function. Thus the placeholder types and repeated function names in the example
are accepted syntactically, without asserting semantic validity.

Both validators read from the current position of a caller-owned stream.
They never seek, clear stream errors, or close the stream. They buffer the
remaining input before validation, including on non-seekable streams.
At capacity a one-byte read distinguishes EOF from more input. Empty input
needs no heap buffer. The first byte triggers a 4096-byte allocation, then
capacity doubles with overflow checks. Each validator frees its buffer on
every exit. Allocation failure reports `out of memory reading source` at 1:1.

A stream error takes precedence over any syntax, delimiter or lexical error
in the incomplete prefix. Neither validator tokenizes that prefix. The
diagnostic `source read failed` points immediately after all bytes received,
including a partial read. Positions start at 1:1 and only LF starts a new line.
An error already set on entry is reported at 1:1. Only the failure path
rescans the prefix to compute the position. Memory usage remains O(input size).

Both validators report `unexpected NUL byte` at the first raw zero byte reached
in valid input, including skipped comments and, for delimiter checks, quoted
text and escapes (AS-LEX-002). An earlier syntax error takes precedence.
Textual `\0` contains no raw zero byte. Neither validator decodes escapes.

Both checks use the [shared lexer](../lexer/README.md) and take diagnostic
positions from token or error spans (AS-LEX-005, AS-LEX-009, AS-LEX-010).
Function mode leaves quotes unsupported so syntax errors point at the opening
quote. The validator accepts classified keywords other than `void` and `return`
in identifier positions to preserve the experimental grammar. The lexer
classifies keyword tokens using its spelling table, independent of enum order.
Only function validation reports `unexpected '/' in function syntax` at a
slash token. The lexer consumes comments before this check.

## Delimiter validation

`validator_validate_delimiters` performs a separate structural check, used for
`compiler/example_files/example.ark`. It balances parentheses, brackets, and
braces using the existing linked list as a stack. Delimiters inside line comments,
non-nesting block comments, strings, and character literals are ignored. Backslash
escapes consume the next byte inside a literal. Unterminated comments/literals,
raw newlines in literals, unexpected closers, mismatched closers, and unclosed
openers produce diagnostics. Unclosed openers are reported at their opening position.
Stack nodes are cleared on both success and failure.

This function does not parse classes, expressions, or statements, validate escape
spellings or character-literal length, or establish that the file has valid Arken
syntax. These remain outside the implemented grammar.

## Diagnostic codes

Both checks require a writable `ValidatorDiagnostic`. Passing NULL for that
output returns false without a report. With an output, success returns true
and clears the code, line, column and message. Failure returns false and
preserves the first error, including during delimiter stack cleanup.

| ValidatorDiagnosticCode | Value | Meaning |
|---|---:|---|
| `VALIDATOR_DIAG_NONE` | 0 | Success |
| `VALIDATOR_DIAG_LEXICAL` | 1 | Lexer rejection in either mode |
| `VALIDATOR_DIAG_DELIMITER` | 2 | Unexpected, mismatched or unclosed delimiter in structural mode |
| `VALIDATOR_DIAG_SYNTAX` | 3 | Function grammar failure, including an unexpected slash or missing delimiter |
| `VALIDATOR_DIAG_IO` | 4 | NULL source stream or read failure |
| `VALIDATOR_DIAG_ALLOCATION` | 5 | Source buffer growth or delimiter stack allocation failed |
| `VALIDATOR_DIAG_POSITION_OVERFLOW` | 6 | Source position overflow |

CLI and editor adapters can switch on `diagnostic.code` and display the
borrowed static `message` unchanged. Use a generic error for unknown codes.
Attach the caller's filename and convert the one-based line and byte column
relative to the stream's starting position to the editor's coordinate system.

Issue #21 awaits the compiler reporting interface in #25. To verify AS-CMP-009,
exercise two files with the same error at the same coordinates and check each
rendered filename, line, byte column and message. Also exercise a failure
without a source position, such as a file that cannot be opened. The driver
will need to specify how it renders that case. A validator fallback position
alone does not establish an applicable source location.

For structural errors, use `validator_format_diagnostic(&diagnostic, buffer, capacity)`
to render the details into caller-owned storage. It follows `snprintf` length and
truncation rules and returns -1 for a missing message or invalid buffer.
For `([)]`, the primary position is 1:3 and the formatted message is
`mismatched closing delimiter: got ')', expected ']' for opener at 1:2`.
Editors can read `actual_closer`, `expected_closer`, `opening_line` and
`opening_column` directly. An unexpected closer has no opener or expected closer.
An unclosed opener has no actual closer and is itself the primary position.
Absent fields are zero. The static message remains available for existing callers.

The lexer separately exposes error kinds
and spans. Rebuild C clients because the structure grew. These values are
local to the validator API pending RFC 0005.

## Relationship to editor tooling

The [VS Code extension](../../../../tools/vscode/README.md) does not call either
validator API. Its highlighting and snippets cover draft examples beyond this
function-syntax subset, so highlighted source may still be rejected here.
The JavaScript formatter independently scans delimiters, comments and literals;
it leaves malformed delimiters, unterminated tokens and raw-newline literals
unchanged. That conservative behavior does not define the language grammar.

The C diagnostic structure is available to C callers, but the extension has no
compiler diagnostics integration. A suitable tooling interface and source-location
contract remain prerequisites. See the
[extension verification record](../../../../tools/vscode/tests/VERIFICATION.md)
for editor checks, which are separate from the C tests below.

## Running the tests

From the repository root:

```sh
bash tests/run-tests.sh
```

The validator is a reusable component with no standalone executable or `main.c`.
The runner builds the C test programs linked directly with `lexer.c`, `validator.c` and
`linked_list.c`. It supplies `braces.ark` to `test_validator.c` and `example.ark`
to `test_delimiters.c` as path arguments. Each test opens its file, passes the
stream to the appropriate validator function, checks the result, and closes it.
The tests also exercise invalid input and diagnostic positions using temporary
streams. Validation functions return a boolean and a diagnostic; callers own file
paths, file opening, and reporting.

Use `CC=cl` in Git Bash with a Visual Studio developer environment for MSVC.
The runner prints the temporary build directory and exits nonzero on a failed
test or compilation. The existing GitHub Actions workflow runs the same suite.

The [shared test guide](../../../../tests/README.md) describes the function,
buffering and delimiter groups. Stream fault injection runs only on glibc.
The December 2, 2026 local MSVC and WSL/GCC 13.3.0 runs each passed all 67 runs.
The expanded 104-run suite, including both validator groups, passed locally
under MSVC on December 4, 2026.

## Verification and traceability

| Draft requirement | Prototype coverage | Verification |
|---|---|---|
| AS-SYN-002, AS-SYN-003 | Function braces and return semicolons | Positive and negative syntax tests |
| AS-SYN-007 | Line and block comments | Ignored delimiters in comments; unterminated comment rejection |
| AS-SYN-009 | Limited standalone functions | Parameters, multiple functions, and repository example |
| AS-CMP-002, AS-CMP-003 | Shared tokenization and subset parsing | Valid input and malformed/token boundary cases |
| AS-CMP-009 | Diagnostic line and column; file identity belongs to the caller | Exact slash and read-error positions through the validator API. Filename rendering (#21) awaits the #25 reporting hook. |
| AS-VER-003, AS-VER-006 | Direct API tests for this subset and example files | `tests/validator/test_validator.c`, `test_delimiters.c`, and shell runner |

These checks support the grammar/minimal-compiler milestones; they do not establish
full conformance to the referenced draft requirements. Dependencies are the C11
standard library and the existing shell test harness. Broader language syntax
depends on future RFC 0002 decisions.

TDD evidence: the tests first compiled against a rejecting stub and failed the
valid-input assertion while linked-list tests passed. After implementation, the
full shell runner passed under Visual Studio 2026 MSVC with C11 and warnings as
errors, including the actual examples and direct API negative cases. On December 2,
2026, both validator groups also passed under WSL/GCC 13.3.0 via direct execution
of `./run-tests.sh` from `tests/`. This local run does not establish remote CI
status. In those historical runs, read-error injection, fuzzing,
and exhaustive resource-boundary testing are not included.

Delimiter-validation tests likewise failed against a rejecting stub before implementation.
The expanded suite passed under MSVC, including `example.ark`, nested/mismatched
delimiters, division, comments, escaped quotes/backslashes, and unterminated literals.
These tests extend partial AS-SYN-002, AS-SYN-007, AS-CMP-009, and AS-VER-003 coverage;
they do not add or approve normative language semantics.
