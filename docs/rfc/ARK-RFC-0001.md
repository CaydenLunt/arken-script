# ARK-RFC-0001

## Arken Script: Language Architecture and Foundational Requirements

| Field | Value |
|---|---|
| RFC | ARK-RFC-0001 |
| Status | Draft — architecture principles approved 2026-12-24 |
| Version | 0.1.0 |
| Date | November 2026 |
| Category | Language specification |
| Project | Arken Script / WireForge |
| Intended audience | Language designers, compiler developers, runtime developers |

## Approval scope (2026-12-24)

The owner approves native compilation, static typing, explicit safety boundaries,
class encapsulation and explicit composition as design principles. The approved
[release gates](../specification/release-scope.md) define the 1.0 scope.
The requirements baseline remains in draft pending §13.1 traceability review.
This decision selects no backend, memory model or other open §16 choice.

## Abstract

Arken Script is a proposed verification-oriented, statically typed systems programming language with class-based encapsulation combining Java-inspired syntax with Rust-inspired ownership and memory safety. It is intended to produce native executables, provide predictable resource management, and expose networking capabilities through WireForge. The language emphasizes readable syntax, explicit safety boundaries, concurrency, and runtime fault detection.

## 1. Status and conventions

This document is a project RFC, not an IETF publication. It consolidates the design discussion to date and proposes a baseline for subsequent specifications. MUST and MUST NOT denote mandatory requirements; SHOULD and SHOULD NOT denote recommendations for which justified exceptions may exist; MAY denotes optional behavior. These terms follow the conventions of RFC 2119 and RFC 8174 when capitalized.

The requirements below are proposed normative requirements, not claims about an implemented compiler. The user has explicitly established Java-style syntax, Rust-inspired design, class-based encapsulation and explicit composition, and rejection of arrow and double-colon access syntax. Other architectural choices remain subject to approval. Existing requirement identifiers are retained where practical; this consolidated draft supersedes earlier conversational wording only upon approval.

## 2. Design objectives

- AS-DP-001: Readability and human comprehension.
- AS-DP-002: Compile-time safety wherever practicable.
- AS-DP-003: Avoid unnecessary runtime overhead.
- AS-DP-004: Predictable resource lifetimes.
- AS-DP-005: Prefer descriptive keywords over specialized notation.
- AS-DP-006: Make consequential operations explicit.
- AS-DP-007: Portability across supported targets.
- AS-DP-008: No mandatory virtual machine.
- AS-DP-009: Native interoperability.
- AS-DP-010: Consistent syntax across storage and ownership models.
- AS-DP-011: Progressive abstraction from safe objects to raw memory.
- AS-DP-012: Runtime observability and fault detection.
- AS-DP-013: Abstraction without unnecessary overhead.
- AS-DP-014: Integrated documentation and executable behavioral examples (proposed; RFC 0010).
- AS-DP-015: Prefer explicit composition, predictable execution and human comprehension over abstraction mechanisms that obscure consequential software behavior.
- AS-DP-016: Evaluate abstraction features by engineering utility, safety, traceability and execution predictability, not adherence to traditional object-oriented conventions.

## 3. Syntax and modules

| ID | Requirement |
|---|---|
| AS-SYN-001 | Source syntax MUST be Java-inspired and C-family. |
| AS-SYN-002 | Blocks MUST use curly braces. |
| AS-SYN-003 | Applicable statements MUST terminate with semicolons. |
| AS-SYN-004 | Namespace and member access MUST use a period. |
| AS-SYN-005 | Explicit variable declarations MUST support type-first syntax. |
| AS-SYN-006 | Local type inference MUST be supported. |
| AS-SYN-007 | Single-line and multiline comments MUST be supported. |
| AS-SYN-008 | Identifiers MUST be case-sensitive. |
| AS-SYN-009 | Standalone functions SHOULD be supported. |
| AS-SYN-010 | Imports MUST support modules and individual symbols. |
| AS-SYN-011 | Imported symbols MUST NOT require redundant namespace qualification. |
| AS-SYN-012 | The period MUST be the sole member and namespace access operator. |
| AS-SYN-013 | Safe member access MUST remain consistent across ownership and storage models. |
| AS-SYN-014 | The arrow operator (`->`) MUST NOT be supported for member access. |
| AS-SYN-015 | Double-colon (`::`) namespace access MUST NOT be supported. |
| AS-SYN-016 | Safe references MUST NOT require explicit dereferencing for member access. |
| AS-SYN-017 | Raw pointer declarations MUST NOT require symbolic pointer modifiers. |
| AS-SYN-018 | Address acquisition and dereferencing MUST have descriptive, non-symbolic interfaces. |

Illustrative syntax (not a finalized grammar):

```java
import System.Console;

int main() {
    Packet packet = new Packet(4, 12);
    Console.print(packet.block);
    return 0;
}
```

## 4. Type system and control flow

| ID | Requirement |
|---|---|
| AS-TYP-001 | The language MUST be statically typed. |
| AS-TYP-002 | The compiler MUST enforce type compatibility. |
| AS-TYP-003 | Fixed-width signed and unsigned integers MUST be supported. |
| AS-TYP-004 | Floating-point types MUST be supported. |
| AS-TYP-005 | Boolean values MUST be supported. |
| AS-TYP-006 | Character and string types MUST be supported. |
| AS-TYP-007 | Fixed-length arrays MUST be supported. |
| AS-TYP-008 | User-defined structures MUST be supported. |
| AS-TYP-009 | Enumerations MUST be supported. |
| AS-TYP-010 | Generic types MUST be supported. |
| AS-TYP-011 | Potentially lossy numeric conversions MUST require explicit conversion. |
| AS-TYP-012 | Explicit optional values MUST be supported. |
| AS-TYP-013 | Binary data MUST support explicit byte ordering. |
| AS-CTL-001 | Conditional branching MUST be supported. |
| AS-CTL-002 | Conditional loops MUST be supported. |
| AS-CTL-003 | Counter-based loops MUST be supported. |
| AS-CTL-004 | Collection iteration MUST be supported. |
| AS-CTL-005 | Pattern matching SHOULD be supported. |
| AS-CTL-006 | Early function returns MUST be supported. |
| AS-CTL-007 | Loop termination and continuation MUST be supported. |
| AS-CTL-008 | Recursion MUST be supported. |

Proposed primitive spellings: `int8`, `int16`, `int32`, `int64`, `uint8`, `uint16`, `uint32`, `uint64`, `float32`, `float64`, `bool`, `char`, `string`, and `void`. Aliases, Unicode representation, overflow behavior, and default mutability remain open.

## 5. Object model: class-based encapsulation and composition

Classes group state, operations, ownership, resource lifetimes and behavioral contracts. Arken is not intended to implement the full traditional object-oriented feature set. The initial language favors concrete classes, explicit composition and statically resolved method calls. Requirements withdrawn from the baseline retain their identifiers for historical traceability; they impose no implementation obligation. Reconsideration requires an explicit design decision in RFC 0003.

| ID | Requirement |
|---|---|
| AS-OOP-001 | User-defined classes MUST be supported. |
| AS-OOP-002 | Object instantiation MUST be supported. |
| AS-OOP-003 | Instance fields and methods MUST be supported. |
| AS-OOP-004 | Static fields and methods MUST be supported. |
| AS-OOP-005 | Access modifiers MUST be supported. |
| AS-OOP-006 | Encapsulation MUST be supported. |
| AS-OOP-007 | Constructors MUST be supported. |
| AS-OOP-008 | Deterministic destructors MUST be supported. |
| AS-OOP-009 | Withdrawn from baseline — single class inheritance is not planned for the initial language. |
| AS-OOP-010 | Withdrawn from baseline — abstract classes are not planned for the initial language. |
| AS-OOP-011 | Deferred — language-level interfaces require separate justification and design approval. |
| AS-OOP-012 | Deferred — multiple interface implementations are outside the initial object model. |
| AS-OOP-013 | Withdrawn from baseline — subtype polymorphism and implicit runtime method dispatch are not planned. Compile-time generics are distinct and remain supported. |
| AS-OOP-014 | Withdrawn from baseline — inherited method overriding is not planned. |
| AS-OOP-015 | Withdrawn from baseline — override declarations are not required without overriding. |
| AS-OOP-016 | Deferred — method overloading requires separate justification; distinct descriptive names are preferred. |
| AS-OOP-017 | Generic classes MUST be supported. |
| AS-OOP-018 | Withdrawn from baseline — class inheritance is not supported initially, so per-class inheritance restrictions are unnecessary. |
| AS-OOP-019 | Withdrawn from baseline — method overriding is not supported initially. |
| AS-OOP-020 | Objects MUST obey ownership and lifetime rules. |
| AS-OOP-021 | The current object MUST be accessible through `this`. |
| AS-OOP-022 | Withdrawn from baseline — access to base-class implementations is not required. |
| AS-OOP-023 | Class-based encapsulation MUST NOT require garbage collection. |
| AS-OOP-024 | Object composition MUST be supported. |
| AS-OOP-025 | Withdrawn from baseline — abstract class instantiation is outside the initial object model. |
| AS-OOP-026 | Deferred — interface implementation checking is conditional on an approved interface model. |
| AS-OOP-027 | Restricted member access MUST be enforced. |
| AS-OOP-028 | Initial class method calls MUST resolve to a concrete callable at compile time; implicit subtype-based runtime dispatch MUST NOT be required. |
| AS-OOP-029 | Composition MUST preserve explicit ownership, borrowing and deterministic resource destruction. |

```java
public class Packet {
    public uint16 opcode;
    public uint16 block;

    public Packet(uint16 opcode, uint16 block) {
        this.opcode = opcode;
        this.block = block;
    }
}
```

Classes and structures are proposed to support both stack and heap storage. Structures SHOULD support explicitly specified binary layouts. Class layout, generic specialization, composition-related borrowing, allocation and destructor ordering require a dedicated object-model RFC. Explicit indirect calls and runtime-selected behavior (for example, tagged variants or function pointers) are separate design questions; excluding implicit subtype dispatch does not prohibit all indirect execution. Generic implementation strategy remains open.

## 6. Ownership, memory and pointers

| ID | Requirement |
|---|---|
| AS-MEM-001 | Safe code MUST use an ownership-based memory model. |
| AS-MEM-002 | Safe code MUST prevent use after deallocation. |
| AS-MEM-003 | Safe code MUST prevent double deallocation. |
| AS-MEM-004 | Explicit ownership transfer MUST be supported. |
| AS-MEM-005 | Immutable borrowing MUST be supported. |
| AS-MEM-006 | Mutable borrowing MUST be supported. |
| AS-MEM-007 | Conflicting borrows MUST be prevented. |
| AS-MEM-008 | References MUST NOT outlive their referents. |
| AS-MEM-009 | Resource destruction MUST be deterministic on defined scope-exit paths. |
| AS-MEM-010 | Garbage collection MUST NOT be mandatory. |
| AS-MEM-011 | Safe array access MUST enforce bounds. |
| AS-MEM-012 | Safe code MUST NOT read uninitialized memory. |
| AS-MEM-013 | Explicit unsafe contexts MUST be supported. |
| AS-MEM-014 | Stack and heap allocation MUST be supported. |
| AS-MEM-015 | Use of moved non-copyable values MUST be rejected. |
| AS-MEM-016 | Implicit safe member dereferencing MUST enforce ownership and mutability. |
| AS-MEM-017 | Implicit dereferencing MUST NOT bypass safety guarantees. |
| AS-MEM-018 | Raw pointer types SHOULD be supported. |
| AS-MEM-019 | Typed raw pointers MUST identify their pointee type. |
| AS-MEM-020 | Raw pointer dereferencing MUST require an unsafe context. |
| AS-MEM-021 | Raw pointer arithmetic MUST require an unsafe context. |
| AS-MEM-022 | Raw memory address acquisition SHOULD be supported. |
| AS-MEM-023 | Safe references MUST NOT be null. |
| AS-MEM-024 | Volatile memory access SHOULD be supported. |
| AS-MEM-025 | Manual allocation and deallocation MUST be confined to unsafe interfaces or verified safe abstractions. |

```java
void inspect(borrow Packet packet) {
    Console.print(packet.block);
}

void modify(borrow mutable Packet packet) {
    packet.block = 42;
}
```

Proposed raw-pointer interface:

```java
unsafe {
    Pointer<uint8> buffer = Memory.allocate<uint8>(1024);
    buffer.write(42);
    Memory.free(buffer);
}
```

The example assumes successful allocation; actual allocation failure handling is TBD. Raw pointer provenance, alignment, aliasing, validity, lifetime inference and unsafe contracts MUST be specified before a memory-safety claim is made. Deterministic destruction does not imply cleanup after process termination, power loss or all abnormal exits.

## 7. Error handling

| ID | Requirement |
|---|---|
| AS-ERR-001 | Typed errors MUST be supported. |
| AS-ERR-002 | Success-or-error return values MUST be supported. |
| AS-ERR-003 | Fallible results MUST be handled, propagated or explicitly dismissed. |
| AS-ERR-004 | Error propagation MUST be supported. |
| AS-ERR-005 | Recoverable errors MUST be distinguishable from unrecoverable failures. |
| AS-ERR-006 | Runtime assertions MUST be supported. |

The proposed `Result<T,E>` model does not settle whether exceptions or stack unwinding are also supported.

## 8. Concurrency and synchronization

| ID | Requirement |
|---|---|
| AS-CON-001 | Concurrent execution MUST be supported. |
| AS-CON-002 | Asynchronous operations SHOULD be supported. |
| AS-CON-003 | Safe code MUST prevent data races. |
| AS-CON-004 | Synchronization primitives MUST be available. |
| AS-CON-005 | Safe cross-thread ownership transfer MUST be supported. |
| AS-CON-006 | Atomic operations MUST be supported. |
| AS-CON-007 | Inter-task communication MUST be supported. |
| AS-CON-008 | Counting semaphores MUST be supported. |
| AS-CON-009 | Binary semaphores MUST be supported. |
| AS-CON-010 | Semaphore acquisition and release MUST be atomic with respect to permit accounting. |
| AS-CON-011 | Blocking acquisition MUST be supported. |
| AS-CON-012 | Nonblocking acquisition MUST be supported. |
| AS-CON-013 | Timed acquisition MUST be supported. |
| AS-CON-014 | Asynchronous acquisition SHOULD be supported. |
| AS-CON-015 | Resource semaphore interfaces MUST prevent release of unowned permits. |
| AS-CON-016 | Resource permits MUST support deterministic release. |
| AS-CON-017 | Resource permits MUST NOT be implicitly copyable. |
| AS-CON-018 | Synchronization operations MUST obey a specified memory model. |
| AS-CON-019 | Bounded semaphore counts MUST remain within configured capacity. |
| AS-CON-020 | Blocking acquisition MUST NOT require continuous busy-waiting. |

Resource semaphores and signaling semaphores SHOULD be distinct abstractions. Signaling semaphores may allow signaling without prior acquisition; resource semaphores use owned permits. Proposed additional primitives include mutexes, reader-writer locks, barriers, condition variables, channels, events and threads.

```java
Semaphore connections = new Semaphore(10);

void handleConnection() {
    Permit permit = connections.acquire();
    // Permit is released on normal scope exit.
}
```

## 9. Watchdogs and runtime observability

[Draft RFC 0012](ARK-RFC-0012.md) proposes log records and severity mapping for watchdog events. Its UTC timestamps are independent of deadline measurement.

| ID | Requirement |
|---|---|
| AS-WDG-001 | Watchdog-enabled semaphores MUST be supported. |
| AS-WDG-002 | Watchdogs MUST be independently configurable. |
| AS-WDG-003 | Configurable permit holding deadlines MUST be supported. |
| AS-WDG-004 | Heartbeat-based deadline renewal SHOULD be supported. |
| AS-WDG-005 | Independent absolute holding deadlines SHOULD be supported. |
| AS-WDG-006 | Deadline measurement MUST use a monotonic clock. |
| AS-WDG-007 | Monitoring MUST execute independently of the monitored task. |
| AS-WDG-008 | Configurable timeout response policies MUST be supported. |
| AS-WDG-009 | Events MUST identify the monitored resource and permit. |
| AS-WDG-010 | Events MUST include elapsed timing information. |
| AS-WDG-011 | Acquisition source locations SHOULD be reported when available. |
| AS-WDG-012 | Monitoring MUST preserve ownership and synchronization guarantees. |
| AS-WDG-013 | Watchdog monitoring MUST be optional. |
| AS-WDG-014 | Cooperative cancellation requests SHOULD be supported. |
| AS-WDG-015 | Safe watchdog interfaces MUST NOT forcibly release active permits. |
| AS-WDG-016 | Concurrent permits MUST be monitored independently. |
| AS-WDG-017 | Timeout, renewal and release transitions MUST be synchronized. |

Proposed policies: logging, notification, cooperative cancellation, supervisor escalation, process termination and custom callbacks. A timeout indicates a missed deadline, not proof of deadlock. Heartbeats indicate reported progress, not independently verified progress. Monitoring MUST NOT be represented as guaranteed recovery from process-wide or operating-system failure.

```java
Semaphore transfers = new Semaphore(10);
transfers.watchdog.setTimeout(Seconds(5));
transfers.watchdog.setMode(WatchdogMode.Heartbeat);

void transferFile(borrow File file) {
    Permit permit = transfers.acquire();
    while (file.hasData()) {
        sendBlock(file.readBlock());
        permit.heartbeat();
    }
}
```

This illustrative API omits error handling. Fairness, callback execution, deadline races, cancellation and watchdog scheduling tolerances require a dedicated RFC.

## 10. Networking and WireForge

| ID | Requirement |
|---|---|
| AS-NET-001 | The standard library MUST provide WireForge-backed networking interfaces. |
| AS-NET-002 | Binary packet declarations SHOULD be supported. |
| AS-NET-003 | Packet fields MUST support explicit widths. |
| AS-NET-004 | Packet fields MUST support explicit byte order. |
| AS-NET-005 | Packet serialization generation SHOULD be supported. |
| AS-NET-006 | Packet deserialization generation SHOULD be supported. |
| AS-NET-007 | Packet validation MUST be supported. |
| AS-NET-008 | Concurrent network connections MUST be supported. |
| AS-NET-009 | Network timeout controls MUST be exposed. |
| AS-NET-010 | Supported WireForge protocols MUST have typed interfaces. |
| AS-NET-011 | Packet definitions SHOULD be independent of transport. |

```java
public packet AckPacket {
    endian big;
    const uint16 opcode = 4;
    uint16 block;
}
```

For TFTP, this proposed declaration represents four wire bytes: two bytes of opcode followed by two bytes of block number, in network byte order. Wire representation MUST NOT depend on native structure padding. WireForge API compatibility has not yet been verified.

## 11. Distributed execution (future scope)

| ID | Requirement |
|---|---|
| AS-DST-001 | Distributable computational tasks SHOULD be declarable. |
| AS-DST-002 | Eligible tasks SHOULD be dispatchable to remote nodes. |
| AS-DST-003 | Remote results MUST be retrievable when distributed execution is supported. |
| AS-DST-004 | Distributed cancellation SHOULD be supported. |
| AS-DST-005 | Remote failures MUST be reported. |
| AS-DST-006 | Workload negotiation between nodes SHOULD be supported. |
| AS-DST-007 | Remote execution timeouts MUST be configurable. |
| AS-DST-008 | Remote execution MUST enforce authentication and authorization. |
| AS-DST-009 | Distributed task inputs and outputs MUST satisfy transferability constraints. |

Remote execution is not required for the initial compiler. Trust boundaries, task identity, retry semantics, duplicate execution and serialization require independent specifications.

## 12. Compiler and interoperability

| ID | Requirement |
|---|---|
| AS-CMP-001 | The initial compiler SHOULD be implemented in C. |
| AS-CMP-002 | Lexical analysis MUST be performed. |
| AS-CMP-003 | Syntactic analysis MUST be performed. |
| AS-CMP-004 | An abstract syntax tree SHOULD be generated. |
| AS-CMP-005 | Semantic analysis MUST be performed. |
| AS-CMP-006 | Compile-time type checking MUST be performed. |
| AS-CMP-007 | Ownership and lifetime analysis MUST be performed. |
| AS-CMP-008 | Native executable generation MUST be supported, directly or through a backend. |
| AS-CMP-009 | Source diagnostics MUST identify file, line and column where applicable. |
| AS-CMP-010 | Separate compilation SHOULD be supported. |
| AS-CMP-011 | Native library linking MUST be supported. |
| AS-CMP-012 | Configurable optimization levels SHOULD be supported. |
| AS-CMP-013 | Debug information generation SHOULD be supported. |
| AS-CMP-014 | Compilation failure MUST produce a nonzero exit status. |
| AS-INT-001 | Calling C ABI functions MUST be supported. |
| AS-INT-002 | Exporting C ABI functions SHOULD be supported. |
| AS-INT-003 | Explicit C-compatible data layouts MUST be supported. |
| AS-INT-004 | Static library linking MUST be supported. |
| AS-INT-005 | Shared library linking SHOULD be supported. |
| AS-INT-006 | Foreign calls MUST observe explicit safety boundaries. |
| AS-INT-007 | Raw pointers MUST support C pointer interoperability when implemented. |

Proposed pipeline: source -> lexer -> parser -> AST -> semantic analysis -> ownership analysis -> intermediate representation -> backend -> linker. [RFC 0005](ARK-RFC-0005.md) records the approved initial backend and target. Proposed file extension: `.ark`; compiler command: `arkc`.

### 12.1 Source visualization and analysis

| ID | Requirement |
|---|---|
| AS-VIS-001 | The lexer MUST retain source spans for emitted tokens, including file identity and start and end positions. |
| AS-VIS-002 | The toolchain MUST support optional token stream visualization. |
| AS-VIS-003 | The toolchain MUST support abstract syntax tree visualization. |
| AS-VIS-004 | The toolchain MUST generate source-level control flowcharts showing entry, exit, branching, loops and early returns for supported constructs. |
| AS-VIS-005 | The toolchain SHOULD support function and module dependency graphs. |
| AS-VIS-006 | The toolchain SHOULD visualize variable scopes and statically determined lifetimes. |
| AS-VIS-007 | The toolchain SHOULD visualize statically identifiable error and failure paths. |
| AS-VIS-008 | The toolchain SHOULD support structural comparison of source revisions. |
| AS-VIS-009 | The toolchain SHOULD identify control-flow branches for test coverage planning without claiming that all paths are feasible or enumerable. |
| AS-VIS-010 | The toolchain SHOULD support SVG, Graphviz DOT, Mermaid and JSON visualization exports. |
| AS-VIS-011 | Visualization MUST be selectable through optional command-line arguments. |
| AS-VIS-012 | Visualization MUST NOT alter the semantics of the compiled program. |

Visualization is a compiler tooling capability, not a runtime dependency. Token visualization consumes lexer output; AST visualization consumes parser output; control flowcharts consume parsed and analyzed control flow. Detailed lexical metadata and compiler visualization interfaces belong in ARK-RFC-0002 and ARK-RFC-0005 respectively. Exact command-line spellings (for example, `arkc main.ark --flowchart`), output schemas and format priorities remain open.

Behavioral contracts and verification reports are proposed in section 12.2 and RFC 0010. Static proof semantics require separate approval and are not initial compiler requirements.

| Requirement | Verification method and acceptance criterion | Dependencies / milestone | Status |
|---|---|---|---|
| AS-VIS-001 | Test: token spans match source fixtures, including multiline input. | AS-CMP-002 / 2 | Draft |
| AS-VIS-002 | Demonstration: visualization preserves token order and kinds. | AS-VIS-001 / 2 | Draft |
| AS-VIS-003 | Test: graph matches parsed node relationships. | AS-CMP-003, AS-CMP-004 / 2 | Draft |
| AS-VIS-004 | Test: graph edges match expected branches, loop back-edges and returns. | AS-CTL-001–008, AS-CMP-005 / 3 | Draft |
| AS-VIS-005 | Test: known calls and imports appear as dependencies; unresolved targets are identified. | AS-SYN-010, AS-CMP-005 / 3 | Draft |
| AS-VIS-006 | Test: nested scopes and analyzed lifetime boundaries match fixtures. | AS-CMP-007 / 4 | Draft |
| AS-VIS-007 | Test: supported error propagation edges match fixtures. | AS-ERR-001–005 / 4 | Draft |
| AS-VIS-008 | Test: whitespace-only changes do not produce structural changes; changed branches do. | AS-VIS-003 / future | Draft |
| AS-VIS-009 | Test: branch inventory matches a known control flow graph. | AS-VIS-004 / future | Draft |
| AS-VIS-010 | Test: supported exports parse and preserve graph nodes and edges. | AS-VIS-002–004 / 3 and later | Draft |
| AS-VIS-011 | Test: visualization is emitted when requested and not emitted by default. | AS-VIS-002 / 2 | Draft |
| AS-VIS-012 | Analysis and test: visualization is read-only with respect to compilation semantics; enabled and disabled builds pass the same behavioral fixtures. | AS-CMP-008 / 2 and later | Draft |

### 12.2 Integrated documentation, testing and behavioral contracts

Structured documentation and native testing are foundational toolchain capabilities, not mandatory parts of every declaration. Declarative behavioral examples are optional, including for public declarations; no exemption marker is required. Verification should reward meaningful evidence rather than annotation counts or compliance-only tests. [ARK-RFC-0010](ARK-RFC-0010.md) proposes detailed semantics and verification.

| ID | Proposed foundational requirement |
|---|---|
| AS-DOC-001 | The compiler MUST parse structured declaration annotations. |
| AS-DOC-003 | The toolchain MUST generate API documentation from analyzed declarations and annotations. |
| AS-TST-001 | The compiler MUST derive an executable test case from each valid declarative behavioral example. |
| AS-TST-004 | The toolchain MUST support explicit test execution without an external testing framework. |
| AS-TST-007 | Production builds MUST exclude test-only generated code and fixtures. |
| AS-TST-017 | Declaration-level behavioral examples MUST be optional; absence MUST NOT require an exemption annotation or invalidate an otherwise valid declaration. |
| AS-TST-018 | Verification reports MUST distinguish absent or unexecuted test evidence from passing evidence and MUST NOT count suppressed failures as passes. |
| AS-CTR-001 | The language SHOULD support typed preconditions, postconditions and invariants. |

These are shared requirement IDs, not independent obligations; acceptance criteria, dependencies and milestones are in RFC 0010 section 7. Exact grammar, contract enforcement and toolchain interfaces remain subject to owner approval. Language-native application tests do not replace compiler implementation tests in section 13.

## 13. Verification and conformance

| ID | Requirement |
|---|---|
| AS-VER-001 | Normative requirements MUST have unique identifiers. |
| AS-VER-002 | Each requirement MUST have an identified verification method before baseline approval. |
| AS-VER-003 | Automated unit tests MUST be maintained. |
| AS-VER-004 | Automated integration tests MUST be maintained. |
| AS-VER-005 | A requirements traceability matrix MUST be maintained. |
| AS-VER-006 | Valid and invalid source programs MUST be tested. |
| AS-VER-007 | Memory-safety tests MUST include expected compilation failures. |
| AS-VER-008 | Network packet tests MUST verify applicable protocol specifications. |
| AS-VER-009 | Malformed-input and fuzz testing MUST be performed. |

Initial verification strategy:

| Area | Method and example acceptance criterion |
|---|---|
| Syntax | Compile valid period access; reject arrow and double-colon access. |
| Types | Reject incompatible assignments and implicit lossy conversions. |
| Object model | Reject private access and unsupported inheritance/overriding; verify concrete method resolution, composition and deterministic destruction. |
| Ownership | Reject use-after-move, dangling references and conflicting borrows. |
| Destruction | Verify exactly-once destruction on defined exit paths. |
| Semaphores | Stress concurrent acquisition; verify capacity and exactly-once release. |
| Watchdogs | Use a controllable clock; test timeout, renewal, release races and absence of forced release. |
| Networking | Compare encoded ACK bytes with expected wire bytes; reject malformed packets. |
| Interoperability | Link C fixtures and verify ABI layout and calling conventions. |
| Distributed execution | Test authentication failures, timeout and duplicate requests. |

This table is a preliminary verification plan, not a complete per-requirement traceability matrix. Testing alone cannot establish soundness of the ownership model. No implementation is certified by this RFC.

### 13.1 Open documentation review items

The November 30, 2026 documentation review identified the following work before
baseline approval. These are review notes, not new normative requirements or
changes to existing requirement IDs.

- AS-VER-002 and AS-VER-005: complete per-requirement verification methods,
  objective acceptance criteria, dependencies, milestones, and status. The
  visualization matrix and implementation guides currently provide only partial
  traceability.
- AS-VER-001: review normative prose outside the requirement tables. Examples
  include explicit structure layouts in section 5, memory-safety prerequisites
  in section 6, semaphore distinctions in section 8, watchdog recovery limits in
  section 9, wire padding in section 10, and security obligations in section 14.
  Map each obligation to an existing requirement or propose a new ID for owner
  approval; no IDs are assigned or retired by this review.
- AS-SYN-004 and AS-SYN-012 overlap on period-based access. Clarify their distinct
  verification scope or document an approved supersession while preserving both
  IDs in the historical record.
- AS-SYN-001 and AS-SYN-003 still need objective boundaries for "Java-inspired"
  syntax and "applicable statements" in draft [RFC 0002](ARK-RFC-0002.md). Other semantic and
  timing details remain subject to the subordinate RFCs and open decisions in
  section 16.

Current implementation and test counts belong in the linked implementation
guides and test guide, rather than being evidence of foundational conformance.
The [VS Code extension guide](../../tools/vscode/README.md) and its
[verification record](../../tools/vscode/tests/VERIFICATION.md) document
provisional editor tooling separately. Highlighting, snippets and formatting do
not approve RFC 0002 syntax or establish compiler diagnostics support under
AS-CMP-009; the relevant lexical and tooling interfaces remain open.

## 14. Security considerations

Unsafe code and foreign libraries can invalidate safe-code guarantees if their contracts are violated. Packet decoders MUST treat network input as untrusted and validate lengths before accessing fields. Watchdog callbacks MUST NOT bypass synchronization invariants. Volatile access is not a substitute for atomic synchronization. Distributed execution MUST establish trust boundaries and resource limits before accepting remote work. Memory safety does not guarantee deadlock freedom, timing determinism, or application correctness.

## 15. Implementation milestones

1. Language grammar, type semantics and design decisions.
2. Minimal compiler: expressions, functions and primitive types; proposed basic annotations, test generation and documentation (RFC 0010).
3. Object model, modules and control flow.
4. Ownership, borrowing, destruction and safety analysis.
5. Native interoperability and standard library.
6. WireForge integration and packet declarations.
7. Concurrency, semaphores and watchdogs.
8. Distributed execution.

## 16. Open decisions

- Annotation grammar, test comparison, fixtures, contract enforcement, policy configuration and toolchain naming (RFC 0010).
- Default mutability, numeric aliases, overflow and string representation.
- Exact ownership, copy, borrowing and lifetime semantics.
- Concrete class layout, allocation, destruction, composition, generic specialization and explicit indirect-call boundaries; reconsider deferred abstraction features only by owner approval.
- Raw pointer API and unsafe semantics.
- Error propagation, exceptions and unwinding.
- Additional target platforms and build tooling. See [RFC 0005](ARK-RFC-0005.md) for the initial choices.
- Module naming and standard library naming conventions.
- Semaphore fairness, memory ordering and watchdog scheduling guarantees.
- WireForge ABI and protocol coverage.
- Distributed execution security and failure semantics.

## 17. Proposed RFC series

| RFC | Proposed subject |
|---|---|
| ARK-RFC-0002 | Lexical grammar and syntax |
| ARK-RFC-0003 | Type system and object model |
| ARK-RFC-0004 | Ownership, borrowing and memory safety |
| [ARK-RFC-0005](ARK-RFC-0005.md) | Compiler architecture and native ABI (draft) |
| ARK-RFC-0006 | Concurrency and synchronization |
| ARK-RFC-0007 | Watchdogs and fault detection |
| ARK-RFC-0008 | WireForge integration and binary packets |
| ARK-RFC-0009 | Distributed execution |
| ARK-RFC-0010 | Integrated documentation, testing and behavioral contracts |
| [ARK-RFC-0011](ARK-RFC-0011.md) | Compiler performance objectives and measurement (draft) |

## 18. References

- RFC 2119, Key words for use in RFCs to Indicate Requirement Levels.
- RFC 8174, Ambiguity of Uppercase vs Lowercase in RFC 2119 Key Words.
- RFC 1350, The TFTP Protocol (Revision 2).
- WireForge: https://github.com/CaydenLunt/WireForge
- WireForge-TFTP: https://github.com/CaydenLunt/WireForge-TFTP

The repository URLs are project references; their current implementation was not inspected for this draft. The external RFCs are background references, not a claim of formal IETF conformance.

End of ARK-RFC-0001.
