# Shared source positions and spans

[`source.h`](../../../../compiler/frontend/common/source.h) defines plain C value
types for frontend components. It includes only `<stddef.h>` and `<stdint.h>`;
there is no lexer dependency, allocation, source manager or file registry.
This is the implementation contract authorized for issues
[#20](https://github.com/CaydenLunt/arken-script/issues/20) and
[#22](https://github.com/CaydenLunt/arken-script/issues/22), not a normative RFC edit.

## Positions and endpoints

`source_position` contains a zero-based byte `offset` and one-based `line` and
`column`. The initial position is `{0, 1, 1}`. LF increments line and resets
column to 1; every other byte increments column once. Thus CRLF advances one
line, a standalone CR advances column, and tabs are one byte rather than display
tab stops. Unicode decoding and display columns are outside this contract.

`source_span` contains a `uint32_t source_id`, inclusive `start`, and exclusive
`end`. Both positions refer to the same immutable source snapshot. Valid spans
satisfy `start.offset <= end.offset <= source_length`; coordinates correspond to
those offsets. Zero-length spans have identical positions, including EOF at
`{length, final_line, final_column}`. Multi-line spans are supported: end column
can be smaller than start column. Length is `end.offset - start.offset`, never
a subtraction of columns. Consumers may combine endpoints only for the same
source ID and ordered positions. The structs do not validate arbitrary values.

## Identity, ownership and lifetime

The caller assigns IDs within a compilation or analysis context. All `uint32_t`
values are valid; `0` suffices for a single-source context. Distinct source
snapshots/files in one context receive distinct IDs, even when their contents
are equal. Multiple readers of the same snapshot can share an ID. IDs are not
paths, pointer hashes, or persistent identities across sessions. A changed source
snapshot needs a distinct ID if old spans remain in use. The caller must not
wrap or reuse an ID while its association is live.

The caller owns immutable source bytes and their association with IDs. The
lexer borrows the buffer during lexing. Tokens and spans contain no pointers and
own no storage: copying them does not extend the source or association lifetime.
Keep bytes available for any later text lookup and retain the identity association
while interpreting spans. Numeric metadata can be copied after buffer release,
but cannot by itself recover a filename or text. No mapping service is introduced.

## Lexer integration and migration

```c
struct lexer lexer = {buffer, byte_count, 7, {0, 1, 1}};
struct token token;
int status = lexer_next_token(&lexer, &token, NULL);
/* On status 0 or EOF, token.span contains ID 7 and both endpoints. */
```

`lexer.position` is now a `source_position`; use `.offset`, `.line` and `.column`.
Assign `lexer.source_id` explicitly. A resumed cursor requires consistent,
nonzero coordinates supplied by the caller; the lexer does not rescan the prefix.
The raw byte helper signatures and return contracts are unchanged.

Tokens contain `type`, `span`, and `value`. The old token pointer `start`,
`length`, `line` and `column` fields were removed to avoid redundant location
state. Use `span.start`, `span.end`, and their offset difference; retrieve text
from the source associated with `span.source_id`. This is a C struct API change,
so external callers must migrate initializers and field access.

The classifier starts a token span after whitespace/comments and ends it after
the complete spelling. EOF is empty after trailing trivia. Comments can span
lines; an unterminated-comment diagnostic can therefore have multiline endpoints.
Quoted-literal token spans include both delimiters. The third next-token argument is an
optional diagnostic output (NULL discards it); see the lexer guide for statuses.
All lexer errors leave the lexer and output token unchanged, including overflow
after tentative trivia consumption. Lexical errors separately populate the
optional diagnostic; argument/bounds/overflow failures leave it unchanged.

## Verification and traceability

The [driver tests](../../../../tests/README.md#driver-verification) cover #21
and #25. The driver resolves a diagnostic span's ID against the invocation's
path list and omits coordinates for file errors (AS-CMP-009).
The [lexer](../lexer/README.md) implements the approved lexical inventory (#22).

The following table and December 5 results describe the historical byte emitter.
For classified-token and diagnostic coverage added December 10, see the
[lexer traceability table](../lexer/README.md#verification-and-traceability).

| Requirement / issue | Evidence and acceptance | Dependency / milestone / status |
|---|---|---|
| AS-VIS-001; #20 | All emitted byte/EOF tokens have ID and stored endpoints. Exact fixtures cover multiline input, EOF, distinct equal-content buffers, CRLF and tabs. | AS-CMP-002 / 2 / implemented for current emitter |
| AS-CMP-002 | Byte emission and raw helpers retain their existing behavior. No new classification. | RFC 0002 / 2 / existing prototype scope |
| AS-CMP-009; #21 | Shared identity can support later diagnostics. Filename resolution and driver rendering remain deferred; validator API is unchanged. | Driver/reporting interface, RFC 0005 / 2 / deferred |
| AS-VER-003 | Arrange/Act/Assert cases check results, full spans, cursor and identity; errors preserve sentinel fields. | C regression runner / 2 / tested |
| #22 | Common types, identity/lifetime contract, stored endpoints and span tests implemented; references corrected. | Token classification awaits approved grammar; diagnostic reporting tracked in #21 |

On December 5, 2026, `CC=cl bash tests/run-tests.sh` passed all 134 runs
(122 lexer scenarios, including 30 next-token scenarios) under MSVC with
`/std:c11 /W4 /WX /TC`. The two new scenarios are
`lexer.next_token_source_identity` and `lexer.next_token_multiline_span`.
Existing 28 token scenarios now check full spans and unchanged IDs, including
null arguments, past-end positions and coordinate overflow with rollback.
The multi-line test constructs a covering span from two emitted token endpoints
and verifies its exact source slice. This is not evidence of multi-line token
classification or end-to-end diagnostic rendering. See the
[test guide](../../../../tests/README.md) for execution and platform limits.
