# Arken Script Language Support

Version 0.3.0 supplies .ark recognition, highlighting, snippets, an icon and
a conservative indentation formatter. No runtime npm dependencies are required.
## Check, build and run

In a trusted folder, save a UTF-8 .ark file without BOM and select **Arken:
Check File**. Enable `arken.checkOnSave` for automatic checks (off by default).
Problems and squiggles follow compiler JSON v1, including related notes.
Editing or closing clears findings. Tool and protocol errors appear as
notifications. Files listed together in a multi-file program skip isolated
checks because other files can define their names. Use Build for those files.

Open examples/hello.ark in a Linux or WSL checkout with a built compiler.
**Arken: Build** links the active saved file to `arken-app` in the workspace
folder. **Arken: Run** always builds first and launches only on success.
Save all program inputs before building. Choose a dedicated output in an
existing directory because successful builds replace it. The task terminal
shows buffered stdout and stderr at each stage and separate build and
program exit statuses. Standard input is closed.

For two files, set folder settings such as

```json
{
    "arken.sources": ["src/main.ark", "src/greet.ark"],
    "arken.output": "my program",
    "arken.checkOnSave": true
}
```

The ordered list replaces the active input. Keep all sources in the same
workspace folder. No globbing is performed. Clear the list to build single files.
Use Ctrl+Shift+B to select Arken Build or configure it as the default build
task. Tasks use type `arken` with action `build` or `run`. To scope Ctrl+F5 to
Arken, add this entry to your user keybindings.json array

```json
{"key":"ctrl+f5","command":"arken.run","when":"editorTextFocus && editorLangId == arken && isWorkspaceTrusted"}
```

## Inspect a saved file

Select a saved standalone Arken source and run **Arken: Show IR** or
**Arken: Show Generated C**. Each command opens a read-only tab beside
the source for verified IR (`--dump-ir`) or C11 output (`--emit-c`).
Rerun from the source to refresh that tab. Editing or closing the source
invalidates both views. Compiler errors replace previous results and open
the **Arken inspection** output channel, which also collects warnings.
Neither command writes generated files. Both ignore `arken.sources`,
so cross-file references and unsupported lowering can fail even when
other checks succeed.

## Workspace compiler runner

Open the project in a VS Code WSL window and install the extension in WSL
to use Linux tools. Use paths visible inside Linux. A Windows window uses
Windows executables directly. Restricted Mode blocks every tool launch.
Formatting, snippets and highlighting remain available without trust or tools.

Example folder settings in `.vscode/settings.json`

```json
{
    "arken.repositoryRoot": "/home/cayden/arken-script",
    "arken.compilerPath": "/home/cayden/arken-script/arken"
}
```

Both settings are optional. Relative paths use the source file's workspace
folder, including in multi-root workspaces. The repository defaults to that
folder. An explicit compiler path must work. Otherwise the runner searches
the repository root then absolute PATH directories for arken (arken.exe on
Windows). Fix an incompatible first match or set the path explicitly.
The driver must report JSON v1 usage for `--diagnostics=json --check`
without input and advertise the requested flag (AS-CMP-009).

Activation exposes `run(uri, operation, {token, output, additionalSources})`
for extension features. Options are optional for standalone operations.
Use a saved file URI.
`check`, `ir` and `c` run in its workspace folder with just the driver.
`object` and `link` require Linux x86-64, Bash, GCC targeting x86-64 Linux,
standard Linux utilities and the checkout's compiler scripts and backend.
They run from the repository root with ARKEN set to the resolved driver.
Supply an explicit output path (.o for objects). Existing outputs may be
replaced. Link accepts extra source paths after the active file. Relative
outputs and extra sources resolve from the workspace folder.

Pass a VS Code CancellationToken as `token`. Cancellation, configuration
and launch errors reject the promise. Completed processes return
`{code, signal, stdout, stderr}`. Check code before consuming output.
Failed driver operations discard stdout. The runner buffers both streams.

## Packaging and installation

Use Node.js 24 and npm in tools/vscode. Install development dependencies
from the committed lockfile before packaging.

```sh
npm ci
npm test
npm run package
code --install-extension arken-script-0.3.0.vsix
```

The package script runs local @vscode/vsce 4.1.1 with --no-dependencies.
A clean install needs the registry unless every required package is already
cached. In that case use `npm ci --offline`. After installation, packaging
needs no network. The VSIX excludes node_modules, the lockfile, tests and
isolated profiles. CI lists the archive contents and records its SHA-256.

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

The manifest declares VS Code `^1.75.0`. Installation and formatting passed
on Windows with 1.75.0 and 1.151.1. See the [host checks](tests/VERIFICATION.md).
Node.js/npm are development and packaging prerequisites,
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
comments, unknown escapes, raw literal controls, raw NUL anywhere in the document, and raw-newline literals leave the entire document unchanged. This is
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

## Working snippets

| Prefix | Where to insert it |
|---|---|
| `hello`, `main` | Empty file. Hello World selects the greeting, and main selects the return value. |
| `write_stdout` | Inside an int32 function. Returns the output status and includes a final LF in the literal. |
| `fn` | Top level. Defaults to a void function. |
| `if`, `while`, `for` | In a function body. The for update uses `i = i + 1`. |

All seven defaults compile in their indicated contexts. None are frontend-only.
String variables and floating-point functions remain frontend-only. The
private output callable accepts one literal and ordinary declarations can
shadow it. Class, packet, unsafe and visibility templates are omitted.

Run `bash tests/native.sh` from tools/vscode on Linux x86-64 with GCC and
Node. It expands the defaults, formats CRLF fixtures, checks, links and runs
each one and compares output. For visual review open examples/hello.ark and
insert hello into a new Arken document. See the [verification record](tests/VERIFICATION.md)
for the isolated host check and limitations.

## Provisional grammar and traceability

[RFC 0002](../../docs/rfc/ARK-RFC-0002.md) v1.0.0 defines AS-LEX-001 through
008. Highlighting distinguishes active words, reserved class/import, decimal
numbers, comments, validated escape spellings and period access. It marks
++ and -- and invalid access via -> or ::. The formatter preserves malformed
delimiters and unterminated tokens. These editor checks cannot validate all
malformed numbers, character lengths, types or names. The compiler remains
authoritative. [RFC 0005](../../docs/rfc/ARK-RFC-0005.md) records the native subset.
AS-CMP-009 diagnostics are separate from this formatter. AS-VER-003/004
coverage includes Node tests, native snippet checks and isolated host tests.
