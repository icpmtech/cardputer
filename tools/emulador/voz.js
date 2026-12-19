// Voz pelo PC (rede local): o aparelho envia e recebe blocos de audio PCM
// (8 kHz, 16 bits, mono) e a pagina /voz no browser faz o outro lado.
// Tambem ha sinalizacao: o PC liga ao aparelho (aparelho toca) e o aparelho
// liga ao PC (PC toca e atende).
//
// Rotas (so LAN; o tunel Cloudflare NAO as expoe):
//   POST /voz/aparelho/enviar    aparelho -> PC (corpo binario)
//   GET  /voz/aparelho/receber   PC -> aparelho (200 binario, ou 204 se vazio)
//   POST /voz/telemovel/enviar   PC -> aparelho
//   GET  /voz/telemovel/receber  aparelho -> PC (200 binario, ou 204)
//   GET  /voz/estado             sinal e contadores (JSON)
//   GET  /voz/aparelho/sinal     o aparelho le o estado da chamada (JSON)
//   POST /voz/pc/ligar           PC liga ao aparelho
//   POST /voz/pc/atender         PC atende chamada do aparelho
//   POST /voz/aparelho/ligar     aparelho liga ao PC
//   POST /voz/aparelho/atender   aparelho atende chamada do PC
//   POST /voz/desligar           termina/recusa (qualquer lado)
//   GET  /voz                    pagina do PC
//
// Filas limitadas: se encherem, descarta-se o audio mais antigo (latencia baixa).

const MAX_QUEUE_BYTES = 32 * 1024;
const MAX_BLOCK_BYTES = 8 * 1024;

function makeQueue() {
  return { chunks: [], bytes: 0 };
}

const toPhone = makeQueue();   // do aparelho, a espera do PC
const toDevice = makeQueue();  // do PC, a espera do aparelho
// Fluxo continuo do PC para o aparelho: respostas HTTP abertas (GET /voz/aparelho/fluxo-receber).
const fluxosDescarga = new Set();

// Sinalizacao (uma chamada de cada vez):
//   livre            sem chamada
//   pc_liga_aparelho PC chamou o aparelho (aparelho toca)
//   aparelho_liga_pc aparelho chamou o PC (PC toca)
//   ativa            em chamada
// Tempo de toque sem resposta. VOZ_RING_TIMEOUT_MS so existe para os testes.
const RING_TIMEOUT_MS = Number(process.env.VOZ_RING_TIMEOUT_MS) || 60 * 1000;
let sinal = { estado: 'livre', desde: Date.now(), de: '', motivo: '' };

function clearQueues() {
  toPhone.chunks = []; toPhone.bytes = 0;
  toDevice.chunks = []; toDevice.bytes = 0;
}

// motivo: porque acabou a chamada (recusada, nao_atendida, sem_resposta, cancelada,
// recusada_aparelho) ou '' quando nao ha motivo.
function mudaSinal(estado, de, motivo) {
  sinal = { estado, desde: Date.now(), de: de || '', motivo: motivo || '' };
  if (estado === 'livre') {
    clearQueues();
    fecharFluxos();
  }
}

// Fim da chamada: o aparelho recebe o fim do fluxo (ligacao fechada).
function fecharFluxos() {
  for (const res of fluxosDescarga) {
    if (!res.writableEnded) res.end();
  }
  fluxosDescarga.clear();
}

// Envia para os fluxos abertos o audio que o PC mandou (sem esperar pelo pedido seguinte).
function despejaParaFluxos() {
  let bloco;
  while (fluxosDescarga.size && (bloco = pop(toDevice, 4096))) {
    for (const res of fluxosDescarga) {
      if (!res.writableEnded) res.write(bloco);
    }
  }
}

function sinalAtual() {
  // Toque sem resposta acaba sozinho.
  if ((sinal.estado === 'pc_liga_aparelho' || sinal.estado === 'aparelho_liga_pc')
      && Date.now() - sinal.desde > RING_TIMEOUT_MS) {
    // Sem resposta: o PC chamou e o aparelho nao atendeu, ou o aparelho chamou e o PC nao atendeu.
    mudaSinal('livre', '', sinal.estado === 'pc_liga_aparelho' ? 'sem_resposta' : 'nao_atendida');
  }
  return sinal;
}

function push(queue, buffer) {
  queue.chunks.push(buffer);
  queue.bytes += buffer.length;
  while (queue.bytes > MAX_QUEUE_BYTES && queue.chunks.length) {
    queue.bytes -= queue.chunks.shift().length;
  }
}

// Devolve ate maxBytes (sem partir amostras de 16 bits) ou null se a fila estiver vazia.
function pop(queue, maxBytes) {
  if (!queue.bytes) return null;
  const parts = [];
  let taken = 0;
  while (queue.chunks.length && taken < maxBytes) {
    const next = queue.chunks[0];
    if (taken + next.length > maxBytes) break;
    parts.push(next);
    taken += next.length;
    queue.chunks.shift();
  }
  if (!parts.length) {
    // Bloco maior do que o pedido: devolve-o partido em duas partes alinhadas.
    const first = queue.chunks.shift();
    const cut = maxBytes & ~1;
    parts.push(first.subarray(0, cut));
    queue.chunks.unshift(first.subarray(cut));
    taken = cut;
  }
  queue.bytes -= taken;
  return Buffer.concat(parts);
}

function readRaw(req) {
  return new Promise((resolve, reject) => {
    const parts = [];
    let total = 0;
    req.on('data', (chunk) => {
      total += chunk.length;
      if (total > MAX_BLOCK_BYTES) {
        reject(new Error('bloco de audio demasiado grande'));
        req.destroy();
        return;
      }
      parts.push(chunk);
    });
    req.on('end', () => resolve(Buffer.concat(parts)));
    req.on('error', reject);
  });
}

function sendBinary(res, buffer) {
  if (!buffer) {
    res.writeHead(204);
    res.end();
    return;
  }
  res.writeHead(200, { 'Content-Type': 'application/octet-stream', 'Content-Length': buffer.length });
  res.end(buffer);
}

function sendJson(res, obj) {
  res.writeHead(200, { 'Content-Type': 'application/json', 'Cache-Control': 'no-store' });
  res.end(JSON.stringify(obj));
}

const PHONE_PAGE = `<!doctype html><html lang="pt"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Voz - Cardputer</title>
<style>
body{font-family:Arial,sans-serif;margin:0;padding:24px;background:#111;color:#eee;text-align:center}
h2{margin-top:0}
button{font-size:20px;padding:14px 26px;border-radius:10px;border:0;margin:8px;color:#fff;cursor:pointer}
.verde{background:#1f8a3a}.vermelho{background:#b3261e}.azul{background:#1d5fbf}
#estado{font-size:22px;margin:18px 0;min-height:30px}
.box{background:#1c1c1c;border-radius:12px;padding:16px;margin:14px auto;max-width:420px}
#msg{margin-top:14px;color:#aaa;min-height:20px}
</style></head>
<body>
<h2>Voz com o Cardputer</h2>
<div id="estado">Sem chamada</div>
<div class="box">
  <button id="ligar" class="verde">Ligar ao aparelho</button>
  <button id="atender" class="azul" hidden>Atender chamada do aparelho</button>
  <button id="desligar" class="vermelho" hidden>Desligar</button>
</div>
<p id="msg"></p>
<script>
const $ = (id) => document.getElementById(id);
const msg = $('msg');
const RATE = 8000;
let ctx = null, stream = null, proc = null, running = false, nextTime = 0;
let sinal = 'livre';

function toPcm(float32) {
  const out = new Int16Array(float32.length);
  for (let i = 0; i < float32.length; i++) {
    const s = Math.max(-1, Math.min(1, float32[i]));
    out[i] = s < 0 ? s * 0x8000 : s * 0x7fff;
  }
  return new Uint8Array(out.buffer);
}
function play(bytes) {
  if (!ctx) return;
  const samples = new Int16Array(bytes.buffer, bytes.byteOffset, bytes.length >> 1);
  const buf = ctx.createBuffer(1, samples.length, RATE);
  const data = buf.getChannelData(0);
  for (let i = 0; i < samples.length; i++) data[i] = samples[i] / 32768;
  const src = ctx.createBufferSource();
  src.buffer = buf;
  src.connect(ctx.destination);
  const when = Math.max(ctx.currentTime + 0.05, nextTime);
  src.start(when);
  nextTime = when + buf.duration;
}
async function pump() {
  while (running) {
    try {
      const r = await fetch('/voz/aparelho/receber', { cache: 'no-store' });
      if (r.status === 200) play(new Uint8Array(await r.arrayBuffer()));
    } catch (e) { /* rede a oscilar: tenta de novo */ }
    await new Promise((resolve) => setTimeout(resolve, 60));
  }
}

async function post(url) {
  const r = await fetch(url, { method: 'POST' });
  return r.json();
}

async function iniciarAudio() {
  if (running) return;
  if (!navigator.mediaDevices || !window.isSecureContext) {
    msg.textContent = 'Sem microfone: abre http://localhost:4181/voz no PC (origem segura).';
    return;
  }
  try {
    stream = await navigator.mediaDevices.getUserMedia({ audio: true });
  } catch (e) {
    msg.textContent = 'Microfone negado ou indisponivel.';
    return;
  }
  ctx = new AudioContext({ sampleRate: RATE });
  const source = ctx.createMediaStreamSource(stream);
  proc = ctx.createScriptProcessor(1024, 1, 1);
  let pending = [];
  proc.onaudioprocess = (e) => {
    if (!running) return;
    pending.push(toPcm(e.inputBuffer.getChannelData(0)));
    if (pending.length >= 2) {
      const total = pending.reduce((n, p) => n + p.length, 0);
      const block = new Uint8Array(total);
      let off = 0;
      for (const p of pending) { block.set(p, off); off += p.length; }
      pending = [];
      fetch('/voz/telemovel/enviar', { method: 'POST', body: block }).catch(() => {});
    }
  };
  source.connect(proc);
  proc.connect(ctx.destination);
  running = true; nextTime = 0;
  pump();
}

function pararAudio() {
  running = false;
  if (stream) stream.getTracks().forEach((t) => t.stop());
  if (proc) proc.disconnect();
  if (ctx) ctx.close();
  stream = null; proc = null; ctx = null;
}

function desenhar(estado) {
  const textos = {
    livre: 'Sem chamada',
    pc_liga_aparelho: 'A tocar no aparelho...',
    aparelho_liga_pc: 'Chamada do aparelho!',
    ativa: 'Em chamada',
  };
  $('estado').textContent = textos[estado] || estado;
  $('ligar').hidden = estado !== 'livre';
  $('atender').hidden = estado !== 'aparelho_liga_pc';
  $('desligar').hidden = estado === 'livre';
}

async function atualizar() {
  try {
    const r = await fetch('/voz/estado', { cache: 'no-store' });
    const e = await r.json();
    if (e.sinal !== sinal) {
      sinal = e.sinal;
      desenhar(sinal);
      if (sinal === 'ativa') { msg.textContent = ''; iniciarAudio(); }
      else if (running) { pararAudio(); msg.textContent = 'Chamada terminada.'; }
    }
  } catch (err) { /* servidor a oscilar */ }
}

$('ligar').onclick = async () => {
  msg.textContent = 'A ligar ao aparelho...';
  const e = await post('/voz/pc/ligar');
  sinal = e.estado; desenhar(sinal);
};
$('atender').onclick = async () => {
  const e = await post('/voz/pc/atender');
  sinal = e.estado; desenhar(sinal);
  if (sinal === 'ativa') iniciarAudio();
};
$('desligar').onclick = async () => {
  const e = await post('/voz/desligar');
  sinal = e.estado; desenhar(sinal);
  pararAudio();
  msg.textContent = 'Chamada terminada.';
};

desenhar(sinal);
setInterval(atualizar, 700);
atualizar();
</script></body></html>`;

// Acesso pela web (Cloudflare, voz.sabemos.app): exige um token secreto.
// O token fica num ficheiro fora do repositorio. Pedidos da LAN (aparelho e PC) nao mudam.
const PUBLIC_HOST = 'voz.sabemos.app';
const TOKEN_FILE = require('path').join(require('os').homedir(), '.cloudflared', 'voz-token.txt');

function tokenEsperado() {
  try {
    return require('fs').readFileSync(TOKEN_FILE, 'utf8').trim();
  } catch (e) {
    return '';
  }
}

function autenticarPublico(req, res, url) {
  const host = (req.headers.host || '').split(':')[0];
  if (host !== PUBLIC_HOST) return true;   // LAN: sem token
  const token = tokenEsperado();
  if (!token) {
    res.writeHead(503, { 'Content-Type': 'text/plain; charset=utf-8' });
    res.end('token de voz nao configurado');
    return false;
  }
  const query = new URL(req.url, 'http://local').searchParams;
  if (url.startsWith('/voz') && query.get('t') === token) {
    res.writeHead(302, {
      'Set-Cookie': `vozt=${token}; Path=/voz; HttpOnly; Secure; SameSite=Strict; Max-Age=2592000`,
      Location: '/voz',
    });
    res.end();
    return false;
  }
  const cookies = (req.headers.cookie || '').split(';').map((c) => c.trim());
  if (cookies.includes(`vozt=${token}`)) return true;
  res.writeHead(401, { 'Content-Type': 'text/plain; charset=utf-8' });
  res.end('nao autorizado');
  return false;
}

async function handleVoz(req, res, url) {
  // Sem query string nas rotas: o token vem em ?t= (so na primeira visita).
  if (!autenticarPublico(req, res, url)) return true;
  url = url.split('?')[0];
  // Sinalizacao PC <-> aparelho
  if (req.method === 'GET' && url === '/voz/aparelho/sinal') {
    sendJson(res, { estado: sinalAtual().estado, de: sinalAtual().de, motivo: sinalAtual().motivo });
    return true;
  }
  if (req.method === 'POST' && url === '/voz/pc/ligar') {
    // Nome da maquina que esta a ligar (o PC onde corre o servidor).
    if (sinalAtual().estado === 'livre') mudaSinal('pc_liga_aparelho', require('os').hostname());
    sendJson(res, sinalAtual());
    return true;
  }
  if (req.method === 'POST' && url === '/voz/aparelho/ligar') {
    if (sinalAtual().estado === 'livre') mudaSinal('aparelho_liga_pc');
    sendJson(res, sinalAtual());
    return true;
  }
  if (req.method === 'POST' && url === '/voz/aparelho/atender') {
    if (sinalAtual().estado === 'pc_liga_aparelho') mudaSinal('ativa');
    sendJson(res, sinalAtual());
    return true;
  }
  if (req.method === 'POST' && url === '/voz/pc/atender') {
    if (sinalAtual().estado === 'aparelho_liga_pc') mudaSinal('ativa');
    sendJson(res, sinalAtual());
    return true;
  }
  // PC desliga: se o aparelho estava a chamar, o PC recusou a chamada.
  if (req.method === 'POST' && url === '/voz/desligar') {
    const anterior = sinalAtual().estado;
    mudaSinal('livre', '', anterior === 'aparelho_liga_pc' ? 'recusada' : '');
    sendJson(res, sinalAtual());
    return true;
  }
  // Aparelho desliga (LAN): se o PC estava a tocar, o aparelho recusou ou cancelou.
  if (req.method === 'POST' && url === '/voz/aparelho/desligar') {
    const anterior = sinalAtual().estado;
    let motivo = '';
    if (anterior === 'pc_liga_aparelho') motivo = 'recusada_aparelho';
    else if (anterior === 'aparelho_liga_pc') motivo = 'cancelada';
    mudaSinal('livre', '', motivo);
    sendJson(res, sinalAtual());
    return true;
  }

  // Audio
  if (req.method === 'POST' && url === '/voz/aparelho/enviar') {
    push(toPhone, await readRaw(req));
    res.writeHead(204);
    res.end();
    return true;
  }
  if (req.method === 'GET' && url === '/voz/aparelho/receber') {
    sendBinary(res, pop(toDevice, 2048));
    return true;
  }
  if (req.method === 'POST' && url === '/voz/telemovel/enviar') {
    push(toDevice, await readRaw(req));
    despejaParaFluxos();
    res.writeHead(204);
    res.end();
    return true;
  }
  // Fluxo continuo do aparelho para o PC: corpo chunked, aceite enquanto a ligacao durar.
  // Nao responde ate o aparelho fechar a ligacao.
  if (req.method === 'POST' && url === '/voz/aparelho/fluxo') {
    req.on('data', (chunk) => push(toPhone, chunk));
    req.on('end', () => {
      if (!res.headersSent) {
        res.writeHead(204);
        res.end();
      }
    });
    req.on('error', () => {});
    return true;
  }
  // Fluxo continuo do PC para o aparelho: corpo cru (sem tamanho) ate a chamada acabar.
  if (req.method === 'GET' && url === '/voz/aparelho/fluxo-receber') {
    res.useChunkedEncodingByDefault = false;
    res.writeHead(200, { 'Content-Type': 'application/octet-stream', 'Connection': 'close', 'Cache-Control': 'no-store' });
    let pendente;
    while ((pendente = pop(toDevice, 4096))) res.write(pendente);
    fluxosDescarga.add(res);
    res.on('close', () => fluxosDescarga.delete(res));
    return true;
  }
  if (req.method === 'GET' && url === '/voz/telemovel/receber') {
    sendBinary(res, pop(toPhone, 4096));
    return true;
  }
  if (req.method === 'GET' && url === '/voz/estado') {
    sendJson(res, {
      sinal: sinalAtual().estado,
      motivo: sinalAtual().motivo,
      aparelhoParaTelemovel: toPhone.bytes,
      telemovelParaAparelho: toDevice.bytes,
    });
    return true;
  }
  if (req.method === 'GET' && url === '/voz') {
    // Pagina do PC: public/voz.html (ecra igual ao do Cardputer ADV).
    const fs = require('fs');
    const path = require('path');
    res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8', 'Cache-Control': 'no-store' });
    res.end(fs.readFileSync(path.join(__dirname, 'public', 'voz.html')));
    return true;
  }
  return false;
}

module.exports = { handleVoz };
