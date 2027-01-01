'use strict';
const assert = require('node:assert/strict');
const path = require('node:path');
const fs = require('node:fs');
const vscode = require('vscode');

async function grammar(extension) {
    // The 1.75 Windows archive ships both engines in node_modules.asar.
    const modules = path.join(vscode.env.appRoot, 'node_modules.asar');
    const tm = require(path.join(modules, 'vscode-textmate'));
    const onig = require(path.join(modules, 'vscode-oniguruma'));
    const wasm = fs.readFileSync(path.join(modules, 'vscode-oniguruma/release/onig.wasm'));
    await onig.loadWASM(wasm.buffer.slice(wasm.byteOffset, wasm.byteOffset + wasm.length));
    const registry = new tm.Registry({
        onigLib: Promise.resolve(onig),
        loadGrammar: async () => require(path.join(extension.extensionPath, 'syntaxes/arken.tmLanguage.json'))
    });
    const syntax = await registry.loadGrammar('source.arken');
    let state = tm.INITIAL;
    for (const [line, expected] of [
        ['/* a->b', ['comment.block']],
        ['*/ a.b // ::', ['comment.block','punctuation.accessor','comment.line.double-slash']],
        ['"a.b->c" 42', ['string.quoted.double','constant.numeric']],
        ["'x' a->b::c", ['string.quoted.single','invalid.illegal.access','invalid.illegal.access']]
    ]) {
        const result = syntax.tokenizeLine(line, state);
        state = result.ruleStack;
        const scopes = result.tokens.map(t => t.scopes.at(-1)).filter(s => s !== 'source.arken');
        assert.deepEqual(scopes.filter((s,i) => s !== scopes[i-1] || s.startsWith('invalid')),
            expected.map(s => s + '.arken'), line);
    }
    registry.dispose();
}

async function inspection(runner) {
    const dir = process.env.ARK_INSPECTION_DIR;
    const fixture = path.join(process.env.ARK_VSCODE_TEST_DIR, 'arithmetic.ark');
    fs.writeFileSync(fixture, dir ? fs.readFileSync(path.join(dir, 'arithmetic.ark')) :
        'int32 add(int32 a, int32 b) { return a + b; }');
    const source = await vscode.workspace.openTextDocument(vscode.Uri.file(fixture));
    const editor = await vscode.window.showTextDocument(source, vscode.ViewColumn.One);
    async function expectText(doc, text) {
        for (let i = 0; i < 100 && doc.getText() !== text; i++)
            await new Promise(resolve => setTimeout(resolve, 20));
        assert.equal(doc.getText(), text);
    }
    const views = [];
    for (const [command, op] of [['arken.showIR','ir'], ['arken.showGeneratedC','c']]) {
        const run = () => vscode.commands.executeCommand(command);
        const stdout = dir ? fs.readFileSync(path.join(dir, op + '.txt'), 'utf8') : op + ' output';
        assert.ok(stdout.length);
        runner.run = async (uri, operation) => {
            assert.equal(uri.toString(), source.uri.toString());
            assert.equal(operation, op);
            return {code: 0, stdout, stderr: 'warning'};
        };
        await run();
        const view = vscode.workspace.textDocuments.find(d => d.uri.scheme === 'arken-view' &&
            d.uri.query === source.uri.toString() && d.uri.path.endsWith('.' + op));
        assert.ok(view);
        views.push(view);
        await expectText(view, stdout);
        await run();
        await expectText(view, stdout);
        runner.run = async () => ({code: 1, stdout: 'partial', stderr: 'unsupported'});
        await run();
        await expectText(view, 'Compilation failed. See Arken inspection output.\nInspection supports one standalone file only.');
        let finish;
        const started = new Promise(resolve => {
            runner.run = (_, operation, {token}) => new Promise(done => {
                finish = done;
                resolve(token);
            });
        });
        const delayed = run();
        const token = await started;
        runner.run = async () => ({code: 0, stdout});
        await run();
        assert.ok(token.isCancellationRequested);
        finish({code: 0, stdout: 'obsolete'});
        await delayed;
        await expectText(view, stdout);
    }
    await editor.edit(b => b.insert(new vscode.Position(0, 0), '// edit\n'));
    for (const view of views) await expectText(view, 'Source changed. Save and rerun the Arken command.');
    let called = false;
    runner.run = async () => { called = true; };
    await vscode.commands.executeCommand('arken.showIR');
    assert.equal(called, false);
    await vscode.commands.executeCommand('workbench.action.revertAndCloseActiveEditor');
}

module.exports = {grammar, inspection};
