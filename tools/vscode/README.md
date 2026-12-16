# Arken Script Language Support

Provisional `.ark` recognition, TextMate highlighting, snippets, icon, comment and
bracket configuration, and document formatting. Imported from the owner's
`arken-script-0.2.0.vsix`; 0.2.1 corrects documentation and leaves raw-newline
literals unchanged. Executable JavaScript registers the formatter. There are no
runtime npm dependencies, compiler diagnostics, or language server.

## Packaging and installation

From `tools/vscode/`, with Node.js 20 or later and npm:

```sh
npm test
npm run package
code --install-extension arken-script-0.2.1.vsix
```

Packaging uses the cached official `@vscode/vsce` in offline mode (verified with
3.9.2). If it is not cached, explicitly obtain it with
`npx @vscode/vsce --version` when network downloads are permitted. The script
does not pin the cached packager version; record the version when verifying a
new artifact. No project dependency installation or compilation is
needed. The VSIX is produced in this directory; tests and test profiles are
excluded. Generated VSIX files and profiles are ignored by Git.

Alternatively choose **Extensions > ... > Install from VSIX** in VS Code.
Open an `.ark` file and check its language mode is **Arken Script**. Use **Format
Document** (Shift+Alt+F on Windows); select this extension if prompted. Optional
settings:

```json
"[arken]": {
    "editor.defaultFormatter": "arken-local.arken-script",
    "editor.formatOnSave": true
}
```

For interactive development:

```sh
code --extensionDevelopmentPath=<absolute-path-to-tools/vscode>
```

## Compatibility and source layout

The manifest declares VS Code `^1.75.0`; actual installation and formatting were
verified on Windows with VS Code 1.148.0. The minimum version and other platforms
have not been tested. Node.js/npm are development and packaging prerequisites,
not additional dependencies needed to use the installed VSIX.

| Source | Purpose |
|---|---|
| `package.json` | Version, language registration, assets and development commands |
| `syntaxes/arken.tmLanguage.json` | Provisional TextMate highlighting |
| `language-configuration.json` | Comments, brackets, auto-closing and indentation rules |
| `snippets/arken.json` | Provisional completion snippets |
| `icons/arken.png` | Extension and language icon |
| `extension.js`, `formatter.js` | Formatting provider and conservative indentation logic |
| `tests/` | Formatter regressions, isolated VS Code runner and verification record |

The tests and verification record are repository resources excluded from the
VSIX; obtain the source checkout to run them. The source license is Apache-2.0.

## Formatting behavior

Leading indentation follows editor tab/space settings and nested braces,
parentheses and brackets. Token spacing, literal contents, line endings,
final-newline presence and brace placement are preserved. Lines beginning inside
block comments are preserved, including their closing line. Other whitespace-only
lines become empty. Mismatched/unbalanced delimiters, unterminated literals or
comments, raw NUL anywhere in the document, and raw-newline literals leave the entire document unchanged. This is
an indentation aid, not a parser. Colors depend on the theme; file icon themes
may override the contributed icon.

## Verification

`npm test` uses Node's built-in test runner for nesting, idempotence, tabs/spaces,
CRLF/LF/CR, missing final newline, comments/literals, escapes and malformed input.
After packaging, Windows users can run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests/test-vscode.ps1
```

This installs the VSIX into a fresh `.test-vscode/` profile and verifies its
version. Installed VS Code then loads that installed extension as its development
target. Real extension-host tests check activation, automatic `.ark` recognition,
formatting via the command API, saved CRLF output, idempotence, malformed-input
preservation and asset presence. No test framework download is needed. Each run
retains isolated logs and profile files; the ordinary profile is unaffected.

For a separate visual smoke check, open `compiler/example_files/example.ark` in
an Extension Development Host, inspect highlighting, insert the `class` snippet,
and inspect the icon with a theme that does not override language icons. Asset
presence checks do not establish visual appearance.

### Recorded results and limits

Version 0.2.1 passed all six formatter test groups, packaging, and isolated
installation/formatting checks on November 30, 2026. The repository's
[verification record](tests/VERIFICATION.md) identifies the tested VSIX by hash
and records commands, environment, retained artifacts and coverage limits.
The checks do not verify visual highlighting, completion-menu snippet insertion
or theme-dependent icon rendering. The current CI workflow runs the C suite
and Node formatter tests in separate jobs. Packaging and installed-extension
checks remain local; the November 30 results are historical evidence. See the repository
[test guide](../../tests/README.md#separate-vs-code-extension-checks) for both suites.

## Provisional grammar and traceability

[RFC 0001](../../docs/rfc/ARK-RFC-0001.md) remains draft;
[RFC 0002](../../docs/rfc/ARK-RFC-0002.md) is draft and RFC 0005 remains planned. Highlighting and
snippets do not establish compiler support or approved grammar. The experimental
function validator currently supports a much smaller subset.

| Existing draft IDs | Editor coverage / verification | Dependency and status |
|---|---|---|
| AS-SYN-004/012/014/015 | Period access; invalid scope for `->` and `::` outside comments/literals. Inspect grammar. | Established access constraint; highlighting is not compiler rejection. |
| AS-SYN-002/007 | Delimiter indentation and protected comments/literals; formatter regression tests. | Provisional tooling; lexical milestone / RFC 0002. |
| AS-TYP-003 through 006, AS-OOP-001, AS-NET-002 through 004 | Type highlighting and class/packet snippets; inspect against RFC 0001 examples. | Draft spellings and semantics; subordinate RFC decisions pending. |
| AS-CMP-009 | Only formatting is registered; compiler diagnostic integration deferred. | Suitable tooling interface and RFC 0005 decisions needed. |
| AS-VER-003/004 | Node regression tests and installed VS Code extension-host checks. | Editor checks only, not language conformance. |

Speculative spellings retained from 0.2.0 include `extends`, `implements`, `super`,
`null`, `var`, `match`, and Java-like loop syntax. Numeric formats, escapes,
keyword reservations, aliases and packet endianness choices are provisional.
TextMate quoted literals end at newlines. The formatter leaves raw-newline
literals unchanged, consistent with their rejection by the current delimiter
validator; neither behavior decides future language semantics.

For each approved syntax decision, review the grammar, snippets, configuration
and formatter together, add relevant regression fixtures and rerun both checks.
Do not add compiler diagnostics until an interface can reliably express supported
diagnostics and source locations. No normative requirement IDs are changed.
