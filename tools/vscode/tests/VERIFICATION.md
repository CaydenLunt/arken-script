# Extension acceptance verification

## #88, #11 and #12 (2027-01-01)

Windows x64, Node 24.15.0, extension 0.3.0. From tools/vscode with the
Windows x64 VS Code 1.75.0 archive extracted into .test-vscode and 1.151.1
on PATH, the following passed in PowerShell.

```powershell
npm.cmd test
npm.cmd run package
wsl.exe bash tests/inspection.sh
$env:ARK_INSPECTION_DIR = "$PWD/.test-vscode/inspection"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests/test-vscode.ps1 -CodeCommand "$PWD/.test-vscode/bin/code.cmd"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests/test-vscode.ps1
```

Node passed 13 tests and skipped three platform or environment dependent
cases. VSIX SHA-256 was
`75A951D0459AF01F7230330E96C5A34BF186FCD180EFF00E9CCE94BA41C5C9B0`.
Both isolated installs passed activation, .ark recognition, CRLF formatting,
repeat formatting and Hello World insertion with the greeting selected.
Insertion used the packaged body via insertSnippet. Completion ranking and
keyboard navigation were outside this check. The minimum remains 1.75.0.

On 1.75.0 the host loaded the packaged grammar with the bundled TextMate
and Oniguruma engines. Multiline and line comments, strings, characters,
numbers, period access and invalid -> and :: scopes passed (AS-GRM-003).
The engine test uses that archive's internal module layout only. Visual
inspection with the default Seti theme on 1.75.0 confirmed the turquoise
Arken icon for arithmetic.ark in Explorer, the tab and breadcrumbs.
Other themes can override it. Syntax remains provisional.

WSL GCC built the driver. The Linux runner matched direct --dump-ir
(136 bytes) and --emit-c (309 bytes) for integer addition. Both Windows
hosts replayed those streams and compared each virtual document with CLI
stdout. Tests covered separate stderr, repeated refresh, simulated unsupported
input, recovery, cancellation of a slower run, edits and dirty input.
Without ARK_INSPECTION_DIR the host uses synthetic output. The Windows
tests did not launch a Linux compiler directly. No language requirements
changed (AS-CMP-009, AS-VER-003/004).

## #86 and #87 (2026-12-27)

- Windows, from the repository root, `npm.cmd --prefix tools/vscode test`
  passed 13 tests and skipped three Linux integration cases. Coverage includes
  UTF-8 byte to UTF-16 conversion, CRLF, EOF, notes and malformed JSON.
  The snippet has an independent expected greeting. The native runner test
  checks the example's complete output against RFC 0005.
- WSL Linux x86-64, from the root with the built driver,
  `ARK_RUNNER_ROOT=$PWD node --test tools/vscode/tests/runner.test.js`
  passed all six. Real checks, the hello example, spaced paths, both input
  orders, successful linking followed by program status 42, and missing
  main with a prior executable all passed. Failed linking skipped execution.
- Windows in tools/vscode, `npm.cmd run package` and
  `powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests/test-vscode.ps1`
  passed with VS Code 1.151.1 and the isolated 0.3.0 VSIX. The host verified
  diagnostic severity and underline range through the Problems API, save,
  cancellation, stale results, multi-file suppression, task discovery and
  Run dispatch with simulated runner responses. No visual inspection of
  rendered pixels or live Remote WSL editor session was performed.
  AS-CMP-009 covers diagnostics and AS-CMP-008 covers native generation.

## Workspace runner (2026-12-27)

- Windows Node 24.15.0, `npm test` in tools/vscode reported 11 passed,
  one failed and two skipped. The existing hello snippet comparison differed
  from the locally edited example. A temporary copy with the committed
  examples/hello.ark passed 12 with the two Linux cases skipped.
- WSL Linux x86-64, Node 18.19.1, from the repository root with a built
  arken executable, `ARK_RUNNER_ROOT=$PWD node --test tools/vscode/tests/runner.test.js`
  passed all four tests. Coverage includes simulated trust and folder selection,
  missing and incompatible tools, process cancellation, paths with spaces and
  shell characters, AS-CMP-009 errors, IR, C, object and link operations.
  Removing GCC from the test PATH left checking available.
- `npm run package -- --out <temporary-file>.vsix` produced a 12-file archive
  including runner.js. No live WSL editor, Windows Arken driver, or installed
  extension-host run was verified here. The linked test binary was not run.

## 0.3.0 — #10 and #84

On Windows with Node 24.15.0, npm 11.12.1 and VSCE 4.1.1, `npm test`
passed 10 tests. `npm run package` produced an 11-file VSIX without
node_modules, tests or package-lock.json. The local archive SHA-256 was
`FFF08E8BB37F12E94E6C411190A4E6D57E4369D66DF7C9DDCDE197D0AE59A73D`.
The clean CI archive has its own hash in the packaging job. The npm audit
reported two moderate development findings for minimatch and VSCE. No
runtime dependencies ship with the extension.

From tools/vscode, `powershell -NoProfile -ExecutionPolicy Bypass -File tests/test-vscode.ps1`
installed that local archive in an isolated profile. VS Code 1.151.1 passed
activation, recognition, saved CRLF formatting, idempotence, malformed-input
preservation, asset presence, Hello World insertion and selection of the
greeting placeholder. The test uses the installed snippet body directly.
Completion-menu discovery, theme rendering, icon appearance and actual
TextMate scopes remain separate #11 checks. The grammar tests exercise
individual patterns using JavaScript regular expressions.

On WSL Linux x86-64, `bash tools/vscode/tests/native.sh` checked, linked
and ran all seven expanded defaults. Both output snippets emitted exactly
the #40 greeting. The other five emitted no bytes. All exited zero.
`bash tests/run-tests.sh` passed 557 tests including driver.json (#83).
See [the driver contract](../../../README.md#structured-diagnostics).

## Historical 0.2.1 record

Verified November 30, 2026 (America/New_York), on Windows with Node 24.15.0,
VS Code 1.148.0 and the official VSCE 3.9.2 packager.

| Proposed criterion | Evidence | Result |
|---|---|---|
| Repository source | Source and assets imported from owner-supplied 0.2.0 VSIX into `tools/vscode/`; patch version 0.2.1. | Pass |
| Recognition, grammar, snippets, icon, formatter | Manifest and source inspection; packaged assets checked; real host recognition and formatter tests. | Pass for inclusion and tested behavior |
| Packaging and installation documentation | Extension README; successful package command and isolated installation. | Pass |
| Formatting and installation in VS Code | Installed final VSIX and exercised actual extension host APIs in VS Code 1.148.0. | Pass |
| Provisional grammar and deferred diagnostics | README traceability and provisional spelling inventory; entry point registers only formatting. RFCs unchanged. | Pass for current draft baseline |

This record describes the November 30 artifact and run. The December 2 lexer
refactor and WSL line-ending fix were verified separately with 67 C runs; they
do not constitute a new extension packaging or installation check. Current CI
also includes Node formatter tests; see the repository test guide for coverage.

## Commands and results

Run from `tools/vscode/`:

- `node --test tests/formatter.test.js`: six test groups passed, zero failures.
- `npm.cmd run package`: passed, 11 archive files, approximately 85.1 KB.
  Sandbox npm-cache access failed; the approved run with cache access succeeded.
  A version-qualified offline npx attempt also failed on an uncached transitive
  package. The final command uses the existing unqualified VSCE cache and passed.
- `powershell -NoProfile -ExecutionPolicy Bypass -File tests/test-vscode.ps1`:
  passed against the final package, exit code 0. Installation, version discovery,
  activation, `.ark` language selection, formatting edits, saved CRLF content,
  idempotence, malformed literal preservation and packaged assets passed.
- `git diff --check` from the repository root: passed.

Recorded VSIX SHA-256 (the archive tested on November 30, 2026):
`F3D5318457FDA04C3CF116F29C4A6942E36AE4F9F666880A54CC199FE61CF42A`

This hash identifies the archive rebuilt and installed by the combined runner
after the documentation update. A future rebuild needs its own artifact hash
and installation result.

Final isolated artifacts are retained locally under
`.test-vscode/2a0c326e5fcc4547a965a924bd3724e4/`, including `passed.json`,
`stdout.log`, `stderr.log`, the installed extension and formatted fixture.
Generated artifacts are not tracked. The extension host used the installed
package directory as its development target; it did not use the source folder.

An initial host run found test harness assumptions about absent formatting edits
and process exit-code retention. Those were corrected and subsequent runs passed.
VS Code emitted unrelated built-in extension/account/mutex warnings; the final
test process exited successfully and wrote its success record.

## Limits and unresolved decisions

Highlighting appearance, completion-menu snippet insertion and theme-dependent
icon rendering were not manually inspected. The automated host check verifies
asset presence, not visual appearance or TextMate tokenization. The README gives
visual smoke-check steps. The declared minimum VS Code version was not tested.
The combined runner also reran the C suite: 26 passed, zero failed under MSVC.

Exact lexical syntax remains subject to RFC 0002; tooling diagnostics await a
suitable interface and RFC 0005 decisions. The formatter is conservative editor
behavior, not a language specification. No normative requirements or IDs changed.
Related existing IDs are mapped in the [extension guide](../README.md#provisional-grammar-and-traceability).
The [repository test guide](../../../tests/README.md#separate-vs-code-extension-checks)
explains how these checks relate to the C suite and current CI coverage.

## Combined runner verification

`powershell -NoProfile -ExecutionPolicy Bypass -File tests/run-all.ps1` from
the repository root passed all four stages and exited 0 on November 30, 2026.
It found Git Bash and initialized the installed Visual Studio C++ environment,
then ran 26 C tests, six formatter groups, packaging, and the real VS Code host
checks against the rebuilt archive identified above. See the
[runner instructions](../../../tests/README.md#run-all-checks-on-windows).
