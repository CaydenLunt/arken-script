'use strict';
const {spawn} = require('node:child_process');
const fs = require('node:fs/promises');
const path = require('node:path');

function guard(workspace, token) {
    if (!workspace.isTrusted) throw new Error('Trust this workspace before running Arken tools.');
    if (token?.isCancellationRequested) throw new Error('Arken operation cancelled.');
}

function execute(workspace, token, executable, args, cwd, env) {
    guard(workspace, token);
    return new Promise((resolve, reject) => {
        // Linux build scripts launch compiler and GCC descendants in this group.
        const grouped = process.platform !== 'win32';
        const child = spawn(executable, args, {
            cwd, env, shell: false, windowsHide: true, detached: grouped,
            stdio: ['ignore', 'pipe', 'pipe']
        });
        let stdout = '';
        let stderr = '';
        let failure;
        let cancelled = false;
        let forceKill;
        child.stdout.setEncoding('utf8').on('data', chunk => { stdout += chunk; });
        child.stderr.setEncoding('utf8').on('data', chunk => { stderr += chunk; });
        child.on('error', error => { failure = error; });
        const subscription = token?.onCancellationRequested(() => {
            cancelled = true;
            if (!child.pid) return;
            try {
                if (grouped) {
                    process.kill(-child.pid, 'SIGTERM');
                    // Give Bash a chance to run its temporary-directory cleanup trap.
                    forceKill = setTimeout(() => {
                        try { process.kill(-child.pid, 'SIGKILL'); }
                        catch (error) { if (error.code !== 'ESRCH') failure = error; }
                    }, 1000);
                } else child.kill();
            } catch (error) {
                if (error.code !== 'ESRCH') failure = error;
            }
        });
        child.once('close', (code, signal) => {
            clearTimeout(forceKill);
            subscription?.dispose();
            if (failure) reject(new Error('Cannot run ' + executable + ' in ' + cwd + ': ' + failure.message));
            else if (cancelled) reject(new Error('Arken operation cancelled.'));
            else resolve({code, signal, stdout, stderr});
        });
    });
}

async function executableAt(file) {
    try {
        await fs.access(file, fs.constants.X_OK);
        return (await fs.stat(file)).isFile();
    } catch {
        return false;
    }
}

async function findTool(name, directories) {
    for (const directory of directories) {
        if (!path.isAbsolute(directory)) continue;
        const file = path.join(directory, name);
        if (await executableAt(file)) return file;
    }
    throw new Error('Cannot find executable ' + name + '. Check PATH and Arken settings.');
}

const flags = new Map([['check', '--check'], ['ir', '--dump-ir'], ['c', '--emit-c']]);

function createRunner(workspace) {
    // Resolve afresh for each resource so folder overrides and settings edits take effect.
    async function run(uri, operation, {token, output, additionalSources = []} = {}) {
        guard(workspace, token);
        const folder = workspace.getWorkspaceFolder(uri);
        if (!folder || uri.scheme !== 'file' || !path.isAbsolute(uri.fsPath)) {
            throw new Error('Open a saved Arken file inside a local or WSL workspace folder.');
        }
        const cwd = folder.uri.fsPath;
        const settings = workspace.getConfiguration('arken', uri);
        const root = path.resolve(cwd, settings.get('repositoryRoot', ''));
        const configured = settings.get('compilerPath', '');
        const directories = (process.env.PATH || '').split(path.delimiter);
        const compiler = configured ? path.resolve(cwd, configured) :
            await findTool(process.platform === 'win32' ? 'arken.exe' : 'arken', [root, ...directories]);
        if (configured && !await executableAt(compiler)) {
            throw new Error('Missing or non-executable arken.compilerPath: ' + compiler);
        }
        const invoke = (file, args, dir = cwd, env) => execute(workspace, token, file, args, dir, env);
        // The current driver has no version flag. Missing input emits a v1 usage diagnostic.
        const probe = await invoke(compiler, ['--diagnostics=json', '--check']);
        let diagnostic;
        try { diagnostic = JSON.parse(probe.stderr); } catch { /* incompatible driver */ }
        const flag = flags.get(operation);
        const required = flag || (operation === 'object' ? '--emit-c' : '--emit-program');
        if (probe.code !== 1 || diagnostic?.version !== 1 ||
            !String(diagnostic.message).includes('usage: arken ') || !diagnostic.message.includes(required)) {
            throw new Error('Incompatible Arken compiler at ' + compiler + '. Expected JSON v1 and ' + required);
        }
        if (flag) {
            const result = await invoke(compiler, ['--diagnostics=json', flag, '--', uri.fsPath]);
            if (result.code !== 0) result.stdout = '';
            return result;
        }
        if (operation !== 'object' && operation !== 'link') throw new Error('Unknown Arken operation.');
        if (process.platform !== 'linux' || process.arch !== 'x64') {
            throw new Error('Native builds require Linux x86-64. Open the folder in WSL on Windows.');
        }
        if (!output || (operation === 'object' && !output.endsWith('.o'))) {
            throw new Error('Specify a build output path (.o for objects).');
        }
        const script = path.join(root, 'compiler', operation === 'object' ? 'emit-object.sh' : 'link.sh');
        try { await fs.access(script, fs.constants.R_OK); }
        catch { throw new Error('Check arken.repositoryRoot. Missing or unreadable script ' + script); }
        const bash = await findTool('bash', directories);
        const gcc = await findTool('gcc', directories);
        const target = await invoke(gcc, ['-dumpmachine'], root);
        if (target.code !== 0 || !/^x86_64.*-linux-/.test(target.stdout)) {
            throw new Error('Native builds require Linux x86-64 GCC.');
        }
        const destination = path.resolve(cwd, output);
        const args = operation === 'object' ? [uri.fsPath, destination] :
            [destination, uri.fsPath, ...additionalSources.map(source => path.resolve(cwd, source))];
        return invoke(bash, [script, ...args], root, {...process.env, ARKEN: compiler});
    }
    const busy = new Set();
    async function build(uri, options, launch, report) {
        const folder = workspace.getWorkspaceFolder(uri);
        if (!folder) throw new Error('Open an Arken workspace folder.');
        const cwd = folder.uri.fsPath;
        const output = path.resolve(cwd, options.output);
        if (busy.has(output)) throw new Error('Arken output is already in use.');
        busy.add(output);
        try {
            const linked = await run(uri, 'link', options);
            report('Build', linked);
            if (!launch || linked.code !== 0) return linked.code ?? 1;
            const program = await execute(workspace, options.token, output, [], cwd);
            report('Program', program);
            return program.code ?? 1;
        } finally {
            busy.delete(output);
        }
    }
    return {run, build};
}

module.exports = {createRunner};
