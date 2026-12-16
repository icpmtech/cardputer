// Frontend do emulador: desenha no <canvas> os comandos de desenho
// devolvidos pelo backend (tools/emulador/server.js, que pilota o binario
// real tests/host/emulator_server.cpp) e envia teclas, tanto do teclado
// fisico como dos botoes na pagina.
(function () {
  const canvas = document.getElementById('screen');
  const ctx = canvas.getContext('2d');
  const bigCanvas = document.getElementById('bigScreenCanvas');
  const bigCtx = bigCanvas.getContext('2d');
  const screenNameEl = document.getElementById('screenName');
  const wifiBadge = document.getElementById('wifiBadge');
  const bigScreenNameEl = document.getElementById('bigScreenName');
  const bigScreenWifiBadge = document.getElementById('bigScreenWifiBadge');
  const logEl = document.getElementById('log');
  const deviceWrap = document.getElementById('deviceWrap');
  const bigScreenOverlay = document.getElementById('bigScreenOverlay');

  const SCALE = canvas.width / 240; // canvas interno em multiplo exato de 240x135
  let lastState = null;
  // Fonte do ecra principal (imagem do aparelho e ecra grande): o
  // emulador ou o espelho do Cardputer real ligado por USB.
  let source = 'emulator';
  let deviceHeartbeat = null;

  function rgb565(value) {
    value &= 0xffff;
    const r5 = (value >> 11) & 0x1f;
    const g6 = (value >> 5) & 0x3f;
    const b5 = value & 0x1f;
    return [Math.round((r5 * 255) / 31), Math.round((g6 * 255) / 63), Math.round((b5 * 255) / 31)];
  }
  function cssColor(value) {
    const [r, g, b] = rgb565(value);
    return 'rgb(' + r + ',' + g + ',' + b + ')';
  }

  // Desenha o mesmo estado num contexto 2D qualquer (usado tanto para o
  // ecra pequeno, encaixado na imagem do aparelho, como para o ecra
  // grande/ecra inteiro): a logica de desenho e identica, so muda o alvo.
  function paint(targetCtx, scale, state) {
    const charW = 6 * scale;
    const charH = 8 * scale;
    const width = targetCtx.canvas.width;
    const height = targetCtx.canvas.height;
    targetCtx.clearRect(0, 0, width, height);
    for (const op of state.ops) {
      if (op.kind === 'fillScreen') {
        targetCtx.fillStyle = cssColor(op.color);
        targetCtx.fillRect(0, 0, width, height);
      } else if (op.kind === 'rect') {
        targetCtx.fillStyle = cssColor(op.color);
        targetCtx.fillRect(op.x * scale, op.y * scale, op.w * scale, op.h * scale);
      } else if (op.kind === 'outline') {
        // drawRect: so o contorno de 1 px, como no ecra do aparelho.
        targetCtx.strokeStyle = cssColor(op.color);
        targetCtx.lineWidth = scale;
        targetCtx.strokeRect((op.x + 0.5) * scale, (op.y + 0.5) * scale, (op.w - 1) * scale, (op.h - 1) * scale);
      } else if (op.kind === 'roundRect') {
        targetCtx.fillStyle = cssColor(op.color);
        const x = op.x * scale, y = op.y * scale, w = op.w * scale, h = op.h * scale;
        const r = Math.max(1, op.radius * scale);
        targetCtx.beginPath();
        targetCtx.moveTo(x + r, y);
        targetCtx.arcTo(x + w, y, x + w, y + h, r);
        targetCtx.arcTo(x + w, y + h, x, y + h, r);
        targetCtx.arcTo(x, y + h, x, y, r);
        targetCtx.arcTo(x, y, x + w, y, r);
        targetCtx.closePath();
        targetCtx.fill();
      } else if (op.kind === 'circle') {
        targetCtx.strokeStyle = cssColor(op.color);
        targetCtx.lineWidth = Math.max(1, scale / 2);
        targetCtx.beginPath();
        targetCtx.arc(op.x * scale, op.y * scale, op.radius * scale, 0, Math.PI * 2);
        targetCtx.stroke();
      } else if (op.kind === 'line') {
        targetCtx.strokeStyle = cssColor(op.color);
        targetCtx.lineWidth = Math.max(1, scale / 2);
        targetCtx.beginPath();
        targetCtx.moveTo(op.x * scale, op.y * scale);
        targetCtx.lineTo(op.x2 * scale, op.y2 * scale);
        targetCtx.stroke();
      } else if (op.kind === 'text') {
        const size = Math.max(1, op.size || 1);
        const w = op.text.length * charW * size;
        const h = charH * size;
        targetCtx.fillStyle = cssColor(op.bg);
        targetCtx.fillRect(op.x * scale, op.y * scale, w, h);
        targetCtx.fillStyle = cssColor(op.color);
        targetCtx.font = 'bold ' + (charH * size * 0.95) + 'px monospace';
        targetCtx.textBaseline = 'top';
        // Grelha fixa de 6x8 px por caracter, como a fonte do aparelho.
        const step = charW * size;
        const glyph = targetCtx.measureText('M').width || step;
        const stretch = (step * 0.9) / glyph;
        targetCtx.save();
        targetCtx.translate(op.x * scale, op.y * scale);
        targetCtx.scale(stretch, 1);
        for (let i = 0; i < op.text.length; i++) {
          targetCtx.fillText(op.text[i], (i * step) / stretch, 0);
        }
        targetCtx.restore();
      }
    }
  }

  function render(state) {
    lastState = state;
    if (state.variant) syncVariant(state);
    if (source !== 'emulator') return;
    paint(ctx, SCALE, state);
    paint(bigCtx, bigCanvas.width / 240, state);
    screenNameEl.textContent = state.screen;
    bigScreenNameEl.textContent = state.screen;
    const wifiText = 'Wi-Fi: ' + (state.wifi ? 'ligado' : 'desligado');
    const wifiClass = 'badge ' + (state.wifi ? 'on' : 'off');
    wifiBadge.textContent = wifiText;
    wifiBadge.className = wifiClass;
    bigScreenWifiBadge.textContent = wifiText;
    bigScreenWifiBadge.className = wifiClass;
  }

  function log(message) {
    const time = new Date().toLocaleTimeString();
    logEl.textContent = '[' + time + '] ' + message + '\n' + logEl.textContent;
  }

  // Fila client-side: se o utilizador escrever depressa (ou um script de
  // teste disparar varios cliques seguidos), cada acao so e enviada depois
  // da resposta da anterior chegar, em vez de ser descartada em silencio
  // enquanto um pedido ainda esta em curso (o que perdia teclas).
  let actionQueue = Promise.resolve();
  function sendAction(body, label) {
    const run = async () => {
      try {
        const response = await fetch('/action', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify(body),
        });
        const state = await response.json();
        if (state.error) {
          log('Erro: ' + state.error);
          return;
        }
        render(state);
        if (label) log(label + ' -> ' + state.screen);
      } catch (error) {
        log('Falha de comunicacao: ' + error);
      }
    };
    const result = actionQueue.then(run, run);
    actionQueue = result;
    return result;
  }

  const keysBothCheck = document.getElementById('keysBothCheck');
  const toEmulator = () => source === 'emulator' || keysBothCheck.checked;
  const toDevice = () => source === 'device' || keysBothCheck.checked;
  function sendKey(char) {
    if (toEmulator()) sendAction({ type: 'key', value: char }, 'tecla "' + char + '"');
    if (toDevice()) deviceSend({ type: 'key', value: char });
  }
  function sendSpecial(name) {
    if (toEmulator()) sendAction({ type: 'special', value: name }, name);
    // O aparelho nao recebe modificadores soltos: Fn+Backspace vai como FN_DEL.
    if (toDevice()) deviceSend({ type: 'special', value: name === 'DEL' && modState.fn ? 'FN_DEL' : name });
  }
  function sendTick(ms) { sendAction({ type: 'tick', value: ms }, '+' + ms + 'ms'); }
  function sendMod(name, on) { sendAction({ type: 'mod', name, on }, (on ? '+' : '-') + name); }

  // Disposicao do teclado do Cardputer ADV, tal como em
  // TCA8418/Keyboard.h da biblioteca oficial M5Cardputer: 4 filas de 14
  // teclas. Fila 4: Ctrl, Opt, Alt, z..m, , . / e Espaco no fim.
  // As teclas com setas enviam direcoes diretamente.
  const modState = { ctrl: false, opt: false, shift: false, alt: false, fn: false };

  // Cada tecla: 'key' (sem Shift), 'shifted' (com Shift, legenda de cima)
  // e 'hint' (seta impressa no aparelho).
  const L = (c) => ({ key: c, shifted: c.toUpperCase() });
  const P = (key, shifted, hint) => ({ key, shifted, hint });
  const HINT_ARROWS = { '▲': 'UP', '◀': 'LEFT', '▼': 'DOWN', '▶': 'RIGHT' };
  const KEY_ROWS = [
    [
      P('`', '~'), P('1', '!'), P('2', '@'), P('3', '#'), P('4', '$'),
      P('5', '%'), P('6', '^'), P('7', '&'), P('8', '*'), P('9', '('),
      P('0', ')'), P('-', '_'), P('=', '+'),
      { special: 'DEL', label: '⌫', color: 'orange', weight: 1.3 },
    ],
    [
      { special: 'TAB', label: 'Tab', weight: 1.3 },
      L('q'), L('w'), L('e'), L('r'), L('t'), L('y'), L('u'), L('i'), L('o'), L('p'),
      P('[', '{'), P(']', '}'), P('\\', '|'),
    ],
    [
      { mod: 'fn', label: 'Fn', color: 'orange', weight: 1.3 },
      { mod: 'shift', label: 'Aa', color: 'blue', weight: 1.3 },
      L('a'), L('s'), L('d'), L('f'), L('g'), L('h'), L('j'), L('k'), L('l'),
      P(';', ':', '▲'), P("'", '"'),
      { special: 'ENTER', label: '⏎', color: 'orange', weight: 1.3 },
    ],
    [
      { mod: 'ctrl', label: 'Ctrl', weight: 1.3 },
      { mod: 'opt', label: 'Opt', color: 'teal', weight: 1.3 },
      { mod: 'alt', label: 'Alt', weight: 1.3 },
      L('z'), L('x'), L('c'), L('v'), L('b'), L('n'), L('m'),
      P(',', '<', '◀'), P('.', '>', '▼'), P('/', '?', '▶'),
      { key: ' ', label: 'Espaco', weight: 4 },
    ],
  ];

  // Modificadores do teclado no ecra sao "uma vez": ao premir a tecla
  // seguinte, soltam-se sozinhos, para Fn/Aa nao ficarem ligados sem se ver.
  function releaseModifiers() {
    for (const name of Object.keys(modState)) {
      if (!modState[name]) continue;
      modState[name] = false;
      document.querySelectorAll('.kb-key-toggle').forEach((el) => {
        if (el.dataset.mod === name) el.classList.remove('kb-key-active');
      });
      sendMod(name, false);
    }
  }

  function keyboardCellElement(cell) {
    const descriptor =
      typeof cell === 'string' ? { key: cell, label: cell.toUpperCase() } : cell;
    const button = document.createElement('button');
    button.className = 'kb-key';
    if (descriptor.color) button.classList.add('kb-key-' + descriptor.color);
    button.style.flexGrow = String(descriptor.weight || 1);
    if (descriptor.shifted) {
      // Legendas do aparelho: Shift por cima, carácter normal em baixo, seta no canto.
      const top = document.createElement('span');
      top.className = 'kb-legend-shift';
      top.textContent = descriptor.shifted;
      button.appendChild(top);
      const main = document.createElement('span');
      main.className = 'kb-legend-main';
      main.textContent = descriptor.key;
      button.appendChild(main);
      if (descriptor.hint) {
        const hint = document.createElement('span');
        hint.className = 'kb-legend-hint';
        hint.textContent = descriptor.hint;
        button.appendChild(hint);
      }
    } else {
      button.textContent = descriptor.label || descriptor.key;
    }
    button.setAttribute('aria-label', descriptor.label || descriptor.key);
    if (descriptor.mod) {
      button.classList.add('kb-key-toggle');
      button.dataset.mod = descriptor.mod;
      button.addEventListener('click', () => {
        modState[descriptor.mod] = !modState[descriptor.mod];
        button.classList.toggle('kb-key-active', modState[descriptor.mod]);
        sendMod(descriptor.mod, modState[descriptor.mod]);
        deviceWrap.focus();
      });
    } else {
      button.addEventListener('click', () => {
        button.classList.add('kb-key-pressed');
        setTimeout(() => button.classList.remove('kb-key-pressed'), 120);
        // A legenda de seta (▲◀▼▶) envia a seta diretamente.
        const arrow = descriptor.hint && HINT_ARROWS[descriptor.hint];
        if (descriptor.special) {
          sendSpecial(descriptor.special);
        } else if (arrow) {
          sendSpecial(arrow);
        } else {
          // Com Aa (Shift) ativo, envia o carácter com Shift, tal como o firmware real.
          const shifted = modState.shift && descriptor.shifted;
          sendKey(shifted ? descriptor.shifted : descriptor.key);
        }
        releaseModifiers();
        button.blur();
        deviceWrap.focus();
      });
    }
    return button;
  }

  function buildKeyboard() {
    const container = document.getElementById('keyboardOverlay');
    container.innerHTML = '';
    for (const row of KEY_ROWS) {
      const rowEl = document.createElement('div');
      rowEl.className = 'kb-row';
      for (const cell of row) rowEl.appendChild(keyboardCellElement(cell));
      container.appendChild(rowEl);
    }
  }
  buildKeyboard();

  // Teclado fisico: funciona com a pagina (ou o ecra grande) focada.
  // Setas mapeiam diretamente para as direcoes do firmware.
  function handleDeviceKeydown(event) {
    if (event.key === 'Escape') return; // deixa o Esc fechar o ecra grande
    event.preventDefault();
    if (event.key === 'Enter') { sendSpecial('ENTER'); return; }
    if (event.key === 'Backspace') { sendSpecial(event.ctrlKey || event.altKey ? 'FN_DEL' : 'DEL'); return; }
    if (event.key === 'Tab') { sendSpecial('TAB'); return; }
    if (event.key === 'ArrowUp') { sendSpecial('UP'); return; }
    if (event.key === 'ArrowDown') { sendSpecial('DOWN'); return; }
    if (event.key === 'ArrowLeft') { sendSpecial('LEFT'); return; }
    if (event.key === 'ArrowRight') { sendSpecial('RIGHT'); return; }
    if (event.key.length === 1) sendKey(event.key);
  }
  deviceWrap.addEventListener('keydown', handleDeviceKeydown);
  deviceWrap.addEventListener('click', () => deviceWrap.focus());
  bigScreenOverlay.addEventListener('keydown', handleDeviceKeydown);

  // Botoes de navegacao e atalhos.
  document.querySelectorAll('button[data-special]').forEach((button) => {
    button.addEventListener('click', () => sendSpecial(button.dataset.special));
  });
  document.querySelectorAll('button[data-key]').forEach((button) => {
    button.addEventListener('click', () => sendKey(button.dataset.key));
  });
  document.querySelectorAll('button[data-tick]').forEach((button) => {
    button.addEventListener('click', () => sendTick(Number(button.dataset.tick)));
  });
  document.getElementById('restartBtn').addEventListener('click', async () => {
    log('A reiniciar o emulador...');
    const response = await fetch('/restart', { method: 'POST' });
    const state = await response.json();
    render(state);
    log('Reiniciado -> ' + state.screen);
  });

  // Firmware simulado (lite / mesh) e skin do aparelho. O servidor reinicia
  // o motor com o binario da variante (POST /variant); a skin e so visual e
  // fica guardada no browser.
  const variantSelect = document.getElementById('variantSelect');
  const skinSelect = document.getElementById('skinSelect');
  const deviceFrame = document.querySelector('.device-frame');
  const meshQueueEl = document.getElementById('meshQueue');
  const capSelect = document.getElementById('capSelect');
  const SKINS = ['adv', 'graphite'];
  const CAPS = ['none', 'lora', 'cc1101'];
  const ccBand = document.querySelector('.cc1101-layer .cc-band');
  deviceFrame.dataset.antenna = '868';
  let currentVariant = null;

  function applySkin(skin) {
    if (!SKINS.includes(skin)) skin = 'adv';
    for (const name of SKINS) deviceFrame.classList.toggle('skin-' + name, name === skin);
    skinSelect.value = skin;
    try { localStorage.setItem('cardputer-skin', skin); } catch (e) { /* sem armazenamento */ }
  }
  // So um CAP de cada vez (mesmo conector, mesmo CS G5). So desenha; a
  // simulacao muda em chooseCap.
  function showCap(cap) {
    if (!CAPS.includes(cap)) cap = 'none';
    for (const name of CAPS) deviceFrame.classList.toggle('cap-' + name, name === cap);
    capSelect.value = cap;
  }
  // Encaixar um CAP: desenha-o e poe a simulacao igual ao aparelho real.
  function chooseCap(cap) {
    showCap(cap);
    sendAction({ type: 'cc1101', value: cap === 'cc1101' ? 'present' : 'missing' }, 'CAP: ' + cap);
    if (currentVariant === 'mesh') {
      sendAction({ type: 'mesh', value: cap === 'lora' ? 'ready' : 'nocap' }, 'CAP: ' + cap);
    }
  }
  function syncVariant(state) {
    // Skin Cap CC1101: a antena desenhada segue a tecla a da app Sub-GHz.
    if (state.subghzAntenna && String(state.subghzAntenna) !== deviceFrame.dataset.antenna) {
      deviceFrame.dataset.antenna = String(state.subghzAntenna);
    }
    if (ccBand) ccBand.textContent = state.cc1101 === false ? 'sem CAP' : 'ANT ' + deviceFrame.dataset.antenna;
    if (state.variant !== currentVariant) {
      currentVariant = state.variant;
      variantSelect.value = state.variant;
      document.querySelectorAll('[data-variant]').forEach((el) => {
        el.hidden = !el.dataset.variant.split(' ').includes(state.variant);
      });
      // O Mesh Kit traz o Cap LoRa; o Lite nao usa o LoRa.
      if (state.variant === 'mesh') showCap('lora');
      else showCap(state.cc1101 ? 'cc1101' : 'none');
    }
    if (state.variant === 'mesh') {
      meshQueueEl.textContent = state.meshQueued
        ? 'Fila de envio: ' + state.meshQueued + ' mensagem(ns); ultima: "' + state.meshLast + '"'
        : 'Fila de envio: vazia.';
    }
  }
  let savedSkin = 'adv';
  try { savedSkin = localStorage.getItem('cardputer-skin') || 'adv'; } catch (e) { /* idem */ }
  applySkin(savedSkin);
  showCap('none');
  skinSelect.addEventListener('change', () => applySkin(skinSelect.value));
  capSelect.addEventListener('change', () => chooseCap(capSelect.value));
  variantSelect.addEventListener('change', async () => {
    const name = variantSelect.value;
    log('A mudar o firmware simulado para ' + name + '...');
    const response = await fetch('/variant', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ name }),
    });
    const state = await response.json();
    if (state.error) {
      log('Erro: ' + state.error);
      variantSelect.value = currentVariant || 'lite';
      return;
    }
    currentVariant = null;
    render(state);
    log('Firmware ' + name + ' -> ' + state.screen);
  });
  document.querySelectorAll('button[data-mesh]').forEach((button) => {
    button.addEventListener('click', () => {
      // "Regiao + radio" e o Cap LoRa a responder; "Sem CAP" tira-o.
      if (button.dataset.mesh === 'ready') showCap('lora');
      else if (button.dataset.mesh === 'nocap' && capSelect.value === 'lora') showCap('none');
      sendAction({ type: 'mesh', value: button.dataset.mesh }, 'malha: ' + button.textContent);
    });
  });
  document.querySelectorAll('button[data-cc1101]').forEach((button) => {
    button.addEventListener('click', () => {
      // CAP presente encaixa o Cap CC1101 (e tira o LoRa); ausente tira-o.
      if (button.dataset.cc1101 === 'present') chooseCap('cc1101');
      else {
        if (capSelect.value === 'cc1101') showCap('none');
        sendAction({ type: 'cc1101', value: 'missing' }, 'Cap CC1101: ' + button.textContent);
      }
    });
  });

  // "Ecra grande": mostra so o ecra simulado, muito ampliado, por cima de
  // tudo. "Ecra inteiro" usa a API Fullscreen do browser sobre essa mesma
  // sobreposicao (ou sobre a imagem do aparelho, se o ecra grande nao
  // estiver aberto), para uma leitura clara em qualquer ecra.
  function openBigScreen() {
    bigScreenOverlay.hidden = false;
    if (source === 'device') {
      bigCtx.fillStyle = '#000';
      bigCtx.fillRect(0, 0, bigCanvas.width, bigCanvas.height);
      paintDevice();
    } else if (lastState) {
      paint(bigCtx, bigCanvas.width / 240, lastState);
    }
    bigScreenOverlay.focus();
  }
  function closeBigScreen() {
    if (document.fullscreenElement === bigScreenOverlay) document.exitFullscreen();
    bigScreenOverlay.hidden = true;
    deviceWrap.focus();
  }
  document.getElementById('bigScreenBtn').addEventListener('click', openBigScreen);
  document.getElementById('closeBigScreenBtn').addEventListener('click', closeBigScreen);
  bigScreenOverlay.addEventListener('keydown', (event) => {
    if (event.key === 'Escape') closeBigScreen();
  });
  document.getElementById('fullscreenBtn').addEventListener('click', () => {
    (deviceWrap.requestFullscreen ? deviceWrap : document.documentElement).requestFullscreen();
  });
  document.getElementById('exitFullscreenBtn').addEventListener('click', () => {
    if (document.fullscreenElement) document.exitFullscreen();
  });
  document.getElementById('bigScreenFullscreenBtn').addEventListener('click', () => {
    bigScreenOverlay.requestFullscreen();
  });

  // ------------------------------------------------------------------
  // Espelho do aparelho real (tools/emulador/device.js + DebugMirror).
  // ------------------------------------------------------------------
  const deviceCanvas = document.getElementById('deviceCanvas');
  const deviceCtx = deviceCanvas.getContext('2d');
  const mirrorScreen = document.getElementById('mirrorScreen');
  const mirrorPlaceholder = document.getElementById('mirrorPlaceholder');
  const portSelect = document.getElementById('portSelect');
  const deviceLogEl = document.getElementById('deviceLog');
  const issueListEl = document.getElementById('issueList');
  const issueCountEl = document.getElementById('issueCount');
  const debugModeCheck = document.getElementById('debugModeCheck');
  const debugPanel = document.getElementById('debugPanel');
  const logFilter = document.getElementById('logFilter');
  const mirrorToggleBtn = document.getElementById('mirrorToggleBtn');

  const fbCanvas = document.createElement('canvas');
  const fbCtx = fbCanvas.getContext('2d');
  let fbImage = null;
  let hasDeviceFrame = false;
  let deviceStatus = null;
  let mirrorOn = true;
  let lastDeviceDataAt = 0;
  let changedRows = [];
  const issues = new Map();

  function ensureFb(w, h) {
    if (fbImage && fbImage.width === w && fbImage.height === h) return;
    fbCanvas.width = w;
    fbCanvas.height = h;
    fbImage = fbCtx.createImageData(w, h);
  }
  function base64ToBytes(text) {
    const binary = atob(text);
    const bytes = new Uint8Array(binary.length);
    for (let i = 0; i < binary.length; ++i) bytes[i] = binary.charCodeAt(i);
    return bytes;
  }
  // Pixeis RGB565 com o byte alto primeiro (tal como no sprite do aparelho).
  function writeRow(y, bytes) {
    const data = fbImage.data;
    const w = fbImage.width;
    let o = y * w * 4;
    for (let x = 0; x < w; ++x) {
      const v = (bytes[x * 2] << 8) | bytes[x * 2 + 1];
      data[o++] = (((v >> 11) & 0x1f) * 255) / 31;
      data[o++] = (((v >> 5) & 0x3f) * 255) / 63;
      data[o++] = ((v & 0x1f) * 255) / 31;
      data[o++] = 255;
    }
  }
  function drawDeviceTo(targetCtx) {
    targetCtx.imageSmoothingEnabled = false;
    targetCtx.drawImage(fbCanvas, 0, 0, targetCtx.canvas.width, targetCtx.canvas.height);
  }
  function paintDevice() {
    if (!fbImage) return;
    fbCtx.putImageData(fbImage, 0, 0);
    drawDeviceTo(deviceCtx);
    if (debugModeCheck.checked && changedRows.length) {
      // Modo debug: assinala as linhas que mudaram na ultima imagem.
      const sy = deviceCanvas.height / fbImage.height;
      deviceCtx.fillStyle = 'rgba(255, 138, 31, 0.28)';
      for (const y of changedRows) deviceCtx.fillRect(0, y * sy, 6, Math.max(1, sy));
    }
    if (source === 'device') {
      drawDeviceTo(ctx);
      drawDeviceTo(bigCtx);
    }
    mirrorPlaceholder.hidden = hasDeviceFrame;
  }
  function applyFullFrame(frame) {
    ensureFb(frame.w, frame.h);
    const bytes = base64ToBytes(frame.fb);
    const rowBytes = frame.w * 2;
    let nonZero = false;
    for (let i = 0; i < bytes.length && !nonZero; ++i) nonZero = bytes[i] !== 0;
    for (let y = 0; y < frame.h; ++y) writeRow(y, bytes.subarray(y * rowBytes, (y + 1) * rowBytes));
    hasDeviceFrame = nonZero;
    paintDevice();
  }
  function applyFrame(frame) {
    ensureFb(frame.w, frame.h);
    changedRows = [];
    for (const row of frame.rows) {
      writeRow(row.y, base64ToBytes(row.data));
      changedRows.push(row.y);
    }
    hasDeviceFrame = true;
    lastDeviceDataAt = Date.now();
    paintDevice();
  }

  function setSource(next) {
    source = next;
    document.querySelectorAll('.source-btn').forEach((b) => b.classList.toggle('active', b.dataset.source === next));
    if (next === 'emulator') {
      if (lastState) render(lastState);
    } else {
      ctx.fillStyle = '#000';
      ctx.fillRect(0, 0, canvas.width, canvas.height);
      bigCtx.fillStyle = '#000';
      bigCtx.fillRect(0, 0, bigCanvas.width, bigCanvas.height);
      paintDevice();
      updateDeviceHeader();
    }
    log('Fonte do ecra: ' + (next === 'emulator' ? 'emulador' : 'dispositivo real'));
  }
  document.querySelectorAll('.source-btn').forEach((b) => b.addEventListener('click', () => setSource(b.dataset.source)));

  function updateDebugToggle() {
    const debugBtn = document.getElementById('debugToggleBtn');
    const open = Boolean(deviceStatus && deviceStatus.portOpen);
    debugBtn.textContent = open ? 'Desativar debug' : 'Ativar debug';
    debugBtn.classList.toggle('danger', open);
  }
  function updateDeviceHeader() {
    updateDebugToggle();
    if (source !== 'device') return;
    const name = deviceHeartbeat ? deviceHeartbeat.screen + ' (aparelho)' : 'Aparelho';
    screenNameEl.textContent = name;
    bigScreenNameEl.textContent = name;
    const linked = deviceStatus && deviceStatus.portOpen;
    const text = 'USB: ' + (linked ? 'ligado' : 'desligado');
    for (const el of [wifiBadge, bigScreenWifiBadge]) {
      el.textContent = text;
      el.className = 'badge ' + (linked ? 'on' : 'off');
    }
  }

  // Um servidor antigo (arrancado antes do espelho existir) responde 404 com
  // texto simples as rotas /device e /events: explica isso em vez de um erro
  // de JSON incompreensivel na consola.
  const OLD_SERVER_HINT = 'Este servidor nao tem o espelho do aparelho (versao antiga). ' +
    'Pare-o e volte a correr: node tools/emulador/server.js';
  let oldServerReported = false;
  function reportOldServer() {
    if (oldServerReported) return;
    oldServerReported = true;
    appendDeviceLog({ t: Date.now(), level: 'error', text: OLD_SERVER_HINT });
    log(OLD_SERVER_HINT);
  }
  async function readJson(response) {
    const type = response.headers.get('content-type') || '';
    if (!type.includes('application/json')) {
      if (response.status === 404) reportOldServer();
      throw new Error('HTTP ' + response.status + ' (' + response.url + ')');
    }
    return response.json();
  }

  async function deviceRequest(url, body) {
    try {
      const response = await fetch(url, {
        method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body || {}),
      });
      const result = await readJson(response);
      if (result.error) appendDeviceLog({ t: Date.now(), level: 'error', text: result.error });
      return result;
    } catch (error) {
      appendDeviceLog({ t: Date.now(), level: 'error', text: 'Falha de comunicacao: ' + error });
      return null;
    }
  }
  function deviceSend(body) {
    if (!deviceStatus || !deviceStatus.portOpen) {
      log('Aparelho nao ligado: tecla ignorada');
      return;
    }
    deviceRequest('/device/send', body);
  }

  // Registos -----------------------------------------------------------
  const LOG_LIMIT = 1500;
  function logVisible(entry) {
    const filter = logFilter.value;
    if ((entry.level === 'raw' || entry.level === 'debug') && !debugModeCheck.checked) return false;
    if (filter === 'problems') return entry.level === 'error' || entry.level === 'warn';
    if (filter === 'events') return entry.level === 'event' || entry.level === 'info';
    return true;
  }
  const allLogEntries = [];
  function logLineElement(entry) {
    const div = document.createElement('div');
    div.className = 'lv-' + entry.level;
    const ts = document.createElement('span');
    ts.className = 'ts';
    ts.textContent = new Date(entry.t).toLocaleTimeString();
    div.appendChild(ts);
    div.appendChild(document.createTextNode(entry.text));
    return div;
  }
  function appendDeviceLog(entry) {
    allLogEntries.push(entry);
    if (allLogEntries.length > LOG_LIMIT) allLogEntries.shift();
    if (!logVisible(entry)) return;
    const atBottom = deviceLogEl.scrollTop + deviceLogEl.clientHeight >= deviceLogEl.scrollHeight - 20;
    deviceLogEl.appendChild(logLineElement(entry));
    while (deviceLogEl.childElementCount > LOG_LIMIT) deviceLogEl.firstChild.remove();
    if (atBottom) deviceLogEl.scrollTop = deviceLogEl.scrollHeight;
  }
  function rerenderLog() {
    deviceLogEl.innerHTML = '';
    for (const entry of allLogEntries) if (logVisible(entry)) deviceLogEl.appendChild(logLineElement(entry));
    deviceLogEl.scrollTop = deviceLogEl.scrollHeight;
  }
  logFilter.addEventListener('change', rerenderLog);
  debugModeCheck.addEventListener('change', () => {
    debugPanel.hidden = !debugModeCheck.checked;
    rerenderLog();
    paintDevice();
    renderDebugPanel();
  });
  document.getElementById('clearLogBtn').addEventListener('click', () => {
    allLogEntries.length = 0;
    deviceLogEl.innerHTML = '';
  });
  document.getElementById('downloadLogBtn').addEventListener('click', () => {
    window.location.href = '/device/log';
  });

  // Erros detetados ----------------------------------------------------
  function renderIssues() {
    issueListEl.innerHTML = '';
    const list = Array.from(issues.values()).sort((a, b) => b.last - a.last);
    const errors = list.filter((i) => i.level === 'error').length;
    issueCountEl.textContent = String(list.length);
    issueCountEl.className = 'badge' + (errors ? ' error' : list.length ? '' : ' on');
    if (!list.length) {
      const li = document.createElement('li');
      li.className = 'empty';
      li.textContent = 'Nenhum erro detetado.';
      issueListEl.appendChild(li);
      return;
    }
    for (const issue of list) {
      const li = document.createElement('li');
      li.className = issue.level;
      const title = document.createElement('div');
      title.textContent = (issue.level === 'error' ? 'Erro' : 'Aviso') + ' [' + issue.kind + '] ' + issue.message;
      li.appendChild(title);
      const meta = document.createElement('div');
      meta.className = 'issue-meta';
      meta.textContent = issue.count + 'x, ultima ' + new Date(issue.last).toLocaleTimeString() +
        (issue.screen ? ' - ecra ' + issue.screen : '');
      li.appendChild(meta);
      if (issue.detail) {
        const details = document.createElement('details');
        const summary = document.createElement('summary');
        summary.textContent = 'Detalhes';
        const pre = document.createElement('pre');
        pre.textContent = issue.detail;
        details.appendChild(summary);
        details.appendChild(pre);
        li.appendChild(details);
      }
      issueListEl.appendChild(li);
    }
  }
  document.getElementById('clearIssuesBtn').addEventListener('click', () => deviceRequest('/device/clear-issues'));

  // Estado -------------------------------------------------------------
  function formatUptime(ms) {
    const s = Math.floor(ms / 1000);
    const h = Math.floor(s / 3600);
    const m = Math.floor((s % 3600) / 60);
    return (h ? h + 'h ' : '') + m + 'm ' + (s % 60) + 's';
  }
  function setStat(id, text, level) {
    const el = document.getElementById(id);
    el.textContent = text;
    el.className = level || '';
  }
  function renderStatus() {
    const st = deviceStatus || {};
    let link = 'desligado';
    let linkLevel = '';
    if (st.connected && st.portOpen) {
      link = st.port + (st.mirrorProtocol ? ' - espelho ativo' : ' - so registos (firmware sem espelho?)');
      linkLevel = st.mirrorProtocol ? '' : 'warn';
    } else if (st.booting) {
      link = 'a arrancar a aplicacao em ' + st.port + ' (esptool)...';
      linkLevel = 'warn';
    } else if (st.connected) {
      link = 'a aguardar ' + st.port + '...';
      linkLevel = 'warn';
    }
    setStat('statLink', link, linkLevel);
    const boot = st.boot;
    setStat('statBoot', boot ? boot.reason + (boot.prevScreen ? ' (antes: ' + boot.prevScreen + ')' : '') : '-',
      boot && boot.abnormal ? 'error' : '');
    const fs = st.frameStats;
    if (fs) setStat('statFrames', fs.frames + ' (' + fs.fps + '/s), ' + fs.errors + ' com falhas', fs.errors ? 'warn' : '');
    updateDeviceHeader();
    renderDebugPanel();
  }
  function renderHeartbeat(hb) {
    deviceHeartbeat = hb;
    lastDeviceDataAt = Date.now();
    setStat('statScreen', hb.screen);
    setStat('statUptime', formatUptime(hb.up));
    setStat('statHeap', (hb.heap / 1024).toFixed(1) + ' KB', hb.heap < 12000 ? 'error' : hb.heap < 25000 ? 'warn' : '');
    setStat('statMinHeap', (hb.minHeap / 1024).toFixed(1) + ' KB / ' + (hb.maxBlock / 1024).toFixed(1) + ' KB',
      hb.minHeap < 25000 || hb.maxBlock < 8000 ? 'warn' : '');
    setStat('statLoop', hb.loopAvg + ' ms / ' + hb.loopMax + ' ms', hb.loopMax > 3000 ? 'error' : hb.loopMax > 700 ? 'warn' : '');
    mirrorOn = hb.mirror;
    mirrorToggleBtn.textContent = mirrorOn ? 'Pausar espelho' : 'Retomar espelho';
    updateDeviceHeader();
    renderDebugPanel();
  }
  function renderDebugPanel() {
    if (!debugModeCheck.checked) return;
    debugPanel.textContent = JSON.stringify({ estado: deviceStatus, batimento: deviceHeartbeat }, null, 2);
  }
  setInterval(() => {
    const live = deviceStatus && deviceStatus.portOpen && deviceStatus.mirrorProtocol;
    mirrorScreen.classList.toggle('stale', Boolean(live && Date.now() - lastDeviceDataAt > 5000));
  }, 1000);

  // Controlos ----------------------------------------------------------
  async function refreshPorts() {
    let result;
    try {
      result = await readJson(await fetch('/device/ports'));
    } catch (error) {
      if (!oldServerReported) {
        appendDeviceLog({ t: Date.now(), level: 'error', text: 'Falha ao listar portas: ' + error.message });
      }
      return;
    }
    const previous = portSelect.value;
    portSelect.innerHTML = '';
    if (result.error) appendDeviceLog({ t: Date.now(), level: 'error', text: result.error });
    const ports = result.ports || [];
    if (!ports.length) portSelect.appendChild(new Option('(sem portas)', ''));
    for (const port of ports) {
      const label = port.device + ' - ' + port.description + (port.espressif ? ' [ESP32]' : '');
      portSelect.appendChild(new Option(label, port.device));
    }
    if (previous && ports.some((p) => p.device === previous)) portSelect.value = previous;
  }
  document.getElementById('refreshPortsBtn').addEventListener('click', refreshPorts);
  function connect(boot) {
    if (!portSelect.value) {
      appendDeviceLog({ t: Date.now(), level: 'warn', text: 'Escolha uma porta serie primeiro.' });
      return;
    }
    deviceRequest('/device/connect', { port: portSelect.value, boot });
  }
  // "Ligar" arranca a aplicacao pelo esptool antes de abrir a porta (a forma
  // fiavel no Windows) e apanha o arranque completo nos registos.
  document.getElementById('connectBtn').addEventListener('click', () => connect(true));
  document.getElementById('connectResetBtn').addEventListener('click', () => connect(false));
  document.getElementById('disconnectBtn').addEventListener('click', () => deviceRequest('/device/disconnect'));
  // Ativar debug = ligar a porta (arranque pelo esptool) e espelho; desativar
  // = desligar a porta, que envia @@BYE e liberta a memoria do espelho.
  document.getElementById('debugToggleBtn').addEventListener('click', () => {
    if (deviceStatus && deviceStatus.portOpen) deviceRequest('/device/disconnect');
    else connect(true);
  });
  document.getElementById('bootloaderBtn').addEventListener('click', () =>
    deviceRequest('/device/leave-bootloader', { port: portSelect.value }));
  mirrorToggleBtn.addEventListener('click', () => deviceSend({ type: 'mirror', on: !mirrorOn }));
  document.getElementById('fullFrameBtn').addEventListener('click', () => deviceSend({ type: 'frame' }));
  document.getElementById('resetDeviceBtn').addEventListener('click', () => {
    if (window.confirm('Reiniciar o Cardputer ligado por USB?')) deviceSend({ type: 'reset' });
  });
  document.getElementById('snapshotBtn').addEventListener('click', () => {
    if (!hasDeviceFrame) return;
    const out = document.createElement('canvas');
    out.width = fbCanvas.width * 4;
    out.height = fbCanvas.height * 4;
    drawDeviceTo(out.getContext('2d'));
    const link = document.createElement('a');
    link.download = 'cardputer-' + new Date().toISOString().replace(/[:.]/g, '-') + '.png';
    link.href = out.toDataURL('image/png');
    link.click();
  });

  // Teclado fisico sobre o espelho: vai sempre para o aparelho real.
  mirrorScreen.addEventListener('click', () => mirrorScreen.focus());
  mirrorScreen.addEventListener('keydown', (event) => {
    const specials = { Enter: 'ENTER', Backspace: 'DEL', Tab: 'TAB', ArrowUp: 'UP', ArrowDown: 'DOWN',
      ArrowLeft: 'LEFT', ArrowRight: 'RIGHT' };
    let body = null;
    if (specials[event.key]) {
      const name = event.key === 'Backspace' && (event.ctrlKey || event.altKey) ? 'FN_DEL' : specials[event.key];
      body = { type: 'special', value: name };
    } else if (event.key === 'Escape') {
      body = { type: 'special', value: 'FN_DEL' };
    } else if (event.key.length === 1) {
      body = { type: 'key', value: event.key };
    }
    if (!body) return;
    event.preventDefault();
    deviceSend(body);
  });

  // Eventos em tempo real ----------------------------------------------
  function connectEvents() {
    const events = new EventSource('/events');
    events.addEventListener('hello', (e) => {
      const hello = JSON.parse(e.data);
      const snap = hello.device;
      deviceStatus = snap.status;
      allLogEntries.length = 0;
      for (const entry of snap.logs) allLogEntries.push(entry);
      rerenderLog();
      issues.clear();
      for (const issue of snap.issues) issues.set(issue.key, issue);
      renderIssues();
      if (snap.status && snap.status.heartbeat) renderHeartbeat(snap.status.heartbeat);
      applyFullFrame(snap.frame);
      renderStatus();
      if (!hello.emulator) log('Emulador nao compilado: so o espelho do aparelho esta disponivel.');
      if (hello.variants) {
        for (const option of variantSelect.options) option.disabled = !hello.variants.includes(option.value);
      }
    });
    events.addEventListener('emu-log', (e) => {
      const entry = JSON.parse(e.data);
      log('[emulador] ' + entry.text);
      appendDeviceLog({ t: entry.t, level: 'emu', text: '[emulador] ' + entry.text });
    });
    events.addEventListener('device-status', (e) => { deviceStatus = JSON.parse(e.data); renderStatus(); });
    events.addEventListener('device-log', (e) => appendDeviceLog(JSON.parse(e.data)));
    events.addEventListener('device-raw', (e) => appendDeviceLog({ t: Date.now(), level: 'raw', text: JSON.parse(e.data) }));
    events.addEventListener('device-heartbeat', (e) => renderHeartbeat(JSON.parse(e.data)));
    events.addEventListener('device-frame', (e) => {
      const frame = JSON.parse(e.data);
      applyFrame(frame);
      if (deviceStatus && deviceStatus.frameStats) {
        deviceStatus.frameStats.frames += 1;
        setStat('statFrames', deviceStatus.frameStats.frames + ' (seq ' + frame.seq + ')');
      }
    });
    events.addEventListener('device-issue', (e) => {
      const issue = JSON.parse(e.data);
      const isNew = !issues.has(issue.key);
      issues.set(issue.key, issue);
      renderIssues();
      if (isNew) log((issue.level === 'error' ? 'ERRO' : 'Aviso') + ' no aparelho: ' + issue.message);
    });
    events.addEventListener('device-issues-cleared', () => { issues.clear(); renderIssues(); });
    events.onerror = () => {
      // O EventSource volta a ligar sozinho; o "hello" seguinte repoe tudo.
      // Num servidor antigo /events nao existe: parar de tentar e explicar.
      fetch('/device/ports').then((response) => {
        if (response.status === 404) {
          events.close();
          reportOldServer();
        }
      }).catch(() => {});
    };
  }
  connectEvents();
  refreshPorts();

  // Estado inicial.
  sendAction({ type: 'state' }, 'Ligado');
  deviceWrap.focus();
})();
