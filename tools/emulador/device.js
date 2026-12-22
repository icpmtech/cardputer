// Espelho do Cardputer real: liga-se a porta serie USB atraves de
// serial_bridge.py, reconstroi a imagem do ecra enviada pela variante
// cardputer-os-debug (ver CardputerOS/DebugMirror.h), recolhe os registos e
// deteta erros (panicos, watchdog, memoria, interface bloqueada, reinicios
// anormais), descodificando backtraces com o addr2line do PlatformIO.
'use strict';

const path = require('path');
const fs = require('fs');
const os = require('os');
const { spawn, execFile } = require('child_process');

const ROOT = path.resolve(__dirname, '..', '..');
const PIO_HOME = process.env.PLATFORMIO_CORE_DIR || path.join(os.homedir(), '.platformio');
const IS_WIN = process.platform === 'win32';
const BRIDGE = path.join(__dirname, 'serial_bridge.py');
const LOG_DIR = path.join(ROOT, '.pio', 'device-logs');
const MAX_LOG_LINES = 400;

function findPython() {
  const candidates = IS_WIN
    ? [path.join(PIO_HOME, 'penv', 'Scripts', 'python.exe')]
    : [path.join(PIO_HOME, 'penv', 'bin', 'python')];
  for (const candidate of candidates) if (fs.existsSync(candidate)) return candidate;
  return IS_WIN ? 'python' : 'python3';
}
// No Windows, penv\Scripts\python.exe e um lancador que arranca o Python
// base como processo filho. Ao terminar a ponte, o filho podia ficar orfao
// com a porta COM aberta ("Access is denied" na ligacao seguinte). Por isso
// usamos diretamente o Python base (pyvenv.cfg "home") com o site-packages do
// PlatformIO no PYTHONPATH: um so processo, que o killTree termina.
function resolvePython() {
  const utf8 = { PYTHONIOENCODING: 'utf-8' };
  if (process.env.DEVICE_PYTHON) return { exe: process.env.DEVICE_PYTHON, env: Object.assign({}, process.env, utf8) };
  if (IS_WIN) {
    try {
      const cfg = fs.readFileSync(path.join(PIO_HOME, 'penv', 'pyvenv.cfg'), 'utf8');
      const home = /^home\s*=\s*(.+)$/m.exec(cfg)[1].trim();
      const base = path.join(home, 'python.exe');
      const site = path.join(PIO_HOME, 'penv', 'Lib', 'site-packages');
      if (fs.existsSync(base) && fs.existsSync(site)) {
        const extra = process.env.PYTHONPATH ? path.delimiter + process.env.PYTHONPATH : '';
        return { exe: base, env: Object.assign({}, process.env, utf8, { PYTHONPATH: site + extra }) };
      }
    } catch (error) {
      // Sem pyvenv.cfg legivel: usa o lancador do venv.
    }
  }
  return { exe: findPython(), env: Object.assign({}, process.env, utf8) };
}
const PY = resolvePython();
const PYTHON = PY.exe;
const ESPTOOL = path.join(PIO_HOME, 'packages', 'tool-esptoolpy', 'esptool.py');
const ADDR2LINE = path.join(PIO_HOME, 'packages', 'toolchain-xtensa-esp32s3', 'bin',
  'xtensa-esp32s3-elf-addr2line' + (IS_WIN ? '.exe' : ''));

function findElf() {
  if (process.env.DEVICE_ELF) return process.env.DEVICE_ELF;
  for (const env of ['cardputer-os-debug', 'cardputer-adv-debug', 'cardputer-os-experimental', 'cardputer-os', 'cardputer-adv']) {
    const elf = path.join(ROOT, '.pio', 'build', env, 'firmware.elf');
    if (fs.existsSync(elf)) return elf;
  }
  return null;
}

// Regras de classificacao das linhas de registo. A primeira que
// corresponder decide o nivel; "kind" agrupa erros repetidos no painel.
const LINE_RULES = [
  { re: /Guru Meditation Error:\s*(.*)/, level: 'error', kind: 'panico', msg: (m) => 'Panico: ' + m[1] },
  { re: /abort\(\) was called/, level: 'error', kind: 'panico', msg: () => 'abort() chamado' },
  { re: /assert(ion)? .*failed/i, level: 'error', kind: 'assert', msg: (m) => m[0] },
  { re: /Stack canary watchpoint triggered \((.*)\)|stack overflow in task (\S+)/i, level: 'error', kind: 'pilha',
    msg: (m) => 'Pilha esgotada na tarefa ' + (m[1] || m[2]) },
  { re: /CORRUPT HEAP|heap_caps_\w+ failed|alloc(ation)? failed/i, level: 'error', kind: 'memoria', msg: (m) => m[0] },
  { re: /task_wdt|Task watchdog got triggered/i, level: 'error', kind: 'watchdog', msg: () => 'Watchdog de tarefa disparou' },
  { re: /Brownout detector was triggered/i, level: 'error', kind: 'energia', msg: () => 'Queda de tensao (brownout)' },
  { re: /^rst:0x\w+ \((\w+)\)/, level: 'info', kind: 'arranque', msg: (m) => 'ROM: reinicio ' + m[1] },
  { re: /^\[E\]\s*([\w-]+):\s*(.*)/, level: 'error', kind: (m) => m[1], msg: (m) => m[2] },
  { re: /^\[W\]\s*([\w-]+):\s*(.*)/, level: 'warn', kind: (m) => m[1], msg: (m) => m[2] },
  { re: /^\[I\]\s*([\w-]+):\s*(.*)/, level: 'info' },
  { re: /^\[\s*\d+\]\[E\]\[([^\]]+)\]\s*(.*)/, level: 'error', kind: (m) => m[1], msg: (m) => m[2] },
  { re: /^\[\s*\d+\]\[W\]\[([^\]]+)\]\s*(.*)/, level: 'warn', kind: (m) => m[1], msg: (m) => m[2] },
  { re: /^E \(\d+\) ([\w-]+):\s*(.*)/, level: 'error', kind: (m) => m[1], msg: (m) => m[2] },
  { re: /^W \(\d+\) ([\w-]+):\s*(.*)/, level: 'warn', kind: (m) => m[1], msg: (m) => m[2] },
];

function killTree(child) {
  if (child.exitCode !== null) return;
  if (IS_WIN) execFile('taskkill', ['/pid', String(child.pid), '/T', '/F'], () => {});
  else child.kill();
}

function createDevice(broadcast) {
  const state = {
    bridge: null,
    port: null,
    portOpen: false,
    lastLineAt: 0,
    lastHeartbeatAt: 0,
    info: null,
    boot: null,
    heartbeat: null,
    width: 240,
    height: 135,
    fb: Buffer.alloc(240 * 135 * 2),
    pendingFrame: null,
    frameStats: { frames: 0, rows: 0, errors: 0, lastAt: 0, fps: 0 },
    logs: [],
    issues: new Map(),
    issueSeq: 0,
    menuHeapSamples: [],
    awaitingMenuHeap: false,
    logFile: null,
    pingTimer: null,
    lastPanicIssue: null,
  };

  function status() {
    return {
      connected: Boolean(state.bridge) || Boolean(state.recovering),
      booting: Boolean(state.recovering),
      port: state.port,
      portOpen: state.portOpen,
      info: state.info,
      boot: state.boot,
      heartbeat: state.heartbeat,
      mirrorProtocol: Boolean(state.info || state.lastHeartbeatAt),
      frameStats: state.frameStats,
      elf: findElf(),
      logFile: state.logFile,
    };
  }
  function sendStatus() { broadcast('device-status', status()); }

  function writeLogFile(line) {
    if (!state.logFile) return;
    fs.appendFile(state.logFile, new Date().toISOString() + ' ' + line + '\n', () => {});
  }

  function addLog(level, text, extra) {
    const entry = Object.assign({ t: Date.now(), level, text }, extra || {});
    state.logs.push(entry);
    if (state.logs.length > MAX_LOG_LINES) state.logs.shift();
    broadcast('device-log', entry);
    writeLogFile('[' + level + '] ' + text);
  }

  function addIssue(level, kind, message, detail) {
    const key = kind + '|' + String(message).replace(/\d+/g, '#');
    let issue = state.issues.get(key);
    if (issue) {
      issue.count += 1;
      issue.last = Date.now();
      if (detail) issue.detail = detail;
    } else {
      issue = { id: ++state.issueSeq, key, level, kind, message, detail: detail || '', count: 1,
        first: Date.now(), last: Date.now(), screen: state.heartbeat ? state.heartbeat.screen : null };
      state.issues.set(key, issue);
    }
    broadcast('device-issue', issue);
    return issue;
  }

  function decodeBacktrace(line, issue) {
    const pcs = (line.match(/0x[0-9a-f]{8}(?=:0x)/gi) || []).slice(0, 24);
    const elf = findElf();
    if (!pcs.length) return;
    if (!elf || !fs.existsSync(ADDR2LINE)) {
      issue.detail = line + '\n(sem firmware.elf ou addr2line para descodificar)';
      broadcast('device-issue', issue);
      return;
    }
    execFile(ADDR2LINE, ['-pfiaC', '-e', elf].concat(pcs), { timeout: 10000 }, (err, stdout) => {
      const decoded = err ? 'Falha no addr2line: ' + err.message : stdout.trim();
      issue.detail = 'ELF: ' + path.relative(ROOT, elf) +
        ' (tem de ser o mesmo firmware que esta no aparelho)\n' + decoded;
      broadcast('device-issue', issue);
      addLog('debug', 'Backtrace descodificado:\n' + decoded);
    });
  }

  function classify(line) {
    for (const rule of LINE_RULES) {
      const m = line.match(rule.re);
      if (!m) continue;
      if (rule.kind && (rule.level === 'error' || rule.level === 'warn')) {
        const kind = typeof rule.kind === 'function' ? rule.kind(m) : rule.kind;
        const issue = addIssue(rule.level, kind, rule.msg(m));
        if (kind === 'panico' || kind === 'pilha' || kind === 'watchdog') state.lastPanicIssue = issue;
      } else if (rule.kind === 'arranque') {
        addLog('info', rule.msg(m));
      }
      return rule.level;
    }
    return 'log';
  }

  function checkHeartbeat(hb) {
    if (hb.loopMax > 3000) addIssue('error', 'ciclo', 'Interface bloqueada ' + hb.loopMax + ' ms em ' + hb.screen);
    else if (hb.loopMax > 700) addIssue('warn', 'ciclo', 'Ciclo lento (' + hb.loopMax + ' ms) em ' + hb.screen);
    if (hb.heap < 12000) addIssue('error', 'memoria', 'Memoria livre critica: ' + hb.heap + ' B em ' + hb.screen);
    else if (hb.minHeap < 25000) addIssue('warn', 'memoria', 'Minimo de memoria livre baixo: ' + hb.minHeap + ' B');
    if (hb.maxBlock < 8000) addIssue('warn', 'memoria', 'Memoria fragmentada: maior bloco ' + hb.maxBlock + ' B');
    if (state.awaitingMenuHeap && hb.screen === 'Menu') {
      state.awaitingMenuHeap = false;
      const samples = state.menuHeapSamples;
      samples.push(hb.heap);
      if (samples.length > 6) samples.shift();
      if (samples.length >= 5) {
        const decreasing = samples.every((v, i) => i === 0 || v < samples[i - 1]);
        const drop = samples[0] - samples[samples.length - 1];
        if (decreasing && drop > 3000) {
          addIssue('warn', 'fuga', 'Possivel fuga de memoria: -' + drop + ' B em ' + samples.length +
            ' regressos ao menu', 'Heap ao voltar ao menu: ' + samples.join(' > '));
        }
      }
    }
  }

  // RGB332 (1 byte: RRRGGGBB) -> RGB565 em 2 bytes, byte alto primeiro (o formato que o browser le).
  function expandRgb332(bytes) {
    const out = Buffer.alloc(bytes.length * 2);
    for (let i = 0; i < bytes.length; ++i) {
      const p = bytes[i];
      const r5 = Math.round((((p >> 5) & 7) * 31) / 7);
      const g6 = Math.round((((p >> 2) & 7) * 63) / 7);
      const b5 = Math.round(((p & 3) * 31) / 3);
      const v = (r5 << 11) | (g6 << 5) | b5;
      out[i * 2] = (v >> 8) & 0xff;
      out[i * 2 + 1] = v & 0xff;
    }
    return out;
  }

  function handleFrameLine(line) {
    const parts = line.split(' ');
    const tag = parts[0];
    if (tag === '@@FB') {
      const w = Number(parts[2]);
      const h = Number(parts[3]);
      if (w !== state.width || h !== state.height) {
        state.width = w;
        state.height = h;
        state.fb = Buffer.alloc(w * h * 2);
      }
      // Formato dos pixeis: '332' = RGB332 (1 byte, firmware novo); sem campo = RGB565 (2 bytes).
      const bpp = parts[5] === '332' ? 1 : 2;
      state.pendingFrame = { seq: parts[1], expected: Number(parts[4]), rows: [], bpp };
    } else if (tag === '@@FR') {
      const frame = state.pendingFrame;
      if (!frame || frame.seq !== parts[1]) return;
      const y = Number(parts[2]);
      const mode = parts[3];
      const data = Buffer.from(parts[4] || '', 'base64');
      const rowBytes = state.width * 2;  // a linha enviada ao browser e sempre RGB565
      const bpp = frame.bpp || 2;
      const srcRowBytes = state.width * bpp;
      let row;
      if (mode === 'P') {
        if (data.length !== srcRowBytes) { row = null; }
        else row = bpp === 2 ? data : expandRgb332(data);
      } else {
        // Repeticoes: [quantas][pixel de bpp bytes], e o mesmo pixel repetido.
        const pixels = Buffer.alloc(srcRowBytes);
        let offset = 0;
        const step = 1 + bpp;
        for (let i = 0; i + step - 1 < data.length && offset < srcRowBytes; i += step) {
          const count = data[i];
          for (let k = 0; k < count && offset < srcRowBytes; ++k) {
            data.copy(pixels, offset, i + 1, i + step);
            offset += bpp;
          }
        }
        row = offset === srcRowBytes ? (bpp === 2 ? pixels : expandRgb332(pixels)) : null;
      }
      if (!row || row.length !== rowBytes || y < 0 || y >= state.height) {
        frame.corrupt = true;
        return;
      }
      row.copy(state.fb, y * rowBytes);
      frame.rows.push({ y, data: row.toString('base64') });
    } else if (tag === '@@FE') {
      const frame = state.pendingFrame;
      state.pendingFrame = null;
      if (!frame || frame.seq !== parts[1]) return;
      const stats = state.frameStats;
      if (frame.corrupt || frame.rows.length !== frame.expected) {
        stats.errors += 1;
        addLog('debug', 'Imagem ' + frame.seq + ' incompleta (' + frame.rows.length + '/' + frame.expected +
          ' linhas); a pedir imagem completa');
        send('@@FRAME');
      }
      const now = Date.now();
      if (stats.lastAt) stats.fps = Math.round((1000 / Math.max(1, now - stats.lastAt)) * 10) / 10;
      stats.lastAt = now;
      stats.frames += 1;
      stats.rows += frame.rows.length;
      broadcast('device-frame', { seq: frame.seq, w: state.width, h: state.height, rows: frame.rows });
      broadcast('device-raw', '@@FB/FE ' + frame.seq + ' linhas=' + frame.rows.length + '/' + frame.expected);
    }
  }

  function parseJson(text) {
    try { return JSON.parse(text); } catch (_) { return null; }
  }

  function handleLine(rawLine) {
    const line = rawLine.replace(/\r$/, '');
    if (!line) return;
    if (!line.startsWith('@@BRIDGE ')) {
      state.lastLineAt = Date.now();
      if (line.startsWith('@@')) state.mirrorSeen = true;
    }
    if (line.startsWith('@@FB') || line.startsWith('@@FR') || line.startsWith('@@FE')) {
      handleFrameLine(line);
      return;
    }
    if (line.startsWith('@@BRIDGE ')) {
      const rest = line.slice(9);
      if (rest.startsWith('connected')) {
        state.portOpen = true;
        addLog('info', 'Porta ' + state.port + ' aberta');
        send('@@HELLO');
      } else if (rest.startsWith('disconnected')) {
        state.portOpen = false;
        addLog('warn', 'Porta serie perdida (' + rest.slice(13) + '); a tentar de novo');
      } else if (rest.startsWith('write-timeout')) {
        if (!state.writeTimeoutLogged) {
          addIssue('error', 'serie', 'O aparelho nao aceita dados pela USB (aplicacao encravada sem ler a porta?)');
          state.writeTimeoutLogged = true;
        }
      } else if (rest.startsWith('waiting')) {
        if (state.portOpen !== false || !state._waitLogged) addLog('debug', 'A aguardar porta: ' + rest.slice(8));
        state._waitLogged = true;
        state.portOpen = false;
      }
      sendStatus();
      return;
    }
    if (line.startsWith('@@')) {
      broadcast('device-raw', line);
      writeLogFile(line);
      const space = line.indexOf(' ');
      const tag = space < 0 ? line : line.slice(0, space);
      const rest = space < 0 ? '' : line.slice(space + 1);
      if (tag === '@@HB') {
        const hb = parseJson(rest);
        if (hb) {
          state.heartbeat = hb;
          state.lastHeartbeatAt = Date.now();
          // O HELLO inicial perde-se se chegar antes de a aplicacao abrir o
          // Serial: pede de novo BOOT/INFO (no maximo a cada 3 s).
          if (!state.info && Date.now() - (state.helloAt || 0) > 3000) {
            state.helloAt = Date.now();
            send('@@HELLO');
          }
          checkHeartbeat(hb);
          broadcast('device-heartbeat', hb);
        }
      } else if (tag === '@@INFO') {
        state.info = parseJson(rest);
        if (state.info && !state.info.shadow) {
          addIssue('error', 'espelho', 'O aparelho nao conseguiu criar a copia do ecra (sem memoria?)');
        }
        sendStatus();
      } else if (tag === '@@BOOT') {
        const boot = parseJson(rest);
        const isNew = !state.boot || JSON.stringify(state.boot) !== JSON.stringify(boot);
        state.boot = boot;
        if (boot && isNew) {
          addLog(boot.abnormal ? 'error' : 'info', 'Arranque: motivo ' + boot.reason +
            (boot.prevScreen ? ', ecra anterior ' + boot.prevScreen : '') +
            (boot.prevKey ? ', ultima tecla ' + boot.prevKey : ''));
          if (boot.abnormal) {
            addIssue('error', 'reinicio', 'Reinicio anormal (' + boot.reason + ')' +
              (boot.prevScreen ? ' no ecra ' + boot.prevScreen : ''),
              'Ultima tecla antes do reinicio: ' + (boot.prevKey || '?'));
          }
        }
        sendStatus();
      } else if (tag === '@@EV') {
        const [type, ...data] = rest.split(' ');
        const value = data.join(' ');
        if (type === 'screen') {
          addLog('event', 'Ecra -> ' + value);
          if (value === 'Menu') state.awaitingMenuHeap = true;
        } else if (type === 'key' || type === 'remote-key') {
          addLog('event', (type === 'key' ? 'Tecla no aparelho: ' : 'Tecla remota: ') + value);
        } else if (type === 'error') {
          addLog('warn', 'Aparelho rejeitou comando: ' + value);
        }
      }
      return;
    }
    const level = classify(line);
    addLog(level, line);
    if (/^Backtrace:/.test(line.trim())) {
      const issue = state.lastPanicIssue || addIssue('error', 'panico', 'Backtrace recebido');
      issue.detail = line;
      decodeBacktrace(line, issue);
    }
  }

  function send(line) {
    if (!state.bridge) return false;
    state.bridge.stdin.write(line + '\n');
    if (line !== '@@PING') broadcast('device-raw', '> ' + line);
    if (line === '@@REBOOT') addLog('info', 'Reinicio pedido ao firmware');
    return true;
  }

  // Arranque fiavel da aplicacao antes de abrir a porta. No Windows, cada
  // reabertura da porta do USB-Serial-JTAG muda DTR/RTS e deixa o ESP32-S3
  // no modo de gravacao; a primeira abertura apos um reinicio por watchdog
  // funciona sempre. Por isso: esptool poe o chip no bootloader (RTS) e
  // sai por watchdog, que arranca a aplicacao; so depois a ponte abre a
  // porta e mantem-na aberta toda a sessao.
  function bootToApp(target) {
    const attempt = (n) => new Promise((resolve) => {
      execFile(PYTHON, [ESPTOOL, '--port', target, '--before', 'default_reset', '--after', 'watchdog_reset',
        '--connect-attempts', '3', 'chip_id'], { timeout: 40000, env: PY.env }, (err, stdout, stderr) => {
        const out = (stdout || '') + (stderr || '');
        if (/watchdog/i.test(out) && /MAC:/.test(out)) { resolve({ ok: true }); return; }
        if (n > 1 && /busy|denied/i.test(out)) { setTimeout(() => attempt(n - 1).then(resolve), 1500); return; }
        resolve({ ok: false, output: out.trim().split('\n').slice(-3).join(' | ') });
      });
    });
    return attempt(6);
  }

  function leaveBootloader(port) {
    const target = port || state.port;
    if (!target) return Promise.resolve({ error: 'Sem porta' });
    connect(target, true);
    return Promise.resolve({ ok: true });
  }

  function scheduleRecovery(reason) {
    if (state.recovering || !state.port) return;
    state.recoveries = (state.recoveries || 0) + 1;
    if (state.recoveries > 3) {
      addIssue('error', 'serie', 'O aparelho nao responde pela USB depois de 3 recuperacoes',
        'Ultimo motivo: ' + reason + '. Confirme que tem o firmware cardputer-os-debug ou cardputer-adv-debug.');
      return;
    }
    addLog('warn', 'Sem resposta do aparelho (' + reason + '); a recuperar pela via esptool');
    connect(state.port, true, true);
  }

  function connect(port, boot, isRecovery) {
    if (!isRecovery) state.recoveries = 0;
    disconnect(true);
    state.port = port;
    if (boot !== false) {
      state.recovering = true;
      addLog('info', 'A arrancar a aplicacao em ' + port + ' (esptool: bootloader e reinicio por watchdog)...');
      sendStatus();
      const token = (state.connectToken = (state.connectToken || 0) + 1);
      bootToApp(port).then((result) => {
        if (token !== state.connectToken) return;
        state.recovering = false;
        if (!result.ok) {
          addIssue('warn', 'arranque', 'Nao consegui reiniciar o aparelho com o esptool; a abrir a porta mesmo assim',
            result.output);
        }
        setTimeout(() => { if (token === state.connectToken) openBridge(port); }, result.ok ? 1200 : 0);
      });
      return;
    }
    openBridge(port);
  }

  function openBridge(port) {
    disconnect(true);
    fs.mkdirSync(LOG_DIR, { recursive: true });
    const stamp = new Date().toISOString().replace(/[:T]/g, '-').slice(0, 19);
    state.logFile = path.join(LOG_DIR, 'device-' + stamp + '.log');
    state.port = port;
    state.info = null;
    state.lastHeartbeatAt = 0;
    state._waitLogged = false;
    state.writeTimeoutLogged = false;
    state.openedAt = Date.now();
    state.mirrorSeen = false;
    const args = ['-u', BRIDGE, port];
    const bridge = spawn(PYTHON, args, { cwd: __dirname, env: PY.env, stdio: ['pipe', 'pipe', 'pipe'] });
    state.bridge = bridge;
    let buffer = '';
    bridge.stdout.on('data', (chunk) => {
      buffer += chunk.toString('utf8');
      let index;
      while ((index = buffer.indexOf('\n')) !== -1) {
        const line = buffer.slice(0, index);
        buffer = buffer.slice(index + 1);
        if (state.bridge === bridge) handleLine(line);
      }
    });
    bridge.stderr.on('data', (chunk) => {
      if (state.bridge === bridge) addLog('error', 'Ponte serie: ' + chunk.toString('utf8').trim());
    });
    bridge.on('error', (error) => {
      if (state.bridge !== bridge) return;
      addLog('error', 'Nao consegui iniciar ' + PYTHON + ': ' + error.message);
      state.bridge = null;
      sendStatus();
    });
    bridge.on('exit', (code) => {
      if (state.bridge !== bridge) return;
      addLog(code ? 'error' : 'info', 'Ponte serie terminou (codigo ' + code + ')');
      state.bridge = null;
      state.portOpen = false;
      sendStatus();
    });
    state.pingTimer = setInterval(() => {
      if (!state.portOpen) return;
      send('@@PING');
      const now = Date.now();
      const lastData = Math.max(state.lastLineAt || 0, state.openedAt || 0);
      // No arranque (antes do primeiro @@ do espelho) o firmware completo com
      // Meshtastic pode ficar mais de 10 s calado (procura de I2C, radio,
      // BLE); so depois de o espelho responder vale o limite curto.
      // O firmware Mesh Kit ("debug mesh") pode bloquear varios segundos
      // depois do arranque (deteccao do GPS, inicio do BLE NimBLE).
      const meshFirmware = Boolean(state.info && /mesh/.test(state.info.fw || ''));
      // Com o espelho pausado (Tempo, Wi-Fi CSI, BLE) a app pode bloquear o
      // loop durante um HTTPS: no teste fisico o TLS ficou ~32 s sem saida,
      // acima do limite de 30 s do firmware mesh, e a ponte reiniciou o
      // aparelho. Nesse estado o limite sobe e a recuperacao so dispara
      // depois de um bloqueio claramente anormal.
      const mirrorPaused = Boolean(state.info && state.info.mirror === false);
      const silenceLimit = !state.mirrorSeen ? 45000 : mirrorPaused ? 75000 : meshFirmware ? 30000 : 7000;
      const silentFor = now - lastData;
      if (mirrorPaused && silentFor > 20000 && !state.pausedWarned) {
        state.pausedWarned = true;
        addIssue('warn', 'pausa', 'Sem dados ha mais de 20 s com o espelho pausado (a app pode estar a aguardar a rede)');
      }
      if (!mirrorPaused) state.pausedWarned = false;
      if (silentFor > silenceLimit) {
        scheduleRecovery('sem dados ha ' + Math.round(silentFor / 1000) + ' s' +
          (mirrorPaused ? ' com o espelho pausado' : ''));
        return;
      }
      const silentHb = state.lastHeartbeatAt && now - state.lastHeartbeatAt > 5000;
      if (silentHb) {
        addIssue('warn', 'batimento', 'Sem batimento do aparelho ha mais de 5 s (bloqueado ou reiniciado?)');
        state.lastHeartbeatAt = 0;
        send('@@HELLO');
      }
    }, 2000);
    addLog('info', 'A ligar a ' + port + '; registo em ' + path.relative(ROOT, state.logFile));
    sendStatus();
  }

  function disconnect(internal) {
    if (!internal) {
      state.connectToken = (state.connectToken || 0) + 1;
      state.recovering = false;
    }
    if (state.pingTimer) clearInterval(state.pingTimer);
    state.pingTimer = null;
    const bridge = state.bridge;
    state.bridge = null;
    state.portOpen = false;
    if (bridge) {
      // Fecha o stdin para a ponte terminar sozinha; depois termina a arvore
      // inteira: o python.exe do PlatformIO e um lancador que corre o Python
      // real num processo filho, e matar so o lancador deixava esse filho
      // orfao com a porta COM aberta.
      try {
        bridge.stdin.write('@@BYE\n');
        bridge.stdin.end();
      } catch (_) { /* ponte ja fechada */ }
      setTimeout(() => killTree(bridge), 1500);
      if (!internal) addLog('info', 'Desligado de ' + state.port);
    }
    if (!internal) sendStatus();
  }

  function listPorts() {
    return new Promise((resolve) => {
      execFile(PYTHON, [BRIDGE, '--list'], { timeout: 8000, env: PY.env }, (err, stdout, stderr) => {
        if (err) {
          resolve({ error: 'Falha a listar portas com ' + PYTHON + ': ' + (stderr || err.message).trim() });
          return;
        }
        resolve({ ports: parseJson(stdout) || [] });
      });
    });
  }

  function snapshot() {
    return {
      status: status(),
      logs: state.logs,
      issues: Array.from(state.issues.values()),
      frame: { w: state.width, h: state.height, fb: state.fb.toString('base64') },
    };
  }

  function clearIssues() {
    state.issues.clear();
    state.lastPanicIssue = null;
    broadcast('device-issues-cleared', {});
  }

  return { connect, disconnect, send, listPorts, snapshot, clearIssues, status, leaveBootloader };
}

module.exports = { createDevice };
