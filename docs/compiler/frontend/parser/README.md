# Parser cursor and expression trees

[The parser](../../../../compiler/frontend/parser/parser.h) implements primary,
postfix, unary and binary expressions from [RFC 0002](../../../rfc/ARK-RFC-0002.md)
sections 3 and 4. Use `parser_parse_expression` on a primed cursor. Success
leaves the next token current. The caller checks the expected delimiter or EOF.
Assignment stays current for statement parsing. Complete files and numeric range checks remain pending.
For a single unparenthesized identifier or literal use `parser_parse_leaf`.

## Expression structure and limits

- `AST_GROUP` includes both parentheses. Its `inner` ID retains the child span.
- Each postfix step extends the span from the original base through the
  member name or closing delimiter. Follow `member.base`, `index.base` or
  `call.callee` back through the left-associated chain. Member names are
  identifier spans. The index expression is stored in `index.subscript`.
- Follow `call.first_argument` and then each argument root's `next_argument`
  in source order. Zero ends the list and represents an empty argument list.
  Nested calls have independent lists. The parser uses `ast_link_argument`
  only on fresh, unpublished roots in construction order. The helper rejects
  invalid IDs, backward or self links and existing successors without mutation.
  The caller is responsible for ownership and publication state.
- `AST_UNARY` stores the operator token and operand ID. Prefixes associate
  right and wrap the complete postfix chain.
- `AST_BINARY` stores the operator token and left and right IDs. Its span
  runs from the left operand's start through the right operand's end.
  From tightest to loosest the levels are multiplicative, additive,
  comparison, equality, logical AND and logical OR. Each associates left.
  The parser loops over equal precedence and recurses only for tighter
  operators, so flat chains do not consume the nesting budget.

The implementation permits 128 recursive steps per path (`PARSER_MAX_NESTING`).
Entering a group, argument, subscript or unary operand costs one step.
Sibling arguments and successive postfix operations reuse the same budget.
Before descending beyond the limit the parser records `PARSER_NESTING_ERROR`
on the current token. Depth is passed by value and starts at zero for each root.

On failure the expression parser clears the output ID and restores the entry
node count. Only new nodes can receive argument links, so earlier trees stay
valid. Capacity may grow even on failure. The cursor keeps its first diagnostic
and does not rewind. Allocation errors cover the node being appended.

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
For leaf allocation errors it covers the attempted leaf. If advancing fails, the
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
| #68 | AS-GRM-002, AS-CMP-003/004, grouping and rollback | `parser.expression_shapes`, `parser.depth_*`, `parser.invalid_*`, `ast.failure_group` |
| #69 | Same IDs, postfix association and argument order | `parser.expression_*`, `parser.depth_*`, `parser.invalid_*`, `ast.failure_call` |
| #70 | Same IDs, unary association and precedence | `parser.expression_*`, `parser.depth_*`, `parser.invalid_*`, `ast.failure_unary` |
| #71 | AS-GRM-002, AS-CMP-003/004, binary grouping and rollback | `parser.binary_*`, `parser.invalid_binary_*`, `parser.depth_mixed`, `ast.failure_binary` |
| #72 | AS-CMP-004, argument links and growth | `ast.link_argument`, `parser.expression_many_arguments`, `parser.invalid_later`, `ast.failure_call` |

For #26 the in-memory tests use the production lexer. Integration still needs
the #25 driver to own source snapshots, pass source IDs through the #22 token
path, check complete input and report lexical and syntax failures with filenames
through #21. Full grammar verification and error recovery remain open.
