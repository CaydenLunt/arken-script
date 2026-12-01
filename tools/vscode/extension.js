'use strict';
const vscode = require('vscode');
const {format} = require('./formatter');
function activate(context) {
    context.subscriptions.push(vscode.languages.registerDocumentFormattingEditProvider('arken', {
        provideDocumentFormattingEdits(document, options) {
            const original = document.getText();
            const formatted = format(original, options);
            if (original === formatted) return [];
            return [vscode.TextEdit.replace(new vscode.Range(document.positionAt(0), document.positionAt(original.length)), formatted)];
        }
    }));
}
module.exports = {activate};
