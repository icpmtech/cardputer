'use strict';

const http = require('node:http');
const crypto = require('node:crypto');

const MAX_BYTES = 160044;
const PAGE = `<!doctype html>
<html lang="pt"><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>Audio Lab</title>
<h1>Audio Lab</h1>
<p>Introduza a chave mostrada no servidor. As gravacoes ficam apenas na memoria do servidor.</p>
<label>Chave <input id="key" type="password" autocomplete="off"></label>
<button id="load">Ouvir ultima gravacao</button>
<p id="status"></p><audio id="audio" controls></audio>
<script>
let previous;
document.querySelector('#load').onclick = async () => {
  const status = document.querySelector('#status');
  try {
    const response = await fetch('/audio', {
      headers: { Authorization: 'Bearer ' + document.querySelector('#key').value },
      cache: 'no-store'
    });
    if (!response.ok) throw new Error('Servidor respondeu ' + response.status);
    const audio = document.querySelector('#audio');
    const url = URL.createObjectURL(await response.blob());
    if (previous) URL.revokeObjectURL(previous);
    previous = url;
    audio.src = url;
    status.textContent = 'Gravacao recebida. Prima play.';
  } catch (error) {
    status.textContent = 'Nao foi possivel obter audio: ' + error.message;
  }
};
</script></html>`;

function isWav(buffer) {
  if (buffer.length < 44 || buffer.length > MAX_BYTES) return false;
  if (buffer.toString('ascii', 0, 4) !== 'RIFF' ||
      buffer.toString('ascii', 8, 16) !== 'WAVEfmt ' ||
      buffer.toString('ascii', 36, 40) !== 'data') return false;
  const rate = buffer.readUInt32LE(24);
  const samples = rate * 5;
  return buffer.readUInt32LE(4) === buffer.length - 8 &&
    buffer.readUInt32LE(16) === 16 &&
    buffer.readUInt16LE(20) === 1 &&
    buffer.readUInt16LE(22) === 1 &&
    buffer.readUInt16LE(22) === 1 &&
    rate >= 8000 && rate <= 16000 &&
    buffer.readUInt16LE(34) === 16 &&
    buffer.readUInt16LE(32) === 2 &&
    buffer.readUInt32LE(28) === rate * 2 &&
    buffer.readUInt32LE(40) === samples * 2 &&
    buffer.length === 44 + samples * 2;
}

function createServer(token) {
  if (typeof token !== 'string' || !/^[0-9a-f]{32}$/.test(token))
    throw new Error('Chave invalida.');
  let latest = null;
  return http.createServer((req, res) => {
    res.setHeader('Cache-Control', 'no-store');
    res.setHeader('X-Content-Type-Options', 'nosniff');
    if (req.method === 'GET' && req.url === '/') {
      res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8' });
      res.end(PAGE);
      return;
    }
    if (req.url !== '/audio' || (req.method !== 'GET' && req.method !== 'POST')) {
      res.writeHead(404).end('Nao encontrado.');
      return;
    }
    if (req.headers.authorization !== 'Bearer ' + token) {
      res.writeHead(401).end('Chave incorreta.');
      return;
    }
    if (req.method === 'GET') {
      if (!latest) return void res.writeHead(404).end('Sem gravacoes.');
      res.writeHead(200, { 'Content-Type': 'audio/wav', 'Content-Length': latest.length });
      res.end(latest);
      return;
    }
    const chunks = [];
    let length = 0;
    let tooLarge = false;
    req.on('data', chunk => {
      length += chunk.length;
      if (length > MAX_BYTES) {
        tooLarge = true;
        chunks.length = 0;
      } else if (!tooLarge) {
        chunks.push(chunk);
      }
    });
    req.on('end', () => {
      if (tooLarge) return void res.writeHead(413).end('Audio demasiado grande.');
      const buffer = Buffer.concat(chunks, length);
      if (!isWav(buffer)) return void res.writeHead(400).end('WAV invalido ou nao tem 5 segundos.');
      latest = buffer;
      res.writeHead(201).end('Recebido.');
    });
  });
}

if (require.main === module) {
  const token = crypto.randomBytes(16).toString('hex');
  const port = Number(process.env.AUDIO_LAB_PORT || 4182);
  const server = createServer(token);
  server.on('error', error => {
    console.error('Audio Lab: ' + error.message);
    process.exitCode = 1;
  });
  server.listen(port, '0.0.0.0', () => {
    console.log('Audio Lab HTTP na rede local, porta ' + port);
    console.log('Chave: ' + token);
    console.log('HTTP nao e cifrado. Use apenas numa rede local de confianca.');
  });
}

module.exports = { createServer };
