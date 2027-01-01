'use strict';
const vscode = require('vscode');
const {format} = require('./formatter');
const {createRunner} = require('./runner');
function activate(context) {
    context.subscriptions.push(vscode.languages.registerDocumentFormattingEditProvider('arken', {
        provideDocumentFormattingEdits(document, options) {
            const original = document.getText();
            const formatted = format(original, options);
            if (original === formatted) return [];
            return [vscode.TextEdit.replace(new vscode.Range(document.positionAt(0), document.positionAt(original.length)), formatted)];
        }
    }));
    const runner = createRunner(vscode.workspace);
    const {registerTasks, sources} = require('./tasks');
    require('./diagnostics').registerChecks(vscode, context, runner, sources);
    require('./views').registerViews(vscode, context, runner);
    registerTasks(context, runner);
    return runner;
}
module.exports = {activate};
