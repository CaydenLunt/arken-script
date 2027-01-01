# ARK-RFC-0005

## Compiler architecture and initial native ABI

Draft 0.2 · 2026-12-25 · [#33](https://github.com/CaydenLunt/arken-script/issues/33),
[#34](https://github.com/CaydenLunt/arken-script/issues/34),
[#35](https://github.com/CaydenLunt/arken-script/issues/35)

Parent [RFC 0001](ARK-RFC-0001.md) §§7, 12–16. Dependencies include
[approved syntax](ARK-RFC-0002.md), the [frontend subset](ARK-RFC-0003.md)
and the [1.0 release gates](../specification/release-scope.md).
This revision includes the owner's December 24 and 25 decisions. The choices in
§1 are approved for the initial compiler. Later ABI extensions remain drafts.
No new requirement IDs or source productions are introduced.

## 1. Approved scope

- Target Linux x86-64, System V AMD64 C calling convention. Emit C11, use
  GCC for ELF64 objects and linking, and request DWARF debug information.
- Evaluate operands and call arguments once in source order, left to right.
  Short-circuit AND and OR. Preserve these decisions in a typed intermediate
  representation (IR) independent of the target.
- Split recoverable typed results into explicit success and error paths.
  Integer overflow, integer division or remainder by zero and failed checked
  integer conversions terminate through a fatal trap without unwinding.
- For the native demo, use a private helper taking a length-delimited UTF-8
  byte sequence. Write exactly `Hello, World!` plus LF to standard output,
  with status zero on success and nonzero on output failure.

On 2026-12-25 the owner approved the following scope for #37 and #38.

- A linked program has exactly one `int32 main()`. The C startup wrapper
  returns its value unchanged. Linux exposes the low eight bits as the
  normal process exit status. All input files share one namespace of
  unique top-level functions. Calls can cross files in either input order.
  Source imports and a stable module ABI remain deferred.
- The private `write_stdout("literal")` binding accepts one string literal
  and returns `int32` status 0 on success or 1 on failure. It adds no newline.
  A declared name takes precedence over the fallback binding.
  The System V C signature is
  `int32_t ark_write_stdout(const unsigned char *bytes, size_t length)`.
  Generated static literal storage contains RFC 0002 decoded bytes (the
  ASCII subset of UTF-8). Length excludes the C terminator and includes
  embedded zeros. See §4 for borrowing and failure behavior.

The [link driver](../../compiler/link.sh) compiles verified IR through
C11. Shared prototypes allow separate object compilation after whole-program
analysis. Independent incremental frontend compilation remains open.
[Clean native checks](../../tests/target/program.sh) cover #37–39. The
[Hello World compile test](../../tests/README.md#hello-world-compile-test)
builds the release example and packages execution evidence (#40, AS-CMP-008).

## 2. Motivation and alternatives

The first backend needs a testable calling boundary and traceable failures
on one target. Keeping the IR independent of C preserves later options.

| Path | ABI and object format on the target | Build and debug tradeoffs |
|---|---|---|
| C11 via GCC, selected | GCC performs System V argument classification, register allocation, relocations and ELF64 emission | GCC, binutils, C headers and startup libraries. Generated C is inspectable. GCC can emit DWARF. Arken line mapping needs validation. |
| LLVM IR | The frontend supplies target layout and ABI details to LLVM for ELF64 generation | Requires LLVM tooling or libraries and compatible IR versions. Offers optimization passes and explicit debug metadata at the cost of a second IR translation. |
| Direct native emission | Compiler implements the calling sequence, instruction encoding, relocations and ELF64 writer | Can use a system linker. Compiler must also supply register allocation, unwind metadata where needed and DWARF mappings. Largest initial verification burden. |

Only the selected C route was probed. Windows x64 with PE/COFF and macOS
with Mach-O would require separate ABI and toolchain validation. Compiler
host portability does not expand the set of supported output targets.

## 3. Pipeline and representation

Load one immutable source snapshot, tokenize, parse, resolve, type-check
and analyze control flow. Lower only successful semantic input. The IR
owns its source bytes, typed slots, signatures, instructions and blocks.
Preserve source identity and half-open byte spans. The
[IR guide](../compiler/ir.md) specifies the current storage, verifier,
dump and supported constructs. Reject a malformed graph before use.
Ownership and lifetime checks remain a future prerequisite for lowering
resource-bearing programs under RFC 0004.

The C emitter sequences effects in separate statements. Passing
several effectful calls directly as C arguments would lose evaluation order.
Check integer operations before any undefined host operation, including
signed minimum divided by minus one. Handle signed minimum remainder by
minus one without evaluating an undefined C remainder expression. Preserve
the mathematical zero remainder. Check ranges before narrowing. Do not
rely on signed wraparound or C's default integer promotions.

A fallible signature carries a success type and a distinct error identity.
Normal return constructs success. Explicit propagation forwards the same
error immediately, even when the caller has a different success type.
Exhaustive handling and explicit dismissal are separate actions. Traps
cannot be caught as typed errors. Future normal and propagated exits need
the cleanup rules of RFC 0004. Result layout, assertion failure policy and
exception support remain open. No stable cross-language Result ABI follows.

## 4. Calling boundary and demo

Use matching C declarations across translation units. The probe passes
seven signed 64-bit arguments across an object boundary and checks the
weighted sum. This exercises register and stack arguments and integer
return under System V. It does not validate aggregate layout, variadics,
floating-point classification or a public Arken ABI. Keep private runtime
symbols separate from user names. A future public interface requires
explicit safety review, fixed layout tests and an approved foreign boundary.

For #38, the caller keeps the input bytes valid through the synchronous
write. The helper retains no pointer. Use the byte count even for embedded
zero. Check both the write count and final flush. The probe exercises a
buffered output failure using Linux `/dev/full`. Handling of signals and
a general standard library I/O error API remains separate.

## 5. Reproduction and evidence

From a Linux x86-64 checkout run `CC=gcc bash tests/target/probe.sh`.
The [script](../../tests/target/probe.sh) compiles the same
[C fixture](../../tests/target/probe.c) twice with C11, strict warnings,
`-O0 -g -fno-lto` and a callee macro on one translation unit. It inspects
ELF headers, decoded source lines and defined/undefined symbols using
readelf and nm, links with GCC, runs the executable and compares bytes
with cmp. A private temporary directory isolates each build. Use Bash,
GNU coreutils, grep, GCC, binutils and glibc development files.

On 2026-12-24 WSL reported x86_64-linux-gnu, Ubuntu GCC 13.3.0
(13.3.0-6ubuntu2~24.04.1), GNU ld 2.42 and glibc 2.39. The probe passed
ELF64 x86-64 REL, DWARF line presence, symbol linkage, the expected sum
138, 14 output bytes with status 0 and output failure with status 1.
The procedure checks behavior and format. Binary identity across builds
and source-level Arken debugging remain unverified.

## 6. Traceability and remaining risks

[Draft RFC 0012](ARK-RFC-0012.md) proposes typed output and logging beyond the approved literal binding. The current ABI remains unchanged.

| Parent obligations | Verification, milestone and status |
|---|---|
| AS-CMP-001–006, 009, 014 | M2 inspection and tests. Check C frontend diagnostics, invalid input, successful lowering and driver failure status. |
| AS-CMP-007 | M4 pending RFC 0004. Analyze lifetimes and rejected escapes. |
| AS-CMP-008, 010–013, AS-INT-001–002 | M2/M5 C probe and [generated object tests](../../tests/target/native.sh) at -O0. [Program checks](../../tests/target/program.sh) cover startup, linking, status and private C output. Optimized builds, Arken debug locations and general outbound foreign calls remain pending. |
| AS-INT-003–007 | M5 pending. Test layout, static and shared libraries, unsafe boundaries and pointer contracts separately. |
| AS-CTL-001–003, 006–008, AS-ERR-001–005, AS-VIS-004, 007 | M2–4 graph tests in [test_ir.c](../../tests/test_ir.c). Inspect joins and failure edges. Native integer checks cover a subset. Cleanup and visualization remain separate. |

Treat source as untrusted. Preserve length bounds, reject invalid references
and propagate allocation failure. Future emitters must escape literal bytes
and identifiers, avoid shell interpolation and never run a stale artifact
after a failed build. The in-memory verifier assumes valid allocation
extents. It is unsuitable as a decoder for external IR files.
