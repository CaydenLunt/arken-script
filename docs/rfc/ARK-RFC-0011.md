# ARK-RFC-0011

## Compiler performance objectives and measurement

Draft 0.1 · Frontend measurement protocol approved 2026-12-24

Parent [RFC 0001](ARK-RFC-0001.md) §§2, 12–15. Related
[RFC 0002](ARK-RFC-0002.md) v1.0.0 and [draft RFC 0010](ARK-RFC-0010.md).
The owner approves §§2–3 for measuring and comparing in-memory lexer,
parser and resolver runs. Section 4 describes verification evidence.
The protocol governs how to report a run. Selection of reference machines,
representative corpora, required repetition counts and CI policy remains
open under §6. Native benchmarks (§5) remain in draft.

This approval covers frontend measurement only. It assigns no new normative
IDs, timing budgets, supported targets or release gates.

### 1. Motivation and scope

Compiler users pay both for repeated edits to small files and for checking
large programs. A single wall-clock number can conceal a slow stage, a
different amount of work, or an allocation tradeoff. The initial
[benchmark implementation](../../benchmarks/README.md) measures successful
in-memory C frontend passes. It excludes the editor, prototype validator,
driver startup, filesystem throughput, type and lifetime analysis, native
generation, linking and execution. Record future cold CLI and incremental
workloads as separate series.

The proposed objectives are to keep typical scanning and parsing work
proportional to input size at fixed syntax density, keep name lookup
practical as the number of visible declarations grows, and make peak
storage and allocation growth explainable from the live representation.
Investigate departures with specific fixtures and profiles. Preserve
observable semantics, diagnostics, source spans and resource bounds before
accepting a speed improvement. These objectives are hypotheses for review.
They do not establish a required complexity class or absolute limit.

### 2. Measurement protocol

A case identifies a workload, exact source digest, number of declarations,
stage and methodology version. Count one declaration per function or local
in this corpus. Count bytes over all snapshots. The fixture generator uses
approved syntax, deterministic ASCII names and LF. Represent modules with
explicit host metadata. Import source syntax remains deferred.

1. Build optimized release binaries without sanitizer or profiling hooks.
   Record the compiler, flags, executable digest, source revision, local
   change indicator, system, processor, clock and iteration configuration.
2. Hold input shape constant within a series. Sweep 10, 100, 1,000 and
   10,000 declarations. Offer 100,000 separately. Include wide scopes,
   bounded nested scopes, repeated uses, long expressions, many functions
   and cross-file exported names. Distinguish fixed depth from increasing
   depth and module size from module graph size.
3. Materialize inputs before timing. Measure lexical scanning from bytes,
   syntax construction from prepared tokens, and resolution from a
   prepared AST. Also run the production path from bytes through resolution.
   Report token replay overhead and full-path metadata handling explicitly.
   Do not infer an isolated stage by subtracting unrelated medians.
4. Validate a separate pass against independently specified work counts
   and binding targets. Check success and complete consumption during the
   experiment. Discard failed runs. Keep independent compiler regression
   tests as evidence for language behavior.
5. Use monotonic elapsed time. Warm up the same operation, retain every
   measured sample including outliers, and report sample count, minimum,
   median, maximum, sample standard deviation and throughput. Mark
   dispersion unavailable for a single observation. A zero clock interval
   requires a different sampling strategy. Never substitute a nominal time.
6. Obtain allocation metrics separately. Identify which allocations and
   storage lifetimes the probe covers. Report requested payload separately
   from OS resident memory. Disclose costs excluded from each interval.

### 3. Interpretation and review

Compare elapsed medians using current divided by prior. Pair equal case
identities and check environment, build mode and harness changes. Inspect
raw samples and rerun on an otherwise quiet machine before attributing a
difference to a patch. Use independent process repeats and alternate build
order for consequential decisions. Same-process samples share allocator,
cache and scheduling state. A distribution from one machine cannot predict
all targets. Avoid aggregating unrelated workloads into a single score.

For a size ratio r, proportional growth would give a time ratio near r.
A quadratic model would give approximately r squared. A measured ratio is
local to two sizes. Distinguish algorithm analysis from cache, memory
pressure, clock resolution and CPU frequency effects. Use targeted
profiling before claiming a cause. A shorter benchmark that loses work,
drops errors or changes binding targets is invalid.

### 4. Verification and traceability

| Existing reference | Proposed evidence and acceptance | Dependency and milestone | Status |
|---|---|---|---|
| AS-CMP-002, AS-VIS-001 | Test fixture token totals and EOF extent. Verify exact spans independently in the lexer suite. | RFC 0002, M2 | Harness implemented |
| AS-CMP-003/004, AS-GRM-001/002 | Compare declaration and node counts. Retain independent shape and error tests. | Parser, M2 | Harness implemented |
| AS-CMP-005, AS-SYN-008/010–012 | Check binding spans, exported names and cross-file reference totals. | Metadata resolver, M3 | Partial semantic coverage |
| AS-VER-003/004/006 | Run positive and malformed harness tests, statistics and JSON comparison regressions separately. | Existing C suite, M2–3 | Implemented |
| AS-DP-013, AS-CMP-008, AS-TST-013 | Demonstrate native workloads with recorded outputs, units and build conditions when code generation exists. | RFCs 0005 and 0010, later | Proposed |

The table references existing work. A performance run cannot approve an RFC
or prove compiler correctness, memory safety or real-time guarantees.

### 5. Future native runtime work

After an executable backend exists, separate compile time, process startup
and steady-state execution. Start with arithmetic, branch and call loops,
data traversal and structured error handling after their semantics are
approved. Include allocation and deterministic destruction after RFC 0004.
Plan synchronization and packet serialization only after their contracts
and test environments are specified. Distributed execution remains outside
the initial scope.

Record target triple, backend, optimization mode, link options, runtime
version, input seed and expected result. Consume and verify outputs outside
the timer and inspect generated code for eliminated work. Compare equivalent
programs with identical overflow, bounds, ownership and error semantics.
Keep setup, teardown and I/O explicit. A separate end-to-end measurement
can include them. Consider throughput, latency distributions, peak memory
and executable size. Draft RFC 0010's opt-in application annotations and
tool commands remain separate proposals.

### 6. Risks, alternatives and open decisions

Bound generated sizes and isolate temporary files. Large scopes can make
the compiler consume substantial CPU or memory. Stress jobs require explicit
selection. Treat build tools as trusted local executables. Review report
metadata for local paths before publication. Future execution of untrusted
programs needs resource limits and isolation.

A subprocess timer captures user-visible startup but obscures in-memory
stage costs. Profilers can explain hot paths but perturb time. Use both
in follow-up studies. Owner decisions remain open on representative
corpora, hardware baselines, sampling policy, historical storage, any CI
integration, acceptable budgets and native benchmark interfaces.
