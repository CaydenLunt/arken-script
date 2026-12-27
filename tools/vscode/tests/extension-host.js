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
    fs.writeFileSync(path.join(process.env.ARK_VSCODE_TEST_DIR, 'passed.json'), JSON.stringify({
        vscode: vscode.version, extension: extension.packageJSON.version,
        checks: ['activation', '.ark recognition', 'formatting', 'saved CRLF output', 'idempotence', 'malformed input', 'assets', 'Hello World snippet and placeholder']
    }, null, 2));
    console.log('PASS: packaged extension activation, .ark recognition, formatting, saved CRLF output, idempotence, malformed input and assets');
}

module.exports = {run};
