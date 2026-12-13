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

  // Posicao (em percentagem de ".device-frame") de cada tecla desenhada em
  // device.png: 4 filas QWERTY de largura igual, mais a fila de baixo com
  // larguras proporcionais (o espaco e 4x mais largo que uma tecla normal).
  // As teclas modificadoras (Ctrl/Opt/Aa/Alt/Fn) nao tem uma acao unica no
  // protocolo do emulador (haveria que manter um modificador premido), por
  // isso ficam assinaladas como "is-noop": reagem ao clique mas nao enviam
  // nada, em vez de fingir uma funcionalidade que nao existe.
  const KEY_AREA = { left: 11.13, right: 88.67, top: 38.77, bottom: 83.5 };
  const KEY_ROWS = [
    ['`', '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '='],
    ['q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']'],
    ['a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', "'"],
    ['z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', { special: 'UP', label: '↑' }],
  ];
  const BOTTOM_ROW = [
    { noop: true, label: 'Ctrl' },
    { noop: true, label: 'Opt' },
    { noop: true, label: 'Aa' },
    { noop: true, label: 'Alt' },
    { key: ' ', label: 'Espaco', weight: 4 },
    { noop: true, label: 'Fn' },
    { special: 'LEFT', label: '←' },
    { special: 'DOWN', label: '↓' },
    { special: 'RIGHT', label: '→' },
  ];

  function buildKeyHotspots() {
    const container = document.getElementById('keyHotspots');
    const rowCount = KEY_ROWS.length + 1;
    const rowHeight = (KEY_AREA.bottom - KEY_AREA.top) / rowCount;
    const areaWidth = KEY_AREA.right - KEY_AREA.left;

    function addHotspot(left, top, width, height, cell) {
      const button = document.createElement('button');
      button.className = 'key-hotspot' + (cell.noop ? ' is-noop' : '');
      button.style.left = left + '%';
      button.style.top = top + '%';
      button.style.width = width + '%';
      button.style.height = height + '%';
      const label = cell.label || cell.key || (typeof cell === 'string' ? cell : '?');
      button.setAttribute('aria-label', label);
      button.title = label;
      button.addEventListener('click', () => {
        button.classList.add('is-pressed');
        setTimeout(() => button.classList.remove('is-pressed'), 120);
        if (cell.noop) {
          log('Tecla "' + label + '" ainda nao tem acao no emulador.');
        } else if (cell.special) {
          sendSpecial(cell.special);
        } else {
          sendKey(cell.key !== undefined ? cell.key : cell);
        }
        button.blur();
        deviceWrap.focus();
      });
      container.appendChild(button);
    }

    KEY_ROWS.forEach((row, rowIndex) => {
      const top = KEY_AREA.top + rowIndex * rowHeight;
      const keyWidth = areaWidth / row.length;
      row.forEach((entry, columnIndex) => {
        const cell = typeof entry === 'string' ? { key: entry, label: entry.toUpperCase() } : entry;
        addHotspot(KEY_AREA.left + columnIndex * keyWidth, top, keyWidth, rowHeight, cell);
      });
    });

    const bottomTop = KEY_AREA.top + KEY_ROWS.length * rowHeight;
    const totalWeight = BOTTOM_ROW.reduce((sum, cell) => sum + (cell.weight || 1), 0);
    let cursor = KEY_AREA.left;
    BOTTOM_ROW.forEach((cell) => {
      const width = (areaWidth * (cell.weight || 1)) / totalWeight;
      addHotspot(cursor, bottomTop, width, rowHeight, cell);
      cursor += width;
    });
  }
  buildKeyHotspots();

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

  // Teclado em ecra: um layout QWERTY simples para clicar com o rato.
  const ROWS = ['1234567890', 'qwertyuiop', 'asdfghjkl', 'zxcvbnm'];
  const keyboardEl = document.getElementById('keyboard');
  ROWS.forEach((row) => {
    for (const char of row) {
      const button = document.createElement('button');
      button.textContent = char;
      button.addEventListener('click', () => sendKey(char));
      keyboardEl.appendChild(button);
    }
  });
  const spaceButton = document.createElement('button');
  spaceButton.textContent = 'Espaco';
  spaceButton.style.gridColumn = 'span 4';
  spaceButton.addEventListener('click', () => sendKey(' '));
  keyboardEl.appendChild(spaceButton);

  // Estado inicial.
  sendAction({ type: 'state' }, 'Ligado');
  deviceWrap.focus();
})();
