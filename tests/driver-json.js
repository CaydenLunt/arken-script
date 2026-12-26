'use strict';
const assert = require('node:assert/strict');
const {writeFileSync} = require('node:fs');
const {spawnSync} = require('node:child_process');

function check(status, args, output = /^$/) {
    const r = spawnSync('./arken.exe', ['--diagnostics=json', ...args], {encoding: 'utf8'});
    assert.ifError(r.error);
    assert.equal(r.status, status, r.stderr);
    assert.match(r.stdout, output);
    const records = r.stderr.trimEnd().split(/\r?\n/).filter(Boolean).map(line => JSON.parse(line));
    for (const d of records) {
        assert.equal(d.version, 1);
        assert.ok(d.message);
        assert.ok(['error','warning','note'].includes(d.severity));
    }
    assert.equal(records.some(d => d.severity === 'error'), status !== 0);
    return records;
}

writeFileSync('ok.ark', 'int32 main(){return 0;}\r\n');
assert.deepEqual(check(0, ['--check','ok.ark']), []);
assert.deepEqual(check(0, ['--emit-program','ok.ark'], /^#include/), []);
const path = 'missing"\\file.ark';
const [missing] = check(1, ['--check',path]);
assert.equal(missing.path, path);
assert.equal(missing.message, 'cannot open source');
assert.ok(!('range' in missing));

writeFileSync('byte.ark', Buffer.from([13,10,9,255]));
for (const flags of [[], ['--check']]) {
    const [byte] = check(1, [...flags,'byte.ark']);
    assert.equal(byte.message, 'invalid source byte');
    assert.deepEqual(byte.range, {
        start: {offset:3,line:2,column:2}, end: {offset:4,line:2,column:3}
    });
}
writeFileSync('syntax.ark', 'void f(){');
assert.equal(check(1,['--parse','syntax.ark'])[0].message, 'unexpected end of source');
writeFileSync('warn.ark','void f(int8 x){\n{int8 x=x;}\n}');
assert.deepEqual(check(0,['--check','-Wshadow','warn.ark']).map(d => d.severity), ['warning','note']);
writeFileSync('bad.ark','int32 g(){\r\nreturn true;}');
for (const mode of ['--check','--emit-program']) {
    const [bad] = check(1,[mode,'ok.ark','bad.ark']);
    assert.equal(bad.message,'type mismatch');
    assert.equal(bad.sourceId,1);
    assert.equal(bad.path,'bad.ark');
    assert.deepEqual(bad.range, {
        start:{offset:19,line:2,column:8}, end:{offset:23,line:2,column:12}
    });
}
writeFileSync('dup.ark','\nint32 main(){return 1;}');
const [use, note] = check(1,['--emit-program','ok.ark','dup.ark']);
assert.equal(use.message,'duplicate name');
assert.equal(use.path,'dup.ark');
assert.equal(use.range.start.offset,7);
assert.equal(note.severity,'note');
assert.equal(note.path,'ok.ark');
assert.equal(note.range.start.offset,6);
