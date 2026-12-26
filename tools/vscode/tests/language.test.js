'use strict';
const {test} = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {patterns} = require('../syntaxes/arken.tmLanguage.json');
const snippets = require('../snippets/arken.json');
const {format} = require('../formatter');

// Exercise the actual grammar patterns without emulating a theme or editor.
function scope(text, rules = patterns) {
    return rules.find(r => new RegExp('^(?:' + (r.match || r.begin) + ')').test(text))?.name;
}
test('RFC 0002 keyword inventory and ordinary call names', () => {
    for (const type of 'bool char float32 float64 int8 int16 int32 int64 uint8 uint16 uint32 uint64 var void string'.split(' '))
        assert.equal(scope(type), 'storage.type.arken', type);
    for (const kw of 'break continue else for if return while'.split(' '))
        assert.equal(scope(kw), 'keyword.control.arken', kw);
    for (const kw of ['true','false']) assert.equal(scope(kw), 'constant.language.arken');
    for (const kw of ['class','import']) assert.equal(scope(kw), 'keyword.other.reserved.arken');
    for (const id of ['int','public','borrow','null','packet','write_stdout','returnValue'])
        assert.equal(scope(id), undefined, id);
    assert.equal(scope('write_stdout ('), 'entity.name.function.arken');
});
test('comments, access, forbidden operators and quoted escape inventory', () => {
    assert.match(scope('// ->'), /^comment\.line/);
    assert.match(scope('/* ++ */'), /^comment\.block/);
    assert.equal(scope('.'), 'punctuation.accessor.arken');
    for (const op of ['->','::','++','--','&','|','+','=','&&','||','!=','>='])
        assert.match(scope(op), ['->','::','++','--','&','|'].includes(op) ? /^invalid/ : /^keyword/);
    for (const literal of patterns.filter(r => r.name.startsWith('string.'))) {
        for (const c of '\\\'"nrt0') assert.match(scope('\\'+c,literal.patterns), /^constant/);
        assert.match(scope('\\x',literal.patterns), /^invalid/);
    }
});
test('native snippets preserve CRLF, escapes and indentation on repeated formatting', () => {
    const hello = fs.readFileSync(path.join(__dirname,'../../../examples/hello.ark'),'utf8').trimEnd();
    for (const [key,s] of Object.entries(snippets)) {
        const body = s.body.join('\n').replace(/\$\{\d+:([^}]*)\}/g,'$1').replace(/\$\d+/g,'');
        if (key === 'hello') assert.equal(format(body), hello.replaceAll('\r\n','\n'));
        const full = ['hello','main'].includes(key) ? body :
            key === 'fn' ? body + '\nint32 main(){name();return 0;}' :
            'int32 main(){\n' + body + (key === 'write_stdout' ? '' : '\nreturn 0;') + '\n}';
        const formatted = format(full.replaceAll('\n','\r\n'));
        assert.equal(format(formatted), formatted);
        assert.ok(formatted.includes('\r\n'));
        if (process.env.ARK_SNIPPET_DIR)
            fs.writeFileSync(path.join(process.env.ARK_SNIPPET_DIR,key+'.ark'),formatted);
    }
});
