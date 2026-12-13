'use strict';

const assert = require('node:assert/strict');
const path = require('node:path');
const { spawnSync } = require('node:child_process');

const root = path.resolve(__dirname, '..', '..');
const executable = path.join(root, '.pio', 'host-tests', 'emulator_server.exe');
const commands = [
  'KEY 1', 'SPECIAL DOWN', 'SPECIAL ENTER',
  'SPECIAL RIGHT', 'SPECIAL LEFT', 'SPECIAL DEL', 'SPECIAL DEL',
  'KEY 6', 'SPECIAL ENTER', 'SPECIAL DOWN', 'SPECIAL ENTER',
  'SPECIAL DEL', 'SPECIAL DEL', 'QUIT',
];
const result = spawnSync(executable, [], {
  cwd: root,
  env: { ...process.env, PATH: 'C:\\msys64\\ucrt64\\bin' + path.delimiter + process.env.PATH },
  input: commands.join('\n') + '\n',
  encoding: 'utf8',
  maxBuffer: 8 * 1024 * 1024,
});
if (result.error) throw result.error;
assert.equal(result.status, 0, result.stderr);
const states = result.stdout.trim().split('\n').map((line) => JSON.parse(line));
assert.equal(states.length, commands.length);
const text = (state) => state.ops.filter((op) => op.kind === 'text').map((op) => op.text);

assert.equal(states[1].screen, 'Library');
assert(text(states[1]).includes('bem-vindo.txt'));
assert(text(states[1]).includes('exemplo.txt'));
const selected = text(states[2]);
assert.equal(selected[selected.indexOf('> ') + 1], 'exemplo.txt');
assert.equal(states[3].screen, 'Reader');
assert(text(states[3]).includes('LIVRO 1'));
assert(text(states[4]).includes('LIVRO 2'));
assert(text(states[5]).includes('LIVRO 1'));
assert.equal(states[6].screen, 'Library');
assert.equal(states[7].screen, 'Menu');
assert.equal(states[8].screen, 'Explorer');
assert(text(states[8]).includes('[D] '));
assert(text(states[8]).includes('books'));
assert.equal(states[9].screen, 'Explorer');
assert(text(states[9]).includes('/books'));
assert.equal(states[11].screen, 'Reader');
assert.equal(states[12].screen, 'Explorer');
assert(text(states[12]).includes('/books'));
assert.equal(states[13].screen, 'Explorer');
assert(text(states[13]).includes('/'));
console.log('PASS: microSD simulado, biblioteca, explorador e paginacao');
