# ARK-RFC-0002

## Lexical grammar and minimal syntax

| Field | Value |
|---|---|
| Status | Approved |
| Version | 1.0.0 |
| Approval date | December 6, 2026 |
| Approved by | Cayden Lunt — Project Owner |
| Implementation status | Lexical inventory implemented; parser and driver reporting pending |
| Date | December 6, 2026 |
| Dependencies | RFC 0001; RFC 0010; planned RFCs 0003–0005 |

## 1. Authority, motivation and scope

This document establishes the approved lexical specification and EBNF for the
minimal grammar before parser expansion. Approval is not evidence of implementation.
Capitalized requirement terms follow RFC 0001. Requirement IDs below are stable;
none supersede or retire foundational IDs.

Owner decisions recorded on December 6, 2026:

- Source and identifiers are ASCII-only. Unicode source support is excluded,
  including in comments and literals; it is not a planned extension here.
- Block comments do not nest.
- The first grammar covers functions, primitive literals, expressions, local
  variables and basic control flow. Classes, imports/modules, ownership syntax
  and annotations require later grammar extensions.

Dot-only access is an established constraint (AS-SYN-004, AS-SYN-012–016).
The detailed lexical and syntactic rules below are approved for this profile.
Deferred semantic and architectural decisions remain outside this approval.

This limited grammar does not withdraw class-based encapsulation, composition,
imports, generics or other foundational requirements. It cannot establish full
language conformance. Runtime string representation, external data encodings,
numeric semantics, ownership, ABI, backend and build system are non-goals.
ASCII source does not prohibit programs from processing arbitrary external bytes.

## 2. Source and lexical rules

### 2.1 Bytes, whitespace and locations

Source is a length-delimited sequence of ASCII bytes. Bytes 0x80–0xFF are invalid
everywhere, including comments and quoted literals. UTF-8/UTF-16 byte-order marks
are therefore invalid; no decoding, normalization or encoding autodetection is
performed. A trailing NUL is not part of source unless included in its length.

Permitted source bytes are printable ASCII 0x20–0x7E and whitespace
0x09–0x0D. All other control bytes, including NUL and DEL, are invalid everywhere.
In particular, a raw NUL (0x00) within the source length is invalid even in
comments, quoted literals and immediately after a backslash. It never marks EOF.
The two source bytes `\0` in a quoted literal encode zero under section 2.4.
Printable bytes still need a valid lexical context: `@`, for example, is allowed
inside a string but has no token in this grammar.

Whitespace is space, tab, LF, vertical tab, form feed and CR. LF ends a line;
CRLF also ends one line because LF advances it. Standalone CR is whitespace,
not a line terminator. A line comment ends at LF or EOF. No final LF is required.
Whitespace separates tokens but never inserts a semicolon.

Locations use original byte offsets starting at zero and line/column starting at
one. LF increments line and resets column to one; every other byte increments
column by one, including tabs and CR. No newline rewriting occurs. Token spans
exclude surrounding whitespace/comments and include their complete spelling;
start is inclusive and end exclusive. EOF has an empty span at source length.
Source identity follows the existing [source contract](../compiler/frontend/common/README.md).

### 2.2 Identifiers and keywords

An identifier starts with an ASCII letter or underscore and continues with ASCII
letters, digits or underscores. Names are case-sensitive; `_` is an ordinary
identifier, not a discard marker. A complete identifier is scanned before keyword
classification: `returnValue` is one identifier, not `return` followed by `Value`.

Active keywords in this minimal grammar:

```text
bool break char continue else false float32 float64 for if
int8 int16 int32 int64 return string true uint8 uint16 uint32 uint64
var void while
```

The following established future spellings are reserved but inactive:

```text
class import
```

The lexer classifies these as reserved keywords, not identifiers. The parser
rejects them in this profile because their productions are deferred. Reservation
does not approve class or import syntax. Both active and inactive reservations
are case-sensitive and apply only to complete identifier spellings; `Class`,
`className` and `importValue` remain identifiers.

All other matching names are identifiers in this profile, not promises of future
availability. Speculative spellings, including `borrow` and annotation names,
remain subject to later review. `int` is not a primitive alias here; its use in
RFC 0001 examples does not finalize such an alias.

### 2.3 Comments and token boundaries

`//` starts a line comment; `/*` starts a block comment ending at the first `*/`.
Inside a block comment, another `/*` has no nesting effect. EOF before its closing
delimiter is an error. Comments separate tokens: `ab/**/cd` is two identifiers.
Quotes inside comments have no lexical meaning; comment markers inside quoted
literals are data. Source-byte validation still applies inside both contexts.

Outside comments/literals, select the longest matching token at the current
position. Comment openers take precedence over `/`. No token spans a comment or
whitespace boundary. The complete operator and punctuation inventory is:

```text
+ - * / % ! = == != < <= > >= && ||
. , ; ( ) { } [ ]
```

Single `&` and `|`, `:`, `?`, `@`, `~`, backslash outside a literal, and all other
unlisted characters have no token. `->` and `::` never form access syntax.
`a->b` may lex as `a`, `-`, `>`, `b`, but parsing rejects it. `a::b` fails lexing.
`++` and `--` are forbidden adjacent operator spellings, not tokens. Outside
comments and quoted literals, the lexer MUST reject either adjacent pair before
matching a single `+` or `-`. Thus `a++b`, `a--b` and `a+++b` fail lexing rather
than being decomposed into binary and unary operators. Separated operators remain
valid where the grammar permits them: `a + +b`, `a - -b`, `a + (+b)` and
`a - (-b)`. Whitespace and comments are token boundaries, not removed bytes that
create adjacent pairs. Exponent signs remain governed by section 2.4. Compound
assignment, bitwise and shift operators are not provided; longest-match otherwise
uses only the listed inventory.

### 2.4 Literals

Decimal integers have one or more digits; leading zeros remain decimal.
Floating literals require digits on both sides of a decimal point, an exponent,
or both. Exponents use `e` or `E`, an optional sign and at least one digit.
Signs are unary operators, not part of the literal except in an exponent.
No base prefixes, digit separators, suffixes, hexadecimal floats, infinity or
NaN literal spellings are defined. Numeric value ranges and inferred types belong
to RFC 0003. Lexical validity is independent of representability in a target type.

After scanning a number, an immediately adjacent identifier-start byte is a
malformed-number error, not a second token (`123abc`, `0x10`, `1_000`). An `e`/`E`
immediately following digits or a fractional part starts an exponent and requires
its digits (`1e+` fails). A dot joins a number only when followed by a digit:
`1.member` is integer, dot, identifier; `.5` is dot then integer, not a float;
`1.` is integer then dot. No numeric token consumes a second decimal point.

Strings use double quotes and contain zero or more decoded ASCII characters.
Character literals use single quotes and contain exactly one decoded ASCII
character. Raw CR/LF and raw control bytes are prohibited in both, even when a
backslash precedes them. Printable ASCII other than the matching quote and
backslash is ordinary literal content.

The complete escape set is `\\`, `\"`, `\'`, `\n`, `\r`, `\t`, `\0`.
Each decodes to one ASCII character; `\0` denotes value zero, not end of a string.
Unknown escapes, dangling backslashes, unclosed quotes, empty character literals
and multiple-character literals are errors. There are no Unicode, hexadecimal,
octal, interpolation or multiline literal escapes/forms. Escaped values are data
and are never rescanned as source syntax. This does not choose a runtime string
layout, allocation strategy or C interoperability convention.

## 3. EBNF

Quoted text denotes terminals; `|` denotes alternatives, `{ ... }` repetition,
`[ ... ]` optional content, and parentheses group productions. `EOF` denotes end
of input, not a source spelling. Lexical productions operate on adjacent bytes;
syntactic productions operate on tokens after whitespace/comment handling.
`identifier` excludes both active and inactive reserved keywords in section 2.2. `string_literal` and
`character_literal` are the delimited tokens defined completely in section 2.4.

```ebnf
letter = "A" … "Z" | "a" … "z" ;
digit = "0" … "9" ;
identifier = (letter | "_"), {letter | digit | "_"} ;
digits = digit, {digit} ;
exponent = ("e" | "E"), ["+" | "-"], digits ;
integer_literal = digits ;
float_literal = digits, ".", digits, [exponent] | digits, exponent ;

source = {function}, EOF ;
function = return_type, identifier, "(", [parameters], ")", block ;
return_type = value_type | "void" ;
value_type = "int8" | "int16" | "int32" | "int64"
           | "uint8" | "uint16" | "uint32" | "uint64"
           | "float32" | "float64" | "bool" | "char" | "string" ;
parameters = parameter, {",", parameter} ;
parameter = value_type, identifier ;
block = "{", {statement}, "}" ;
statement = block | local, ";" | simple_statement, ";"
          | "return", [expression], ";"
          | "break", ";" | "continue", ";"
          | if_statement | while_statement | for_statement ;
local = value_type, identifier, ["=", expression]
      | "var", identifier, "=", expression ;
if_statement = "if", "(", expression, ")", block,
               ["else", (block | if_statement)] ;
while_statement = "while", "(", expression, ")", block ;
for_statement = "for", "(", [local | simple_statement], ";",
                [expression], ";", [simple_statement], ")", block ;
simple_statement = expression, ["=", expression] ;
expression = logical_or ;
logical_or = logical_and, {"||", logical_and} ;
logical_and = equality, {"&&", equality} ;
equality = comparison, {("==" | "!="), comparison} ;
comparison = additive, {("<" | "<=" | ">" | ">="), additive} ;
additive = multiplicative, {("+" | "-"), multiplicative} ;
multiplicative = unary, {("*" | "/" | "%"), unary} ;
unary = ("!" | "+" | "-"), unary | postfix ;
postfix = primary, {".", identifier | "(", [arguments], ")"
                  | "[", expression, "]"} ;
arguments = expression, {",", expression} ;
primary = identifier | integer_literal | float_literal | string_literal
        | character_literal | "true" | "false" | "(", expression, ")" ;
```

Here `…` in the lexical definitions means the inclusive ASCII character range;
it is EBNF notation, not an Arken operator. Commas in EBNF concatenate elements;
quoted commas are source tokens.

## 4. Parsing boundaries and semantic dependencies

Precedence increases from logical-or through logical-and, equality, comparison,
additive, multiplicative, unary and postfix to primary. Unary operators associate
right; repeated binary and postfix forms associate left. Thus `a - b - c` groups
as `(a - b) - c` and `a + b * c` as `a + (b * c)`.

Assignment is a statement form, not an expression operator. One assignment may
appear in a simple statement or in the initializer/update clause of a `for` loop;
local declarations retain their optional or required initializer as specified in
section 3. Chained assignments, assignments inside parentheses, conditions,
arguments, return expressions, index expressions and declaration initializer
expressions are rejected syntactically. Equality (`==`) remains an expression
operator. Assignability of the left expression remains a semantic check.
Grouping is specified here, not operand evaluation
order, short-circuit behavior or whether a given operand type supports an operator.
Those semantics need RFC 0003 before executable behavior is implemented.

Braces are required for control-flow bodies. There are no empty statements,
trailing argument/parameter commas, function prototypes, nested functions or
multiple declarators in one local declaration. Empty source and empty blocks are
syntactically valid. No entry-point signature is prescribed.

Member access and calls have syntax now so expression grammar is explicit;
declaring classes/modules remains deferred. Indexing syntax does not settle array
declaration syntax. There is no symbolic pointer declaration or dereference form.

Parsing success is not semantic validity. Assignment targets must later be checked
for assignability, conditions for boolean type, names/calls/members for resolution,
returns for type and control-flow correctness, and `break`/`continue` for loop
context. Typed locals without initializers are syntactically permitted, but
AS-MEM-012 still prohibits reading uninitialized memory. `var` requires an
initializer; its mutability is not settled here. No type conversions, overflow,
string ownership or character ABI follow from this grammar.

RFC 0010 annotation syntax remains an explicit gap: this profile rejects `@`
outside literals/comments and does not satisfy AS-DOC-001. Its proposed newline
termination needs an approved extension. Original source and spans allow newline
recovery; this RFC does not choose trivia tokens or an annotation lexer API.
Declarations without annotations remain valid and require no exemption marker
(AS-TST-017). This sequencing does not silently remove RFC 0001 milestone 2's
proposed annotation work; milestone completion still depends on that extension.

## 5. Requirements and verification plan

All rows below are approved requirements for this minimal profile. Verification
entries are acceptance criteria, not executed results. Design review is milestone 1;
implementation tests are milestone 2. Implementation is authorized within the scope
of this RFC; approval does not establish implementation or verification.

Status cells below preserve the December 6 approval-time implementation state.
For subsequent implementation and executed verification, see section 7 and the
[lexer traceability table](../compiler/frontend/lexer/README.md#verification-and-traceability).

| ID | Obligation | Verification / acceptance criterion | Dependencies | Status |
|---|---|---|---|---|
| AS-LEX-001 | The lexer MUST reject bytes outside ASCII anywhere in source. | Test: each byte 0x80–0xFF fails in code, comments and literals, including BOM sequences. | AS-CMP-002 | Approved; unimplemented |
| AS-LEX-002 | The lexer MUST reject source control bytes excluded by section 2.1. | Test: NUL, DEL and each excluded control fail in every lexical context; no early EOF. | AS-LEX-001 | Approved; verification pending |
| AS-LEX-003 | The lexer MUST recognize whitespace and line boundaries according to section 2.1. | Test: all six whitespace bytes, LF, CRLF, standalone CR and final-line EOF match specified boundaries. | AS-CMP-002 | Approved; verification pending |
| AS-LEX-004 | The lexer MUST classify complete identifier spellings using section 2.2. | Test: `_x2`, `Return`, `returnValue`, `Class` and `className` are names; `return` is active; `class` and `import` are reserved but inactive; non-ASCII names fail. | AS-SYN-008, AS-LEX-001 | Approved; classification pending |
| AS-LEX-005 | The lexer MUST consume comments according to section 2.3. | Test: first `*/` ends a block, nested opener does not increase depth, LF/EOF ends a line comment, unclosed block fails. | AS-SYN-007 | Approved; integration pending |
| AS-LEX-006 | The lexer MUST select tokens using the inventory and boundary rules of section 2.3. | Test: `>=`, `&&`, `returnValue`, `ab/**/cd` and slash/comment boundaries produce exact token sequences; adjacent `++`/`--` fail; separated signs and literal/comment content remain valid. | AS-CMP-002 | Approved; verification pending |
| AS-LEX-007 | The lexer MUST validate numeric spellings according to section 2.4. | Test: decimal/exponent fixtures pass; missing exponent digits, suffixes and prefixes fail; dot-boundary fixtures match exact tokens. | AS-TYP-003–004 | Approved; verification pending |
| AS-LEX-008 | The lexer MUST validate quoted literals and escapes according to section 2.4. | Test: every allowed escape decodes exactly; invalid escapes, character lengths and raw controls/newlines fail. | AS-TYP-006, AS-LEX-001–002 | Approved; verification pending |
| AS-LEX-009 | The lexer MUST retain original source identity and token endpoints according to section 2.1. | Test: exact byte spans after comments/CRLF/tabs and empty EOF span match fixtures. | AS-VIS-001 | Approved; extension of current byte-token coverage pending |
| AS-GRM-001 | The parser MUST accept exactly the syntactic forms in section 3 for this profile. | Test: independently specified positive and negative fixtures for every production, including complete input consumption, inactive keyword rejection, statement-only assignment and `for` clause boundaries. | AS-CMP-003, AS-SYN-001–003/005–006/009 | Approved; verification pending |
| AS-GRM-002 | The parser MUST group expressions according to section 4. | Test: inspect parsed trees for mixed precedence, parentheses and left/right associativity. | AS-GRM-001 | Approved; verification pending |
| AS-GRM-003 | The frontend MUST reject member/namespace access expressed with `->` or `::`. | Test: reject both forms outside comments/literals; parse `object.member` and `module.symbol` as dot access. | AS-SYN-004, AS-SYN-012–016 | Established constraint; implementation pending |
| AS-LEX-010 | The frontend MUST report lexical/syntax failures with a source identity and offending span. | Test: exact source identity and both endpoints match the diagnostic rules and fixtures below, including malformed bytes/tokens, unclosed quotes/comments and missing tokens at EOF. | AS-CMP-009, AS-VIS-001 | Approved; verification pending |
| AS-LEX-011 | The frontend MUST terminate malformed-input processing without reading beyond the supplied source length. | Analysis and tests: review bounds/progress; exercise every truncated token prefix, explicit embedded NUL, random bytes and resource limits under memory instrumentation. | AS-VER-009 | Approved; not proven by ordinary fixtures |

For AS-LEX-010, primary diagnostic spans use the same source identity, byte
coordinates and inclusive-start/exclusive-end convention as tokens. Both endpoints
MUST be reported, and neither may exceed source length. The following rules define
exact spans for the current profile; related locations may be reported separately.

| Failure | Primary diagnostic span |
|---|---|
| Invalid source byte or unsupported single character | Exactly that byte, `[i, i+1)` |
| Forbidden adjacent `++` or `--` | Exactly the first forbidden pair, two bytes |
| Unknown escape | Backslash and following byte |
| Dangling escape at EOF | Backslash through EOF (one byte) |
| Escape followed by raw CR/LF or other prohibited raw control | Exactly the prohibited byte |
| Malformed number | From the first digit through the malformed numeric spelling, as defined below |
| Unterminated block comment | From opening `/` through EOF |
| Unterminated quoted literal | From opening quote through EOF, or up to but excluding the first raw CR/LF that interrupts it |
| Closed character literal with invalid decoded length | Entire literal, including both quotes |
| Unexpected token, including an inactive reserved keyword | Entire offending token |
| Missing required token at EOF | Empty EOF span `[length, length)` |

For malformed numbers, scan the decimal digits, optional fractional part and
optional exponent according to section 2.4. Include an exponent marker and its
optional sign even when exponent digits are missing. Include an immediately
adjacent run of identifier-continuation bytes (letters, digits or underscores)
when it causes or extends the malformed spelling. Stop at the first other byte
or EOF; do not include a following operator, delimiter, dot or whitespace.
For example, `1e+`, `0x10` and `123abc` each have a diagnostic covering their
entire spelling, while the semicolon in `1e+;` is excluded.

Source-byte violations take precedence over a lexical interpretation of the same
byte, including in comments and literals. For raw CR/LF inside a quoted literal,
which are permitted source whitespace but invalid literal content, use the
unterminated-literal rule above unless preceded by an escape, in which case use
the prohibited escaped-control rule. Other prohibited raw literal controls use
the one-byte span at the offending byte. A dangling escape at EOF takes precedence
over the general unterminated-literal rule. These rules apply to the failure
encountered first during scanning, not to a global search for later invalid bytes.

A driver maps source identity to a filename (AS-CMP-009) and returns a nonzero
failure exit status (AS-CMP-014). No diagnostic numeric codes or C signatures are
selected. Recovery may stop at the first error. If it continues, each step
consumes input or terminates; invalid input never becomes successful compilation
after recovery.

AS-SYN-004 covers ordinary dot access in examples; AS-SYN-012–016 cover exclusive
access spelling and consistent safe access. Both sets retain their IDs; this
mapping does not supersede either. Safe reference behavior still depends on
RFC 0004 and cannot be established by syntax tests alone.

## 6. Examples and expected outcomes

These are approved acceptance fixtures, not claims about today's validator.

```java
int32 add(int32 left, int32 right) {
    return left + right;
}

void count() {
    var total = 0;
    for (int32 i = 0; i < 3; i = i + 1) {
        total = total + i;
    }
    if (total == 3) { return; } else { return; }
}
```

Both programs are syntactically valid; execution and type inference remain
dependent on semantic specifications. Additional independently specified cases:

| Input / context | Expected result | Requirement |
|---|---|---|
| Empty or comment-only file | Syntax accepted | AS-GRM-001 |
| `void f() { return; }` | Syntax accepted | AS-GRM-001 |
| `void f() { string s = "ASCII text\n"; char c = '\t'; }` | Syntax accepted | AS-LEX-008, AS-GRM-001 |
| `void f() { obj.member(1); }` | Syntax accepted; unresolved `obj` is a later semantic error | AS-GRM-001/003 |
| `void f() { if (true) return; }` | Rejected: braces required | AS-GRM-001 |
| `void f() { var x; }` | Rejected: initializer required | AS-GRM-001 |
| `void class() {}` / `void import() {}` | Rejected: inactive reserved keyword is not an identifier | AS-LEX-004, AS-GRM-001 |
| `void className() {}` / `void Class() {}` | Syntax accepted: complete, case-sensitive identifiers | AS-LEX-004, AS-GRM-001 |
| `a++b`, `a--b`, `a+++b` in code | Rejected lexically: adjacent operator pair | AS-LEX-006 |
| `a + +b`, `a - (-b)`, `a+/**/+b` as expressions | Syntax accepted: signs separated by whitespace, parentheses or comments | AS-LEX-005–006, AS-GRM-001 |
| `"++ --"` as a literal; `/* ++ -- */` as trivia | Accepted in these lexical contexts | AS-LEX-005–006, AS-LEX-008 |
| `void f() { a = b; for (a = 0; a < 3; a = a + 1) {} }` | Syntax accepted: assignment statements and permitted `for` clauses | AS-GRM-001 |
| `a = b = c;`, `if (a = b) {}`, `foo(a = b);` in a block | Rejected: assignment cannot be nested in expressions | AS-GRM-001 |
| `return a = b;`, `var x = (a = b);`, `a[b = c];` in a block | Rejected: assignment cannot occur in return, initializer or index expressions | AS-GRM-001 |
| `for (; a = b; ) {}` in a block | Rejected: condition requires an expression without assignment | AS-GRM-001 |
| `void f() { return }` | Rejected: missing semicolon | AS-GRM-001 |
| `void f() {} junk` | Rejected: trailing input is not a function | AS-GRM-001 |
| `void f() { obj->field; }` / `obj::field` in an expression | Rejected | AS-GRM-003 |
| `/* outer /* inner */ void f() {}` | Accepted: first closer ends the comment | AS-LEX-005 |
| `/* outer /* inner */ outer */` | Rejected: remaining text is code, not a nested comment | AS-LEX-005, AS-GRM-001 |
| `"/* not a comment */"` as a literal | Accepted literal | AS-LEX-008 |
| `"\u0041"`, `"\x41"`, `"\q"` | Rejected escapes; no Unicode or numeric escapes | AS-LEX-008 |
| `''`, `'ab'`, raw tab inside quotes | Rejected literals | AS-LEX-008 |
| `"\0"` | Accepted one-character literal value containing zero | AS-LEX-008 |
| `0`, `0012`, `1.25`, `1e3`, `1.25e-2` | Accepted numeric tokens | AS-LEX-007 |
| `0x10`, `1_000`, `1e+`, `12abc` | Rejected numeric spellings | AS-LEX-007 |
| `.5`, `1.` used as entire expressions | Rejected syntax, not floating tokens | AS-LEX-007, AS-GRM-001 |
| `1.2.3` | Float, dot, integer; rejected expression syntax | AS-LEX-007, AS-GRM-001 |
| Non-ASCII byte inside a name, string or comment | Rejected even in otherwise ignored text | AS-LEX-001 |
| Actual NUL embedded before remaining source | Rejected, never treated as EOF | AS-LEX-002 |
| `int32 f() { return; }` | Syntax accepted; return typing must reject later | AS-GRM-001; AS-CMP-006 dependency |
| `void f() { break; }` | Syntax accepted; loop-context analysis must reject later | AS-GRM-001; AS-CMP-005 dependency |

### 6.1 Exact diagnostic span fixtures

The following isolated lexical inputs use source ID 7. Backticks in the table
are notation; they are not source bytes. `LF` and `NUL` in descriptions denote
actual bytes. Positions are `(offset, line, column)`; all ranges are half-open.

| Source bytes / failure | Start | End |
|---|---|---|
| `a` followed by NUL | `(1,1,2)` | `(2,1,3)` |
| `a++b` | `(1,1,2)` | `(3,1,4)` |
| `"\q"` (unknown escape) | `(1,1,2)` | `(3,1,4)` |
| `1e+;` | `(0,1,1)` | `(3,1,4)` |
| `123abc` | `(0,1,1)` | `(6,1,7)` |
| `/*a` followed by LF then `b`, then EOF | `(0,1,1)` | `(5,2,2)` |
| `"abc` followed by LF | `(0,1,1)` | `(4,1,5)` |
| `"abc` then EOF | `(0,1,1)` | `(4,1,5)` |
| `'ab'` | `(0,1,1)` | `(4,1,5)` |
| `void class() {}` (unexpected reserved keyword) | `(5,1,6)` | `(10,1,11)` |
| `void f() {` then EOF (missing closer) | `(10,1,11)` | `(10,1,11)` |

Lexical fixtures are tested independently of parsing; the last two rows require
the parser. Every reported span must retain source ID 7. Repeat representative
fixtures under another source ID to verify identity propagation. These fixtures
are approved acceptance criteria, not executed results.

## 7. Historical comparison and implementation follow-up

The table below records the pre-classification implementation on December 6,
2026. The December 10 update implements the ten lexer helpers for source-byte
validation, diagnostics, trivia, identifiers/keywords, numbers and operators.
See the [lexer guide](../compiler/frontend/lexer/README.md) for current scope,
API migration and requirement-level verification. The December 11 update adds
quoted literals and shared escape decoding. Parsing and driver diagnostic
rendering remain pending. This is an implementation-status
update, not a normative revision.

Inspection on December 6, 2026 covered the lexer and validator headers/sources,
their component guides, shared source contract and existing test descriptions
and validator fixtures. No compiler tests were executed for this document.

| Area | Current implementation | Required implementation follow-up |
|---|---|---|
| Lexer tokens | `lexer_next_token` emits one non-whitespace byte as `TOKEN_CHARACTER`; enum names do not establish classification | Implement classified tokens; do not interpret current `TOKEN_CHARACTER` as a character-literal implementation |
| ASCII validation | Byte helpers and emitter preserve high-bit and zero bytes deliberately | Add language-level validation; retain raw byte helper contracts unless separately changed |
| Comments/identifiers | Independent validator scanner recognizes ASCII names, `void`, `return`, line comments and non-nesting block comments | Integrate approved scanning behavior without promoting prototype restrictions to language rules |
| Positions | Byte columns, LF line advancement, original offsets and source IDs in lexer | Preserve convention and extend exact span coverage to classified/multiline tokens |
| Validator grammar | Arbitrary identifier types, functions, parameters, only `return;` bodies | New grammar narrows types but adds expressions/control flow; existing placeholder `type` examples are not valid under this profile |
| Literals | Delimiter checker ignores escaped next byte, without escape/character-length validation | Add actual literal validation; delimiter balancing alone is insufficient |
| Diagnostics | Validator returns first line/column/message; caller owns filename; no driver | Connect source identity and spans to reporting under RFC 0005; avoid inventing an existing driver |
| Editor | Independent provisional highlighting/formatter | Review after syntax approval; highlighting is not frontend conformance |

The December 6 lexer tests intentionally expected arbitrary byte emission, including
non-ASCII and NUL. Those were valid tests of the then-current API, not evidence against
the owner decision. The December 10 language-level tokenization update deliberately migrated these
API/test expectations; this RFC does not silently reinterpret historical passes.

## 8. Security and implementation considerations

ASCII-only source removes Unicode decoding/normalization and identifier-confusable
policy from this grammar. It does not establish compiler memory safety. Source
lengths, lookahead, position arithmetic, token lengths and nesting depths still
need bounds/resource checks. Comments/literals are data, not additional parsing
or execution contexts. Rejected bytes cannot be skipped as if harmless trivia.
Do not use locale-dependent character classes to expand the ASCII grammar.

Long tokens, deeply nested expressions and blocks, truncated escapes and
unterminated comments require adversarial fixtures and documented resource limits.
Rejecting a resource limit is a diagnostic, not acceptance of a partial program.
Exact limits and parser strategy belong to implementation planning/RFC 0005.
This grammar requires no new dependency and chooses no backend or build system.

## 9. Approved decisions and deferred work

| Decision group | Approved baseline | Deferred work / rationale |
|---|---|---|
| Lines and controls | Six whitespace bytes and LF-based positions; standalone CR is whitespace, not a line terminator | Preserves established spans; a legacy-CR line comment continues until LF or EOF |
| Literals | Decimal-only numbers and the fixed ASCII escape set in section 2.4 | Additional spellings require a normative revision; no Unicode source extension is planned here |
| Declarations/control flow | Fixed-width primitive spellings, `var`, required control-flow braces | Mutability and numeric semantics remain RFC 0003 work |
| Operators and assignment | Reject adjacent `++`/`--`; permit separated unary signs; statement-only assignment including permitted `for` clauses | Runtime operator semantics remain open |
| Future reservations/extensions | Reserve `class` and `import` as inactive; do not reserve speculative spellings | Extend grammar later for classes/imports and RFC 0010 annotations without implying inheritance/interfaces |
| Diagnostic spans | Exact half-open endpoints, failure precedence and fixtures in sections 5 and 6.1 | Diagnostic ABI and recovery strategy are not selected |

Issue #8's specification deliverables are satisfied by this approved baseline.
Implementation remains tracked separately, including token classification under
#22 and driver diagnostic integration under #21. Approval does not establish
that any new acceptance fixture has passed.

## 10. Approval record

**Decision:** Approved

**Approved by:** Cayden Lunt — Project Owner

**Date:** December 6, 2026

**Approved baseline:** Version 1.0.0

The lexical grammar, minimal syntax, requirements, and associated verification
criteria defined in this RFC are approved for implementation within the
specified scope. Deferred semantic and architectural decisions remain subject
to their respective RFCs.

Approval establishes the authoritative specification for implementation and
verification. It does not establish implementation completion or demonstrate
compliance.

Subsequent normative changes require explicit project owner approval and
documented revision history.

### Revision history

| Version | Date | Change |
|---|---|---|
| 0.1.0 | December 6, 2026 | Initial lexical and minimal grammar draft |
| 0.1.1 | December 6, 2026 | Adjacent operator rejection, inactive keyword reservation, statement-only assignment and exact diagnostic spans |
| 1.0.0 | December 6, 2026 | Owner approval of the 0.1.1 baseline; status and traceability updated without changing grammar or normative obligations |
