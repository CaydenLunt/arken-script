# arken-script
Arken Script is a proposed native-compiled, object-oriented systems programming
language combining Java-inspired syntax with Rust-inspired safety and planned
WireForge networking. The language design remains a draft.

## Current implementation

The repository contains C frontend prototypes and a shell test runner, not a
complete compiler or runtime:

- Two lexer byte-access helpers, `lexer_peek` and `lexer_advance`, with 14 unit tests. Token emission,
  source spans, and a complete lexical grammar are not implemented in this module.
- A streaming function-syntax validator for a small experimental grammar.
- A delimiter validator backed by a linked-list stack.

The validator currently uses its own scanning logic; it does not call the new
lexer helpers. There is no standalone compiler executable. Ownership checking,
native code generation, concurrency, watchdogs, and WireForge integration remain
design work. Backend and other unresolved architectural choices remain open.

## Tests

From a Bash shell at the repository root, with a C compiler available:

```bash
bash tests/run-tests.sh
```

The compiler defaults to `cc`. On Windows, use Git Bash with the Visual Studio
developer environment loaded:

```bash
CC=cl bash tests/run-tests.sh
```

The runner reports 26 test runs: nine linked-list cases, one linked-list API
group, two validator groups, and 14 individual lexer cases. The latest local
run on November 30, 2026 passed all 26 under MSVC. Lexer results are grouped by
test file and then by production function. See the
[test guide](tests/README.md) for setup, reporting, and verification limits.

## Documentation

- [Draft RFCs and planned specifications](docs/rfc/README.md)
- [Lexer helper API and implementation status](docs/compiler/frontend/lexer/README.md)
- [Validator grammar, diagnostics, and limitations](docs/compiler/frontend/validator/README.md)
- [Lexer test cases](tests/lexer/README.md)
- [Linked-list tests and adapter behavior](tests/linked_list/README.md)
