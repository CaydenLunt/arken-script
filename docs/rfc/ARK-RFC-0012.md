# ARK-RFC-0012

## Formatting, output and structured logging

Draft 0.1.0 · 2027-01-01 · Pending owner approval · Unimplemented proposal

[Design #92](https://github.com/CaydenLunt/arken-script/issues/92) ·
[Native output #93](https://github.com/CaydenLunt/arken-script/issues/93) ·
[Display #94](https://github.com/CaydenLunt/arken-script/issues/94)

### 1. Scope and compatibility

[RFC 0005](ARK-RFC-0005.md) governs the current literal-only native binding.
This draft preserves declared-name precedence, embedded zero bytes, no implicit
newline and int32 status (0 success, 1 failure). It does not change the C ABI,
compiler diagnostics or editor protocols. Examples below illustrate proposed syntax.

```c
int32 main() {
    int32 value = (10 + 5) * 2;
    log(INFO, "Calculation complete");
    return write_stdout(value);
}
```

With the default routing, stdout contains exactly `30`. The log goes to stderr.

### 2. Formatting and destinations

Resolve one display implementation by static type. Evaluate each argument once.
Initially support literal bytes, base-ten integers (including signed minima)
and lowercase booleans. A single literal always preserves braces. Defer template
syntax. Diagnose unsupported or ambiguous types at the argument span.

A display implementation borrows a byte sink for the call, cannot retain it,
and returns failure on the first failed write. A Point rendered as `(10, 20)`
uses the same implementation for a memory buffer, file, log message or any
console destination. No public per-type write functions or intermediate
heap strings are required. Coordinate ownership with RFC 0004 and #47.

| Operation | Purpose | Proposed default |
|---|---|---|
| `write_stdout(value)` | Program output | stdout |
| `write_stderr(value)` | Error output | stderr |
| `write_stdinfo(value)` | Informational output | stderr, independently configurable |
| `log(level, value)` | Structured event | Configurable sink, initially stderr |

Raw writes add no metadata. Selecting a destination never assigns severity.

### 3. Log records

Expose timestamp, level, numeric severity and message separately to monitoring
sinks. The text sink writes timestamp, level and message separated by spaces
and appends LF. Escape backslashes, CR and LF in messages to preserve record
boundaries. Example with the default clock format:

```text
2027-01-01T20:50:00Z INFO Calculation complete
```

Use ISO 8601 UTC per [RFC 3339 §5.1](https://www.rfc-editor.org/rfc/rfc3339#section-5.1).
Convert to UTC before formatting. Use uppercase T and Z, zero-padded fields
and whole seconds by default. Proposed optional precision is exactly three
or six fractional digits before Z, truncating finer units. Fix precision
per stream and across streams intended for lexical merging. Equal timestamps
can tie. Wall time can move backwards.

| Label | Severity | Meaning |
|---|---:|---|
| DEBUG | 7 | Debug |
| INFO | 6 | Informational |
| WARN | 4 | Warning |
| ERROR | 3 | Error |
| FATAL | 2 | Critical |

Use [RFC 5424 Table 2](https://www.rfc-editor.org/rfc/rfc5424#section-6.2.1).
FATAL maps to Critical by project convention and does not itself terminate
the process. A syslog adapter computes PRI as 8 × facility + severity.
The text sink does not produce complete syslog frames.

### 4. Proposed runtime policy

- Configure sinks, clock and minimum severity explicitly. Compile out levels
  below the threshold (larger syslog numbers). Require a constant level for
  this mode. Disabled calls return success without evaluating the message.
- Supply a UTC clock through the runtime. If unavailable, return failure
  before writing a timestamped record. Never invent UTC from uptime.
  Raw output remains usable. Keep [watchdog](ARK-RFC-0001.md) deadlines
  on an independent monotonic clock.
- Use bounded scratch storage for primitive conversions. No mandatory heap
  allocation. On partial progress advance by the accepted count. On zero
  progress or error stop and return 1. A prefix may remain. Never recursively
  log a sink failure. Success means acceptance by the sink, not durability.

### 5. Verification and decisions

- #93: capture each destination, redirect independently, exercise all integer
  bounds, literal braces and NUL, shadowing, single evaluation and failure.
- #94: reuse one formatter across sinks and logs. Test nested values,
  missing and ambiguous implementations and propagation of short writes.
- #48: demonstrate raw and logged output together. Use injected clocks across
  timezone and date boundaries, all precisions, ties and missing UTC.
  Verify all five codes, filtering side effects and escaping.
- #56 and #57: simulate clock jumps and failed sinks during watchdog recovery.
  Verify logging cannot change timeout decisions.

Before approval settle routing configuration, precision choices, clock failure
policy, filtering semantics, formatter syntax and recursion limits, and
concurrent sink ordering. No new ABI symbols are reserved by this draft.

### Revision history

2027-01-01 · 0.1.0 · Initial proposal for review.
