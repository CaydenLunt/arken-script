# Resolver and AST memory measurements

Local WSL2 x86-64, Intel i7-11850H, GCC 13.3.0, Python 3.12.3.
The baseline was a8e06e4. The changed build used the same revision with
resolver.c Git blob 9b32cac1da7e7ba28c1109e02386b315c0ad4e1c.
Both reports flagged a dirty checkout in WSL. Windows Git showed a clean
baseline. The build used `-std=c11 -O2 -DNDEBUG -Wall -Wextra -Werror -pedantic`.
Times are medians of seven samples after two warmups on each build.

Run each command before and after the change with distinct output paths.

```bash
python3 benchmarks/run.py --full --resolver --workload lookup --workload nested --workload repeated --workload expression --output benchmarks/results/issue76-before.json
python3 benchmarks/run.py --full --stress --frontend --resolver --workload nested --workload expression --output benchmarks/results/issue77-before.json
```

## Resolver storage (#76)

At 10,000 declarations, each binding occupies 136 bytes. Peak live counts
follow from [fixture scopes](fixtures.py), including the function. Lookup
keeps all locals, nested keeps at most 16, repeated keeps two and expression
keeps one. Capacity follows from the untimed resolver peak divided by 136.
The graph allocation ends before binding starts. Calls include that allocation.

| Workload | Peak live | Slots before → after | Peak bytes before → after | Calls | Median ms |
|---|---:|---:|---:|---:|---:|
| Lookup | 10,000 | 20,001 → 16,384 | 2,720,136 → 2,228,224 | 2 → 12 | 235.522 → 260.564 |
| Nested | 17 | 30,000 → 32 | 4,080,000 → 4,352 | 2 → 3 | 0.721 → 0.644 |
| Repeated | 3 | 169,971 → 16 | 23,116,056 → 2,176 | 2 → 2 | 7.458 → 5.443 |
| Expression | 2 | 49,997 → 16 | 6,799,592 → 2,176 | 2 → 2 | 0.804 → 0.450 |

The wide lookup median increased 10.6% and required ten additional allocations.
Lookup still scans linearly. Sample ranges overlapped, so these runs cannot
isolate the timing cost of growth. Small inputs can also reserve more slots
than before. The change targets memory use in narrow scopes.

## AST attribution (#77)

For these single-file fixtures, subtract the resolver peak from the frontend
peak to obtain the resident AST payload. Dividing by the capacity from
[AST growth](../compiler/frontend/ast/ast.c) gives 224 bytes per slot on this
build. Both versions yield the same AST sizes. Unused bytes are spare slots
times 224. Source bytes are separate exact-length input buffers.

| Fixture | Source bytes | Live nodes / slots | Live AST bytes | Unused bytes | Allocated bytes per live node | Resolver bytes before → after |
|---|---:|---:|---:|---:|---:|---:|
| Nested 1k | 15,371 | 3,000 / 4,096 | 672,000 | 245,504 | 305.8 | 408,000 → 4,352 |
| Nested 10k | 153,748 | 30,000 / 32,768 | 6,720,000 | 620,032 | 244.7 | 4,080,000 → 4,352 |
| Nested 100k | 1,537,498 | 300,000 / 524,288 | 67,200,000 | 50,240,512 | 391.5 | 40,800,000 → 4,352 |
| Expression 1k | 14,997 | 4,997 / 8,192 | 1,119,328 | 715,680 | 367.2 | 679,592 → 2,176 |
| Expression 10k | 149,997 | 49,997 / 65,536 | 11,199,328 | 3,480,736 | 293.6 | 6,799,592 → 2,176 |
| Expression 100k | 1,499,997 | 499,997 / 524,288 | 111,999,328 | 5,441,184 | 234.9 | 67,999,592 → 2,176 |

At 100k the nested frontend peak fell from 158,240,512 to 117,444,864
bytes (19 → 20 calls), while median time rose from 70.977 to 78.665 ms.
Expression fell from 185,440,104 to 117,442,688 bytes (19 calls each)
and 96.771 to 92.943 ms. The expression resolver alone slowed from 13.087
to 13.653 ms. These are local observations without a performance gate.

Keep the AST layout unchanged. Both 100k inputs reached the same capacity
but differed by nearly 45 MB of spare storage. Compare smaller growth factors
on representative programs before trading more reallocations for less slack.

The [separate probe](memory.c) excludes source and cached token buffers,
prebuilt inputs, stack, allocator metadata and transient copies during growth.
These payload counts do not measure process RSS. Timing binaries omit the probe.
