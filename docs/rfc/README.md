# RFC index

| RFC | Subject | Status |
|---|---|---|
| [0001](ARK-RFC-0001.md) | Foundational requirements | Draft, architecture principles approved |
| [0002](ARK-RFC-0002.md) | Lexical grammar and minimal syntax | Approved v1.0.0; lexical inventory and complete minimal syntax implemented |
| [0003](ARK-RFC-0003.md) | Types, control flow, typed errors and composition | Draft 0.2, frontend subset approved 2026-12-24 |
| 0004 | Ownership, borrowing and memory safety | Planned |
| [0005](ARK-RFC-0005.md) | Compiler architecture and native ABI | Draft 0.2, target and failure policy approved 2026-12-24, startup and private output approved 2026-12-25, [native program checks](../../tests/README.md#native-programs) |
| 0006 | Concurrency and synchronization | Planned |
| 0007 | Watchdogs and fault detection | Planned |
| 0008 | WireForge integration and binary packets | Planned |
| 0009 | Distributed execution | Planned |
| [0010](ARK-RFC-0010.md) | Integrated documentation, testing and behavioral contracts | Draft, opt-in testing policy approved |
| [0011](ARK-RFC-0011.md) | Compiler performance objectives and measurement | Draft 0.1, frontend measurement protocol approved, [frontend harness](../../benchmarks/README.md) implemented, native benchmarks deferred |
| [0012](ARK-RFC-0012.md) | Formatting, output and structured logging | Draft 0.1.0, pending review (#92–#94) |

The scoped approvals for 0001, 0010 and 0011 took effect on 2026-12-24.
The linked RFCs define the limits of each decision.

Planned RFCs are not approved specifications. RFC 0001 section 5 defines the initial concrete class and composition model; inheritance, abstract classes, subtype polymorphism and overriding are outside the initial baseline. Interfaces and overloading remain deferred pending explicit justification. RFC 0003 records the retained object model and defers layout.

The [1.0 conformance matrix](../specification/release-scope.md) maps RFC
families to milestones, proposed checks and approved release gates for #24.

Implementation status is tracked separately in the
[project overview](../../README.md), [lexer documentation](../compiler/frontend/lexer/README.md),
[validator documentation](../compiler/frontend/validator/README.md), and
[VS Code extension guide](../../tools/vscode/README.md).
The byte-peek, advance, match, lookahead and whitespace helpers and experimental validator
do not establish implementation completion or verification of RFC 0002. Current test results are recorded in the
[test guide](../../tests/README.md); foundational requirement IDs and normative
text are unchanged by these implementation updates.

RFC 0001 records outstanding traceability and requirement-review work in
[section 13.1](ARK-RFC-0001.md#131-open-documentation-review-items).
These review items do not approve language semantics or allocate new requirement IDs.

## Editor tooling and draft decisions

The VS Code extension provides provisional highlighting, snippets and indentation
formatting. Its TextMate grammar is maintained separately from the C frontend;
it does not establish implementation or verification of RFC 0002. The extension guide records the
speculative spellings and maps tooling behavior to existing requirement IDs.
The [driver](../../README.md#check-source-files) renders lexical, syntax and name diagnostics. RFC 0005
is still planned. No new normative requirements follow from the extension.

See the [extension verification record](../../tools/vscode/tests/VERIFICATION.md)
for the tested artifact and local results. These checks are separate from the
[C test suite](../../tests/README.md) and do not establish language conformance.

RFC 0010 proposes structured documentation annotations, compiler-generated tests, native documentation and verification tooling, and behavioral contracts. Declaration-level tests are optional, including on public declarations; separate tests remain supported, and no `@no_test` marker is currently required. Verification reporting distinguishes absent, unexecuted and passing evidence. RFC 0001 section 12.2 records the foundational proposals. Exact syntax and enforcement semantics remain subject to owner approval; implementation is not claimed.

## Shared source metadata implementation

The [shared source contract](../compiler/frontend/common/README.md) records the
caller-assigned ID convention and stored start/end positions implemented for
classified tokens and EOF under issues #20 and #22. Tests cover exact spans,
multiline input, distinct source buffers, EOF and preserved error state.
The lexer provides AS-VIS-001 metadata. The driver (#25) uses the same IDs
for AS-CMP-009 reporting (#21) and returns failure for AS-CMP-014.
See the [CLI tests](../../tests/README.md#driver-verification) for scope and evidence.

## RFC approval convention

Drafts use 0.x.x versions. The initial approved baseline is version 1.0.0.
Record the owner, approval date, approved scope, implementation status and
revision history in each approved RFC. Subsequent normative changes require
explicit owner approval and documented revision history. Approval, implementation
and verification are separate states. Existing drafts remain drafts until
explicitly approved.

## Approved lexical specification

[RFC 0002](ARK-RFC-0002.md) records the owner's December 6, 2026 decisions:
ASCII-only source (including comments and literals), non-nesting block comments,
and a minimal compiler grammar. Version 1.0.0, approved by the project owner on December 6, 2026, establishes
the detailed lexical rules, EBNF, AS-LEX-001–011 and AS-GRM-001–003, examples and
verification criteria for the minimal profile. Deferred semantic and architectural
choices remain outside the approval. The December 10 lexer update implements trivia, identifiers/keywords, numbers
and operators with token/error spans. The December 11 update adds quoted literals
and shared escape decoding. The [parser and AST guide](../compiler/frontend/parser/README.md)
tracks #27 and #65 through #72 under AS-GRM-001–003 and AS-CMP-003/004.
The [resolver guide](../compiler/frontend/resolution.md) records the approved
#29 metadata model. Source import syntax remains deferred.
