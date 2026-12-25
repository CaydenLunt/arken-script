# ARK-RFC-0003

## Types, control flow, typed errors and composition

Draft 0.2 · 2026-12-24 · [#28](https://github.com/CaydenLunt/arken-script/issues/28)
· Parent [RFC 0001](ARK-RFC-0001.md) §§4–5, 7, 16 · Syntax [RFC 0002](ARK-RFC-0002.md) v1.0.0

The owner approved six defaults for drafting on December 22, 2026 and
approved the frontend rules and examples below for implementation on
December 24. This decision covers #28, #30, #31 and #32. It includes host
metadata for classes and typed results. It leaves RFC 0002 unchanged.
The remaining runtime and layout proposals retain draft status.

## 1. Motivation and boundaries

A backend needs a consistent interpretation of a parsed expression regardless
of host integer promotion, string conventions or exception behavior. A binding
is a name associated with a declaration. A contextual literal receives a type
from an expected destination, parameter or return type. A fallible result is
a value containing either a success value or a typed error.

[Name resolution](../compiler/frontend/resolution.md) precedes these checks.
It determines which declaration a name denotes. It cannot establish whether
a value is initialized or a call is type-correct.

## 2. Decisions and review cases

| Approved default | Expected acceptance | Expected rejection or failure |
|---|---|---|
| Exact numeric types with contextual literals | `int8 x=127;` and `int32 y=1;` | `int8 x=128;` and implicit widening in `int8 x=1; int32 y=x;` |
| Checked overflow | `int8 x=126; x=x+1;` yields 127 | Incrementing an int8 parameter at 127 detects overflow before storing a result |
| Mutable locals, including var | `int32 x=1; x=2;` and `var y=true; y=false;` | `var y=true; y=1;` changes type |
| Immutable UTF-8 strings | `string s="a\0b"; s="next";` rebinds s and preserves embedded zero in the original value | `s[0]='b';` attempts mutation |
| All paths return a value for non-void functions | `int32 f(bool b){if(b){return 1;}else{return 2;}}` | `int32 f(bool b){if(b){return 1;}}` reaches the closing brace |
| Explicit same-error propagation | A caller returning Result of int32 or E explicitly forwards E from a callee | Implicit discard or direct forwarding of E into a different error type F |

Local fragments assume an enclosing block. Result notation is conceptual.
The ASCII source restriction still applies inside literals. UTF-8 describes
runtime values and permits future non-ASCII input through validated APIs.

## 3. Approved frontend rules and open runtime choices

### Numeric checking and assignment

Use the fixed widths in RFC 0002. Match operand types exactly after contextual
typing. An already typed expression retains its type even when its value fits
a narrower destination. Permit an explicit checked conversion when the target
can represent the value. A lossy conversion needs separately specified rounding
or truncation. Numeric aliases, conversion syntax and float precision rules
remain open. Implicit lossless widening reduces annotations but complicates
mixed signedness. Exact matching keeps the conversion site visible.

Use int32 and float64 for unconstrained literals such as `var x=1;` and
`var y=1.5;`. Requiring context everywhere would prevent these inferences.
Arithmetic and ordering require matching numeric types. Remainder accepts
integers only. Equality accepts matching primitive value types. Match direct
calls against declared argument count, parameter types and return type.
Check an immediately negated integer literal as a signed mathematical value
so `int8 x=-128;` fits and `int8 x=-129;` fails. Reject a negative unsigned
value. Reject constant integer overflow during checking. For runtime overflow,
including signed minimum divided by minus one, check before performing a host
operation that could be undefined. [RFC 0005](ARK-RFC-0005.md) records the
approved fatal trap for integer overflow, integer division or remainder by
zero and failed checked integer conversions. A recoverable failure would
change the result type. Floating-point exceptional values remain open.

Require a writable destination for assignment. Reject `1=2;` and a read of
`int32 x;` before assignment along every incoming path. Permit declaration
without reading the storage. Parameters are read-only to reduce accidental
writes. A local copy permits rebinding where needed.
Binding mutability grants no permission to mutate shared storage.

### Text and conditions

Represent string contents logically as length-delimited valid UTF-8. Do not
derive length from a zero terminator. Reject invalid external encodings or
require an explicit replacement policy. Byte offsets simplify interoperability
but can split a scalar. Scalar indexing needs validation and potentially linear
scans. Leave indexing, normalization, char range, storage and ownership open
for review with RFC 0004. No ABI or allocation model is selected.

Require bool conditions and operands for logical operators. Reject `if(1){}`.
Use left-to-right evaluation with short-circuit AND and OR, so a false
left operand of AND skips the right call. Eager evaluation simplifies some
lowering but changes side effects. An omitted for condition acts as true.
Continue targets the for update or while condition. Break exits the nearest
loop. Reject either outside a loop. Reject a value in a void return and an
empty non-void return. Allow void fallthrough. For non-void functions, begin
with conservative branch analysis, treating loops as potentially exiting.
A proof of divergence could later accept more functions such as an endless
loop without break. Confirm that exception before admitting it. Recursion
uses the declared signature without promising termination.

### Error flow

A fallible call yields one success or error variant. Approved handling paths
are exhaustive inspection, explicit propagation or explicit dismissal. A
temporary assignment transfers the obligation to the binding. A join with
any unhandled path fails. For example, handling an error only in the true
branch and silently dropping it on the false branch fails. A propagation
operation evaluates its input once, continues with the success payload, or
returns the original error immediately while honoring normal scope cleanup.
Different success types can coexist when the error type matches. Require
explicit mapping for a different error type. Implicit conversion reduces
boilerplate but can hide loss of error information.

Propose an assertion failure as a distinct unrecoverable event. A false
assertion cannot silently construct a recoverable error. Trap versus unwind,
cleanup on fatal paths, result representation, dismissal spelling and error
syntax need separate review with RFCs 0004 and 0005. RFC 0002 provides no
Result declaration, propagation operator or assertion grammar.

## 4. Concrete objects and deferred work

Retain concrete classes, encapsulation and explicit composition. Resolve
calls to a concrete callable at compile time. A composed field does not
implicitly export its methods. Test that an inaccessible field remains
inaccessible through a containing class. Preserve withdrawn and deferred
AS-OOP entries in RFC 0001 §5. Interfaces and overloading require separate
owner approval.

Track physical layout separately from type compatibility. Field ordering,
padding, alignment, explicit structure layouts, specialized code generation and
foreign representations await a layout review with RFC 0005. Lifetime,
construction lifetimes and destruction require RFC 0004. No layout, inheritance,
backend or garbage collector is implied by this draft.

### Member resolution review for #32

These examples describe approved metadata. RFC 0002 has no class production.
Consider a Pair with public fields left and right of concrete type Counter.
Counter has a public instance method step and a private field count.

| Decision | Approved outcome | Alternative and cost |
|---|---|---|
| Visibility | Default to private within the declaring class. Reject external access to pair.left.count at count and identify its declaration. | Module privacy permits more helpers but expands access. |
| Composition | Resolve pair.left.step() directly. Reject pair.step() even if only one field provides step. Reject duplicate declarations at the second name. | Forwarding requires collision and ambiguity rules. |
| Construction | Require each field exactly once before exposing the value. Reject missing right and duplicate left. | Default construction requires a default for every field type. |
| Dispatch | Require a class receiver for static methods and a value for instance methods. Permit recursive calls to a known signature. Reject calls through stored values. | Explicit indirect calls require a callable type and lifetime contract. |
| Specialization | Select one exact concrete specialization. Reject missing or duplicate matches. Reject direct and mutual by-value containment cycles, including through specialization. | Inference needs ambiguity rules. Shared code needs representation guarantees. |

### Frontend review fixtures for #30 and #31

Each row describes an independent check after successful name resolution.
For a diagnostic, retain the source ID and half-open span of the indicated
expression or exit. Keep related declaration locations across files.

| Case | Accept | Reject and locate |
|---|---|---|
| Contextual argument to a function taking uint8 | `take(255);` | `take(256);` at 256 |
| Return compatibility | `int32 f(){return 1;}` | `int32 f(){return true;}` at true |
| Definite assignment | `int32 x; if(b){x=1;}else{return 0;} return x;` | Remove the else clause and report the final x |
| Loop exit | `while(b){break;}` | `while(b){x=1;break;} return x;` at x if initially uninitialized |
| Update edge | `for(;b;x=x+1){x=0;continue;}` | Move continue before the assignment and report the update read of initially uninitialized x |
| Missing value | `int32 f(){return 0;}` | `int32 f(){while(true){return 0;}}` at the function closing brace under conservative analysis |

On 2026-12-24 the WSL driver built from 459b849 accepted both columns
with `--resolve` in one file using distinct function names, a bool parameter
b, a local `int32 x;` where needed and `void take(uint8 v){}`.
This historical check covers syntax and name lookup only. See the
[frontend guide](../compiler/frontend/semantics.md) for semantic tests.

For fallible metadata, compare a call returning error E in a caller returning
E with the same call in a caller returning F. Mark the propagation site in
the latter. For a stored result, exercise dismissal on both branches, then
remove one dismissal and identify the unhandled exit and original call.

## 5. Verification and dependencies

The rows below describe verification scope including future work.
Current tests cover the frontend subset. Milestone 1 covers owner review. The
implementation milestones below follow RFC 0001 §15 subject to #24.

| Parent IDs | Method and acceptance | Dependencies and milestone |
|---|---|---|
| AS-TYP-001–005, 011 | Compile exact, mismatched and boundary values at each width. Exercise min, max and one beyond, including runtime checks before stores. | AS-CMP-005/006, RFC 0002, M2 |
| AS-TYP-006 | Test embedded zero, valid and malformed external UTF-8, rebinding and rejected mutation. | RFC 0004, M2/4 |
| AS-MEM-012, AS-SYN-005/006 | Analyze definite assignment across branches and test inferred type stability. | Control flow, M2/4 |
| AS-CTL-001–003, 006–008 | Compare branch exits, loop targets and recursive calls with expected paths. Reject missing returns and out-of-loop jumps. | AS-CMP-005/006, M2/3 |
| AS-ERR-001–005 | Inspect result paths and test matching propagation, mismatches, dismissal and exactly-once cleanup. | Error grammar, RFC 0004, proposed M4 |
| AS-ERR-006 | Exercise true and false assertions and verify distinct failure reporting. | RFC 0005 failure policy, proposed M4 |
| AS-OOP-001–008, 017, 020–021, 023–024, 027–029 | Inspect access and static targets. Test rejected private access and cleanup order after ownership review. | Class grammar, RFCs 0004/0005, M3/4 |
| AS-TYP-007–010, 012–013, AS-CTL-004–005 | Deferred. Require separate examples for aggregates, generics, options, byte order, iteration and matching before verification. | Additional grammar and owner decisions, milestone open |

Runtime failure handling, float precision, representation, grammar extensions
and allocation of error semantics between RFCs 0003 and 0005 remain open.
The design avoids
relying on host overflow, C string termination or unchecked error loss.
