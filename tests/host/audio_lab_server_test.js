'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const { createServer } = require('../../tools/audio-lab/server');

function wave() {
  const rate = 8000;
  const data = Buffer.alloc(44 + rate * 5 * 2);
  data.write('RIFF', 0);
  data.writeUInt32LE(data.length - 8, 4);
  data.write('WAVEfmt ', 8);
  data.writeUInt32LE(16, 16);
  data.writeUInt16LE(1, 20);
  data.writeUInt16LE(1, 22);
  data.writeUInt32LE(rate, 24);
  data.writeUInt32LE(rate * 2, 28);
  data.writeUInt16LE(2, 32);
  data.writeUInt16LE(16, 34);
  data.write('data', 36);
  data.writeUInt32LE(data.length - 44, 40);
  return data;
}

test('recebe apenas WAV de 5 segundos com chave e conserva o ultimo valido', async t => {
  const key = '0123456789abcdef0123456789abcdef';
  const server = createServer(key);
  await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
  t.after(() => new Promise(resolve => server.close(resolve)));
  const url = `http://127.0.0.1:${server.address().port}/audio`;
  const headers = { Authorization: `Bearer ${key}` };
  assert.equal((await fetch(url)).status, 401);
  assert.equal((await fetch(url, { headers })).status, 404);
  const good = wave();
  assert.equal((await fetch(url, { method: 'POST', headers, body: good })).status, 201);
  const invalidChannels = Buffer.from(good);
  invalidChannels.writeUInt16LE(2, 22);
  assert.equal((await fetch(url, { method: 'POST', headers, body: invalidChannels })).status, 400);
  assert.equal((await fetch(url, { method: 'POST', headers, body: good.subarray(0, 200) })).status, 400);
  assert.equal((await fetch(url, { method: 'POST', headers, body: Buffer.alloc(160045) })).status, 413);
  const response = await fetch(url, { headers });
  assert.equal(response.status, 200);
  assert.deepEqual(Buffer.from(await response.arrayBuffer()), good);
});
