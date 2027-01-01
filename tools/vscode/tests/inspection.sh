#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
d=tools/vscode/.test-vscode/inspection
mkdir -p "$d"
echo 'int32 add(int32 a, int32 b) { return a + b; }' > "$d/arithmetic.ark"
gcc -std=c11 compiler/driver.c compiler/backend/c11.c compiler/ir/*.c \
    compiler/frontend/{lexer/lexer,parser/parser,ast/ast,resolver,semantic}.c -o "$d/arken"
"$d/arken" --dump-ir "$d/arithmetic.ark" > "$d/ir.txt"
"$d/arken" --emit-c "$d/arithmetic.ark" > "$d/c.txt"
wc -c "$d"/*.txt
node - "$d" <<'JS'
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {createRunner} = require('./tools/vscode/runner');
const root = path.resolve(process.argv[2]);
const runner = createRunner({
    isTrusted: true,
    getWorkspaceFolder: () => ({uri: {fsPath: root}}),
    getConfiguration: () => ({get: (_, fallback) => fallback})
});
async function compare() {
    const uri = {scheme: 'file', fsPath: path.join(root, 'arithmetic.ark')};
    for (const op of ['ir', 'c']) {
        const result = await runner.run(uri, op);
        assert.equal(result.code, 0, result.stderr);
        assert.equal(result.stdout, fs.readFileSync(path.join(root, op + '.txt'), 'utf8'));
    }
}
compare().catch(error => { console.error(error); process.exitCode = 1; });
JS
