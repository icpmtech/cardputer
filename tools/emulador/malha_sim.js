// Simulador da malha de voz (Meshtastic / Cap LoRa-1262): modelo sem hardware.
//
// Modela:
//   - tempo no ar de cada pacote (formula do SX1262, AN1200.13 da Semtech);
//   - duty cycle por no (depois de emitir T ms, espera T / duty antes de emitir de novo);
//   - perda aleatoria por salto;
//   - empacotamento de voz: cabecalho 4 bytes + frames Codec2 de 6 bytes (1200 bit/s, 40 ms).
//
// Uso:  node malha_sim.js --duty 0.01 --hops 2 --loss 0.05 --seconds 20 --preset shortturbo
// Saida: JSON com latencia, frames perdidos e duty cycle usado.

const PRESETS = {
  // Meshtastic ShortTurbo: SF7, BW500, CR 4/5
  shortturbo: { sf: 7, bw: 500000, cr: 1 },
  // Meshtastic LongFast: SF11, BW250, CR 4/5 (padrao, lento)
  longfast: { sf: 11, bw: 250000, cr: 1 },
};

const MAX_PAYLOAD = 233;     // bytes de dados por pacote Meshtastic (aprox.)
const HEADER = 4;            // seq (2), numero de frames (1), flags (1)
const FRAME_BYTES = 6;       // Codec2 1200 bit/s
const FRAME_MS = 40;         // Codec2 1200 bit/s
const FRAMES_PER_PACKET = Math.floor((MAX_PAYLOAD - HEADER) / FRAME_BYTES); // 38

// Tempo no ar (ms) de um pacote LoRa, formula da Semtech (AN1200.13).
function airtimeMs(payloadBytes, { sf, bw, cr }) {
  const tsym = (2 ** sf) / bw * 1000;               // ms
  const de = tsym > 16 ? 1 : 0;                     // otimizacao de baixa taxa
  const preamble = (8 + 4.25) * tsym;
  const ih = 0;                                     // cabecalho explicito
  const crc = 1;
  const num = 8 * payloadBytes - 4 * sf + 28 + 16 * crc - 20 * ih;
  const den = 4 * (sf - 2 * de);
  const payloadSymbols = 8 + Math.max(Math.ceil(num / den) * (cr + 4), 0);
  return preamble + payloadSymbols * tsym;
}

// Gerador deterministico (para repetir cenarios).
function rng(seed) {
  let s = seed >>> 0;
  return () => {
    s = (s * 1664525 + 1013904223) >>> 0;
    return s / 4294967296;
  };
}

// Simula a transmissao de `segundos` de voz por `hops` saltos (cada salto e um no).
function simular(opcoes) {
  const preset = PRESETS[opcoes.preset] || PRESETS.shortturbo;
  const duty = opcoes.duty;               // 0.01 ou 0.10
  const hops = opcoes.hops;
  const loss = opcoes.loss;
  const segundos = opcoes.segundos;
  const rand = rng(opcoes.seed || 1);

  const framesTotal = Math.floor((segundos * 1000) / FRAME_MS);
  const pacotes = [];
  for (let i = 0; i < framesTotal; i += FRAMES_PER_PACKET) {
    pacotes.push({ seq: pacotes.length, frames: Math.min(FRAMES_PER_PACKET, framesTotal - i) });
  }

  // Cada pacote chega ao fim da cadeia? (perda independente por salto)
  // Latencia: o pacote so esta disponivel depois de os frames serem gravados (FRAMES x 40 ms).
  // Cada salto e um no com o seu proprio duty cycle: livreEm[h] e quando o no h volta a poder emitir.
  const livreEm = new Array(hops).fill(0);
  let dutyUsado = 0;
  let ultimo = 0;
  const resultados = [];
  for (const p of pacotes) {
    const bytes = HEADER + p.frames * FRAME_BYTES;
    const toa = airtimeMs(bytes, preset);
    const gravado = (p.seq * FRAMES_PER_PACKET + p.frames) * FRAME_MS;  // quando o ultimo frame existe
    let t = gravado;
    let entregue = true;
    for (let h = 0; h < hops; h++) {
      const inicio = Math.max(t, livreEm[h]);           // espera pelo duty cycle do no h
      const fim = inicio + toa;
      // Depois de emitir toa, o no fica calado ate toa/duty (duty = fracao do tempo no ar).
      livreEm[h] = inicio + toa / duty;
      dutyUsado += toa;
      t = fim;
      if (rand() < loss) { entregue = false; break; }
    }
    resultados.push({ seq: p.seq, frames: p.frames, entregue, latenciaMs: entregue ? t - gravado : null });
    ultimo = Math.max(ultimo, t);
  }

  const entregues = resultados.filter((r) => r.entregue);
  const framesPerdidos = resultados.filter((r) => !r.entregue).reduce((n, r) => n + r.frames, 0);
  const lat = entregues.map((r) => r.latenciaMs);
  const tempoTotal = ultimo || 1;
  return {
    preset: opcoes.preset || 'shortturbo',
    duty,
    hops,
    loss,
    segundosAudio: segundos,
    bytesPorPacote: HEADER + FRAMES_PER_PACKET * FRAME_BYTES,
    framesPorPacote: FRAMES_PER_PACKET,
    airtimePacoteMs: Math.round(airtimeMs(HEADER + FRAMES_PER_PACKET * FRAME_BYTES, preset)),
    pacotes: pacotes.length,
    pacotesEntregues: entregues.length,
    framesPerdidos,
    framesPerdidosPct: Math.round((framesPerdidos / framesTotal) * 1000) / 10,
    latenciaMediaMs: lat.length ? Math.round(lat.reduce((a, b) => a + b, 0) / lat.length) : null,
    latenciaMaxMs: lat.length ? Math.round(Math.max(...lat)) : null,
    dutyUsadoPct: Math.round((dutyUsado / (tempoTotal * hops)) * 1000) / 10,
  };
}

function lerArgs(argv) {
  const o = { preset: 'shortturbo', duty: 0.01, hops: 1, loss: 0.05, segundos: 20, seed: 1 };
  for (let i = 0; i < argv.length; i += 2) {
    const k = argv[i].replace(/^--/, '');
    const v = argv[i + 1];
    if (k === 'preset') o.preset = v;
    else if (k === 'duty') o.duty = Number(v);
    else if (k === 'hops') o.hops = Number(v);
    else if (k === 'loss') o.loss = Number(v);
    else if (k === 'seconds') o.segundos = Number(v);
    else if (k === 'seed') o.seed = Number(v);
  }
  return o;
}

module.exports = { simular, airtimeMs, FRAMES_PER_PACKET, PRESETS };

if (require.main === module) {
  console.log(JSON.stringify(simular(lerArgs(process.argv.slice(2))), null, 2));
}
