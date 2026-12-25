# Name resolution and module review (#29)

[Foundational RFC](../../rfc/ARK-RFC-0001.md) §§3, 12 and 16 · AS-SYN-004,
008, 010–012 and AS-CMP-005, 009 · milestones 2–3.

## Owner-directed lexical scopes

Collect all functions before walking bodies, including mutually recursive
functions. Parameters share the outer body scope. Each inner block opens a
scope. A for initializer belongs to a scope covering the condition, update
and body, ending after the loop. A local enters scope after its initializer
(or immediately after an uninitialized declaration). Resolve the nearest
binding first, proceeding outward to the file. Compare exact bytes.
Reject same-scope duplicates. In an inner block, `int32 x=x;` reads outer x
and introduces a new x. Definite initialization remains a later check.

`-Wshadow` requests a warning with the hiding and hidden declarations.
`-Werror=shadow` enables the check and makes it fatal. Neither flag changes
lookup. Without either flag, shadowing alone produces no diagnostic.

## Module model

The owner approved these scope and module rules on December 22, 2026
for the frontend implementation. RFC 0002 syntax is unchanged.

Use a closed list of immutable parsed files with explicit metadata. One file
defines one module. Use unique, case-sensitive dotted names whose components
are RFC 0002 identifiers. No path search, case folding, prelude, wildcard
imports, implicit re-exports or order-based tie breaking. The host supplies
the metadata and its source locations separately. RFC 0002 still reserves
`import`. No new Arken syntax or filesystem layout follows from this model.

| File | Module | Arken source | Metadata |
|---|---|---|---|
| math.ark | Lib.Math | `int32 twice(int32 x){return x+x;} void helper(){}` | Export twice only |
| main.ark | App | `int32 run(){return Math.twice(twice(1));}` | Import module Lib.Math and symbol twice from Lib.Math |

A module import binds its final component (`Math`). A symbol import binds
the exported function directly (`twice`). Both share file scope with functions.
A module qualifier is only valid as the base of dot access. Members on values
use a separate [class metadata API](semantics.md). All functions default to private. Reject every import
cycle including self-imports. Function recursion alone is legal.

## Calling the resolver

[resolver.h](../../../compiler/frontend/resolver.h) defines `resolve_names`.
Pass a nonempty array of modules with one successful source root each,
the original bytes, immutable trees, metadata and unique snapshot IDs.
Keep them alive through the call. Supply the module name location in
`site`, an array of exported function IDs, and import records with their
locations. A null symbol selects a module import. The driver treats each
input separately as Main and supplies no imports or exports.

The listener receives RESOLVED_NAME with the use and target spans. Save
these pairs only on overall success. For diagnostics the second span is a
related declaration, import or context. The callback receives source IDs,
and its caller owns the ID-to-path mapping. The resolver validates the
graph before binding file bodies. Invalid graphs can prevent later checks.
Each resolution call indexes exact dotted module names in registration order.
Graph traversal still follows input and import order. The first direct or
qualified member lookup builds a function index for that module, including
private declarations so diagnostics can distinguish them from missing names.

File bindings use a separate hash table. Bucket chains hold one-based offsets
in newest-first order. Scope exit pops entries in reverse declaration order,
restoring shadowed names even when unrelated names share the same bucket.
Storage starts at 16 slots on first use and doubles when full. Rebuilding
chains in declaration order preserves visibility across growth. Every lookup
checks exact bytes. Many collisions can still make a lookup linear.
Allocation failure returns RESOLVE_NO_MEMORY and invalidates provisional
events. See the [index measurements](../../../benchmarks/INDEXES.md) and
[earlier storage measurements](../../../benchmarks/MEMORY.md).

Expression traversal relies on the parser's contiguous postorder
storage and processes flat chains iteratively.

## Acceptance examples

[Resolver tests](../../../tests/parser/test_resolver.c) check two-file resolution by checking both uses of twice against its declaration
in math.ark. The suite reverses input order and exercises these changes independently.

| Change | Primary location | Related location |
|---|---|---|
| Add a second import of twice | Second import | First import |
| Reference Math.missing | missing | Lib.Math module metadata |
| Reference Math.helper | helper use | Private helper declaration |
| Import a missing module | Import | Importing module context |
| Add a reverse edge to App | Cycle closing edge | Earlier edge in cycle |
| Use x after its block ends | x use | Enclosing function context |

An unknown name has no declaration. Identify context as such. Preserve source
IDs and both endpoints, including metadata spans. Alternatives include path
inference (less configuration, platform-dependent collisions), implicit public
exports (simpler, weaker encapsulation) and cycle grouping (more flexible,
requires initialization rules). Import syntax, package discovery, aliases,
object members and standard library naming remain open.
