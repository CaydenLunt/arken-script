'use strict';
const {test} = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const {createRunner} = require('../runner');
const {decode} = require('../diagnostics');

test('JSON v1 maps UTF-8 byte ranges to UTF-16 including CRLF and EOF', () => {
    const file = 'é.ark';
    const bytes = Buffer.from('a\r\n😀é!');
    const row = (start, end, severity) => JSON.stringify({
        version: 1, sourceId: 0, path: Buffer.from(file).toString('latin1'), message: 'm',
        severity, range: {start: {offset: start}, end: {offset: end}}
    });
    const stderr = [row(9, 10, 'error'), row(3, 7, 'note'), row(10, 10, 'warning')].join('\n');
    const parsed = decode({code: 1, stderr}, file, bytes);
    assert.deepEqual(parsed.map(d => [d.start, d.end, d.severity]),
        [[6, 7, 'error'], [3, 5, 'note'], [7, 7, 'warning']]);
    assert.throws(() => decode({code: 1, stderr}, 'other', bytes), /Invalid/);
    assert.throws(() => decode({code: 1, stderr: 'junk'}, file, bytes), /Invalid/);
    assert.throws(() => decode({code: 1, stderr: ''}, file, bytes), /check failed/);
});

test('native run, reversed sources and failed rebuild never launches prior output',
    {skip: !process.env.ARK_RUNNER_ROOT}, async t => {
        const {add, build} = fixture(t);
        const repositoryRoot = process.env.ARK_RUNNER_ROOT;
        const uri = add('program files', {repositoryRoot});
        const dir = path.dirname(uri.fsPath);
        const library = path.join(dir, 'lib file.ark');
        const output = 'app with spaces';
        const events = [];
        const report = (stage, result) => events.push([stage, result]);
        fs.copyFileSync(path.join(repositoryRoot, 'examples/hello.ark'), uri.fsPath);
        assert.equal(await build(uri, {output}, true, report), 0, JSON.stringify(events));
        assert.match(events[1][1].stdout, /^Hello, World!\n/);
        fs.writeFileSync(library, 'int32 answer(){return 42;}');
        fs.writeFileSync(uri.fsPath, 'int32 main(){return answer();}');
        for (const reverse of [false, true]) {
            const first = reverse ? library : uri.fsPath;
            const second = reverse ? uri.fsPath : library;
            // Use the same workspace settings for either entry in the ordered list.
            const saved = uri.fsPath;
            uri.fsPath = first;
            events.length = 0;
            assert.equal(await build(uri, {output, additionalSources: [second]}, true, report), 42, JSON.stringify(events));
            assert.deepEqual(events.map(([stage, r]) => [stage, r.code]), [['Build', 0], ['Program', 42]]);
            uri.fsPath = saved;
        }
        events.length = 0;
        fs.writeFileSync(uri.fsPath, 'int32 other(){return 0;}');
        assert.notEqual(await build(uri, {output}, true, report), 0);
        assert.deepEqual(events.map(e => e[0]), ['Build']);
        assert.match(events[0][1].stderr, /missing int32 main/);
        assert.ok(fs.existsSync(path.join(dir, output)));
    });

function fixture(t) {
    const root = fs.mkdtempSync(path.join(os.tmpdir(), 'arken runner '));
    t.after(() => fs.rmSync(root, {recursive: true, force: true}));
    const folders = new Map();
    function add(name, settings = {}) {
        const dir = path.join(root, name);
        fs.mkdirSync(dir);
        const uri = {scheme: 'file', fsPath: path.join(dir, 'hello $(false) & world.ark')};
        fs.writeFileSync(uri.fsPath, 'int32 main() { return 0; }\n');
        folders.set(uri, {uri: {fsPath: dir}, settings});
        return uri;
    }
    const workspace = {
        isTrusted: true,
        getWorkspaceFolder: uri => folders.get(uri),
        getConfiguration(section, uri) {
            assert.equal(section, 'arken');
            return {get: (key, fallback) => folders.get(uri).settings[key] ?? fallback};
        }
    };
    return {add, workspace, ...createRunner(workspace)};
}

test('trust and cancellation precede configuration and execution', async t => {
    const {run, workspace} = fixture(t);
    workspace.isTrusted = false;
    await assert.rejects(run({}, 'check'), /Trust/);
    workspace.isTrusted = true;
    await assert.rejects(run({}, 'check', {token: {isCancellationRequested: true}}), /cancelled/);
    await assert.rejects(run({}, 'check'), /workspace folder/);
});

test('folder-specific paths, missing tools and incompatible executable', async t => {
    const {run, add} = fixture(t);
    const settings = {compilerPath: 'missing'};
    const a = add('first', settings);
    const b = add('second', {compilerPath: 'other'});
    await assert.rejects(run(a, 'check'), /first.*missing/);
    await assert.rejects(run(b, 'check'), /second.*other/);
    settings.compilerPath = process.execPath;
    await assert.rejects(run(a, 'check'), /Incompatible Arken/);
});

test('cancel a running process group and dispose the listener', {skip: process.platform !== 'linux'}, async t => {
    const {run, add} = fixture(t);
    const uri = add('cancel');
    const compiler = path.join(path.dirname(uri.fsPath), 'arken');
    fs.writeFileSync(compiler, '#!/bin/sh\nsleep 15\n', {mode: 0o755});
    let disposed = false;
    const token = {onCancellationRequested(cancel) {
        setTimeout(cancel, 100);
        return {dispose() { disposed = true; }};
    }};
    const start = Date.now();
    await assert.rejects(run(uri, 'check', {token}), /cancelled/);
    assert.ok(disposed && Date.now() - start < 10000);
});

test('real Linux driver, generated output, failure and native scripts', {skip: !process.env.ARK_RUNNER_ROOT}, async t => {
    const {add, run} = fixture(t);
    const settings = {repositoryRoot: process.env.ARK_RUNNER_ROOT};
    const uri = add('project', settings);
    for (const operation of ['check', 'ir', 'c', 'object', 'link']) {
        const output = operation === 'object' ? 'my object.o' : 'my app';
        const result = await run(uri, operation, {output});
        assert.equal(result.code, 0, result.stderr);
        if (['ir', 'c'].includes(operation)) assert.ok(result.stdout.length);
        if (['object', 'link'].includes(operation)) {
            assert.ok(fs.statSync(path.join(path.dirname(uri.fsPath), output)).size);
        }
    }
    settings.compilerPath = path.join(settings.repositoryRoot, 'arken');
    const originalPath = process.env.PATH;
    const bin = path.dirname(uri.fsPath);
    fs.symlinkSync('/bin/bash', path.join(bin, 'bash'));
    try {
        process.env.PATH = bin;
        assert.equal((await run(uri, 'check')).code, 0);
        await assert.rejects(run(uri, 'link', {output: 'app'}), /executable gcc/);
    } finally {
        process.env.PATH = originalPath;
    }
    settings.repositoryRoot = 'missing';
    await assert.rejects(run(uri, 'link', {output: 'app'}), /repositoryRoot/);
    fs.writeFileSync(uri.fsPath, 'int32 main( {');
    const checked = await run(uri, 'check');
    const findings = decode(checked, uri.fsPath, fs.readFileSync(uri.fsPath));
    assert.ok(findings.some(d => d.severity === 'error'));
    const failure = await run(uri, 'c');
    assert.equal(failure.code, 1);
    assert.equal(failure.stdout, '');
    assert.equal(JSON.parse(failure.stderr.trim().split('\n')[0]).version, 1);
});
