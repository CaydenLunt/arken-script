# RFC index

| RFC | Subject | Status |
|---|---|---|
| [0001](ARK-RFC-0001.md) | Foundational requirements | Draft |
| 0002 | Lexical grammar and syntax | Planned |
| 0003 | Type system and object model | Planned |
| 0004 | Ownership, borrowing and memory safety | Planned |
| 0005 | Compiler architecture and native ABI | Planned |
| 0006 | Concurrency and synchronization | Planned |
| 0007 | Watchdogs and fault detection | Planned |
| 0008 | WireForge integration and binary packets | Planned |
| 0009 | Distributed execution | Planned |

Planned RFCs are not approved specifications.

Implementation status is tracked separately in the
[project overview](../../README.md), [lexer documentation](../compiler/frontend/lexer/README.md),
and [validator documentation](../compiler/frontend/validator/README.md).
The byte-peek and byte-advance helpers and experimental validator do not establish completion or
approval of RFC 0002. Current test results are recorded in the
[test guide](../../tests/README.md); foundational requirement IDs and normative
text are unchanged by these implementation updates.

RFC 0001 records outstanding traceability and requirement-review work in
[section 13.1](ARK-RFC-0001.md#131-open-documentation-review-items).
These review items do not approve language semantics or allocate new requirement IDs.
