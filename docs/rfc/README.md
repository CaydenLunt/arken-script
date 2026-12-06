# RFC index

| RFC | Subject | Status |
|---|---|---|
| [0001](ARK-RFC-0001.md) | Foundational requirements | Draft |
| [0002](ARK-RFC-0002.md) | Lexical grammar and minimal syntax | Draft; ASCII-only source, non-nesting comments and initial scope approved |
| 0003 | Type system and composition-first object model | Planned |
| 0004 | Ownership, borrowing and memory safety | Planned |
| 0005 | Compiler architecture and native ABI | Planned |
| 0006 | Concurrency and synchronization | Planned |
| 0007 | Watchdogs and fault detection | Planned |
| 0008 | WireForge integration and binary packets | Planned |
| 0009 | Distributed execution | Planned |
| [0010](ARK-RFC-0010.md) | Integrated documentation, testing and behavioral contracts | Draft |

Planned RFCs are not approved specifications. RFC 0001 section 5 defines the initial concrete class and composition model; inheritance, abstract classes, subtype polymorphism and overriding are outside the initial baseline. Interfaces and overloading remain deferred pending explicit justification. RFC 0003 will specify the retained object model.

Implementation status is tracked separately in the
[project overview](../../README.md), [lexer documentation](../compiler/frontend/lexer/README.md),
[validator documentation](../compiler/frontend/validator/README.md), and
[VS Code extension guide](../../tools/vscode/README.md).
The byte-peek, advance, match, lookahead and whitespace helpers and experimental validator
do not establish completion or
approval of RFC 0002. Current test results are recorded in the
[test guide](../../tests/README.md); foundational requirement IDs and normative
text are unchanged by these implementation updates.

RFC 0001 records outstanding traceability and requirement-review work in
[section 13.1](ARK-RFC-0001.md#131-open-documentation-review-items).
These review items do not approve language semantics or allocate new requirement IDs.

## Editor tooling and draft decisions

The VS Code extension provides provisional highlighting, snippets and indentation
formatting. Its TextMate grammar is maintained separately from the C frontend;
it neither implements nor approves RFC 0002. The extension guide records the
speculative spellings and maps tooling behavior to existing requirement IDs.
Compiler diagnostics remain deferred until a suitable interface exists; RFC 0005
is still planned. No new normative requirements follow from the extension.

See the [extension verification record](../../tools/vscode/tests/VERIFICATION.md)
for the tested artifact and local results. These checks are separate from the
[C test suite](../../tests/README.md) and do not establish language conformance.

RFC 0010 proposes structured documentation annotations, compiler-generated tests, native documentation and verification tooling, and behavioral contracts. Declaration-level tests are optional, including on public declarations; separate tests remain supported, and no `@no_test` marker is currently required. Verification reporting distinguishes absent, unexecuted and passing evidence. RFC 0001 section 12.2 records the foundational proposals. Exact syntax and enforcement semantics remain subject to owner approval; implementation is not claimed.

## Shared source metadata implementation

The [shared source contract](../compiler/frontend/common/README.md) records the
caller-assigned ID convention and stored start/end positions implemented for
current byte/EOF tokens under issues #20 and #22. Tests cover exact spans,
multiline input, distinct source buffers, EOF and preserved error state.
This provides AS-VIS-001 metadata for the current emitter. AS-CMP-009 driver
reporting remains deferred to issue #21; token classification awaits lexical
grammar decisions. That implementation update did not change RFC requirement text or IDs.

## Lexical specification draft

[RFC 0002](ARK-RFC-0002.md) records the owner's December 6, 2026 decisions:
ASCII-only source (including comments and literals), non-nesting block comments,
and a minimal compiler grammar. It proposes detailed lexical rules, EBNF,
AS-LEX-001–011 and AS-GRM-001–003, examples and verification criteria. Remaining
choices are explicitly pending approval. Current byte-emission behavior has not
changed; the comparison in RFC 0002 identifies the implementation gaps.
