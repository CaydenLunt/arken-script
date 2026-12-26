'use strict';
const assert = require('node:assert/strict');
const {test} = require('node:test');
const {format} = require('../formatter');

test('indents blocks and continuation delimiters; preserves token spacing', () => {
    const source = 'class Packet {\nvoid send() {\ncall(\n  value,\nother);\n}\n}\n';
    const expected = 'class Packet {\n  void send() {\n    call(\n      value,\n      other);\n  }\n}\n';
    assert.equal(format(source, {tabSize: 2}), expected);
    assert.equal(format(expected, {tabSize: 2}), expected);
});

test('supports tabs, CRLF, CR, LF and missing final newline', () => {
    for (const eol of ['\r\n', '\r', '\n']) {
        const source = ['void f() {', 'return;', '}'].join(eol);
        assert.equal(format(source, {insertSpaces: false}), ['void f() {', '\treturn;', '}'].join(eol));
    }
});

test('preserves literal contents and ignores delimiters inside literals/comments', () => {
    const source = ['void f() {', 'string s = "  } ([ // /*  ";', "char c = '}';", '// } ] )', '/* }', '  ([ comment contents', '*/', 'return;', '}'].join('\n');
    const expected = ['void f() {', '    string s = "  } ([ // /*  ";', "    char c = '}';", '    // } ] )', '    /* }', '  ([ comment contents', '*/', '    return;', '}'].join('\n');
    assert.equal(format(source), expected);
    assert.equal(format(expected), expected);
});

test('escaped quotes and backslashes do not alter delimiter scanning', () => {
    const line = String.raw`string s = "quote: \" } and slash: \\";`;
    assert.equal(format(`void f() {\n${line}\n}`), `void f() {\n    ${line}\n}`);
});

test('leaves malformed delimiters, unterminated tokens and raw-newline literals unchanged', () => {
    for (const source of [
        'void f() {\n"\\q";\n}', 'void f() {\n"\t";\n}',
        'void f() {\nreturn;', 'void f() {\n]\n}', '}',
        'void f() {\n/* missing end\n}', 'void f() {\n"missing end\n}',
        'void f() {\n"first\nlast";\n}', "void f() {\n'first\nlast';\n}",
        'void f() {\n"first\\\nlast";\n}'
    ]) assert.equal(format(source), source);
});

test('handles empty documents, blank lines, and mixed line endings', () => {
    assert.equal(format(''), '');
    assert.equal(format('void f() {\r\n   \nreturn;\r}\n'), 'void f() {\r\n\n    return;\r}\n');
});

test('raw NUL prevents formatting even in comments and quotes', () => {
    for (const text of ['\0', '// \0', '/* \0 */', '"\0"', "'\0'", '"\\\0"']) {
        const source = 'void f() {\n' + text + '\n}';
        assert.equal(format(source), source);
    }
    assert.equal(format('{\n"\\0"\n}'), '{\n    "\\0"\n}');
});
