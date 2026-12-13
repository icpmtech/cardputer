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
        targetCtx.fillText(op.text, op.x * scale, op.y * scale);
      }
    }
  }

  function render(state) {
    lastState = state;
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

  function sendKey(char) { sendAction({ type: 'key', value: char }, 'tecla "' + char + '"'); }
  function sendSpecial(name) { sendAction({ type: 'special', value: name }, name); }
  function sendTick(ms) { sendAction({ type: 'tick', value: ms }, '+' + ms + 'ms'); }
  function sendMod(name, on) { sendAction({ type: 'mod', name, on }, (on ? '+' : '-') + name); }

  // Disposicao real do teclado do Cardputer ADV (4 filas de 14 teclas,
  // confirmada a partir de fotografias oficiais do produto): Esc/Tab/Fn/Aa
  // na fila de cima e do meio, Ctrl/Opt/Alt na fila de baixo, Enter no fim
  // da 2a fila, Backspace no fim da 1a, setas Cima/Baixo no fim da 3a/4a.
  // Esquerda/Direita continuam disponiveis pelos botoes de navegacao (Fn
  // mantido + ';'/'.' tambem funciona, tal como no firmware real).
  const modState = { ctrl: false, opt: false, shift: false, alt: false, fn: false };

  const KEY_ROWS = [
    [
      { noop: true, label: 'Esc', color: 'orange', weight: 1.3 },
      '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=',
      { special: 'DEL', label: '⌫', color: 'orange', weight: 1.3 },
    ],
    [
      { special: 'TAB', label: 'Tab', weight: 1.3 },
      'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']',
      { special: 'ENTER', label: '⏎', color: 'orange', weight: 1.3 },
    ],
    [
      { mod: 'fn', label: 'Fn', color: 'orange', weight: 1.3 },
      { mod: 'shift', label: 'Aa', color: 'blue', weight: 1.3 },
      'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', "'",
      { special: 'UP', label: '▲', color: 'orange', weight: 1.3 },
    ],
    [
      { mod: 'ctrl', label: 'Ctrl', weight: 1.3 },
      { mod: 'opt', label: 'Opt', color: 'teal', weight: 1.3 },
      { mod: 'alt', label: 'Alt', weight: 1.3 },
      'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/',
      { special: 'DOWN', label: '▼', color: 'orange', weight: 1.3 },
    ],
  ];
  // Barra de espaco: uma 5a "fila" curta, por baixo da ultima, tal como no
  // aparelho real (nao faz parte das 4 filas de 14 teclas).
  const SPACE_ROW = [{ key: ' ', label: 'Espaco', weight: 8 }];

  function keyboardCellElement(cell) {
    const descriptor =
      typeof cell === 'string' ? { key: cell, label: cell.toUpperCase() } : cell;
    const button = document.createElement('button');
    button.className = 'kb-key';
    if (descriptor.color) button.classList.add('kb-key-' + descriptor.color);
    button.style.flexGrow = String(descriptor.weight || 1);
    button.textContent = descriptor.label || descriptor.key;
    button.setAttribute('aria-label', descriptor.label || descriptor.key);
    if (descriptor.mod) {
      button.classList.add('kb-key-toggle');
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
        if (descriptor.noop) {
          log('Tecla "' + descriptor.label + '" ainda nao tem acao no emulador.');
        } else if (descriptor.special) {
          sendSpecial(descriptor.special);
        } else {
          sendKey(descriptor.key);
        }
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
    const spaceRowEl = document.createElement('div');
    spaceRowEl.className = 'kb-row kb-row-space';
    for (const cell of SPACE_ROW) spaceRowEl.appendChild(keyboardCellElement(cell));
    container.appendChild(spaceRowEl);
  }
  buildKeyboard();

  // Teclado fisico: funciona com a pagina (ou o ecra grande) focada.
  // Setas mapeiam diretamente para Fn+setas do dispositivo real, para nao
  // ser preciso premir Fn no browser.
  function handleDeviceKeydown(event) {
    if (event.key === 'Escape') return; // deixa o Esc fechar o ecra grande
    event.preventDefault();
    if (event.key === 'Enter') { sendSpecial('ENTER'); return; }
    if (event.key === 'Backspace') { sendSpecial('DEL'); return; }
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

  // "Ecra grande": mostra so o ecra simulado, muito ampliado, por cima de
  // tudo. "Ecra inteiro" usa a API Fullscreen do browser sobre essa mesma
  // sobreposicao (ou sobre a imagem do aparelho, se o ecra grande nao
  // estiver aberto), para uma leitura clara em qualquer ecra.
  function openBigScreen() {
    bigScreenOverlay.hidden = false;
    if (lastState) paint(bigCtx, bigCanvas.width / 240, lastState);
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

  // Estado inicial.
  sendAction({ type: 'state' }, 'Ligado');
  deviceWrap.focus();
})();
