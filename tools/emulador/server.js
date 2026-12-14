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
const { createDevice } = require('./device');

const ROOT = path.resolve(__dirname, '..', '..');
// Duas variantes do firmware simulado (ver tests/host/Build-Emulator.ps1):
//   lite: cardputer-os-experimental (Wi-Fi CSI, GPS, Mercado), sem Meshtastic
//   mesh: cardputer-adv (Mesh Kit), com a app Meshtastic e o core simulado
// EMULATOR_EXE / EMULATOR_MESH_EXE permitem usar outros binarios (ex.:
// enquanto o .exe normal esta bloqueado por outro servidor aberto);
// EMULATOR_VARIANT escolhe a variante inicial.
const EXES = {
  lite: process.env.EMULATOR_EXE || path.join(ROOT, '.pio', 'host-tests', 'emulator_server.exe'),
  mesh: process.env.EMULATOR_MESH_EXE || path.join(ROOT, '.pio', 'host-tests', 'emulator_mesh.exe'),
};
const PORT = process.env.EMULATOR_PORT ? Number(process.env.EMULATOR_PORT) : 4180;

// As DLL do MSYS2/UCRT64 (libstdc++, libgcc, libwinpthread) sao precisas
// para correr o executavel, mesmo que quem lancou este servidor nao as
// tenha no PATH.
const MINGW_BIN = 'C:\\msys64\\ucrt64\\bin';
const childEnv = Object.assign({}, process.env, {
  PATH: MINGW_BIN + path.delimiter + (process.env.PATH || ''),
});

// Eventos em tempo real para a pagina (Server-Sent Events): registos do
// emulador e tudo o que vem do aparelho real (imagem, registos, erros).
const sseClients = new Set();
function broadcast(type, data) {
  const payload = 'event: ' + type + '\ndata: ' + JSON.stringify(data) + '\n\n';
  for (const res of sseClients) res.write(payload);
}
const device = createDevice(broadcast);

function availableVariants() {
  return Object.keys(EXES).filter((name) => fs.existsSync(EXES[name]));
}
let variant = process.env.EMULATOR_VARIANT === 'mesh' ? 'mesh' : 'lite';
if (!fs.existsSync(EXES[variant])) variant = availableVariants()[0] || variant;
const emulatorAvailable = availableVariants().length > 0;
if (!emulatorAvailable) {
  console.error('Nao encontrei ' + EXES.lite + ' nem ' + EXES.mesh);
  console.error('Compile primeiro: tests\\host\\Build-Emulator.ps1 (e -Variant mesh)');
  console.error('O espelho do aparelho real continua disponivel.');
}

// Cada processo tem o seu proprio estado (buffer de linhas e fila de
// resolvers), guardado num objeto isolado em vez de variaveis globais
// partilhadas: um evento tardio do processo ANTERIOR (por exemplo, dados
// ainda por enviar no stdout quando o reinicio ja criou um processo novo)
// nunca pode contaminar o processo atual, porque so atualiza o seu
// proprio objeto, nunca a referencia partilhada "current".
let current = null; // { proc, buffer, pendingResolvers }

function startChild() {
  const proc = spawn(EXES[variant], [], { cwd: ROOT, env: childEnv, stdio: ['pipe', 'pipe', 'pipe'] });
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
  let stderrBuffer = '';
  proc.stderr.on('data', (chunk) => {
    process.stderr.write(chunk);
    stderrBuffer += chunk.toString('utf8');
    let index;
    while ((index = stderrBuffer.indexOf('\n')) !== -1) {
      const line = stderrBuffer.slice(0, index).replace(/\r$/, '');
      stderrBuffer = stderrBuffer.slice(index + 1);
      if (line && current === state) broadcast('emu-log', { t: Date.now(), text: line });
    }
  });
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

function sendJson(res, status, value) {
  res.writeHead(status, { 'Content-Type': 'application/json' });
  res.end(JSON.stringify(value));
}

async function handleDevice(req, res, url) {
  if (req.method === 'GET' && url === '/device/ports') {
    sendJson(res, 200, await device.listPorts());
  } else if (req.method === 'POST' && url === '/device/connect') {
    const body = JSON.parse((await readBody(req)) || '{}');
    if (!body.port || !/^[\w./\\:-]+$/.test(body.port)) {
      sendJson(res, 400, { error: 'Porta invalida' });
      return;
    }
    // Por omissao arranca a aplicacao antes de abrir a porta (ver
    // bootToApp em device.js); boot:false abre a porta tal como esta.
    device.connect(body.port, body.boot !== false);
    sendJson(res, 200, device.status());
  } else if (req.method === 'POST' && url === '/device/disconnect') {
    device.disconnect();
    sendJson(res, 200, device.status());
  } else if (req.method === 'POST' && url === '/device/send') {
    const body = JSON.parse((await readBody(req)) || '{}');
    let line = null;
    if (body.type === 'key' && typeof body.value === 'string' && body.value.length === 1) line = '@@KEY ' + body.value;
    else if (body.type === 'special' && /^[A-Z_]+$/.test(body.value || '')) line = '@@SPECIAL ' + body.value;
    else if (body.type === 'mirror') line = '@@MIRROR ' + (body.on ? '1' : '0');
    else if (body.type === 'frame') line = '@@FRAME';
    else if (body.type === 'reset') line = '@@REBOOT';
    else if (body.type === 'sddiag') line = '@@SDDIAG';
    if (!line) {
      sendJson(res, 400, { error: 'Comando invalido' });
      return;
    }
    sendJson(res, 200, { sent: device.send(line) });
  } else if (req.method === 'POST' && url === '/device/leave-bootloader') {
    const body = JSON.parse((await readBody(req)) || '{}');
    if (body.port && !/^[\w./\\:-]+$/.test(body.port)) {
      sendJson(res, 400, { error: 'Porta invalida' });
      return;
    }
    sendJson(res, 200, await device.leaveBootloader(body.port));
  } else if (req.method === 'POST' && url === '/device/clear-issues') {
    device.clearIssues();
    sendJson(res, 200, {});
  } else if (req.method === 'GET' && url === '/device/log') {
    const file = device.status().logFile;
    if (!file || !fs.existsSync(file)) {
      res.writeHead(404);
      res.end('Sem registo nesta sessao');
      return;
    }
    res.writeHead(200, {
      'Content-Type': 'text/plain; charset=utf-8',
      'Content-Disposition': 'attachment; filename="' + path.basename(file) + '"',
    });
    fs.createReadStream(file).pipe(res);
  } else {
    res.writeHead(404);
    res.end('Nao encontrado');
  }
}

const server = http.createServer(async (req, res) => {
  const url = req.url.split('?')[0];
  if (req.method === 'GET' && url === '/events') {
    res.writeHead(200, {
      'Content-Type': 'text/event-stream',
      'Cache-Control': 'no-cache',
      Connection: 'keep-alive',
    });
    res.write('event: hello\ndata: ' + JSON.stringify({ emulator: emulatorAvailable, variant, variants: availableVariants(), device: device.snapshot() }) + '\n\n');
    sseClients.add(res);
    req.on('close', () => sseClients.delete(res));
    return;
  }
  if (url.startsWith('/device/')) {
    try {
      await handleDevice(req, res, url);
    } catch (error) {
      sendJson(res, 500, { error: String((error && error.message) || error) });
    }
    return;
  }
  if (req.method === 'POST' && req.url === '/action') {
    try {
      const body = JSON.parse((await readBody(req)) || '{}');
      let line = 'STATE';
      if (body.type === 'key') line = 'KEY ' + body.value;
      else if (body.type === 'special') line = 'SPECIAL ' + body.value;
      else if (body.type === 'tick') line = 'TICK ' + (body.value || 1000);
      else if (body.type === 'csi' && /^\w+$/.test(body.value || '')) line = 'CSI ' + body.value;
      else if (body.type === 'mesh' && /^\w+$/.test(body.value || '')) line = 'MESH ' + body.value;
      else if (body.type === 'cc1101' && /^(present|missing)$/.test(body.value || '')) line = 'CC1101 ' + body.value;
      else if (body.type === 'wifi' && /^(on|off)$/.test(body.value || '')) line = 'WIFI ' + body.value;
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
  if (req.method === 'GET' && url === '/variant') {
    sendJson(res, 200, { variant, variants: availableVariants() });
    return;
  }
  if (req.method === 'POST' && url === '/variant') {
    const body = JSON.parse((await readBody(req)) || '{}');
    if (!Object.prototype.hasOwnProperty.call(EXES, body.name) || !fs.existsSync(EXES[body.name])) {
      sendJson(res, 400, { error: 'Variante indisponivel (compile com Build-Emulator.ps1 -Variant ' + body.name + ')' });
      return;
    }
    variant = body.name;
    if (current) current.proc.kill();
    startChild();
    const result = await sendCommand('STATE');
    res.writeHead(200, { 'Content-Type': 'application/json' });
    res.end(result);
    return;
  }
  if (req.method === 'POST' && req.url === '/restart') {
    if (!emulatorAvailable) {
      sendJson(res, 500, { error: 'emulador nao compilado' });
      return;
    }
    if (current) current.proc.kill();
    startChild();
    const result = await sendCommand('STATE');
    res.writeHead(200, { 'Content-Type': 'application/json' });
    res.end(result);
    return;
  }
  serveStatic(req, res);
});

if (emulatorAvailable) startChild();
// Mantem as ligacoes SSE vivas atraves de proxies e deteta clientes mortos.
setInterval(() => broadcast('ping', {}), 15000);
server.listen(PORT, () => {
  console.log('Emulador Cardputer OS em http://localhost:' + PORT + '/');
});
