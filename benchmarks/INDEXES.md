# Resolver indexes (#73–75)

Local WSL2 x86-64, Intel i7-11850H, GCC 13.3.0. Baseline 3d91712 and
the same checkout with resolver.c Git blob 10d4f3a11f79633047f6a79a3f7025e8dfce6d44.
The WSL reports flag both trees as dirty. Windows Git showed a clean baseline.
The import benchmark is new. Use the same fixture code on both revisions.
Each cell shows median microseconds before → after, seven samples after
two warmups. Each sample includes building and freeing all resolver indexes
on immutable parsed inputs. Parsing, fixture creation and I/O are excluded.
All three changes were measured together. Results compare the complete
resolver and cannot attribute a speedup to one isolated function.

## Active bindings (#73)

| Workload | 10 declarations | 1,000 | 10,000 | 1k to 10k factor |
|---|---:|---:|---:|---:|
| Lookup | 2.77 → 1.80 | 2,562.61 → 136.41 | 256,161.12 → 931.55 | 100.0 → 6.8 |
| Functions | 2.74 → 3.14 | 1,133.10 → 104.36 | 123,991.26 → 935.02 | 109.4 → 9.0 |
| Nested | 0.68 → 0.86 | 67.08 → 57.52 | 617.05 → 716.04 | 9.2 → 12.4 |

Small function and nested fixtures regressed. At 10k, nested took 16% longer.
The separate allocation probe measured peak requested bytes rising from
2,228,224 to 2,555,904 for both wide fixtures and 4,352 to 4,992 for nested.
The latter includes the old bucket array during growth. These are local
samples with timing noise, particularly at small sizes.

## Module members (#74)

Two modules, 1,000 library functions and repeated qualified calls to the
last function. Export the final one or all 1,000. Holding function count
constant separates changes in export count from changes in reference count.

| Exports | One call | 4,000 calls |
|---|---:|---:|
| 1 | 845.80 → 91.25 | 21,740.25 → 496.05 |
| 1,000 | 876.22 → 111.30 | 21,425.21 → 365.39 |

The one-call result includes registering all library functions in file scope.
The repeated-call results show a much smaller increase in total time after
indexing. The ordering between export counts varied with call count.

## Module registration and traversal (#75)

Empty modules with zero exports hold member work constant. Zero edges
measure registration plus visiting and resolving empty files. Fixed fan-out
varies module count independently of edge count. Chains and full fan-out
have equal edge counts. Cycles stop after graph validation, before file binding.

| Graph | 128 modules | 2,048 modules |
|---|---:|---:|
| Zero edges | 60.36 → 29.78 | 6,707.64 → 756.76 |
| Fan-out, 31 edges | 46.71 → 32.93 | 5,917.85 → 718.68 |
| Fan-out, N−1 edges | 97.35 → 41.40 | 20,629.70 → 932.22 |
| Chain, N−1 edges | 85.06 → 49.60 | 20,713.36 → 1,330.90 |
| Cycle, N edges | 60.85 → 33.21 | 11,337.32 → 652.97 |

## Reproduction

Run from the repository root in Bash with distinct output names per revision.
The POSIX [import benchmark](imports.c) prints workload, two dimensions
(modules and edges or exports and references), then seven raw microsecond
samples. It checks success for valid inputs and failure for cycles. The C
suite checks event kinds and locations separately.

```bash
mkdir -p benchmarks/results
python3 benchmarks/run.py --full --resolver --workload lookup --workload functions --workload nested --output benchmarks/results/scopes-after.json
cc -std=c11 -O2 -DNDEBUG -Wall -Wextra -Werror -pedantic benchmarks/imports.c \
  compiler/frontend/{resolver,ast/ast,parser/parser,lexer/lexer}.c -o benchmarks/results/imports
benchmarks/results/imports > benchmarks/results/imports-after.txt
```
