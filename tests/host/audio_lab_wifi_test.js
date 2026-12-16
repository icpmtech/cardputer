'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const path = require('node:path');
const { spawn } = require('node:child_process');
const { createServer } = require('../../tools/audio-lab/server');

test('envia WAV do firmware ao recetor e trata rejeicao e cancelamento', async t => {
  const key = '0123456789abcdef0123456789abcdef';
  const server = createServer(key);
  await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
  t.after(() => new Promise(resolve => server.close(resolve)));
  const exe = path.resolve(__dirname, '../../.pio/host-tests/audio_lab_wifi_test.exe');
  const child = spawn(exe, [String(server.address().port), key], {
    env: { ...process.env, PATH: 'C:\\msys64\\ucrt64\\bin;' + process.env.PATH },
  });
  let errors = '';
  child.stderr.on('data', chunk => { errors += chunk; });
  const code = await new Promise((resolve, reject) => {
    child.once('error', reject);
    child.once('exit', resolve);
  });
  assert.equal(code, 0, errors);
  const response = await fetch(`http://127.0.0.1:${server.address().port}/audio`, {
    headers: { Authorization: `Bearer ${key}` },
  });
  assert.equal(response.status, 200);
  const wav = Buffer.from(await response.arrayBuffer());
  assert.equal(wav.length, 80044);
  assert.equal(wav.toString('ascii', 0, 4), 'RIFF');
});
