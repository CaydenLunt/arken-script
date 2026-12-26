'use strict';
// Conservative indentation formatter. Never rewrites tokens or literal contents.
function format(source, options = {}) {
    const unit = options.insertSpaces === false ? '\t' : ' '.repeat(Math.max(1, Number(options.tabSize) || 4));
    const lines = source.split(/(\r\n|\n|\r)/);
    let startDepth = 0, stack = [], mode = '', escaped = false;
    const pairs = {')':'(', ']':'[', '}':'{'};
    for (let k = 0; k < lines.length; k += 2) {
        const line = lines[k];
        if (line.includes('\0')) return source;
        const protectedLine = mode !== '';
        let leading = true, closing = 0;
        for (let i = 0; i < line.length; i++) {
            const c = line[i], n = line[i+1];
            if (mode === 'comment') { if (c === '*' && n === '/') { mode = ''; i++; } continue; }
            if (mode) {
                if (escaped) {
                    if (!"\\'\"nrt0".includes(c)) return source;
                    escaped = false;
                } else if (c === '\\') escaped = true;
                else if (c === mode) mode = '';
                else if (c.charCodeAt(0) < 32 || c.charCodeAt(0) > 126) return source;
                continue;
            }
            if (/\s/.test(c)) continue;
            if (c === '/' && n === '/') break;
            if (c === '/' && n === '*') { mode = 'comment'; leading = false; i++; continue; }
            if (c === '"' || c === "'") { mode = c; leading = false; continue; }
            if ('([{'.includes(c)) { stack.push(c); leading = false; }
            else if (Object.prototype.hasOwnProperty.call(pairs,c)) {
                if (stack.pop() !== pairs[c]) return source;
                if (leading) closing++;
            } else leading = false;
        }
        // Raw newlines in quoted literals are rejected by the current delimiter
        // validator. Leave malformed input untouched rather than guessing syntax.
        if (mode === '"' || mode === "'") return source;
        if (!protectedLine) {
            const depth = Math.max(0, startDepth - closing);
            lines[k] = line.trim() ? unit.repeat(depth) + line.trimStart() : '';
        }
        startDepth = stack.length;
    }
    if (stack.length || mode) return source;
    return lines.join('');
}
module.exports = {format};
