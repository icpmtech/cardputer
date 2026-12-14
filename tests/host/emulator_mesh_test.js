'use strict';

// Testa a variante Mesh Kit do emulador (Build-Emulator.ps1 -Variant mesh):
// a app Meshtastic real (MeshUi.cpp) com o core simulado (MeshtasticSim.cpp).
const assert = require('node:assert/strict');
const path = require('node:path');
const { spawnSync } = require('node:child_process');

const root = path.resolve(__dirname, '..', '..');
const executable = process.env.EMULATOR_MESH_EXE || path.join(root, '.pio', 'host-tests', 'emulator_mesh.exe');
const commands = [
  'KEY 6',                                   // 1 abre Meshtastic (sem regiao)
  'KEY t', 'KEY x', 'SPECIAL ENTER', 'KEY y', // 2-5 envio recusado
  'MESH ready',                              // 6
  'MESH msg',                                // 7
  'SPECIAL DOWN', 'SPECIAL DOWN',            // 8-9 seleciona RUI
  'KEY t', 'KEY O', 'KEY i', 'SPECIAL ENTER', // 10-13
  'KEY y',                                   // 14 colocada na fila
  'TICK 4000',                               // 15 aviso expira
  'MESH nocap',                              // 16
  'KEY t', 'KEY a', 'SPECIAL ENTER', 'KEY y', // 17-20
  'MESH down',                               // 21
  'SPECIAL DEL',                             // 22 volta ao menu
  'QUIT',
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
const has = (state, fragment) => text(state).some((line) => line.includes(fragment));

assert.equal(states[0].variant, 'mesh');
assert(text(states[0]).includes('Meshtastic'), 'o launcher do Mesh Kit tem Meshtastic na tecla 6');
assert.equal(states[1].screen, 'Meshtastic');
assert(has(states[1], 'Regiao: nao definida'));
assert(has(states[1], 'Defina a regiao na app Meshtastic'));
assert(has(states[4], 'CONFIRMAR ENVIO'));
assert(has(states[5], 'Defina a regiao LoRa primeiro.'));
assert.equal(states[5].meshQueued, 0);

assert(has(states[6], 'Regiao: EU_868'));
assert(has(states[6], 'Nos: 3'));
assert(has(states[6], 'Sem mensagens recebidas.'));
assert(has(states[7], 'ANA1: Ola da malha!'));
assert(has(states[9], '> RUI'));

assert(has(states[12], 'Oi'));
assert(has(states[13], 'CONFIRMAR ENVIO'));
assert(has(states[14], 'Mensagem colocada na fila.'));
assert.equal(states[14].meshQueued, 1);
assert.equal(states[14].meshLast, 'Oi');
// Com o aviso so cabem 2 nos; o selecionado (RUI) continua visivel.
const nodeRows = (state) => text(state).filter((line) => / dB$/.test(line));
assert.equal(nodeRows(states[14]).length, 2);
assert(has(states[14], '> RUI'));
assert(!has(states[15], 'Mensagem colocada na fila.'));
assert.equal(nodeRows(states[15]).length, 3);

assert(has(states[16], 'Radio: indisponivel'));
assert(has(states[16], 'CAP LoRa indisponivel'));
assert(has(states[20], 'Radio indisponivel ou TX desativada.'));
assert.equal(states[20].meshQueued, 1);

assert(has(states[21], 'Core Meshtastic indisponivel.'));
assert.equal(states[22].screen, 'Menu');

console.log('PASS: emulador Mesh Kit (Meshtastic simulado: regiao, nos, mensagens, fila, sem CAP)');
