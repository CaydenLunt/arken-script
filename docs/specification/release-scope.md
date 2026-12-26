# Arken Script 1.0 scope and conformance

Release scope approved by the owner on 2026-12-24 for [#24](https://github.com/CaydenLunt/arken-script/issues/24).
Milestone numbers follow [RFC 0001 §§13–16](../rfc/ARK-RFC-0001.md).
The [RFC index](../rfc/README.md) tracks approval. This family-level plan
supports AS-VER-002 and AS-VER-005. Individual requirement mappings
still need review. Proposed checks are not test results.

| RFC family | Status | Milestone | Proposed verification and acceptance |
|---|---|---|---|
| 0001 Foundations | Draft, architecture principles approved | 1, review through 7 | Inspect IDs for uniqueness and trace each approved obligation to evidence and a milestone. |
| 0002 Syntax | Approved 1.0.0 | 1–3 | Test accepted and rejected files, token spans, tree shapes and diagnostic positions against the grammar. |
| 0003 Types, control flow, errors and composition | Draft 0.2, frontend subset approved | 1–4 | Test both sides of conversion boundaries, missing returns, propagation and invalid member references. |
| 0004 Ownership | Planned | 4 | Analyze aliasing and lifetime invariants. Test rejected escapes and trace destruction on every exit path. |
| [0005 Compiler and ABI](../rfc/ARK-RFC-0005.md) | Draft 0.2, initial target, backend, startup and private output approved | 2, 5 | Verify IR, probe the target and demonstrate the native demo below. Compare layout and calls with C fixtures. |
| 0006 Concurrency | Planned | 7 | Analyze permitted interleavings and test permit accounting under contention and cancellation. |
| 0007 Watchdogs | Planned | 7 | Inject missed heartbeats and check detection timing and continued ownership of active permits. |
| 0008 WireForge | Planned | 6 | Compare encodings with reviewed protocol fixtures and verify rejection of malformed packets. |
| 0009 Distributed execution | Planned | 8, after 1.0 | Test authentication failures, timeouts and duplicate requests separately from 1.0 acceptance. |
| 0010 Documentation and contracts | Draft, opt-in testing policy approved | 2 | Test generated examples against independent outcomes and verify that unannotated declarations still compile. |
| 0011 Performance | Draft 0.1, frontend measurement protocol approved | 2, 5 | Repeat frontend measurements with recorded inputs and tool versions. Measure native programs separately once available. |

## Approved release gates

- For [#40](https://github.com/CaydenLunt/arken-script/issues/40) build a
  checked-in Arken Script Hello World from a clean checkout using the driver.
  Run the standalone native executable. Require stdout to contain exactly
  `Hello, World!` followed by one LF byte (0x0A) and exit status 0. Record
  the source subset, build command, executable, captured bytes and limitations.
- Linux x86-64 with the System V ABI is the sole required native target.
  Host compiler tests on Windows do not establish native target support.
- Require the core of milestones 2–5 including primitive types, functions,
  control flow, modules, concrete classes, ownership and memory safety,
  native compilation, standard library support and C interoperability.
  Milestone 1 supplies the reviewed design. RFC 0005 records the separate
  C11 via GCC backend decision.
- Defer generated tests, WireForge, concurrency and watchdogs beyond 1.0.
  Distributed execution remains a separate future milestone. Interfaces
  and overloading remain deferred. Milestones in the table identify where
  work belongs, including work outside the gate.

## Verification gates for #24

| RFC 0001 §13 | Evidence required at review | Current gap |
|---|---|---|
| AS-VER-001, 002, 005 | Inspect each in-scope obligation for a unique ID, method, acceptance criterion, milestone and evidence link. | This family matrix leaves the individual obligations in §13.1 open. |
| AS-VER-003, 004, 006 | Run unit and driver tests on accepted and rejected programs. Compare exit codes and diagnostic spans. | Frontend and [native program samples](../../tests/target/program.sh) cover the implemented subset. |
| AS-VER-007 | Compile unsafe lifetime examples and verify each fails at the intended use. | Await M4 ownership rules. |
| AS-VER-008 | Check valid and malformed packets against independent protocol fixtures. | Await M6 protocol selection. |
| AS-VER-009 | Record malformed fixtures, fuzz seeds, limits and minimized failures for each input surface. | Seeded validator cases cover only part of the frontend. |

## Available evidence

The [frontend test guide](../../tests/README.md), [parser matrix](../compiler/frontend/parser/README.md)
and [benchmark guide](../../benchmarks/README.md) describe current coverage.
[Target probes](../../tests/target/probe.sh) and [native program tests](../../tests/README.md#native-programs) cover Linux x86-64. The [Hello World compile test](../../tests/README.md#hello-world-compile-test) checks the #40 release gate and packages the executable and evidence for AS-CMP-008.
