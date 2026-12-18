// Cores RGB565 do firmware (CardputerOS/Ui.h) convertidas para CSS.
function c565(v) {
  const r = ((v >> 11) & 31) * 255 / 31, g = ((v >> 5) & 63) * 255 / 63, b = (v & 31) * 255 / 31;
  return `rgb(${Math.round(r)},${Math.round(g)},${Math.round(b)})`;
}
const COR = {
  fundo: c565(0x0863), superficie: c565(0x1947), acento: c565(0x3C1E), texto: c565(0xFFFF),
  sub: c565(0xCE79), positivo: c565(0x3E4B), negativo: c565(0xE2CB), barra: c565(0x10A3),
  verdeBotao: c565(0x07E0), vermelhoBotao: c565(0xF800),
};
// Lista de contactos e regras iguais a app Voz do aparelho (CardputerOS/Voice.cpp).
// No aparelho a lista fica no microSD; aqui fica so em memoria da pagina.
const MAX_CONTACTOS = 8;
const contatos = [{ nome: 'Ana', id: 'ANA-01' }, { nome: 'Bruno', id: 'BRU-02' }];
let sel = 0;
let vista = 'contactos';   // 'contactos' | 'chamada' (como View::Contacts / View::Call)
let transporte = 'Wi-Fi';
const contactoAtual = () => contatos[sel] || { nome: '', id: '' };

const tela = document.getElementById('tela');
const ctx = tela.getContext('2d');

function desenharFrame(titulo, rodape) {
  ctx.fillStyle = COR.fundo; ctx.fillRect(0, 0, 240, 135);
  ctx.fillStyle = COR.superficie; ctx.fillRect(0, 0, 240, 16);
  ctx.fillStyle = COR.acento; ctx.fillRect(0, 16, 240, 2);
  ctx.fillStyle = COR.texto; ctx.font = '8px "Courier New", monospace'; ctx.textBaseline = 'top';
  ctx.fillText(titulo, 3, 4);
  ctx.fillStyle = COR.barra; ctx.fillRect(4, 117, 232, 14);
  ctx.fillStyle = COR.sub; ctx.font = '7px "Courier New", monospace';
  ctx.fillText(rodape, 8, 120);
}
function texto(x, y, s, cor, tamanho) {
  ctx.fillStyle = cor || COR.texto;
  ctx.font = `${tamanho || 8}px "Courier New", monospace`;
  ctx.textBaseline = 'top'; ctx.fillText(s, x, y);
}
function botaoChamada(x, y, desligar) {
  ctx.fillStyle = desligar ? COR.vermelhoBotao : COR.verdeBotao;
  ctx.beginPath(); ctx.arc(x, y, 14, 0, Math.PI * 2); ctx.fill();
  ctx.fillStyle = '#fff';
  ctx.fillRect(x - 6, y - 1, 12, 3);  // simbolo simples do telefone
}

// Ecra de contactos (View::Contacts do firmware).
function desenharContactos() {
  desenharFrame('VOZ | CONTACTOS', 'setas escolher  ENTER ligar  N novo  X apagar');
  contatos.forEach((c, i) => {
    const y = 24 + i * 14;
    ctx.fillStyle = i === sel ? c565(0xFFE0) : c565(0x7BEF);
    ctx.fillRect(4, y, 8, 8);
    texto(24, y, `${c.nome.padEnd(8)} ${c.id}`, i === sel ? COR.texto : COR.sub, 8);
  });
  if (contatos.length === 0) texto(24, 24, 'Sem contactos (N novo)', COR.sub, 8);
  texto(4, 100, `Transporte: ${transporte}  (T muda)`, COR.sub, 7);
}

// Desenha o ecra da app Voz conforme o estado da chamada.
function desenharEcra(sinal) {
  if (sinal === 'livre') {
    desenharFrame('VOZ | CHAMADA', 'ENTER ligar  BACKSPACE contactos');
    texto(4, 24, contactoAtual().nome, COR.texto, 10);
    texto(4, 40, contactoAtual().id, COR.sub, 8);
    botaoChamada(34, 74, false);
    texto(56, 66, 'Pronto para ligar', COR.texto, 8);
    texto(56, 82, 'Transporte: Wi-Fi', COR.sub, 8);
    texto(56, 98, 'verde: ligar', COR.sub, 8);
  } else if (sinal === 'aparelho_liga_pc') {
    // O aparelho chama o PC: o PC toca e espera "atender".
    desenharFrame('VOZ | CHAMADA', 'ENTER atender  BACKSPACE recusar');
    texto(4, 24, contactoAtual().nome, COR.texto, 10);
    texto(4, 40, contactoAtual().id, COR.sub, 8);
    botaoChamada(34, 74, false);
    texto(56, 66, 'Chamada do aparelho!', COR.positivo, 8);
    texto(56, 82, 'Transporte: Wi-Fi', COR.sub, 8);
    texto(56, 98, 'verde: atender', COR.sub, 8);
  } else if (sinal === 'pc_liga_aparelho') {
    // O PC chama o aparelho: a aguardar que o aparelho atenda.
    desenharFrame('VOZ | CHAMADA', 'ENTER desligar  BACKSPACE contactos');
    texto(4, 24, contactoAtual().nome, COR.texto, 10);
    texto(4, 40, contactoAtual().id, COR.sub, 8);
    botaoChamada(34, 74, true);
    texto(56, 66, 'A chamar...', COR.texto, 8);
    texto(56, 82, 'Transporte: Wi-Fi', COR.sub, 8);
    texto(56, 98, 'vermelho: desligar', COR.sub, 8);
  } else {  // ativa
    desenharFrame('VOZ | CHAMADA', 'ENTER desligar  BACKSPACE contactos');
    texto(4, 24, contactoAtual().nome, COR.texto, 10);
    texto(4, 40, contactoAtual().id, COR.sub, 8);
    botaoChamada(34, 74, true);
    texto(56, 66, 'Em chamada', COR.positivo, 8);
    texto(56, 82, 'Transporte: Wi-Fi', COR.sub, 8);
    texto(56, 98, 'vermelho: desligar', COR.sub, 8);
  }
}

// ---------- audio (mesmo fluxo de antes) ----------
const msg = document.getElementById('msg');
const RATE = 8000;
let ctxAudio = null, stream = null, proc = null, running = false, nextTime = 0;
let sinal = 'livre';

function toPcm(float32) {
  const out = new Int16Array(float32.length);
  for (let i = 0; i < float32.length; i++) {
    const s = Math.max(-1, Math.min(1, float32[i]));
    out[i] = s < 0 ? s * 0x8000 : s * 0x7fff;
  }
  return new Uint8Array(out.buffer);
}
function tocar(bytes) {
  if (!ctxAudio) return;
  const samples = new Int16Array(bytes.buffer, bytes.byteOffset, bytes.length >> 1);
  const buf = ctxAudio.createBuffer(1, samples.length, RATE);
  const data = buf.getChannelData(0);
  for (let i = 0; i < samples.length; i++) data[i] = samples[i] / 32768;
  const src = ctxAudio.createBufferSource();
  src.buffer = buf; src.connect(ctxAudio.destination);
  const quando = Math.max(ctxAudio.currentTime + 0.05, nextTime);
  src.start(quando); nextTime = quando + buf.duration;
}
async function bombear() {
  while (running) {
    try {
      const r = await fetch('/voz/telemovel/receber', { cache: 'no-store' });
      if (r.status === 200) tocar(new Uint8Array(await r.arrayBuffer()));
    } catch (e) { /* rede a oscilar */ }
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
  try { stream = await navigator.mediaDevices.getUserMedia({ audio: true }); }
  catch (e) { msg.textContent = 'Microfone negado ou indisponivel.'; return; }
  ctxAudio = new AudioContext({ sampleRate: RATE });
  const origem = ctxAudio.createMediaStreamSource(stream);
  proc = ctxAudio.createScriptProcessor(1024, 1, 1);
  let pendentes = [];
  proc.onaudioprocess = (e) => {
    if (!running) return;
    pendentes.push(toPcm(e.inputBuffer.getChannelData(0)));
    if (pendentes.length >= 2) {
      const total = pendentes.reduce((n, p) => n + p.length, 0);
      const bloco = new Uint8Array(total);
      let off = 0;
      for (const p of pendentes) { bloco.set(p, off); off += p.length; }
      pendentes = [];
      fetch('/voz/telemovel/enviar', { method: 'POST', body: bloco }).catch(() => {});
    }
  };
  origem.connect(proc); proc.connect(ctxAudio.destination);
  running = true; nextTime = 0;
  bombear();
}
function pararAudio() {
  running = false;
  if (stream) stream.getTracks().forEach((t) => t.stop());
  if (proc) proc.disconnect();
  if (ctxAudio) ctxAudio.close();
  stream = null; proc = null; ctxAudio = null;
}

// ---------- estado e botoes ----------
const TEXTOS = {
  livre: 'Sem chamada',
  pc_liga_aparelho: 'A tocar no aparelho...',
  aparelho_liga_pc: 'O aparelho esta a chamar',
  ativa: 'Em chamada',
};
function desenhar(estado) {
  if (vista === 'contactos') desenharContactos(); else desenharEcra(estado);
  const chamada = vista === 'chamada';
  document.getElementById('estado').textContent = chamada ? (TEXTOS[estado] || estado) : 'Contactos: escolhe com as setas';
  document.getElementById('ligar').hidden = !(chamada && estado === 'livre');
  document.getElementById('atender').hidden = !(chamada && estado === 'aparelho_liga_pc');
  document.getElementById('desligar').hidden = !(chamada && estado !== 'livre');
}
async function atualizar() {
  try {
    const r = await fetch('/voz/estado', { cache: 'no-store' });
    const e = await r.json();
    if (e.sinal !== sinal) {
      sinal = e.sinal;
      // Chamada que chega (do aparelho) muda para o ecra de chamada, como no firmware.
      if (sinal !== 'livre') vista = 'chamada';
      desenhar(sinal);
      if (sinal === 'ativa') { msg.textContent = ''; iniciarAudio(); }
      else if (running) { pararAudio(); msg.textContent = 'Chamada terminada.'; }
    }
  } catch (err) { /* servidor a oscilar */ }
}
async function ligarContacto() {
  if (transporte !== 'Wi-Fi') { msg.textContent = 'LoRa nao simulado: usa Wi-Fi.'; return; }
  vista = 'chamada';
  msg.textContent = 'A ligar ao aparelho...';
  const e = await post('/voz/pc/ligar');
  sinal = e.estado; desenhar(sinal);
}
async function atender() {
  const e = await post('/voz/pc/atender');
  sinal = e.estado; desenhar(sinal);
  if (sinal === 'ativa') iniciarAudio();
}
async function desligarChamada() {
  const e = await post('/voz/desligar');
  sinal = e.estado; desenhar(sinal);
  pararAudio();
  msg.textContent = 'Chamada terminada.';
}
function novoContacto() {
  if (contatos.length >= MAX_CONTACTOS) return;
  const nome = (window.prompt('Nome do contacto:') || '').trim().slice(0, 15);
  if (!nome) return;
  const tres = nome.slice(0, 3).toUpperCase();
  contatos.push({ nome, id: `${tres}-${String(contatos.length + 1).padStart(2, '0')}` });
  sel = contatos.length - 1;
}
function apagarContacto() {
  if (contatos.length === 0) return;
  contatos.splice(sel, 1);
  if (sel >= contatos.length && sel > 0) sel--;
}
document.getElementById('ligar').onclick = ligarContacto;
document.getElementById('atender').onclick = atender;
document.getElementById('desligar').onclick = desligarChamada;

// Teclas como no Cardputer: setas (; . , /) ou 1/2 para escolher, ENTER, BACKSPACE, N, X, T.
document.addEventListener('keydown', (ev) => {
  if (ev.target && ev.target.tagName === 'INPUT') return;
  const k = ev.key;
  const cima = k === 'ArrowUp' || k === ';' || k === '1';
  const baixo = k === 'ArrowDown' || k === '.' || k === '2';
  if (vista === 'contactos') {
    if (cima && sel > 0) sel--;
    else if (baixo && sel + 1 < contatos.length) sel++;
    else if (k === 'Enter' && contatos.length > 0) ligarContacto();
    else if (k === 'n' || k === 'N') novoContacto();
    else if (k === 'x' || k === 'X') apagarContacto();
    else if (k === 't' || k === 'T') transporte = transporte === 'Wi-Fi' ? 'LoRa' : 'Wi-Fi';
    else return;
    ev.preventDefault();
    desenhar(sinal);
    return;
  }
  if (k === 'Enter') {
    ev.preventDefault();
    if (sinal === 'livre') ligarContacto();
    else if (sinal === 'aparelho_liga_pc') atender();
    else desligarChamada();
  } else if (k === 'Backspace') {
    ev.preventDefault();
    if (sinal !== 'livre') desligarChamada();
    vista = 'contactos';
    desenhar(sinal);
  }
});

desenhar(sinal);
setInterval(atualizar, 700);
atualizar();
