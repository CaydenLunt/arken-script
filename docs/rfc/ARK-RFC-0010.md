# ARK-RFC-0010

## Integrated Documentation, Testing and Behavioral Contracts

| Field | Value |
|---|---|
| RFC | ARK-RFC-0010 |
| Status | Draft — opt-in testing policy approved 2026-12-24 |
| Version | 0.1.0 |
| Date | December 2026 |
| Category | Language specification and toolchain |
| Dependencies | ARK-RFC-0001; [0002](ARK-RFC-0002.md) v1.0.0, [0003](ARK-RFC-0003.md) frontend subset, planned 0004–0007 |

## Approval scope (2026-12-24)

The owner approves optional declaration-level tests, including for public
declarations. Separate tests remain supported. Compilation requires neither
a test annotation nor an exemption marker. Reports must distinguish absent,
skipped and unexecuted tests from passing tests. A declaration without an
inline test can compile without receiving credit for a passing test.

Proposed requirement IDs, annotation syntax, contract enforcement, tooling
and coverage thresholds remain in draft. This decision claims no implementation.

## Abstract

Documentation and testing are first-class, opt-in Arken Script capabilities at the declaration level. First-class support is a toolchain obligation, not an obligation to annotate every declaration. Structured declaration annotations express intent, examples and expected behavior. The compiler derives executable test cases from those annotations and documentation from the same analyzed declarations. This requires neither an external testing framework nor an external documentation generator.

## 1. Scope and motivation

Keep implementation, behavioral examples and API documentation together; reduce test boilerplate and detect drift between signatures and annotations. Support explicit procedural tests for behavior that cannot be expressed in examples. This RFC proposes requirements under the conventions of RFC 0001; examples are illustrative, not finalized grammar or implemented features. Formal proof, exhaustive testing, backend selection, a specific build system and exception semantics are non-goals.

## 2. Proposed surface syntax

```java
@description "Returns the incremented value."
@param x "The integer to increment."
@returns "The incremented integer."
@when 1 expect 2
@when 0 expect 1
@when -1 expect 0
public int32 increment(int32 x) {
    return x + 1;
}
```

Annotations are parsed language constructs, not free-form comments. A contiguous sequence attaches to the following declaration. A scalar input is shorthand for one positional argument; parentheses delimit multiple or zero arguments. Strings use normal language literal rules. The proposed line-oriented termination applies only outside nested delimiters or strings; RFC 0002 must resolve line endings, semicolons, multiline forms and recovery. Existing comments remain ordinary comments. All names below are provisional contextual keywords within annotations.

```java
@description "Multiplies two integers."
@param a "First factor."
@param b "Second factor."
@returns "Product."
@when (2, 3) expect 6
@when (0, 7) expect 0
public int32 multiply(int32 a, int32 b) {
    return a * b;
}
```

| Annotation | Proposed purpose |
|---|---|
| @description | Human-readable summary |
| @param | Named parameter documentation |
| @returns | Return value documentation |
| @when ... expect | Executable input/output example |
| @when ... throws | Possible exception expectation, conditional on an approved exception model |
| @when ... expect error | Typed error outcome, subject to Result semantics |
| @requires | Preconditions |
| @ensures | Postconditions |
| @invariant | Object or state invariant |
| @property | Generated-input property checks |
| @benchmark | Opt-in performance measurements |
| @example | Executable usage example with explicit expected behavior |
| @deprecated | Deprecation metadata and diagnostic |
| @since | Version metadata |

Documentation applies to appropriate declarations (including concrete classes, methods and modules); behavioral annotations apply only to supported callable or object targets. The semantic analyzer resolves each parameter by name, each callable by declaration identity rather than textual name lookup, and checks arity, argument and expected-result types using ordinary conversion rules. Duplicate singleton metadata, unknown parameters, orphan annotations and unsupported target kinds are diagnosed. Multiple cases are legal. Parameter documentation is not an executable expression.

Declarative behavioral examples are optional on every otherwise valid declaration, including public declarations. Zero examples is valid and requires no exemption annotation. Ordinary compilation and documentation generation MUST NOT reject declarations solely because no tests are attached. Developers may use separate procedural, integration or external tests instead, or leave a declaration untested. Absence of a declaration-level test does not establish absence of all verification.

## 3. Declarative and procedural testing

Each case generates a separately identifiable test with its source span and declaration identity. The harness arranges typed inputs and a fresh fixture where needed, invokes the actual compiled implementation once, then asserts against the independently specified expected outcome. Expected values are not inferred from the implementation. Inputs and expectations must obey ordinary type, ownership, lifetime and unsafe rules; a generated test must not obtain privileged access. Initial cases use deterministic literals or approved constant expressions. Exact equality follows the type's specified equality semantics; unsupported comparisons require explicit predicates. Floating-point approximate comparisons require an explicit tolerance policy (absolute/relative tolerance, NaN and infinity semantics); no implicit approximate equality.

Typed error expectations distinguish success, expected error and unexpected failure. A panic, timeout or unrelated failure does not satisfy an expected typed error. Exception syntax remains conditional on RFC 0001 section 7. A contract violation is distinct from an application error. A case outside a declared precondition must be rejected or explicitly designated as a contract-violation test, not treated as an ordinary valid input. Do not combine a nonzero divisor precondition with a zero-divisor ordinary error example.

Procedural tests support Arrange/Act/Assert, setup and cleanup, custom assertions and fixtures for methods, generic instantiations, stateful objects, networking and asynchronous operations. Exact test block, fixture and mock interfaces remain open. Each case must have independent state where practicable; explicitly shared resources must be declared and scheduled safely. Timeouts, crashes, assertion failures, skips and infrastructure failures are distinct results. Tests do not run as a side effect of ordinary compilation or documentation generation. Test builds compile the real implementation, not a generated substitute.

Property testing is opt-in, using bounded generated inputs, recorded seeds and reproducible counterexamples; shrinking is recommended. It does not prove a universally quantified property. Benchmarks are opt-in and report units, sample count and measurement conditions; timing results are not correctness proofs. Concurrency and external I/O tests need explicit fixtures, time limits and environmental permissions; use controlled clocks for watchdog cases where feasible.

## 4. Behavioral contracts

```java
@description "Returns a nonnegative value for a nonnegative input."
@param x "Nonnegative input."
@returns "The original value."
@requires x >= 0
@ensures result >= 0
@when 0 expect 0
@when 7 expect 7
public int32 identity(int32 x) {
    return x;
}
```

Preconditions describe valid calls; postconditions describe successful returns; invariants describe valid object states at specified observation boundaries. The proposed reserved contextual name result denotes the returned value in postconditions. Expressions must be boolean and side-effect-free, must not introduce unsafe access or extend lifetimes, and must obey synchronization rules. Old-state capture, composition and nested-object invariants, mutation boundaries, constructors/destructors, error exits, async suspension and concurrent invariant checks require explicit specifications. Contract expressions are not permission to optimize away safety checks. Distinguish checked, violated, proven (only with sound evidence) and not checked/unverifiable. Test-only assertions never become production runtime checks. Contract enforcement policies, failure mechanism and optimization rules remain open; disabling optional checks cannot disable mandatory language safety.

## 5. Toolchain and artifacts

The lexer retains annotation tokens and source spans; the parser attaches structured annotation nodes to declarations; semantic and ownership analysis validate them. The analyzed representation feeds documentation generation and test lowering separately from normal code generation. The backend remains independent. Test generation produces a separate harness linked to the compiled implementation. Production builds exclude generated test-only code, fixtures and benchmark machinery; optional runtime contracts are a separate policy. Documentation is available as human-readable output and should offer a versioned machine-readable representation containing signatures, source locations, annotations and stable case identities. Documentation generation does not execute user code. Test result links are optional and must identify the actual run, build and status; unexecuted cases must not be shown as passing.

The compiler command in RFC 0001 is arkc. Proposed companion driver spelling arken (or equivalent arkc modes; not an approved build system):

| Command | Proposed behavior |
|---|---|
| arken build | Compile production artifact |
| arken run | Compile/run program as appropriate |
| arken test | Discover, compile and execute declared and procedural tests |
| arken test --coverage | Report instrumented coverage |
| arken doc | Generate API documentation without executing tests |
| arken check | Static diagnostics without execution |
| arken verify | Build, test and validate documentation/policy |
| arken bench | Run opt-in benchmarks |

Test reports identify case, declaration, source location, inputs, expected/actual outcome and summary; failure returns nonzero exit status. Provide filters and machine-readable reports as tooling matures. Coverage distinguishes statement/branch metrics and scope; it does not imply path completeness or correctness.

## 6. Project policies

Proposed configuration, not an approved configuration format:

```toml
[documentation]
require_public_description = true
require_parameter_docs = true
require_return_docs = true

[testing]
# Optional project verification policies; no per-declaration test requirement.
# minimum_coverage = 90

[compiler]
warnings_as_errors = true
```

Policies are opt-in, with explicit scope and exclusions; declarations without return values do not require return-value text. Projects may opt into coverage and other evidence-based verification policies, but declaration-level test presence or a minimum number of annotations MUST NOT be treated as evidence of correctness or required for language validity. No mandatory per-declaration test annotation or exemption marker is defined. A possible future `@no_test` marker, including its spelling, rationale, scope and review policy, requires separate owner approval; it is not required now. Coverage thresholds apply to the selected metric and scope and must fail when measurement is unavailable rather than silently report success. Diagnostics identify the relevant declaration or annotation and policy. Policy does not require redundant documentation of private implementation details by default.

### Verification integrity and compliance complacency

The toolchain should encourage meaningful evidence rather than annotation quotas. Developers must not be incentivized to add placeholder cases, tautological assertions, expectations copied from the implementation, or blanket expected failures merely to satisfy policy. Reports MUST distinguish no declared cases, not executed, passed, failed, skipped and infrastructure failures. A run with zero discovered cases must report that fact, not claim tested behavior. An expected typed application error is a passing case only when the declared specific outcome is actually observed; it is not a mechanism for suppressing a failing test. Any future expected-failure or quarantine facility requires explicit semantics, separate reporting and review; it must not silently convert failures into passes. Test count and coverage alone do not establish test quality; review and targeted negative or mutation checks may supplement them. No claim is made that the compiler can generally identify fabricated or weak tests.

## 7. Proposed normative requirements and verification

The following new IDs are proposed, not approved baseline additions. Each row is a traceable requirement with an objective acceptance criterion. Milestones refer to RFC 0001 and are proposed; advanced features may be deferred without claiming complete conformance.

| ID | Requirement | Verification / acceptance | Dependencies / milestone | Status |
|---|---|---|---|---|
| AS-DOC-001 | The compiler MUST parse structured declaration annotations. | Test: valid annotations attach to the correct declaration; malformed and orphan forms fail. | AS-SYN-001–003, AS-CMP-002–005 / 1–2 | Draft |
| AS-DOC-002 | The semantic analyzer MUST validate documentation references against the annotated declaration. | Test: unknown parameter and incompatible target rejected; valid references accepted. | AS-CMP-005–006 / 2 | Draft |
| AS-DOC-003 | The toolchain MUST generate API documentation from analyzed declarations and annotations. | Test: generated signature, parameter text and examples match fixture. | AS-DOC-001–002 / 2–3 | Draft |
| AS-DOC-004 | Documentation generation MUST NOT execute user code. | Test: sentinel side effect absent during doc generation. | AS-DOC-003 / 2 | Draft |
| AS-DOC-005 | The toolchain SHOULD export versioned machine-readable documentation. | Test: schema validates and preserves declaration identity and source span. | AS-DOC-003 / 3 | Draft |
| AS-DOC-006 | The toolchain SHOULD expose deprecation and version metadata. | Test: deprecated usage yields source diagnostic and docs show version. | AS-DOC-002–003 / 3 | Draft |
| AS-TST-001 | The compiler MUST derive an executable test case from each valid declarative behavioral example. | Test: three annotations generate three independently reported cases. | AS-DOC-001, AS-CMP-005–008 / 2 | Draft |
| AS-TST-002 | The compiler MUST type-check generated test inputs and expectations. | Test: wrong arity/type fails before execution. | AS-CMP-006, AS-TST-001 / 2 | Draft |
| AS-TST-003 | The test runner MUST invoke the annotated implementation and compare the actual outcome to the specified expectation. | Test: deliberate wrong implementation fails; corrected implementation passes. | AS-TST-001–002 / 2 | Draft |
| AS-TST-004 | The toolchain MUST support explicit test execution without an external testing framework. | Demonstration: run fixtures using shipped toolchain alone. | AS-TST-003 / 2 | Draft |
| AS-TST-005 | The runner MUST report case identity, source location, outcome and summary. | Test: mixed pass/fail fixtures report correct source and counts. | AS-CMP-009, AS-TST-004 / 2 | Draft |
| AS-TST-006 | Failed test runs MUST return nonzero exit status. | Test: failing assertion and runner failure return nonzero; all-pass run returns zero. | AS-TST-004 / 2 | Draft |
| AS-TST-007 | Production builds MUST exclude test-only generated code and fixtures. | Analysis/test: inspect production artifact and verify test sentinel never runs. | AS-CMP-008, AS-TST-001 / 2 | Draft |
| AS-TST-008 | The toolchain MUST support procedural tests. | Test: setup/action/assertion/cleanup fixture produces expected result. | AS-TST-004 / 3 | Draft |
| AS-TST-009 | Generated tests MUST obey normal safety and access rules. | Test: illegal borrow, private access and unsafe operation rejected. | AS-MEM-001–025, AS-OOP-027 / 4 | Draft |
| AS-TST-010 | The runner MUST distinguish expected typed errors from unexpected failures. | Test: correct error passes; wrong error, crash and timeout fail. | AS-ERR-001–005 / 3–4 | Draft |
| AS-TST-011 | The runner SHOULD provide reproducible property testing. | Test: seed replays a failing generated input. | AS-TST-008 / later | Draft |
| AS-TST-012 | The toolchain SHOULD support optional coverage measurement. | Test: known branch fixture yields expected covered/total counts. | AS-VIS-009, AS-TST-004 / 3+ | Draft |
| AS-TST-013 | The toolchain SHOULD support opt-in benchmarks. | Demonstration: explicit benchmark run reports samples and units; normal tests omit benchmarks. | AS-TST-004 / later | Draft |
| AS-TST-014 | The runner MUST distinguish incomplete execution from a passing case. | Test: timeout, crash, skip and infrastructure error are not pass. | AS-TST-004 / 2–3 | Draft |
| AS-TST-015 | The toolchain SHOULD support configurable documentation and test policies. | Test: enabled documentation or coverage policy diagnoses a violating fixture; disabled policy permits it; an otherwise valid declaration without inline cases remains valid. | AS-DOC-002, AS-TST-004, AS-TST-012 / 3+ | Draft |
| AS-TST-016 | The toolchain SHOULD support a combined verification operation. | Test: build, documentation policy or test failure makes verification fail. | AS-DOC-003, AS-TST-006, AS-TST-015 / 3+ | Draft |
| AS-TST-017 | Declaration-level behavioral examples MUST be optional; absence MUST NOT require an exemption annotation or invalidate an otherwise valid declaration. | Test: compile public and private declarations without test annotations; discover separate procedural tests independently. | AS-CMP-003–006, AS-TST-008 / 2–3 | Draft |
| AS-TST-018 | Verification reports MUST distinguish absent or unexecuted test evidence from passing evidence and MUST NOT count suppressed failures as passes. | Test: zero-case, skipped, failed and expected typed-error fixtures produce distinct accurate outcomes. | AS-TST-005–006, AS-TST-010, AS-TST-014 / 2–3 | Draft |
| AS-CTR-001 | The language SHOULD support typed preconditions, postconditions and invariants. | Test: valid boolean constraints accepted; wrong-type constraint rejected. | AS-CMP-005–006, AS-ERR-006 / 3–4 | Draft |
| AS-CTR-002 | Contract checks MUST NOT circumvent safety or change application state. | Analysis/test: side-effecting or unsafe constraint rejected; state unchanged by checks. | AS-MEM-001–025, AS-CON-003 / 4+ | Draft |
| AS-CTR-003 | The toolchain MUST distinguish test assertions from runtime contract enforcement. | Test: ordinary build excludes test cases; contract behavior follows explicit policy. | AS-TST-007, AS-CTR-001 / 4+ | Draft |
| AS-CTR-004 | Verification reports MUST NOT represent unproven constraints as proven. | Inspection/test: unchecked and dynamically sampled constraints are identified distinctly from sound proofs. | AS-CTR-001 / 4+ | Draft |

## 8. Security and limitations

Tests execute project code with the permissions of the runner; do not imply sandboxing unless specified. Do not automatically run tests on opening an untrusted project. Provide resource limits and explicit permission policies for external I/O and concurrent work. Reports may contain sensitive test data; redaction policy is open. Passing tests and coverage do not prove correctness, memory safety, timing guarantees or deadlock freedom. Contract checks cannot replace ownership analysis or required protocol validation.

## 9. Alternatives and open decisions

Ordinary comment-based doctests are simple but weaker in attachment/type checking; a standalone framework offers flexibility but adds boilerplate; executable annotations plus procedural tests combine both. Existing precedents include Python doctest, Rust documentation tests, D and Zig integrated testing, and Eiffel/Ada/SPARK contracts. No external compatibility is required.

Owner review is requested for annotation delimiters and exact keywords; whether error expectations use expect error or another Result spelling; equality/tolerance syntax; receiver/fixture and generic binding; property generators; benchmark interfaces; contract enforcement and failure policy; composition and concurrency semantics; test isolation; report schemas; tool command and configuration naming; and optional coverage and public documentation policies; any future explicit no-test marker or expected-failure/quarantine policy. RFC 0002 should settle lexical rules, 0003 typing and object attachment, 0004 safety, 0005 harness and tooling, 0006 concurrency, and 0007 controllable timing. No implementation or test execution is claimed.

End of ARK-RFC-0010.
