'use strict';

function registerViews(vscode, context, runner) {
    const {workspace, window, commands} = vscode;
    const changes = new vscode.EventEmitter();
    const views = new Map();
    const log = window.createOutputChannel('Arken inspection');
    const stale = 'Source changed. Save and rerun the Arken command.';

    function invalidate(document) {
        for (const view of views.values()) {
            if (view.source !== document.uri.toString()) continue;
            view.pending?.cancel();
            view.pending = undefined;
            view.text = stale;
            changes.fire(view.uri);
        }
    }

    async function show(operation) {
        const document = window.activeTextEditor?.document;
        if (document?.languageId !== 'arken' || document.uri.scheme !== 'file' || document.isDirty) {
            window.showWarningMessage('Save and select a single .ark file before inspecting it.');
            return;
        }
        const source = document.uri.toString();
        const uri = document.uri.with({scheme: 'arken-view', path: document.uri.path + '.' + operation,
            query: source});
        const key = uri.toString();
        views.get(key)?.pending?.cancel();
        const pending = new vscode.CancellationTokenSource();
        const view = {source, uri, pending, text: 'Running Arken…'};
        views.set(key, view);
        changes.fire(uri);
        try {
            const result = await runner.run(document.uri, operation, {token: pending.token});
            if (pending.token.isCancellationRequested) return;
            if (result.stderr) log.appendLine(source + ' (' + operation + ')\n' + result.stderr);
            if (result.code !== 0) throw new Error('Compilation failed. See Arken inspection output.');
            view.text = result.stdout;
        } catch (error) {
            if (pending.token.isCancellationRequested) return;
            view.text = error.message + '\nInspection supports one standalone file only.';
            log.appendLine(view.text);
            log.show(true);
        } finally {
            pending.dispose();
            view.pending = undefined;
        }
        changes.fire(uri);
        await window.showTextDocument(await workspace.openTextDocument(uri),
            {viewColumn: vscode.ViewColumn.Beside, preserveFocus: true, preview: false});
    }

    context.subscriptions.push(log, changes,
        workspace.registerTextDocumentContentProvider('arken-view', {
            onDidChange: changes.event,
            provideTextDocumentContent: uri => views.get(uri.toString())?.text ?? stale
        }),
        workspace.onDidChangeTextDocument(event => invalidate(event.document)),
        workspace.onDidCloseTextDocument(document => {
            invalidate(document);
            const key = document.uri.toString();
            views.get(key)?.pending?.cancel();
            views.delete(key);
        }),
        commands.registerCommand('arken.showIR', () => show('ir')),
        commands.registerCommand('arken.showGeneratedC', () => show('c')));
}

module.exports = {registerViews};
