# Frontend semantic checks

The owner approved the [RFC 0003 frontend subset](../../rfc/ARK-RFC-0003.md)
on 2026-12-24. [Build the driver](../../../README.md#check-source-files) and
run `./arken --check file.ark`. Each file is independent. For example,

```ark
int8 choose(bool first) {
    int8 value;
    if (first) { value = 127; } else { return -128; }
    return value;
}
```

Removing the else clause leaves a reachable read of uninitialized storage.
The diagnostic points to the final use of value. Changing 127 to 128
reports the literal. The driver stops at the first semantic error per file.

## Calling the checker

[semantic.h](../../../compiler/frontend/semantic.h) declares `check_semantics`.
Supply one successful parser tree, its original bytes and source ID as a
[resolver module](resolution.md) without imports. Keep the inputs alive
through the call. The checker resolves names and forwards resolver events
to the optional listener. Check the boolean return. On failure inspect the
required error output for a static message and primary and related spans.
A name rejection uses the resolver events instead.

Declaration and use offsets index the resolver's span pairs. Calls use
declared signatures, including for forward and recursive calls. Literal
constraints come from the destination or a typed operand. Integer constants
use sign and unsigned magnitude to check ranges before host arithmetic.
The checker bounds expression recursion at depth 256. A longer flat chain
may parse successfully and exceed this implementation limit.

Branches intersect initialized locals across live exits. Literal boolean
conditions can exclude an arm or skip a logical operand. Loops keep a
conservative exit path even for an omitted condition. Continue joins the
body fallthrough before a for update. Break joins the exit. A return checks
outstanding results and ends that path. The checker copies one state byte
per AST slot for each flow snapshot. Deeply nested branches in large files
can therefore consume substantial memory.

## Explicit host metadata

Pass NULL for ordinary source checks. Otherwise supply a zeroed
`struct semantic_info` array of tree count plus one entries indexed by
one-based AST ID. RFC 0002 supplies no source syntax for these operations.

- Set a nonzero error identity on a function. Its declared return type
  describes the success payload. On a call, RESULT_PROPAGATE requires the
  same error identity on the caller. The error edge exits immediately.
  RESULT_DISMISS and RESULT_INSPECT produce no value. Inspection requires
  the host to describe both success and error handlers.
- A plain fallible initializer of a var transfers the obligation to that
  binding. Apply the action to the identifier use that consumes it.
  An obligation on any live exit fails. The checker rejects ambiguous
  partial consumption and changes to outstanding outer results across a
  loop back edge. Stored results support consumption or transfer into a
  fresh var. Reassignment of result bindings is unsupported.
- For an explicit checked integer conversion, set convert_to on the
  expression. Optional convert_from supplies the source context. Without
  it an unconstrained integer literal starts as int32. A dynamic conversion
  still needs a runtime check during future lowering.

[classes.h](../../../compiler/frontend/classes.h) defines a separate closed
table of borrowed concrete declarations. Supply stable, terminated names
and unique host identities for concrete argument tuples. Validate the
table with `validate_classes` before querying it. Preserve class pointer
identity for private access. Call `resolve_member` with a receiver key,
caller or NULL, receiver kind, a nonempty sequence of field and member
names with spans, and whether the last step is a direct call. Success
returns the exact member declaration. No forwarding or indirect calls
are inferred. Use `check_construction` for the ordered instance field
writes on each path before exposure. The host supplies paths, concrete
types and specialization identities. These checks do not generate layouts,
instantiate generic code or parse class bodies.

## Verification and limits

Run `bash tests/run-tests.sh` or `SANITIZE=1 bash tests/run-tests.sh`.
[Semantic cases](../../../tests/parser/test_semantic.c) and the
[driver checks](../../../tests/test-driver.sh) exercise the following scope.

| Ticket and requirements | Evidence |
|---|---|
| #30 AS-TYP-001–006, 011 and AS-CMP-006 | Width limits, all 64 integer conversion pairs at the source maximum, overflow, exact operands, argument counts and diagnostic locations |
| #31 AS-CTL-001–003, 006–008 and AS-MEM-012 | Branch joins, loop updates, recursion, missing returns, invalid jumps and uninitialized reads |
| #31 AS-ERR-001–004 | Matching and mismatched propagation, exhaustive inspection, dismissal, leaked and consumed results |
| #32 AS-OOP-001–007, 017, 024, 027–028 | Composition, private and ambiguous members, receiver kind, exact specialization, initialization and containment cycles |

Runtime overflow, short-circuit code generation, UTF-8 storage, floating-point
precision, cleanup and ABI behavior remain outside this frontend evidence.
Source grammar for metadata operations needs separate review.
