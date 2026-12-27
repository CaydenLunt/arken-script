'use strict';
const fs = require('node:fs/promises');

// Scan once in byte order, even when notes refer back to earlier tokens.
function decode(result, file, bytes) {
    const invalid = () => { throw new Error('Invalid Arken diagnostic JSON or range.'); };
    const offsets = new Map();
    const findings = result.stderr.split('\n').filter(line => line.trim()).map(line => {
        let item;
        try { item = JSON.parse(line); } catch { invalid(); }
        if (item?.version !== 1 || !['error', 'warning', 'note'].includes(item.severity) ||
            typeof item.message !== 'string') invalid();
        if (item.path === undefined) throw new Error('Compiler invocation failed: ' + item.message);
        if (typeof item.path !== 'string' || item.sourceId !== 0 ||
            Buffer.from(item.path, 'latin1').toString() !== file) invalid();
        const start = item.range === undefined ? 0 : item.range?.start?.offset;
        const end = item.range === undefined ? 0 : item.range?.end?.offset;
        if (!Number.isSafeInteger(start) || !Number.isSafeInteger(end) ||
            start < 0 || end < start || end > bytes.length) invalid();
        offsets.set(start, 0);
        offsets.set(end, 0);
        return {start, end, severity: item.severity, message: item.message};
    });
    if (result.code !== 0 && (result.code !== 1 || !findings.some(d => d.severity === 'error')))
        throw new Error('Compiler check failed: ' + (result.signal || result.code));
    let cursor = 0;
    let units = 0;
    for (const offset of [...offsets.keys()].sort((a, b) => a - b)) {
        // A lexer error can point inside a multibyte character.
        let boundary = offset;
        while (boundary && (bytes[boundary] & 192) === 128) boundary--;
        units += bytes.toString('utf8', cursor, boundary).length;
        cursor = boundary;
        offsets.set(offset, units);
    }
    return findings.map(d => ({...d, start: offsets.get(d.start), end: offsets.get(d.end)}));
}

function registerChecks(v, context, runner, sources) {
    const collection = v.languages.createDiagnosticCollection('arken');
    const pending = new Map();
    const severity = {error: v.DiagnosticSeverity.Error, warning: v.DiagnosticSeverity.Warning,
        note: v.DiagnosticSeverity.Information};
    function clear(doc) {
        pending.get(doc)?.cancel();
        pending.delete(doc);
        collection.delete(doc.uri);
    }
    async function check(doc, automatic = false) {
        if (!doc || doc.languageId !== 'arken' || doc.uri.scheme !== 'file') return;
        clear(doc);
        const inputs = sources(doc.uri);
        if (inputs.length > 1 && inputs.includes(doc.uri.fsPath)) {
            if (!automatic) v.window.showInformationMessage('Use Arken: Build for configured multi-file programs.');
            return;
        }
        if (doc.isDirty) return v.window.showWarningMessage('Save the Arken file before checking.');
        const request = new v.CancellationTokenSource();
        const version = doc.version;
        pending.set(doc, request);
        const current = () => pending.get(doc) === request && !doc.isClosed && doc.version === version;
        try {
            const result = await runner.run(doc.uri, 'check', {token: request.token});
            if (!current()) return;
            const bytes = await fs.readFile(doc.uri.fsPath);
            if (!current()) return;
            if (bytes.toString() !== doc.getText()) throw new Error('Save as UTF-8 without BOM before checking.');
            const findings = decode(result, doc.uri.fsPath, bytes);
            collection.set(doc.uri, findings.map(d => {
                const range = new v.Range(doc.positionAt(d.start), doc.positionAt(d.end));
                const diagnostic = new v.Diagnostic(range, d.message, severity[d.severity]);
                diagnostic.source = 'Arken';
                return diagnostic;
            }));
        } catch (error) {
            if (current()) v.window.showErrorMessage('Arken check: ' + error.message);
        } finally {
            if (pending.get(doc) === request) pending.delete(doc);
            request.dispose();
        }
    }
    const reset = () => {
        for (const doc of pending.keys()) clear(doc);
        collection.clear();
    };
    context.subscriptions.push({dispose: reset}, collection,
        v.commands.registerCommand('arken.check', () => check(v.window.activeTextEditor?.document)),
        v.workspace.onDidChangeTextDocument(e => { if (e.contentChanges.length) clear(e.document); }),
        v.workspace.onDidCloseTextDocument(clear),
        v.workspace.onDidChangeConfiguration(e => { if (e.affectsConfiguration('arken')) reset(); }),
        v.workspace.onDidSaveTextDocument(doc => {
            if (v.workspace.isTrusted && v.workspace.getConfiguration('arken', doc.uri).get('checkOnSave'))
                void check(doc, true);
        }));
}

module.exports = {decode, registerChecks};
