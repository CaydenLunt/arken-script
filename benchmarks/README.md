# Arken frontend benchmarks

Run these opt-in measurements from the repository root. They use the Python
standard library, a C11 compiler and the existing frontend. No packages,
project build system, CI jobs or performance thresholds are required.

## Run

See [resolver and AST memory measurements](MEMORY.md) for #76 and #77.
See [resolver index measurements](INDEXES.md) for #73–75, including the
separate POSIX import benchmark.

Use Python 3.9 or later. Linux uses `cc`. On Windows open an x64 Visual
Studio Developer PowerShell with `cl` on PATH and substitute `py -3` for
`python3`. Set `CC` to an executable path or command name without flags to
select another installed compiler.

```sh
python3 benchmarks/run.py --quick
python3 benchmarks/run.py --full --output benchmarks/results/before.json
python3 benchmarks/run.py --full --compare benchmarks/results/before.json --output benchmarks/results/after.json
python3 benchmarks/run.py --full --resolver --workload lookup --warmups 3 --repetitions 11
python3 benchmarks/run.py --full --stress --workload nested --frontend
python3 benchmarks/test_benchmarks.py -v
```

- Default `--quick` runs 10 and 100 declarations with three measurements.
  `--full` adds 1,000 and 10,000 and defaults to seven measurements. Both
  discard a validation pass and two warmups. Override with positive
  `--warmups` and `--repetitions` counts up to 1,000,000 each.
- `--stress` appends 100,000 to the selected sizes. Start with one
  workload. Wide scopes and module access can be very slow. Large ASTs and
  cached tokens can require hundreds of MiB. Stress is never implicit.
- All stages run by default. Combine `--lexer`, `--parser`, `--resolver`
  and `--frontend` to select a subset. Repeat `--workload NAME` for a subset
  of the table below.
- The default report is `benchmarks/results/latest.json`. Use a separate
  `--output` for any baseline you want to keep. Generated reports are
  ignored by Git. The [initial report](BASELINE.md) records observed results.

## Workloads

[fixtures.py](fixtures.py) generates LF-delimited ASCII snapshots. N counts
functions and locals together. A two-file case counts both snapshots.
The generators use [approved syntax](../docs/rfc/ARK-RFC-0002.md).

| Name | Shape and intent |
|---|---|
| lookup | One function with N−1 same-scope locals. All initialized references target the earliest local. Fixed-width names exercise deep searches and duplicate checks. |
| nested | Groups of up to 16 nested blocks. One local per block. Inner initializers read the outermost local in the group. |
| repeated | One outer local and N−2 sibling blocks. Each block declares a local with eight references to the outer variable. |
| expression | N−2 short local blocks and one local initialized by an N-term addition chain. Flat binary grouping avoids unbounded recursive syntax. |
| functions | N distinct parameterless functions, each returning 1. Isolates declaration collection without identifier uses. |
| modules | N−1 functions in Lib.Math. One App function calls the last exported function N−1 times through Math. Uses the [metadata API](../docs/compiler/frontend/resolution.md) with one import edge. |

## What the clocks measure

[run.py](run.py) builds temporary binaries with `-O2 -DNDEBUG` or
`/O2 /DNDEBUG`. It supplies no sanitizer, coverage, profiling or LTO flags.
Use a normal release toolchain without implicitly injected instrumentation.
Each case runs in its own [C process](harness.c). Linux uses
`clock_gettime(CLOCK_MONOTONIC)`. Windows uses `QueryPerformanceCounter`
and its frequency. Each sample brackets one in-memory operation, in series.
Generation, building, process launch, file I/O, source preparation, cursor
initialization, validation walks, final AST disposal and reporting are outside
the reported intervals. The stage's own allocations and status checks remain
inside. Tiny cases include clock and call overhead.

| Stage | Interval |
|---|---|
| lexer | Repeated strict token calls through EOF with a running token count. |
| parser | Prime and parse the entire cached token stream into a fresh AST. [Replay](replay.c) compiles the same parser with renamed symbols and a token supplier that copies precomputed tokens. Includes replay cost. |
| resolver | Resolve immutable parsed inputs with shadow reporting disabled and no listener. Includes the resolver's internal module-name validation, graph traversal and allocation/free operations. |
| frontend | Production parser consuming the real lexer, then resolution. For modules the export ID is rebound to each new tree. Includes this traversal. No type checking, native generation or execution. |

Absolute stage timings need not add up. Separate processes, allocator reuse,
replay and real scanning produce different cache behavior. The first pass
checks successful status, source extents, expected token totals, node and
declaration counts where applicable, and resolved spelling, source identity
and cross-file counts for resolution. Timed passes still require success
and stable token or tree counts. Python uses independent fixture formulas.
Invalid runs exit unsuccessfully before writing a new report. An existing
output can therefore describe an earlier run. These checks complement the
[correctness suite](../tests/README.md).

A separate [probe](memory.c) wraps the current AST and resolver allocation
sites. It replays one validation pass. `peak_bytes` measures additional
simultaneously live requested payload above prebuilt inputs.
`allocation_calls` counts successful calloc and realloc requests, including
growth. No allocator headers, transient copies, stack, source buffers,
cached tokens, already prepared trees or OS resident-set measurements are
included. Review the probe if allocation sites change.

## Read and compare results

Schema 1 stores build flags, compiler identity, measurement binary SHA-256,
platform, logical CPU count, Python version, UTC time, Git revision and
dirty flag when available. Each result carries its stage, workload, N,
fixture SHA-256, byte count, validation counts, clock frequency, raw
`elapsed_ns`, median, minimum, maximum and sample standard deviation in
nanoseconds. A single sample has null deviation. Console times use µs.
Throughput divides declarations or bytes by median seconds. Console MB/s
uses decimal megabytes. Byte rate for resolution expresses source-equivalent
work, even though the input is an AST.

`scale` is median elapsed time divided by the preceding size's median in
that stage and workload. Check `previous_n`, especially with quick stress.
`vs_baseline` (console `vs_x`) divides the new median by the matching old
one. A value of 1.2 means 20% more elapsed time. Absent matches display
a dash. Comparison rejects no overlap, duplicate baseline keys,
incompatible schema or changed fixture hashes. Check the machine, compiler,
flags and method manually before interpreting a ratio. Repeat on an idle
host with comparable power settings. No timing ratio fails a build.

See [draft RFC 0011](../docs/rfc/ARK-RFC-0011.md) for objectives and future
native runtime work.
