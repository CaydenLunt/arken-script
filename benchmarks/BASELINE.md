# First frontend baseline

Measured December 22, 2026 (New York), December 23 UTC. Compiler revision
`73a37c7561620d30e42b77a711230a9655b06836` with a local, uncommitted harness.
The production compiler sources were unchanged. Both runs used the same
Intel Core i7-11850H host with 16 logical CPUs. No CPU affinity, thermal
control or fixed-frequency policy was applied.

## Reproduction

Follow the [benchmark guide](README.md). Each full run had 96 cases, two
warmups and seven samples per case after validation. No sanitizers were
enabled for timing. Local JSON files under `benchmarks/results/` are ignored
by Git. Run the following from the repository root in the corresponding shell.

```sh
# WSL2 Linux 6.6.87.2, Ubuntu GCC 13.3.0 -O2, Python 3.12.3
python3 benchmarks/run.py --full --output benchmarks/results/linux-full.json
python3 benchmarks/run.py --full --stress --workload nested --compare benchmarks/results/linux-full.json --output benchmarks/results/nested-stress.json
```

```powershell
# Windows x64, MSVC 19.51.36257 /O2, Python 3.11.9
py -3.11 benchmarks/run.py --full --output benchmarks/results/windows-full.json
```

## Measured medians

All times below are milliseconds for **10,000 declarations**. Growth is
the resolver median at 10,000 divided by its median at 1,000. Peak is
the full frontend's requested live allocation payload in MiB. The two
platforms reported identical payload sizes and allocation counts for these
full frontend cases. Each stage was measured independently.

| WSL2 | Lexer | Parser | Resolver | Frontend | Resolver growth | Peak MiB | Calls |
|---|---:|---:|---:|---:|---:|---:|---:|
| lookup | 2.107 | 0.955 | 227.357 | 223.863 | 103.44× | 9.6 | 15 |
| nested | 2.128 | 1.276 | 0.648 | 4.381 | 11.19× | 10.9 | 15 |
| repeated | 6.659 | 19.536 | 8.776 | 32.927 | 51.93× | 78.0 | 18 |
| expression | 2.148 | 2.049 | 0.818 | 5.780 | 14.02× | 20.5 | 16 |
| functions | 2.397 | 1.715 | 105.817 | 107.795 | 99.30× | 19.2 | 16 |
| modules | 4.737 | 8.797 | 1180.385 | 1183.178 | 176.18× | 33.2 | 31 |

| Windows | Lexer | Parser | Resolver | Frontend | Resolver growth |
|---|---:|---:|---:|---:|---:|
| lookup | 3.301 | 2.758 | 335.514 | 342.261 | 100.58× |
| nested | 3.018 | 3.594 | 0.681 | 7.191 | 13.04× |
| repeated | 10.136 | 25.370 | 3.505 | 38.945 | 27.36× |
| expression | 2.494 | 7.373 | 0.512 | 10.948 | 9.12× |
| functions | 3.566 | 6.315 | 179.917 | 194.672 | 96.42× |
| modules | 5.960 | 11.876 | 1233.312 | 1240.838 | 163.19× |

The WSL2 module frontend processed 8,452 declarations/s with a
1,150.752–1,306.987 ms range and 56.674 ms sample standard deviation.
The nested frontend processed 2,282,673 declarations/s. These workloads
perform very different work per declaration. Stage medians need not sum
to the frontend median. In particular, the WSL2 lookup resolver median
slightly exceeded the independent frontend median.

In the **separate nested stress run** on WSL2, 100,000 declarations took
23.343 ms to lex, 38.984 ms to parse, 11.844 ms to resolve and 67.429 ms
for the frontend (1.48 million declarations/s, 150.9 MiB, 19 calls).
The frontend grew 15.97× from 10,000 in that same run. Other 100,000-case
timings were not collected.

## Interpretation and suggested experiments

1. **Index names within scopes.** From 1,000 to 10,000, function and
   wide-local resolution grew roughly 100× on both platforms. In
   [resolver.c](../compiler/frontend/resolver.c), `bind_name` calls
   `lookup` on every insertion. A flat scope of N distinct functions
   entails N(N−1)/2 unsuccessful binding comparisons. Reads of the oldest
   local also traverse the intervening bindings. Compare a scoped name
   index with the current array while preserving declaration order,
   duplicate diagnostics, shadow locations and scope restoration.
2. **Index module members once.** The module case had the largest elapsed
   time. `exported` scans function declarations on every qualified use.
   The fixture requests the last of N−1 functions N−1 times, so this
   search alone visits (N−1)² function entries. Compare a per-module name
   index retaining private declarations and export status. Validate both
   inaccessible and unknown diagnostics. This experiment exercises a
   single edge and provides no evidence about scaling with module count.
3. **Investigate storage before changing the parser.** Repeated references
   produced the largest allocation peak. The 10,000 case requested 56 MiB
   for AST capacity and about 22 MiB for resolver scratch. `resolve_file`
   reserves bindings by AST node count even for a small live scope. Profile
   resizing, page faults and cache behavior. Compare storage proportional
   to live bindings and investigate AST layout, while preserving stable IDs
   and allocation failure behavior. Timings alone cannot identify which
   memory effects caused the observed jumps.

Lexing grew 9.07–11.79× across the 10× input step. Parsing was less
uniform, with 9.76–37.93× growth. Bounded scopes and repeated references
do not imply quadratic lookup work merely because one interval grew
faster than 10×. The formulas above are source analysis. No speedup or
unmeasured runtime is projected. The two systems vary in compiler,
operating environment and allocator, so these observations do not isolate
a compiler or OS effect.

## Verification record

- `python3 benchmarks/test_benchmarks.py -v` and the Windows Python
  equivalent passed eight tests each, including invalid inputs and
  comparison round trips. Full runs validated all 96 cases on each
  platform. The nested stress run validated 20 cases.
- WSL2 `bash tests/run-tests.sh` and `SANITIZE=1 bash tests/run-tests.sh`
  passed 423 cases each. `bash format-c.sh --check` passed with clang-format 18.
- Separate WSL2 builds with `-O1 -g -fsanitize=address,undefined
  -fno-sanitize-recover=all -fno-omit-frame-pointer` passed all 24
  workload/stage pairs at N=100 for each of the harness and allocation
  probe. Timing output from these checks was discarded.
- `powershell -NoProfile -ExecutionPolicy Bypass -File tests/run-all.ps1`
  passed all four Windows stages, including MSVC, formatter, packaging and
  isolated extension-host checks. These checks run separately from timing.
