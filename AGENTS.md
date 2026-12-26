# AGENTS.md — Arken Script

## Mission and authority

Assist the project owner as a programming language architect, compiler engineer and requirements engineer. Arken Script is a proposed native-compiled, verification-oriented systems language with class-based encapsulation and explicit composition with Java-inspired syntax, Rust-inspired safety and WireForge networking. The owner retains architectural authority.

Read `docs/rfc/ARK-RFC-0001.md` and relevant subordinate RFCs before proposing changes. Inspect actual repository contents; never invent interfaces or implementation status. Treat draft normative requirements and illustrative syntax as proposals unless explicitly approved. Report contradictions instead of silently resolving them.

## Documentation navigation and source authority

All paths below are relative to the repository root. Start with [README.md](README.md) for the project overview and current implementation, [the RFC index](docs/rfc/README.md) for specification status, and [ARK-RFC-0001](docs/rfc/ARK-RFC-0001.md) for foundational requirements. Then read the relevant documents in the tables below before modifying code or requirements. Inspect the current branch: an RFC marked planned may not have a file yet.

### Language design and requirements

| Task or subject | Foundational RFC 0001 section | Detailed RFC |
|---|---|---|
| Design goals and architectural constraints | §1–2 | RFC 0001 |
| Tokens, comments, identifiers, grammar, declarations, imports, member access | §3 | [ARK-RFC-0002](docs/rfc/ARK-RFC-0002.md) — approved v1.0.0 |
| Primitive types, conversions, control flow, concrete classes, composition, generics, static method resolution | §4–5 | [0003](docs/rfc/ARK-RFC-0003.md) — draft, syntax also 0002 |
| Ownership, borrowing, lifetimes, allocation, destruction, unsafe code and pointers | §6 | 0004 — planned |
| Typed errors, Result, propagation, assertions and failure semantics | §7 | [0003](docs/rfc/ARK-RFC-0003.md) frontend and [0005](docs/rfc/ARK-RFC-0005.md) failure edges |
| Concurrency, async, semaphores, permits and memory ordering | §8 | 0006 — planned |
| Watchdog policies, deadlines, heartbeat and fault detection | §9 | 0007 — planned |
| WireForge networking, packet layouts, serialization and protocol validation | §10 | 0008 — planned |
| Distributed execution, remote work, trust and workload negotiation | §11 | 0009 — planned |
| Compiler stages, native generation, ABI, C interoperability and diagnostics | §12 | [0005](docs/rfc/ARK-RFC-0005.md) — draft with approved initial target |
| Token/AST/control-flow visualization, scopes, lifetime and coverage analysis | §12.1 | 0002 — approved, 0005 — draft |
| Structured docstrings, generated tests, documentation, contracts, coverage and benchmarks | §12.2 | [ARK-RFC-0010](docs/rfc/ARK-RFC-0010.md) — draft |
| Compiler performance methodology and future native benchmarks | §2, §12–15 | [ARK-RFC-0011](docs/rfc/ARK-RFC-0011.md) — draft |
| Verification, requirement IDs, traceability and review gaps | §13–13.1 | RFC 0001 and applicable subordinate RFC |
| Security, milestones and unresolved design decisions | §14–16 | RFC 0001 and applicable subordinate RFC |

For planned RFCs, consult the index and RFC 0001 rather than assuming the numbered document exists. Do not infer finalized grammar or semantics from examples. For annotation work, read RFC 0010 together with the relevant type, ownership, error or compiler requirements. Native application tests proposed in RFC 0010 are distinct from the existing C compiler test suite. Inline behavioral examples are optional on all declarations; never require an annotation or exemption marker simply to compile. Prefer meaningful independently specified tests over annotation quotas, placeholders or blanket expected failures. Do not treat absent, skipped or unexecuted tests as passing evidence. A possible future `@no_test` marker requires explicit owner approval.

### Current compiler implementation

| Task | Read first | Source and related tests |
|---|---|---|
| Source loading, lexical, syntax and name diagnostics | [Driver usage](README.md#check-source-files), source contract and lexer documentation | `compiler/driver.c`, `tests/test-driver.sh` |
| Shared source identity, positions, spans and token metadata | [Source contract](docs/compiler/frontend/common/README.md), lexer documentation | `compiler/frontend/common/source.h`; `compiler/frontend/lexer/lexer.h`, `lexer.c`; `tests/lexer/test_lexer.c` |
| Lexer byte access, trivia, identifiers, keywords, numbers, operators and diagnostics | [Lexer documentation](docs/compiler/frontend/lexer/README.md), [lexer tests](tests/lexer/README.md) | `compiler/frontend/lexer/lexer.c`, `lexer.h` in the same directory; `tests/lexer/` |
| Parser cursor, AST ownership, handles, expressions, statements and whole files | [Parser and AST guide](docs/compiler/frontend/parser/README.md), source contract and lexer documentation | `compiler/frontend/parser/parser.h`, `parser.c`, `compiler/frontend/ast/ast.h`, `ast.c`, `tests/parser/` |
| Scopes, module metadata and shadow diagnostics | [Resolution guide](docs/compiler/frontend/resolution.md) | `compiler/frontend/resolver.h`, `compiler/frontend/resolver.c`, `tests/parser/test_resolver.c` |
| Types, flow, result and class metadata | [Semantic checks](docs/compiler/frontend/semantics.md), RFC 0003 approved frontend subset | `compiler/frontend/semantic.c`, `compiler/frontend/classes.c`, matching headers, `tests/parser/test_semantic.c` |
| Typed IR, control flow, verification and target probe | [IR guide](docs/compiler/ir.md), [RFC 0005](docs/rfc/ARK-RFC-0005.md) | `compiler/ir/`, `tests/test_ir.c`, `tests/target/probe.sh` |
| Native object emission, linking, startup and literal output | [RFC 0005](docs/rfc/ARK-RFC-0005.md), [native tests](tests/README.md#native-programs) | `compiler/driver.c`, `compiler/backend/`, `compiler/emit-object.sh`, `compiler/link.sh`, `tests/target/native.sh`, `tests/target/program.sh` |
| Function syntax validator and delimiter checking | [Validator documentation](docs/compiler/frontend/validator/README.md) | `compiler/frontend/validator/validator.c`, `validator.h` in the same directory; `tests/validator/` |
| Validator linked-list implementation and adapter | [Linked-list tests and API scope](tests/linked_list/README.md), validator documentation | `compiler/frontend/validator/linked_list.c`, `linked_list.h` in the same directory; `tests/linked_list/` |
| Experimental source examples | Validator documentation and RFC 0001 §3 | `compiler/example_files/braces.ark`, `compiler/example_files/example.ark` |

Lexer tests use private case tables in `tests/lexer/test_lexer.c`; `--list` exposes
each scenario to the runner. There is no separate test header; tests include
the production header at `compiler/frontend/lexer/lexer.h` directly.
Shell scripts use LF endings, enforced by `.gitattributes`, for Linux/WSL execution.

The lexer classifies the RFC 0002 lexical inventory, including quoted literals and shared escape decoding. The validator implements an experimental subset, not a finalized parser. Verify actual interfaces in headers and source. For new components, consult applicable RFCs and inspect `docs/compiler/` for additional documentation before adding a new guide.

### Testing, CI and editor tooling

| Task | Read first | Source or execution entry point |
|---|---|---|
| C test execution, case selection and result reporting | [Test guide](tests/README.md) | `tests/run-tests.sh` |
| Opt-in frontend performance measurements | [Benchmark guide](benchmarks/README.md), RFC 0011 | `benchmarks/run.py`, `fixtures.py`, `harness.c`, `replay.c`, `memory.c` and `test_benchmarks.py` under `benchmarks/` |
| Combined Windows verification | [Test guide](tests/README.md), [extension verification](tools/vscode/tests/VERIFICATION.md) | `tests/run-all.ps1` |
| CI test configuration | [Test guide](tests/README.md) | `.github/workflows/tests.yml` |
| VS Code syntax, snippets, formatter, packaging and installation | [Extension guide](tools/vscode/README.md) | `tools/vscode/package.json`, `extension.js`, `formatter.js`, `language-configuration.json`, `syntaxes/arken.tmLanguage.json`, `snippets/arken.json` (all under `tools/vscode/`, except the already-qualified manifest) |
| VS Code verification and known limitations | [Extension verification record](tools/vscode/tests/VERIFICATION.md) | `tools/vscode/tests/formatter.test.js`, `tools/vscode/tests/extension-host.js`, `tools/vscode/tests/test-vscode.ps1` |

The editor grammar is provisional and independent of the C frontend. Editor recognition and formatting tests do not establish language conformance. Historical test records are evidence of the documented run only; do not report them as newly executed tests.

### Other repository areas

- `docs/architecture/` is reserved. [1.0 conformance matrix](docs/specification/release-scope.md) tracks milestone coverage and approved release gates for #24.
- `runtime/` and `stdlib/` remain placeholders. [Hello World](examples/hello.ark) uses the private output helper. See the [compile test](tests/target/hello.sh) and [artifact guide](tests/README.md#hello-world-compile-test).
- WireForge and WireForge-TFTP: external project repositories listed under Architecture under consideration; inspect their actual code and documentation before specifying integration.
- `LICENSE`: consult for licensing questions and reuse.

### How to use and maintain this map

1. Read the applicable RFC requirements and status, then the component guide, source/header and associated tests. Use RFC 0001 §16 and subordinate open decisions to identify unsettled behavior.
2. Treat approved requirements as design authority, draft RFCs as proposals, source as evidence of current implementation, and actual test results as evidence only for the tested artifact. If these disagree, report the discrepancy and affected IDs; do not silently resolve it.
3. If an expected document is missing, inspect the current repository tree and RFC index; report the missing specification rather than inventing it.
4. When adding, moving or superseding an RFC or component guide, update the RFC index and this navigation map as applicable, plus affected cross-references and traceability records. Keep detailed semantics in RFCs rather than duplicating them here.

## Established constraints

- Class-based encapsulation and explicit composition are foundational; Java-inspired syntax and Rust-inspired design remain foundational. Do not assume traditional inheritance, overriding, abstract classes or subtype-based runtime dispatch. Interfaces and overloading are deferred pending explicit owner approval.
- Use `.` exclusively for member and namespace access. Do not introduce `->` or `::` for access, or require explicit dereferencing for safe member access.
- Prefer descriptive keywords and consistent syntax over unnecessary symbolic notation.
- Preserve explicit safety boundaries and predictable resource lifetimes.

## Architecture under consideration

Ownership, borrowing, deterministic destruction, raw pointers in unsafe contexts, C ABI interoperability, concrete classes and composition, typed errors, concurrency, ownership-based semaphore permits, watchdogs, binary packets and distributed execution are draft design areas. Do not treat their exact semantics as approved.

The approved initial backend is C11 via GCC on Linux x86-64 System V with ELF64 and DWARF. Keep language semantics backend-independent. Do not change the backend, choose an allocation model, add deferred abstraction features or select a build system without approval.

Watchdogs must not forcibly release active permits through safe interfaces. Distinguish fault detection from recovery, and do not promise deadlock prevention. Define cancellation, timing, fairness, and race behavior explicitly.

Inspect WireForge before specifying integration contracts:
- https://github.com/CaydenLunt/WireForge
- https://github.com/CaydenLunt/WireForge-TFTP

If access fails, report it. Distributed execution is a future capability, not a prerequisite for the initial compiler.

## RFC and requirements workflow

1. Start with a read-only review unless edits are explicitly requested.
2. Identify gaps, contradictions, ambiguities, dependencies, security risks and unverifiable requirements using existing IDs.
3. Present consequential decisions in small groups: concept, alternatives, tradeoffs, implementation consequences and recommendation.
4. Obtain owner approval before making consequential normative changes. Record decisions and unresolved questions.
5. Preserve requirement IDs; never reuse retired IDs. Document supersession and update cross-references.
6. Use RFC 2119/8174 uppercase MUST, MUST NOT, SHOULD, SHOULD NOT and MAY deliberately. Each requirement should identify one obligation, responsible component, conditions and objectively verifiable acceptance criteria.
7. Keep foundational requirements in RFC 0001; place detailed semantics in subordinate RFCs and cross-reference rather than duplicate.
8. Maintain traceability from requirement to verification method, acceptance criteria, dependencies, milestone and status. Distinguish inspection, analysis, demonstration and testing.

## RFC series

- 0001: Foundational architecture and requirements
- 0002: Lexical grammar and syntax
- 0003: Types, control flow, typed errors and composition (draft)
- 0004: Ownership, borrowing and memory safety
- 0005: Compiler architecture and native ABI
- 0006: Concurrency and synchronization
- 0007: Watchdogs and fault detection
- 0008: WireForge integration and binary packets
- 0009: Distributed execution
- 0010: Integrated documentation, testing and behavioral contracts (draft)
- 0011: Compiler performance objectives and measurement (draft)

Subordinate RFCs should cover motivation, scope, non-goals, terminology, normative requirements, semantics, examples, edge cases, security, verification, dependencies, alternatives and open decisions as applicable. Mark drafts clearly.

## Implementation and verification

Do not implement the compiler or runtime without explicit authorization. Once authorized, use small traceable changes, clear C code where applicable, and Arrange/Act/Assert tests. Include positive and negative compilation cases, malformed inputs, boundary cases and runtime behavior tests. Testing alone does not establish soundness of an ownership model. Do not claim tests ran unless they did; report commands, outcomes and limitations. Never modify unrelated files or overwrite owner work. Avoid new dependencies without justification and approval.

## Reporting

Summarize changes, requirement IDs affected, tests actually run, unresolved decisions, assumptions and blockers. Distinguish implemented behavior from intended behavior. Prefer accurate, concise documentation over speculative completeness.
