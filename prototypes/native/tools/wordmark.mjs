// Rebuild the native paths for art/COSMOS.svg and art/blackhole.svg.
// Supports the two Illustrator exports in this repository. No packages required.
import { readFileSync, writeFileSync } from 'node:fs';
import { strict as assert } from 'node:assert';

const source = readFileSync(new URL('../art/COSMOS.svg', import.meta.url), 'utf8');
const output = new URL('../src/wordmark_data.hpp', import.meta.url);
const attributes = str => Object.fromEntries([...str.matchAll(/([\w-]+)="([^"]*)"/g)].map(m => [m[1], m[2]]));
const [, , width, height] = attributes(source).viewBox.split(' ').map(Number);
const styles = new Map([...source.matchAll(/\.(cls-\d+)\{fill:#(\w+);([^}]*)\}/g)]
    .map(([, name, fill, stroke]) => [name, {fill: fill.length === 3 ? fill.replace(/./g, '$&$&') : fill, stroke}]));
const layers = [], data = [], xs = [];
const emit = (op, ...coords) => {
    assert(coords.every(Number.isFinite));
    for (let i = 0; i < coords.length; i += 2) xs.push(data.length + 1 + i);
    data.push(op, ...coords.map(n => Math.round(n * 100)));
};

function path(d) {
    const tokens = d.match(/[A-Za-z]|-?(?:\d*\.)?\d+/g);
    assert.equal(d.replace(/[\s,]/g, ''), tokens.join(''));
    let i = 0, command, x = 0, y = 0, rx = 0, ry = 0;
    const number = () => Number(tokens[i++]);
    while (i < tokens.length) {
        if (/^[a-z]$/i.test(tokens[i])) command = tokens[i++];
        if (command === 'c' || command === 'C' || command === 's') {
            const ox = command === 'C' ? x : 0, oy = command === 'C' ? y : 0;
            const a = command === 's' ? rx : number() - ox, b = command === 's' ? ry : number() - oy;
            const c = number() - ox, e = number() - oy, dx = number() - ox, dy = number() - oy;
            emit(3, x + a, y + b, x + c, y + e, x + dx, y + dy);
            rx = dx - c; ry = dy - e;
            x += dx; y += dy;
            continue;
        }
        rx = ry = 0;
        switch (command) {
        case 'M': x = number(); y = number(); emit(1, x, y); command = 'L'; break;
        case 'l': x += number(); y += number(); emit(2, x, y); break;
        case 'h': x += number(); emit(2, x, y); break;
        case 'v': y += number(); emit(2, x, y); break;
        case 'z':
        case 'Z': assert(i === tokens.length || tokens[i] === 'M'); command = null; break;
        default: throw Error('Unsupported SVG command ' + command);
        }
    }
}

function ellipse(attrs) {
    const {cx, cy, r, rx = r, ry = r, transform} = attrs;
    let rotation = 0, tx = 0, ty = 0;
    if (transform) {
        assert.match(transform, /^translate\([-\d.]+ [-\d.]+\) rotate\([-\d.]+\)$/);
        [tx, ty, rotation] = transform.match(/-?[\d.]+/g).map(Number);
    }
    const c = Math.cos(rotation * Math.PI / 180), s = Math.sin(rotation * Math.PI / 180);
    const point = (u,v) => {
        const x = Number(cx) + u * rx, y = Number(cy) + v * ry;
        return [tx + c * x - s * y, ty + s * x + c * y];
    };
    const k = 4 * (Math.sqrt(2) - 1) / 3;
    emit(1, ...point(1,0));
    for (const [u,v] of [[1,0],[0,1],[-1,0],[0,-1]])
        emit(3, ...point(u-k*v, v+k*u), ...point(k*u-v, u+k*v), ...point(-v,u));
}

function encodeLayer() {
    // Each layer fits in 16-bit deltas at hundredth-unit precision.
    const origin = Math.min(...xs.map(i => data[i]));
    let x = origin, y = 0;
    for (const i of xs) {
        const [a,b] = [data[i], data[i + 1]];
        assert(a - origin < 65536 && 0 <= b && b < 65536);
        data[i] = (a - x) & 65535;
        data[i + 1] = (b - y) & 65535;
        x = a; y = b;
    }
    xs.length = 0;
    return origin;
}

function pathLines() {
    assert(data.every(n => Number.isInteger(n) && n >= 0 && n <= 65535));
    const lines = [];
    for (let i=0; i<data.length; i+=14) lines.push('    ' + data.slice(i,i+14).join(', ') + ',');
    return lines;
}

let symbolCount = 0;
for (const [,tag,body] of source.matchAll(/<(\w+)\b([^>]*)>/g)) {
    const a = attributes(body);
    if (tag === 'g' && a.id === 'TEXT') symbolCount = layers.length;
    if (['svg','defs','style','g'].includes(tag)) {
        assert(!a.transform);
        continue;
    }
    const {fill,stroke} = styles.get(a.class);
    assert(['','stroke:#141414;stroke-miterlimit:10;stroke-width:8px;'].includes(stroke));
    if (tag === 'path') {
        assert(!a.transform && a.d.startsWith('M'));
        path(a.d);
    } else {
        assert(['circle','ellipse'].includes(tag));
        ellipse(a);
    }
    const origin = encodeLayer();
    layers.push('    {0x' + fill + ', ' + origin + ', ' + data.length + ', ' + !!stroke + '},');
}
assert(symbolCount > 0 && symbolCount < layers.length && data.length < 65536);
const lines = pathLines();

// All five contours use the same ink, so both renderers can fill them together.
data.length = 0;
const blackhole = readFileSync(new URL('../art/blackhole.svg', import.meta.url), 'utf8');
assert.equal(attributes(blackhole).viewBox, '0 0 486 486');
assert(!blackhole.includes('transform='));
const contours = [...blackhole.matchAll(/<path\b([^>]*)>/g)];
assert.equal(contours.length, 5);
for (const [,body] of contours) path(attributes(body).d);
assert.equal(encodeLayer(), 0);

const header = [
    '#pragma once',
    '// Generated from art/COSMOS.svg and art/blackhole.svg by tools/wordmark.mjs. Deltas are in hundredths.',
    'namespace wordmark {',
    'inline constexpr float width = '+width+'f, height = '+height+'f;',
    'inline constexpr unsigned symbolCount = '+symbolCount+';',
    'struct Layer { unsigned color; int origin; unsigned short end; bool stroke; };',
    'inline constexpr Layer layers[] = {', ...layers, '};',
    'inline constexpr unsigned short paths[] = {', ...lines, '};',
    'inline constexpr float blackholeSize = 486.f;',
    'inline constexpr unsigned short blackholePaths[] = {', ...pathLines(), '};',
    '} // namespace wordmark', ''
].join('\n');
if (process.argv.includes('--check'))
    assert(readFileSync(output,'utf8').replaceAll('\r\n','\n') === header, 'Run node tools/wordmark.mjs');
else writeFileSync(output,header);
