// Servidor do emulador do Cardputer OS: pilota o binario interativo real do
// firmware (tests/host/emulator_server.cpp, compilado para o PC com hardware
// simulado) e serve uma pagina web que mostra o aparelho e deixa interagir
// com ele a partir do teclado ou do rato. Sem dependencias externas (so
// modulos nativos do Node).
'use strict';

const http = require('http');
const path = require('path');
const fs = require('fs');
const { spawn } = require('child_process');

const ROOT = path.resolve(__dirname, '..', '..');
const EXE = path.join(ROOT, '.pio', 'host-tests', 'emulator_server.exe');
const PORT = process.env.EMULATOR_PORT ? Number(process.env.EMULATOR_PORT) : 4180;

// As DLL do MSYS2/UCRT64 (libstdc++, libgcc, libwinpthread) sao precisas
// para correr o executavel, mesmo que quem lancou este servidor nao as
// tenha no PATH.
const MINGW_BIN = 'C:\\msys64\\ucrt64\\bin';
const childEnv = Object.assign({}, process.env, {
  PATH: MINGW_BIN + path.delimiter + (process.env.PATH || ''),
});

if (!fs.existsSync(EXE)) {
  console.error('Nao encontrei ' + EXE);
  console.error('Compile primeiro: tests\\host\\Build-Emulator.ps1');
  process.exit(1);
}

// Cada processo tem o seu proprio estado (buffer de linhas e fila de
// resolvers), guardado num objeto isolado em vez de variaveis globais
// partilhadas: um evento tardio do processo ANTERIOR (por exemplo, dados
// ainda por enviar no stdout quando o reinicio ja criou um processo novo)
// nunca pode contaminar o processo atual, porque so atualiza o seu
// proprio objeto, nunca a referencia partilhada "current".
let current = null; // { proc, buffer, pendingResolvers }

function startChild() {
  const proc = spawn(EXE, [], { cwd: ROOT, env: childEnv, stdio: ['pipe', 'pipe', 'pipe'] });
  const state = { proc, buffer: '', pendingResolvers: [] };
  current = state;
  proc.stdout.on('data', (chunk) => {
    state.buffer += chunk.toString('utf8');
    let newlineIndex;
    while ((newlineIndex = state.buffer.indexOf('\n')) !== -1) {
      const line = state.buffer.slice(0, newlineIndex).trim();
      state.buffer = state.buffer.slice(newlineIndex + 1);
      if (!line) continue;
      const resolve = state.pendingResolvers.shift();
      if (resolve) resolve(line);
    }
  });
  proc.stderr.on('data', (chunk) => process.stderr.write(chunk));
  proc.on('exit', (code) => {
    console.error('emulator_server.exe terminou (codigo ' + code + ')');
    if (current === state) current = null;
  });
}

// Uma linha de comando -> uma linha de resposta JSON. As chamadas podem
// chegar sobrepostas (por exemplo, ao recarregar a pagina); encadeamos
// numa fila para nunca escrever um comando novo antes de ler a resposta
// do anterior, o que trocaria as respostas entre pedidos concorrentes.
let commandQueue = Promise.resolve();
function sendCommand(line) {
  const run = () =>
    new Promise((resolve, reject) => {
      if (!current) {
        reject(new Error('emulador nao esta a correr'));
        return;
      }
      current.pendingResolvers.push(resolve);
      current.proc.stdin.write(line + '\n');
    });
  // Encadeia sempre, mesmo que o comando anterior tenha falhado, para uma
  // falha isolada nunca bloquear os pedidos seguintes.
  const result = commandQueue.then(run, run);
  commandQueue = result.catch(() => {});
  return result;
}

const STATIC_DIR = path.join(__dirname, 'public');
const MIME = { '.html': 'text/html', '.js': 'application/javascript', '.css': 'text/css', '.png': 'image/png', '.svg': 'image/svg+xml' };

function serveStatic(req, res) {
  let reqPath = decodeURIComponent(req.url.split('?')[0]);
  if (reqPath === '/') reqPath = '/index.html';
  const filePath = path.join(STATIC_DIR, reqPath);
  if (!filePath.startsWith(STATIC_DIR)) { res.writeHead(403); res.end('Proibido'); return; }
  fs.readFile(filePath, (err, data) => {
    if (err) { res.writeHead(404); res.end('Nao encontrado'); return; }
    const ext = path.extname(filePath);
    res.writeHead(200, { 'Content-Type': MIME[ext] || 'application/octet-stream' });
    res.end(data);
  });
}

function readBody(req) {
  return new Promise((resolve, reject) => {
    let data = '';
    req.on('data', (chunk) => { data += chunk; });
    req.on('end', () => resolve(data));
    req.on('error', reject);
  });
}

const server = http.createServer(async (req, res) => {
  if (req.method === 'POST' && req.url === '/action') {
    try {
      const body = JSON.parse((await readBody(req)) || '{}');
      let line = 'STATE';
      if (body.type === 'key') line = 'KEY ' + body.value;
      else if (body.type === 'special') line = 'SPECIAL ' + body.value;
      else if (body.type === 'tick') line = 'TICK ' + (body.value || 1000);
      else if (body.type === 'mod') line = 'MOD ' + body.name + ' ' + (body.on ? 'on' : 'off');
      const result = await sendCommand(line);
      res.writeHead(200, { 'Content-Type': 'application/json' });
      res.end(result);
    } catch (error) {
      res.writeHead(500, { 'Content-Type': 'application/json' });
      res.end(JSON.stringify({ error: String(error && error.message || error) }));
    }
    return;
  }
  if (req.method === 'POST' && req.url === '/restart') {
    if (current) current.proc.kill();
    startChild();
    const result = await sendCommand('STATE');
    res.writeHead(200, { 'Content-Type': 'application/json' });
    res.end(result);
    return;
  }
  serveStatic(req, res);
});

startChild();
server.listen(PORT, () => {
  console.log('Emulador Cardputer OS em http://localhost:' + PORT + '/');
});
