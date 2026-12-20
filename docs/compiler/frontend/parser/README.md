# Parser cursor and AST leaves

[The parser](../../../../compiler/frontend/parser/parser.h) implements the seven
unparenthesized alternatives of [RFC 0002 §3](../../../rfc/ARK-RFC-0002.md).
A successful leaf parse consumes one token. It does not validate a complete
expression, module or file. Parentheses and unary signs belong to later
expression parsing. Numeric conversion and range checks belong to semantic analysis.

## Ownership and spelling

The caller initializes a unique [AST owner](../../../../compiler/frontend/ast/ast.h)
with `ast_init` or zero initialization. It owns a growable array of nodes.
Never shallow-copy a live owner. Call `ast_dispose` on all exit paths, including
partial parses. Disposal releases the array and restores the empty state.
Repeating disposal is safe. Initializing a live owner would leak its storage.

The caller also owns each immutable source snapshot and its
[ID association](../common/README.md). Retain both while the parser or tree
uses them and through any later spelling lookup from copied spans. Disposal
does not free source bytes. Use distinct source IDs even for identical text.
Each leaf copies a kind and the complete `struct source_span`. Select the
snapshot by `source_id` and read bytes in `[start.offset, end.offset)`.
For example, the spelling of a string includes quotes and escape bytes.
The token's single-byte `value` cannot reconstruct that spelling.

`ast_add_leaf` accepts strict lexer tokens and trusts their spans. It distinguishes
identifiers, integers, floats, strings, characters, true and false. Unsupported
tokens and failed allocations publish no ID. Growth checks arithmetic before
reallocating. Previously issued one-based IDs survive growth and failures
within the same owner until disposal. Zero is invalid. Never reuse IDs across
owners or after disposal. Reacquire the pointer from `ast_get` after any append
or parse attempt, even one that fails after growing storage.

## Cursor and diagnostics

```c
static const char input[] = "name + 1";
struct ast tree = {0};
struct parser cursor = {0};
cursor.lexer = (struct lexer){input, sizeof input - 1, 7, {0, 1, 1}};
ast_id id = AST_INVALID_ID;
enum parser_status status = parser_advance(&cursor);
if (status == PARSER_SUCCESS)
    status = parser_parse_leaf(&cursor, &tree, &id);
/* On success id names "name" and parser_peek(&cursor)->type is TOKEN_PLUS. */
ast_dispose(&tree);
```

Prime a zero-initialized cursor once with `parser_advance`. EOF is a successful
advance. Parsing a leaf at EOF is a syntax error with an empty span.
On success the previous token is the consumed leaf and the current token
is the next non-trivia token or EOF. Do not advance again to prime the next leaf.

On failure a supplied output ID becomes zero. Null arguments and an unprimed
cursor return `PARSER_INVALID_ARGUMENT` without recording a source error.
Otherwise `first_error` stops further advancement and parsing. Start a fresh
cursor to restart. For syntax errors `error_span` covers the unexpected token.
For allocation errors it covers the attempted leaf. If advancing fails, the
parser removes the unpublished leaf, preserves earlier IDs and retains the
current token. A lexical failure preserves the lexer's exact span and kind
in `lexer_diagnostic`, including failures during priming. Internal errors
indicate invalid lexer state and need not have a usable source position.

## Verification scope

| Issue | Requirement coverage | Standard C suite |
|---|---|---|
| #65 | AS-CMP-004, storage and cleanup | `ast.storage`, `ast.allocation_failure`, `parser.partial_tree` |
| #66 | AS-CMP-004, typed leaves and source identity | `parser.leaf_*`, `ast.storage`, `parser.reject_*`, `ast.allocation_failure` |
| #67 | AS-CMP-003, partial AS-GRM-001 and AS-LEX-010 | Success, EOF, syntax, lexical and allocation cases in [parser tests](../../../../tests/parser/test_parser.c) and [fault injection](../../../../tests/parser/test_ast_allocation.c) |

These checks cover the in-memory portion of #26. Full grammar verification,
driver integration and error recovery remain open.
