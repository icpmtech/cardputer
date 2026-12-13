// Frontend do emulador: desenha no <canvas> os comandos de desenho
// devolvidos pelo backend (tools/emulador/server.js, que pilota o binario
// real tests/host/emulator_server.cpp) e envia teclas, tanto do teclado
// fisico como dos botoes na pagina.
(function () {
  const canvas = document.getElementById('screen');
  const ctx = canvas.getContext('2d');
  const screenNameEl = document.getElementById('screenName');
  const wifiBadge = document.getElementById('wifiBadge');
  const logEl = document.getElementById('log');
  const deviceWrap = document.getElementById('deviceWrap');

  const SCALE = canvas.width / 240; // canvas interno em multiplo exato de 240x135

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

  function render(state) {
    const charW = 6 * SCALE;
    const charH = 8 * SCALE;
    ctx.clearRect(0, 0, canvas.width, canvas.height);
    for (const op of state.ops) {
      if (op.kind === 'fillScreen') {
        ctx.fillStyle = cssColor(op.color);
        ctx.fillRect(0, 0, canvas.width, canvas.height);
      } else if (op.kind === 'rect') {
        ctx.fillStyle = cssColor(op.color);
        ctx.fillRect(op.x * SCALE, op.y * SCALE, op.w * SCALE, op.h * SCALE);
      } else if (op.kind === 'roundRect') {
        ctx.fillStyle = cssColor(op.color);
        const x = op.x * SCALE, y = op.y * SCALE, w = op.w * SCALE, h = op.h * SCALE;
        const r = Math.max(1, op.radius * SCALE);
        ctx.beginPath();
        ctx.moveTo(x + r, y);
        ctx.arcTo(x + w, y, x + w, y + h, r);
        ctx.arcTo(x + w, y + h, x, y + h, r);
        ctx.arcTo(x, y + h, x, y, r);
        ctx.arcTo(x, y, x + w, y, r);
        ctx.closePath();
        ctx.fill();
      } else if (op.kind === 'circle') {
        ctx.strokeStyle = cssColor(op.color);
        ctx.lineWidth = Math.max(1, SCALE / 2);
        ctx.beginPath();
        ctx.arc(op.x * SCALE, op.y * SCALE, op.radius * SCALE, 0, Math.PI * 2);
        ctx.stroke();
      } else if (op.kind === 'line') {
        ctx.strokeStyle = cssColor(op.color);
        ctx.lineWidth = Math.max(1, SCALE / 2);
        ctx.beginPath();
        ctx.moveTo(op.x * SCALE, op.y * SCALE);
        ctx.lineTo(op.x2 * SCALE, op.y2 * SCALE);
        ctx.stroke();
      } else if (op.kind === 'text') {
        const size = Math.max(1, op.size || 1);
        const w = op.text.length * charW * size;
        const h = charH * size;
        ctx.fillStyle = cssColor(op.bg);
        ctx.fillRect(op.x * SCALE, op.y * SCALE, w, h);
        ctx.fillStyle = cssColor(op.color);
        ctx.font = (charH * size * 0.95) + 'px monospace';
        ctx.textBaseline = 'top';
        ctx.fillText(op.text, op.x * SCALE, op.y * SCALE);
      }
    }
    screenNameEl.textContent = state.screen;
    wifiBadge.textContent = 'Wi-Fi: ' + (state.wifi ? 'ligado' : 'desligado');
    wifiBadge.className = 'badge ' + (state.wifi ? 'on' : 'off');
  }

  function log(message) {
    const time = new Date().toLocaleTimeString();
    logEl.textContent = '[' + time + '] ' + message + '\n' + logEl.textContent;
  }

  let busy = false;
  async function sendAction(body, label) {
    if (busy) return;
    busy = true;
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
    } finally {
      busy = false;
    }
  }

  function sendKey(char) { sendAction({ type: 'key', value: char }, 'tecla "' + char + '"'); }
  function sendSpecial(name) { sendAction({ type: 'special', value: name }, name); }
  function sendTick(ms) { sendAction({ type: 'tick', value: ms }, '+' + ms + 'ms'); }

  // Teclado fisico: funciona com a pagina focada (clique na imagem do
  // aparelho primeiro). Setas mapeiam diretamente para Fn+setas do
  // dispositivo real, para nao ser preciso premir Fn no browser.
  deviceWrap.addEventListener('keydown', (event) => {
    event.preventDefault();
    if (event.key === 'Enter') { sendSpecial('ENTER'); return; }
    if (event.key === 'Backspace') { sendSpecial('DEL'); return; }
    if (event.key === 'ArrowUp') { sendSpecial('UP'); return; }
    if (event.key === 'ArrowDown') { sendSpecial('DOWN'); return; }
    if (event.key === 'ArrowLeft') { sendSpecial('LEFT'); return; }
    if (event.key === 'ArrowRight') { sendSpecial('RIGHT'); return; }
    if (event.key.length === 1) sendKey(event.key);
  });
  deviceWrap.addEventListener('click', () => deviceWrap.focus());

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
