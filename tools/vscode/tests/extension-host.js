'use strict';
// Loaded by the installed VS Code extension host, not by plain Node.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vscode = require('vscode');

async function run() {
    const extension = vscode.extensions.getExtension('arken-local.arken-script');
    assert.ok(extension, 'packaged extension is discoverable');
    assert.equal(extension.packageJSON.version, '0.3.0');
    const runner = await extension.activate();
    assert.equal(typeof runner.run, 'function', 'packaged runner is available');
    assert.ok(extension.isActive, 'extension activates');
    const fixture = path.join(process.env.ARK_VSCODE_TEST_DIR, 'format.ark');
    const original = 'public class Packet {\r\npublic void send() {\r\nstring s = " } ([ ";\r\n}\r\n}\r\n';
    const expected = 'public class Packet {\r\n  public void send() {\r\n    string s = " } ([ ";\r\n  }\r\n}\r\n';
    fs.writeFileSync(fixture, original);
    const document = await vscode.workspace.openTextDocument(vscode.Uri.file(fixture));
    assert.equal(document.languageId, 'arken', '.ark automatically selects the language');
    await vscode.window.showTextDocument(document);
    const options = {tabSize: 2, insertSpaces: true};
    const edits = await vscode.commands.executeCommand('vscode.executeFormatDocumentProvider', document.uri, options);
    assert.ok(edits && edits.length > 0, 'real formatting provider returns edits');
    const edit = new vscode.WorkspaceEdit();
    edit.set(document.uri, edits);
    assert.equal(await vscode.workspace.applyEdit(edit), true);
    assert.equal(document.getText(), expected);
    assert.equal(await document.save(), true);
    assert.equal(fs.readFileSync(fixture, 'utf8'), expected);
    const repeat = await vscode.commands.executeCommand('vscode.executeFormatDocumentProvider', document.uri, options);
    assert.equal((repeat || []).length, 0, 'formatting is idempotent in the editor');
    const tasks = await vscode.tasks.fetchTasks({type: 'arken'});
    assert.deepEqual(tasks.map(t => t.definition.action).sort(), ['build', 'run']);
    // Replay the driver protocol in the Windows host. Linux tests use the real compiler.
    const originalRun = runner.run;
    const finding = {code: 1, stderr: JSON.stringify({
        version: 1, severity: 'error', message: 'test finding', sourceId: 0,
        path: Buffer.from(document.uri.fsPath).toString('latin1'),
        range: {start: {offset: 7}, end: {offset: 12}}
    })};
    runner.run = async () => finding;
    const check = () => vscode.commands.executeCommand('arken.check');
    const problems = () => vscode.languages.getDiagnostics(document.uri).filter(d => d.source === 'Arken');
    await check();
    assert.equal(problems().length, 1);
    assert.equal(problems()[0].severity, vscode.DiagnosticSeverity.Error);
    assert.equal(document.getText(problems()[0].range), 'class');
    let finish;
    const started = new Promise(resolve => {
        runner.run = (_, operation, {token}) => new Promise(done => {
            finish = done;
            resolve(token);
        });
    });
    const delayed = check();
    const token = await started;
    runner.run = async () => ({code: 0, stderr: ''});
    await check();
    assert.ok(token.isCancellationRequested);
    finish(finding);
    await delayed;
    assert.equal(problems().length, 0);
    const config = vscode.workspace.getConfiguration('arken', document.uri);
    const target = vscode.ConfigurationTarget.WorkspaceFolder;
    await config.update('checkOnSave', true, target);
    runner.run = async () => finding;
    const editorForSave = await vscode.window.showTextDocument(document);
    await editorForSave.edit(builder => builder.insert(document.positionAt(expected.length), '// saved'));
    assert.ok(await document.save());
    for (let i = 0; i < 100 && !problems().length; i++)
        await new Promise(resolve => setTimeout(resolve, 30));
    assert.equal(problems().length, 1, 'save checks publish Problems');
    await config.update('sources', ['format.ark', 'other.ark'], target);
    let isolated = false;
    runner.run = async () => { isolated = true; return finding; };
    await check();
    assert.equal(isolated, false);
    assert.equal(problems().length, 0);
    runner.run = originalRun;
    const originalBuild = runner.build;
    let invocation;
    runner.build = async (uri, options, launch, report) => {
        invocation = [uri.fsPath, options.additionalSources, launch];
        report('Build', {code: 0});
        return 0;
    };
    const finished = new Promise(resolve => {
        const listener = vscode.tasks.onDidEndTask(event => {
            if (event.execution.task.definition.type === 'arken') {
                listener.dispose();
                resolve();
            }
        });
    });
    await vscode.commands.executeCommand('arken.run');
    await finished;
    assert.deepEqual(invocation, [document.uri.fsPath, [path.join(path.dirname(document.uri.fsPath), 'other.ark')], true]);
    runner.build = originalBuild;
    const malformed = await vscode.workspace.openTextDocument({language: 'arken', content: 'void f() {\n"first\nlast";\n}'});
    const unchanged = await vscode.commands.executeCommand('vscode.executeFormatDocumentProvider', malformed.uri, options);
    assert.equal((unchanged || []).length, 0, 'malformed literals produce no edits');
    for (const file of ['syntaxes/arken.tmLanguage.json', 'snippets/arken.json', 'icons/arken.png', 'language-configuration.json']) {
        assert.ok(fs.statSync(path.join(extension.extensionPath, file)).size > 0, `${file} is packaged`);
    }
    const snippets = require(path.join(extension.extensionPath, 'snippets/arken.json'));
    const empty = await vscode.workspace.openTextDocument({language: 'arken', content: ''});
    const editor = await vscode.window.showTextDocument(empty);
    assert.ok(await editor.insertSnippet(new vscode.SnippetString(snippets.hello.body.join('\n'))));
    assert.equal(empty.getText(editor.selection), 'Hello, World!');
    assert.equal(empty.getText().replace(/\r\n/g, '\n').replace(/^\s+/gm, ''),
        'int32 main() {\nreturn write_stdout("Hello, World!\\n");\n}');
    await vscode.commands.executeCommand('workbench.action.revertAndCloseActiveEditor');
    if (vscode.version === '1.75.0') await require('./editor').grammar(extension);
    await require('./editor').inspection(runner);
    fs.writeFileSync(path.join(process.env.ARK_VSCODE_TEST_DIR, 'passed.json'), JSON.stringify({
        vscode: vscode.version, extension: extension.packageJSON.version,
        textMate: vscode.version === '1.75.0', cliReplay: !!process.env.ARK_INSPECTION_DIR,
        checks: ['inspection refresh, failure and edits', 'activation', 'tasks', 'Problems ranges and stale results', '.ark recognition', 'formatting', 'saved CRLF output', 'idempotence', 'malformed input', 'assets', 'Hello World snippet and placeholder']
    }, null, 2));
    console.log('PASS: packaged extension activation, .ark recognition, formatting, saved CRLF output, idempotence, malformed input and assets');
}

module.exports = {run};
