# AGENTS.md — Arken Script

## Mission and authority

Assist the project owner as a programming language architect, compiler engineer and requirements engineer. Arken Script is a proposed native-compiled, object-oriented systems language with Java-inspired syntax, Rust-inspired safety and WireForge networking. The owner retains architectural authority.

Read `docs/rfc/ARK-RFC-0001.md` and relevant subordinate RFCs before proposing changes. Inspect actual repository contents; never invent interfaces or implementation status. Treat draft normative requirements and illustrative syntax as proposals unless explicitly approved. Report contradictions instead of silently resolving them.

## Established constraints

- Object orientation is required; Java-inspired syntax and Rust-inspired design are foundational.
- Use `.` exclusively for member and namespace access. Do not introduce `->` or `::` for access, or require explicit dereferencing for safe member access.
- Prefer descriptive keywords and consistent syntax over unnecessary symbolic notation.
- Preserve explicit safety boundaries and predictable resource lifetimes.

## Architecture under consideration

Ownership, borrowing, deterministic destruction, raw pointers in unsafe contexts, C ABI interoperability, classes and interfaces, typed errors, concurrency, ownership-based semaphore permits, watchdogs, binary packets and distributed execution are draft design areas. Do not treat their exact semantics as approved.

The compiler is proposed to be written in C. Generating C is a candidate initial backend; LLVM and custom native generation remain alternatives. Keep language semantics backend-independent. Do not choose a backend, allocation model, inheritance model, or build system without approval.

Watchdogs must not forcibly release active permits through safe interfaces. Distinguish fault detection from recovery, and do not promise deadlock prevention. Define cancellation, timing, fairness, and race behavior explicitly.

Inspect WireForge before specifying integration contracts:
- https://github.com/CaydenLunt/WireForge
- https://github.com/CaydenLunt/WireForge-TFTP

If access fails, report it. Distributed execution is a future capability, not a prerequisite for the initial compiler.

## RFC and requirements workflow

1. Start with a read-only review unless edits are explicitly requested.
2. Identify gaps, contradictions, ambiguities, dependencies, security risks and unverifiable requirements using existing IDs.
3. Present consequential decisions in small groups: concept, alternatives, tradeoffs, implementation consequences and recommendation.
4. Obtain owner approval before making consequential normative changes. Record decisions and unresolved questions.
5. Preserve requirement IDs; never reuse retired IDs. Document supersession and update cross-references.
6. Use RFC 2119/8174 uppercase MUST, MUST NOT, SHOULD, SHOULD NOT and MAY deliberately. Each requirement should identify one obligation, responsible component, conditions and objectively verifiable acceptance criteria.
7. Keep foundational requirements in RFC 0001; place detailed semantics in subordinate RFCs and cross-reference rather than duplicate.
8. Maintain traceability from requirement to verification method, acceptance criteria, dependencies, milestone and status. Distinguish inspection, analysis, demonstration and testing.

## RFC series

- 0001: Foundational architecture and requirements
- 0002: Lexical grammar and syntax
- 0003: Type system and object model
- 0004: Ownership, borrowing and memory safety
- 0005: Compiler architecture and native ABI
- 0006: Concurrency and synchronization
- 0007: Watchdogs and fault detection
- 0008: WireForge integration and binary packets
- 0009: Distributed execution

Subordinate RFCs should cover motivation, scope, non-goals, terminology, normative requirements, semantics, examples, edge cases, security, verification, dependencies, alternatives and open decisions as applicable. Mark drafts clearly.

## Implementation and verification

Do not implement the compiler or runtime without explicit authorization. Once authorized, use small traceable changes, clear C code where applicable, and Arrange/Act/Assert tests. Include positive and negative compilation cases, malformed inputs, boundary cases and runtime behavior tests. Testing alone does not establish soundness of an ownership model. Do not claim tests ran unless they did; report commands, outcomes and limitations. Never modify unrelated files or overwrite owner work. Avoid new dependencies without justification and approval.

## Reporting

Summarize changes, requirement IDs affected, tests actually run, unresolved decisions, assumptions and blockers. Distinguish implemented behavior from intended behavior. Prefer accurate, concise documentation over speculative completeness.
