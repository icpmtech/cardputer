// Testes da sinalizacao e do audio da Voz (PC <-> aparelho).
// Corre com: cd tools/emulador && node --test test/
//
// Arranca o servidor numa porta livre (sem ligar o aparelho) e fala com as rotas
// HTTP, como o aparelho (LAN) e a pagina do PC fazem. O toque sem resposta usa
// um tempo curto (VOZ_RING_TIMEOUT_MS) para o teste nao demorar 60 s.
const { test, before, after } = require('node:test');
const assert = require('node:assert/strict');
const { spawn } = require('node:child_process');
const path = require('node:path');
const os = require('node:os');
const http = require('node:http');

const PORTA = 4190 + Math.floor(Math.random() * 500);
const BASE = `http://127.0.0.1:${PORTA}`;
let servidor;

async function esperarServidor() {
  for (let i = 0; i < 100; i++) {
    try {
      const r = await fetch(`${BASE}/voz/estado`);
      if (r.ok) return;
    } catch (e) { /* ainda a arrancar */ }
    await new Promise((resolve) => setTimeout(resolve, 100));
  }
  throw new Error('servidor de teste nao arrancou');
}

before(async () => {
  servidor = spawn(process.execPath, ['server.js'], {
    cwd: path.join(__dirname, '..'),
    env: { ...process.env, EMULATOR_PORT: String(PORTA), VOZ_RING_TIMEOUT_MS: '400' },
    stdio: 'ignore',
  });
  await esperarServidor();
});

after(() => {
  if (servidor) servidor.kill();
});

async function post(caminho, corpo) {
  const r = await fetch(`${BASE}${caminho}`, { method: 'POST', body: corpo });
  return r.json();
}
async function get(caminho) {
  return (await fetch(`${BASE}${caminho}`, { cache: 'no-store' })).json();
}
async function reset() {
  await post('/voz/desligar');
}
const pausa = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

test('estado inicial e reset', async () => {
  await reset();
  const e = await get('/voz/estado');
  assert.equal(e.sinal, 'livre');
  assert.equal(e.motivo, '');
});

test('PC liga ao aparelho: aparelho ve pc_liga_aparelho com o nome da maquina', async () => {
  await reset();
  const e = await post('/voz/pc/ligar');
  assert.equal(e.estado, 'pc_liga_aparelho');
  const aparelho = await get('/voz/aparelho/sinal');
  assert.equal(aparelho.estado, 'pc_liga_aparelho');
  assert.equal(aparelho.de, os.hostname());
});

test('PC liga e aparelho atende: ativa; desligar volta a livre sem motivo', async () => {
  await reset();
  await post('/voz/pc/ligar');
  const atendeu = await post('/voz/aparelho/atender');
  assert.equal(atendeu.estado, 'ativa');
  const fim = await post('/voz/desligar');
  assert.equal(fim.estado, 'livre');
  assert.equal(fim.motivo, '');
});

test('aparelho liga ao PC: aparelho_liga_pc; PC atende: ativa', async () => {
  await reset();
  const e = await post('/voz/aparelho/ligar');
  assert.equal(e.estado, 'aparelho_liga_pc');
  const atendeu = await post('/voz/pc/atender');
  assert.equal(atendeu.estado, 'ativa');
  await reset();
});

test('PC recusa a chamada do aparelho: livre com motivo recusada', async () => {
  await reset();
  await post('/voz/aparelho/ligar');
  const fim = await post('/voz/desligar');
  assert.equal(fim.estado, 'livre');
  assert.equal(fim.motivo, 'recusada');
  const estado = await get('/voz/estado');
  assert.equal(estado.motivo, 'recusada');
});

test('aparelho cancela a sua chamada: livre com motivo cancelada', async () => {
  await reset();
  await post('/voz/aparelho/ligar');
  const fim = await post('/voz/aparelho/desligar');
  assert.equal(fim.estado, 'livre');
  assert.equal(fim.motivo, 'cancelada');
});

test('aparelho recusa a chamada do PC: livre com motivo recusada_aparelho', async () => {
  await reset();
  await post('/voz/pc/ligar');
  const fim = await post('/voz/aparelho/desligar');
  assert.equal(fim.estado, 'livre');
  assert.equal(fim.motivo, 'recusada_aparelho');
});

test('toque do aparelho sem resposta acaba sozinho com motivo nao_atendida', async () => {
  await reset();
  await post('/voz/aparelho/ligar');
  await pausa(500);
  const e = await get('/voz/aparelho/sinal');
  assert.equal(e.estado, 'livre');
  assert.equal(e.motivo, 'nao_atendida');
});

test('toque do PC sem resposta acaba sozinho com motivo sem_resposta', async () => {
  await reset();
  await post('/voz/pc/ligar');
  await pausa(500);
  const e = await get('/voz/aparelho/sinal');
  assert.equal(e.estado, 'livre');
  assert.equal(e.motivo, 'sem_resposta');
});

test('fiabilidade: 30 chamadas PC->aparelho seguidas, estado sempre consistente', async () => {
  for (let i = 0; i < 30; i++) {
    await reset();
    assert.equal((await post('/voz/pc/ligar')).estado, 'pc_liga_aparelho', `ciclo ${i} ligar`);
    assert.equal((await post('/voz/aparelho/atender')).estado, 'ativa', `ciclo ${i} atender`);
    assert.equal((await post('/voz/desligar')).estado, 'livre', `ciclo ${i} desligar`);
  }
});

test('fiabilidade: 30 chamadas aparelho->PC com recusa e atendimento alternados', async () => {
  for (let i = 0; i < 30; i++) {
    await reset();
    assert.equal((await post('/voz/aparelho/ligar')).estado, 'aparelho_liga_pc', `ciclo ${i} ligar`);
    if (i % 2 === 0) {
      const fim = await post('/voz/desligar');
      assert.equal(fim.estado, 'livre', `ciclo ${i} recusar`);
      assert.equal(fim.motivo, 'recusada', `ciclo ${i} motivo`);
    } else {
      assert.equal((await post('/voz/pc/atender')).estado, 'ativa', `ciclo ${i} atender`);
      assert.equal((await post('/voz/desligar')).estado, 'livre', `ciclo ${i} desligar`);
    }
  }
});

test('audio aparelho -> PC: o que o aparelho envia chega ao browser', async () => {
  await reset();
  await post('/voz/pc/ligar');
  await post('/voz/aparelho/atender');
  const bloco = Buffer.alloc(1024, 7);
  const envio = await fetch(`${BASE}/voz/aparelho/enviar`, { method: 'POST', body: bloco });
  assert.equal(envio.status, 204);
  const recebido = await fetch(`${BASE}/voz/telemovel/receber`, { cache: 'no-store' });
  assert.equal(recebido.status, 200);
  const bytes = Buffer.from(await recebido.arrayBuffer());
  assert.equal(bytes.length, 1024);
  assert.ok(bytes.every((b) => b === 7));
  await reset();
});

test('audio PC -> aparelho: o que o browser envia chega ao aparelho', async () => {
  await reset();
  await post('/voz/aparelho/ligar');
  await post('/voz/pc/atender');
  const bloco = Buffer.alloc(2048, 9);
  const envio = await fetch(`${BASE}/voz/telemovel/enviar`, { method: 'POST', body: bloco });
  assert.equal(envio.status, 204);
  const recebido = await fetch(`${BASE}/voz/aparelho/receber`, { cache: 'no-store' });
  assert.equal(recebido.status, 200);
  const bytes = Buffer.from(await recebido.arrayBuffer());
  assert.equal(bytes.length, 2048);
  await reset();
});

// fetch nao deixa mudar o cabecalho Host: usa-se o modulo http.
function pedidoComHost(caminho, host) {
  return new Promise((resolve, reject) => {
    const req = http.request({ host: '127.0.0.1', port: PORTA, path: caminho, method: 'GET', headers: { Host: host } }, (res) => {
      res.resume();
      resolve(res.statusCode);
    });
    req.on('error', reject);
    req.end();
  });
}

test('host publico sem token: a rota do aparelho nao responde (401)', async () => {
  assert.equal(await pedidoComHost('/voz/aparelho/sinal', 'voz.sabemos.app'), 401);
});

// Fluxos continuos (usados pelo aparelho durante a chamada): um pedido aberto por
// sentido, em vez de um pedido por bloco de audio.
test('fluxo aparelho -> PC: blocos enviados no mesmo pedido chegam ao browser', async () => {
  await reset();
  await post('/voz/pc/ligar');
  await post('/voz/aparelho/atender');
  const pedido = http.request({
    host: '127.0.0.1', port: PORTA, path: '/voz/aparelho/fluxo', method: 'POST',
    headers: { 'Transfer-Encoding': 'chunked', 'Content-Type': 'application/octet-stream' },
  });
  pedido.on('error', () => {});
  pedido.write(Buffer.alloc(512, 5));
  pedido.write(Buffer.alloc(512, 6));
  await pausa(150);
  const recebido = await fetch(`${BASE}/voz/telemovel/receber`, { cache: 'no-store' });
  const bytes = Buffer.from(await recebido.arrayBuffer());
  assert.equal(bytes.length, 1024);
  assert.ok(bytes.subarray(0, 512).every((b) => b === 5));
  assert.ok(bytes.subarray(512).every((b) => b === 6));
  pedido.destroy();
  await reset();
});

test('fluxo PC -> aparelho: o audio do browser chega com a ligacao aberta', async () => {
  await reset();
  await post('/voz/aparelho/ligar');
  await post('/voz/pc/atender');
  const recebidos = [];
  let terminou = false;
  const pedido = http.get({
    host: '127.0.0.1', port: PORTA, path: '/voz/aparelho/fluxo-receber', headers: { Connection: 'close' },
  }, (res) => {
    res.on('data', (c) => recebidos.push(c));
    res.on('end', () => { terminou = true; });
  });
  pedido.on('error', () => {});
  await pausa(100);
  await fetch(`${BASE}/voz/telemovel/enviar`, { method: 'POST', body: Buffer.alloc(512, 3) });
  await fetch(`${BASE}/voz/telemovel/enviar`, { method: 'POST', body: Buffer.alloc(256, 4) });
  await pausa(150);
  const bytes = Buffer.concat(recebidos);
  assert.equal(bytes.length, 768);
  assert.ok(bytes.subarray(0, 512).every((b) => b === 3));
  assert.ok(bytes.subarray(512).every((b) => b === 4));
  assert.equal(terminou, false);
  pedido.destroy();
  await reset();
});

test('fluxo PC -> aparelho: o que ja estava na fila chega logo ao abrir o fluxo', async () => {
  await reset();
  await post('/voz/aparelho/ligar');
  await post('/voz/pc/atender');
  await fetch(`${BASE}/voz/telemovel/enviar`, { method: 'POST', body: Buffer.alloc(300, 8) });
  const recebidos = [];
  const pedido = http.get({
    host: '127.0.0.1', port: PORTA, path: '/voz/aparelho/fluxo-receber', headers: { Connection: 'close' },
  }, (res) => {
    res.on('data', (c) => recebidos.push(c));
  });
  pedido.on('error', () => {});
  await pausa(150);
  const bytes = Buffer.concat(recebidos);
  assert.equal(bytes.length, 300);
  assert.ok(bytes.every((b) => b === 8));
  pedido.destroy();
  await reset();
});

test('fluxo PC -> aparelho: termina quando a chamada acaba (desligar)', async () => {
  await reset();
  await post('/voz/aparelho/ligar');
  await post('/voz/pc/atender');
  let terminou = false;
  const pedido = http.get({
    host: '127.0.0.1', port: PORTA, path: '/voz/aparelho/fluxo-receber', headers: { Connection: 'close' },
  }, (res) => {
    res.resume();
    res.on('end', () => { terminou = true; });
  });
  pedido.on('error', () => {});
  await pausa(100);
  await post('/voz/desligar');
  await pausa(150);
  assert.equal(terminou, true);
  pedido.destroy();
});
