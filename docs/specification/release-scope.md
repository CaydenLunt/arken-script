# Arken Script 1.0 scope and conformance

Draft for [#24](https://github.com/CaydenLunt/arken-script/issues/24).
Milestone numbers follow [RFC 0001 §§13–16](../rfc/ARK-RFC-0001.md).
The [RFC index](../rfc/README.md) tracks approval. This family-level plan
supports AS-VER-002 and AS-VER-005. Individual requirement mappings and
release gates still need review. Proposed checks are not test results.

| RFC family | Status | Milestone | Proposed verification and acceptance |
|---|---|---|---|
| 0001 Foundations | Draft | 1, review through 7 | Inspect IDs for uniqueness and trace each approved obligation to evidence and a milestone. |
| 0002 Syntax | Approved 1.0.0 | 1–3 | Test accepted and rejected files, token spans, tree shapes and diagnostic positions against the grammar. |
| 0003 Types, control flow, errors and composition | Draft 0.1 | 1–3 | Test both sides of conversion boundaries, missing returns, propagation and invalid member references once rules are approved. |
| 0004 Ownership | Planned | 4 | Analyze aliasing and lifetime invariants. Test rejected escapes and trace destruction on every exit path. |
| 0005 Compiler and ABI | Planned | 2, 5 | Demonstrate the native demo below. Compare layout and calls with C fixtures on each approved target. |
| 0006 Concurrency | Planned | 7 | Analyze permitted interleavings and test permit accounting under contention and cancellation. |
| 0007 Watchdogs | Planned | 7 | Inject missed heartbeats and check detection timing and continued ownership of active permits. |
| 0008 WireForge | Planned | 6 | Compare encodings with reviewed protocol fixtures and verify rejection of malformed packets. |
| 0009 Distributed execution | Planned | 8, after 1.0 | Test authentication failures, timeouts and duplicate requests separately from 1.0 acceptance. |
| 0010 Documentation and contracts | Draft | 2 | Test generated examples against independent outcomes and verify that unannotated declarations still compile. |
| 0011 Performance | Draft 0.1 | 2, 5 | Repeat frontend measurements with recorded inputs and tool versions. Measure native programs separately once available. |

## Decisions awaiting owner approval

- **Minimum demo.** [#40](https://github.com/CaydenLunt/arken-script/issues/40)
  proposes compiling a checked-in Hello World program from a clean checkout.
  Confirm the source subset and exact output bytes, including the newline.
  Record the executable, stdout, zero exit status and limitations.
- **Targets.** Select the first OS, architecture and ABI and decide which
  additional combinations, if any, block 1.0. Host C test coverage does
  not establish support for generated executables.
- **Scope.** Confirm which milestone 2–7 capabilities gate 1.0, especially
  generated tests, networking and concurrency. Distributed execution is
  tracked separately under #24. Interfaces and overloading remain deferred
  pending explicit approval.

## Available evidence

The [frontend test guide](../../tests/README.md), [parser matrix](../compiler/frontend/parser/README.md)
and [benchmark guide](../../benchmarks/README.md) describe current coverage.
The native demo and target validation remain outstanding.
