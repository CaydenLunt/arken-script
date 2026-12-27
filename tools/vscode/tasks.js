'use strict';
const path = require('node:path');
const v = require('vscode');

function sources(uri) {
    const folder = v.workspace.getWorkspaceFolder(uri);
    if (!folder) return [];
    return v.workspace.getConfiguration('arken', uri).get('sources', [])
        .map(file => path.resolve(folder.uri.fsPath, file));
}

function registerTasks(context, runner) {
    const actions = ['build', 'run'];
    function makeTask(folder, action, definition = {type: 'arken', action}) {
        if (!actions.includes(action) || !folder?.uri) return;
        const execution = new v.CustomExecution(async () => {
            const active = v.window.activeTextEditor?.document;
            const write = new v.EventEmitter();
            const close = new v.EventEmitter();
            const cancel = new v.CancellationTokenSource();
            const print = text => write.fire(text.replace(/\r?\n/g, '\r\n'));
            function report(stage, result) {
                if (result.stdout) print(result.stdout);
                if (result.stderr) print(result.stderr);
                print('\n' + stage + ' exited with ' + (result.signal || result.code) + '\n');
            }
            async function start() {
                const files = sources(folder.uri);
                if (!files.length && active?.languageId === 'arken') files.push(active.uri.fsPath);
                if (!files.length || files.some(file => !file.endsWith('.ark') ||
                    v.workspace.getWorkspaceFolder(v.Uri.file(file))?.index !== folder.index))
                    throw new Error('Select a saved .ark file or configure arken.sources in this folder.');
                const output = v.workspace.getConfiguration('arken', folder.uri).get('output');
                if (!output || output.endsWith('.ark')) throw new Error('Choose a non-source executable path.');
                const paths = new Set([...files, path.resolve(folder.uri.fsPath, output)]);
                if (v.workspace.textDocuments.some(doc => doc.isDirty && paths.has(doc.uri.fsPath)))
                    throw new Error('Save modified inputs and output before building.');
                return runner.build(v.Uri.file(files[0]), {
                    additionalSources: files.slice(1), output, token: cancel.token
                }, action === 'run', report);
            }
            return {
                onDidWrite: write.event, onDidClose: close.event,
                open() {
                    start().catch(error => {
                        print('Arken: ' + error.message + '\n');
                        return 1;
                    }).then(code => {
                        close.fire(code);
                        cancel.dispose();
                        write.dispose();
                        close.dispose();
                    });
                },
                close() { cancel.cancel(); }
            };
        });
        const task = new v.Task(definition, folder, action === 'build' ? 'Build' : 'Run',
            'Arken', execution, []);
        if (action === 'build') task.group = v.TaskGroup.Build;
        return task;
    }
    context.subscriptions.push(v.tasks.registerTaskProvider('arken', {
        provideTasks: () => (v.workspace.workspaceFolders || []).flatMap(folder =>
            actions.map(action => makeTask(folder, action))),
        resolveTask: task => makeTask(task.scope, task.definition.action, task.definition)
    }));
    for (const action of actions) {
        context.subscriptions.push(v.commands.registerCommand('arken.' + action, async () => {
            const uri = v.window.activeTextEditor?.document.uri;
            const folders = v.workspace.workspaceFolders || [];
            const folder = (uri && v.workspace.getWorkspaceFolder(uri)) ||
                (folders.length === 1 ? folders[0] : await v.window.showWorkspaceFolderPick());
            if (folder) await v.tasks.executeTask(makeTask(folder, action));
        }));
    }
}

module.exports = {registerTasks, sources};
