# Typed intermediate representation

[Build the driver](../../README.md#check-source-files) and run
`./arken --dump-ir source.ark`. Each file is independent. The option includes
parsing, resolution, semantic analysis and verification. It writes a listing
to stdout only after successful verification of that file. Diagnostics go to
stderr. Other driver modes do not emit IR.

For `int8 f(){return 1;}` as the first input, the listing is

```text
fn f1 f/0 int8
  v1 int8
b1
  v1 = literal 1 @0:16..17
  return v1 @0:9..18
```

Function IDs follow declaration order. The number after the slash is arity.
Each function numbers its typed slots and blocks independently starting at
one. Parameters occupy the first slots. Zero in the C API means absent.
A suffix such as `int8!7` pairs a success type with host error identity 7.
Locations give the source ID and half-open byte offsets. The in-memory
instructions also retain line and column coordinates. Literal slices retain
their original spelling. For a directly negated integer, the minus token is
separate from the digit slice to accommodate the signed minimum and trivia.

## Ownership and lowering

[ir.h](../../compiler/ir/ir.h) defines the C API. Give `ir_lower` a zeroed
module, a successful parser snapshot, the same optional metadata and
listener as [semantic checking](frontend/semantics.md), and an error output.
It obtains type and declaration facts from `analyze_semantics`. The caller
can release the AST, metadata and input buffer after the call. On success
the module owns source bytes, function and slot tables, blocks, instructions
and call argument arrays. Keep the external source ID to filename mapping.
Do not shallow copy the owner. Call `ir_dispose` to release it. Failure
cleans up partial storage. Name diagnostics use the resolver listener.

[Lowering](../../compiler/ir/lower.c) registers signatures before bodies.
It supports one file of primitive functions, direct calls, literals, locals,
assignment, unary and binary expressions, conditionals, loops and returns.
Imports, class bodies and resource cleanup are outside this
subset. Result actions and checked conversions use host metadata.

- Each block ends with one terminator. Block 1 is the entry. Locals use
  mutable slots. A join reads the slot written by its incoming paths.
  This implementation does not require SSA or phi nodes.
- Calls evaluate arguments in order before the call instruction. A logical
  expression copies its left value to a temporary and branches around the
  right operand when appropriate. The right path overwrites the temporary.
  Literal boolean conditions can jump directly to the selected block.
- A while continue targets the test. A for continue targets the update
  when present and otherwise the test. Break targets the nearest exit.
  Missing loop conditions jump into the body. Dead joins may end with
  `unreachable`. A reachable non-void fallthrough is rejected.
- The first branch target is true or success. The second is false or
  failure. Checked integer arithmetic and conversions define the destination
  on success and go to a trap on failure. A result split branches to a
  success payload and same-error propagation, or to explicit host handler
  markers that rejoin. Dismissal consumes the result without branching.
  Handler bodies and native Result execution remain future work.

The private `write_stdout` instruction uses the exact string token span
in the owned snapshot and defines one plain int32 status slot. Verification
re-lexes the span. The backend decodes escapes and emits fixed-width octal
bytes with an explicit length, including embedded zeros. No general string
slot or pointer crosses the IR boundary for this operation.

## Verification

[The verifier](../../compiler/ir/verify.c) checks signature and slot types,
literal ranges, source bounds, call operands, block targets, terminators
and result and trap edges. A forward analysis intersects defined slots at
reachable joins until stable. Entry storage uses one bit per slot plus a
reachability bit per block. Large graphs can require substantial memory.
Only structural checks apply to unreachable blocks. Verification assumes
intact C allocations and extents. It does not repeat source-level ownership
or result-consumption analysis.

[Fixtures](../../tests/test_ir.c) compare exact dumps, corrupt graphs and
follow hand-selected edges. For example, in `a() && (b() || c())`, false
from a visits only a, true from a and b visits a then b, and true from a
with false from b visits all three. Nested loop cases check the exact
sequence of calls before and after continue and break. These traces inspect
graph topology and order without executing native instructions. See
[RFC 0005](../rfc/ARK-RFC-0005.md) for the target probe and traceability.
