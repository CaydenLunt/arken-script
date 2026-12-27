'use strict';
const {test} = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const {createRunner} = require('../runner');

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
    return {add, workspace, run: createRunner(workspace).run};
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
    const failure = await run(uri, 'c');
    assert.equal(failure.code, 1);
    assert.equal(failure.stdout, '');
    assert.equal(JSON.parse(failure.stderr.trim().split('\n')[0]).version, 1);
});
