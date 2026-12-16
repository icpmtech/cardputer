'use strict';

// Testa a variante Mesh Kit do emulador (Build-Emulator.ps1 -Variant mesh):
// a app Meshtastic real (MeshUi.cpp) com o core simulado (MeshtasticSim.cpp).
// Percorre o mesmo fluxo do guia oficial do Mesh Kit: definir a regiao,
// enviar e receber no canal, escolher o destino com TAB, criar um canal,
// responder a uma mensagem direta e mudar o nome do no.
const assert = require('node:assert/strict');
const path = require('node:path');
const { spawnSync } = require('node:child_process');

const root = path.resolve(__dirname, '..', '..');
const executable = process.env.EMULATOR_MESH_EXE || path.join(root, '.pio', 'host-tests', 'emulator_mesh.exe');

// Cada passo tem um nome; o estado depois do passo e state(nome).
const steps = [
  ['abrirAudioLauncher', 'KEY v'],
  ['audioIp', 'KEY i'], ['audioIp1', 'KEY 1'], ['audioIp2', 'KEY .'],
  ['audioIp3', 'KEY 2'], ['audioIpGuardado', 'SPECIAL ENTER'],
  ['audioChave', 'KEY k'], ['audioChave1', 'KEY a'],
  ['audioChaveInvalida', 'SPECIAL ENTER'], ['audioChaveCancelar', 'SPECIAL FN_DEL'],
  ['audioEnviar', 'KEY s'],
  ['sairAudioLauncher', 'SPECIAL DEL'],
  ['abrir', 'KEY 6'],
  ['tentar', 'KEY x'], ['tentarEnter', 'SPECIAL ENTER'],    // envio sem regiao
  ['menu', 'SPECIAL ENTER'],                                  // menu Definicoes
  ['menuRegiao', 'SPECIAL DOWN'], ['regioes', 'SPECIAL ENTER'],
  ['us', 'SPECIAL DOWN'], ['eu', 'SPECIAL DOWN'],
  ['regiaoGravada', 'SPECIAL ENTER'],
  ['nos', 'MESH node'], ['nos2', 'MESH node'],
  ['escrever', 'KEY O'], ['escrever2', 'KEY i'], ['ponto', 'KEY .'],
  ['enviado', 'SPECIAL ENTER'],                               // pagina Mensagens
  ['recebida', 'MESH msg'],
  ['tab', 'SPECIAL TAB'], ['destinoAna', 'SPECIAL DOWN'], ['escolhido', 'SPECIAL ENTER'],
  ['dm1', 'KEY o'], ['dm2', 'KEY k'], ['dmEnviada', 'SPECIAL ENTER'],
  ['paginaNos', 'SPECIAL RIGHT'],
  ['selecionarAna', 'SPECIAL DOWN'], ['acoesAna', 'SPECIAL ENTER'],
  ['menuDiretaAna', 'SPECIAL DOWN'], ['menuDetalhesAna', 'SPECIAL DOWN'],
  ['detalhesAna', 'SPECIAL ENTER'], ['voltarNos', 'SPECIAL DEL'],
  ['acoesWifi', 'SPECIAL ENTER'], ['wifiItem1', 'SPECIAL DOWN'],
  ['wifiItem2', 'SPECIAL DOWN'], ['wifiItem3', 'SPECIAL DOWN'],
  ['paginaWifi', 'SPECIAL ENTER'], ['pesquisarWifi', 'SPECIAL ENTER'],
  ['selecionarWifi', 'SPECIAL DOWN'], ['voltarWifi', 'SPECIAL DEL'],
  ['radar', 'SPECIAL RIGHT'], ['radarPerto', 'SPECIAL UP'],
  ['mapa', 'SPECIAL RIGHT'], ['mapaZoom', 'SPECIAL UP'], ['mapaMover', 'KEY d'],
  ['menuMapa', 'SPECIAL ENTER'], ['mapa1', 'SPECIAL DOWN'], ['mapaProximo', 'SPECIAL DOWN'],
  ['centradoNo', 'SPECIAL ENTER'],
  ['paginaLora', 'SPECIAL RIGHT'],
  ['paginaCanais', 'SPECIAL RIGHT'],
  ['menuCanal', 'SPECIAL ENTER'], ['novoCanal1', 'SPECIAL DOWN'], ['novoCanal2', 'SPECIAL DOWN'],
  ['nomeCanal', 'SPECIAL ENTER'], ['c1', 'KEY E'], ['c2', 'KEY q'], ['c3', 'KEY u'],
  ['canalCriado', 'SPECIAL ENTER'],
  ['canal1', 'SPECIAL DOWN'], ['acoesCanal1', 'SPECIAL ENTER'], ['enviarCanal', 'SPECIAL DOWN'],
  ['paraCanal', 'SPECIAL ENTER'], ['k1', 'KEY h'], ['k2', 'KEY i'], ['enviadaCanal', 'SPECIAL ENTER'],
  ['direta', 'MESH dm'],
  ['menuMsg', 'SPECIAL ENTER'], ['responder', 'SPECIAL DOWN'], ['resposta', 'SPECIAL ENTER'],
  ['r1', 'KEY s'], ['r2', 'KEY i'], ['respondida', 'SPECIAL ENTER'],
  ['inicio', 'SPECIAL DEL'],
  ['definicoes', 'SPECIAL ENTER'],
  ['d1', 'SPECIAL DOWN'], ['d2', 'SPECIAL DOWN'], ['d3', 'SPECIAL DOWN'], ['d4', 'SPECIAL DOWN'],
  ['d5', 'SPECIAL DOWN'], ['nomeCurto', 'SPECIAL DOWN'], ['editarNome', 'SPECIAL ENTER'],
  ['apagar1', 'SPECIAL DEL'], ['apagar2', 'SPECIAL DEL'], ['apagar3', 'SPECIAL DEL'],
  ['apagar4', 'SPECIAL DEL'], ['n1', 'KEY P'], ['n2', 'KEY M'], ['nomeGravado', 'SPECIAL ENTER'],
  ['memoria', 'SPECIAL LEFT'],
  ['menuMemoria', 'SPECIAL ENTER'], ['apagarMsgs', 'SPECIAL DOWN'], ['msgsApagadas', 'SPECIAL ENTER'],
  ['menuMemoria2', 'SPECIAL ENTER'], ['m1', 'SPECIAL DOWN'], ['apagarNos', 'SPECIAL DOWN'],
  ['confirmar', 'SPECIAL ENTER'], ['sim', 'SPECIAL DOWN'], ['nosApagados', 'SPECIAL ENTER'],
  ['voltaInicio', 'SPECIAL RIGHT'],
  ['menuAudio', 'SPECIAL ENTER'], ['selecionarAudio', 'SPECIAL UP'],
  ['audioLab', 'SPECIAL ENTER'], ['voltarAudio', 'SPECIAL DEL'],
  ['semCap', 'MESH nocap'],
  ['tentarSemCap', 'KEY a'], ['recusaSemCap', 'SPECIAL ENTER'],
  ['semGps', 'MESH nogps'], ['g1', 'SPECIAL RIGHT'], ['g2', 'SPECIAL RIGHT'],
  ['radarSemGps', 'SPECIAL RIGHT'],
  ['g3', 'SPECIAL LEFT'], ['g4', 'SPECIAL LEFT'], ['g5', 'SPECIAL LEFT'],
  ['down', 'MESH down'],
  ['sair', 'SPECIAL DEL'],
  // Sub-GHz (Cap CC1101): com o core parado o CAP simulado responde.
  ['subghz', 'KEY r'], ['subghzPico', 'KEY p'], ['subghzSair', 'SPECIAL DEL'],
  // Com o Cap LoRa a responder (radio pronto), a app recusa: mesmo CS G5.
  ['loraPronto', 'MESH ready'], ['subghzLoRa', 'KEY r'], ['subghzFim', 'SPECIAL DEL'],
];
const commands = steps.map(([, command]) => command).concat('QUIT');
const result = spawnSync(executable, [], {
  cwd: root,
  env: { ...process.env, PATH: 'C:\\msys64\\ucrt64\\bin' + path.delimiter + process.env.PATH },
  input: commands.join('\n') + '\n',
  encoding: 'utf8',
  maxBuffer: 64 * 1024 * 1024,
});
if (result.error) throw result.error;
assert.equal(result.status, 0, result.stderr);
const states = result.stdout.trim().split('\n').map((line) => JSON.parse(line));
assert.equal(states.length, commands.length);
// states[0] e o arranque; o estado depois do passo i e states[i + 1].
const byName = new Map(steps.map(([name], index) => [name, states[index + 1]]));
const state = (name) => byName.get(name);
const text = (name) => state(name).ops.filter((op) => op.kind === 'text').map((op) => op.text);
const has = (name, fragment) => text(name).some((line) => line.includes(fragment));
const check = (name, fragment) => assert(has(name, fragment), `${name}: falta "${fragment}" em ${JSON.stringify(text(name))}`);

assert.equal(states[0].variant, 'mesh');
assert(states[0].ops.some((op) => op.kind === 'text' && op.text === 'Meshtastic'), 'o launcher tem Meshtastic');
check('abrirAudioLauncher', 'Audio Lab experimental');
check('audioIp', 'IP do computador');
check('audioIpGuardado', 'IP: 1.2');
check('audioChave1', '*');
assert(!text('audioChave1').includes('a'), 'a chave nao deve aparecer no ecra');
check('audioChaveInvalida', 'Chave: 32 digitos hex.');
check('audioChaveCancelar', 'Audio Lab experimental');
check('audioEnviar', 'Wi-Fi indisponivel no emulador.');
assert.equal(state('sairAudioLauncher').screen, 'Menu');
check('sairAudioLauncher', 'Audio Lab');
check('selecionarAudio', '> Audio Lab <');
check('audioLab', 'Audio Lab experimental');
check('audioLab', 'I IP  K chave  S enviar Wi-Fi');
check('audioLab', 'LoRa audio e BLE indisponiveis.');
check('voltarAudio', 'Inicio');

// Estado de fabrica: sem regiao nao se transmite.
assert.equal(state('abrir').screen, 'Meshtastic');
check('abrir', 'Inicio');
check('abrir', 'Regiao: nao definida');
check('abrir', 'Defina a regiao LoRa: ENTER >');
check('tentar', 'Nova mensagem');
check('tentarEnter', 'Defina a regiao LoRa primeiro.');
assert.equal(state('tentarEnter').meshQueued, 0);

// Menu de definicoes ao estilo oficial e escolha da regiao.
check('menu', 'Definicoes');
check('menu', '> Back <');
check('menuRegiao', '> Regiao LoRa <');
check('regioes', 'EU_868');
assert(!has('regioes', 'EU_433'), 'regioes de 433 MHz nao cabem no CAP');
check('eu', '> EU_868 <');
check('regiaoGravada', 'Regiao: EU_868  LongFast');
check('regiaoGravada', 'Regiao gravada.');
assert.equal(state('regiaoGravada').meshRegion, 3);

// Escrever comeca com qualquer tecla; ponto e texto, nao seta.
check('escrever', 'Para: #LongFast');
check('ponto', 'Oi.');
check('enviado', 'Mensagens');
check('enviado', 'eu > #LongFast');
check('enviado', 'Mensagem colocada na fila.');
assert.equal(state('enviado').meshQueued, 1);
assert.equal(state('enviado').meshLast, 'Oi.');
assert.equal(state('enviado').meshTo, 0xFFFFFFFF);

// Rececao: aviso e historico.
check('recebida', 'ANA1 > #LongFast');
check('recebida', 'Ola da malha! Recebes-me?');
check('recebida', 'Nova de ANA1');

// TAB escolhe o destino: canais e nos.
check('tab', 'Destino');
check('tab', '> #LongFast <');
check('destinoAna', '> @ANA1 Ana Lisboa <');
check('escolhido', 'Para: @ANA1');
assert.equal(state('dmEnviada').meshTo, 0xA11C);
assert.equal(state('dmEnviada').meshLast, 'ok');
check('dmEnviada', 'eu > @ANA1');

// Paginas Nos e LoRa.
check('paginaNos', 'Nos');
check('paginaNos', 'Rui Base Mov');
check('paginaNos', '(eu)');
check('menuDetalhesAna', '> Detalhes do no <');
check('detalhesAna', 'No ANA1');
check('detalhesAna', 'SNR: 6.5 dB  saltos: 0');
check('detalhesAna', 'Bateria: 73%');
check('detalhesAna', 'Tensao: 3.90 V');
check('detalhesAna', 'Canal 0: ok');
check('paginaWifi', 'Pontos de acesso, sem localizacao.');
check('paginaWifi', 'Pode desligar BLE ate reiniciar.');
check('pesquisarWifi', 'Rede exemplo -53 dBm C6 prot');
check('selecionarWifi', '> Visitantes -78 dBm C11 aberta');
// Radar: distancia e rumo a partir da minha posicao; rede pelos saltos.
check('radar', 'Radar');
check('radar', 'No   Dist Rumo');
check('radar', '5.0k auto');
assert(text('radar').some((line) => /^ANA1 +1\.\dk +3\d\d$/.test(line)), `radar: ANA1 a noroeste ${JSON.stringify(text('radar'))}`);
assert(text('radar').some((line) => /^RUI +2\.\dk +1\d\d$/.test(line)), `radar: RUI a sudeste ${JSON.stringify(text('radar'))}`);
assert(state('radar').ops.some((op) => op.kind === 'circle'), 'radar tem aneis');
assert(state('radar').ops.some((op) => op.kind === 'line' && op.color === 0x0320), 'radar liga vizinhos diretos');
check('radarPerto', '2.0k');
assert(!has('radarPerto', 'auto'), 'alcance manual');

// Mapa OpenStreetMap: sem mosaicos no emulador, grelha com os nos.
check('mapa', 'Mapa');
check('mapa', 'z12');  // zoom ajustado para caberem ANA1 e RUI
check('mapa', '(c) OpenStreetMap');
check('mapa', 'RUI');
assert(state('mapa').ops.some((op) => op.kind === 'line' && op.color === 0x8410), 'grelha sem mosaicos');
check('mapa', 'ANA1');
check('mapaZoom', 'z13');
check('mapaMover', 'z13');
assert.equal(state('mapaMover').screen, 'Meshtastic');
assert(!has('mapaMover', 'Nova mensagem'), 'WASD move o mapa, nao abre mensagem');
check('menuMapa', '> Back <');
check('mapaProximo', '> Proximo no <');
check('centradoNo', 'Centrado em ANA1');

check('paginaLora', 'Faixa: 869.400-869.650 MHz');
check('paginaLora', 'Ciclo de emissao: 10%');
check('paginaLora', 'Pre-definicao: LongFast');

// Canais: o primario e um novo secundario com chave propria.
check('paginaCanais', '0 P #LongFast');
check('paginaCanais', '1   (livre)');
check('novoCanal2', '> Novo canal <');
check('nomeCanal', 'Novo canal');
check('canalCriado', 'Canal 1 criado.');
check('canalCriado', '1 S #Equ');
check('canalCriado', 'chave propria');
check('enviarCanal', '> Enviar neste canal <');
check('paraCanal', 'Para: #Equ');
assert.equal(state('enviadaCanal').meshChannel, 1);
assert.equal(state('enviadaCanal').meshLast, 'hi');

// Mensagem direta recebida e resposta direta ao remetente.
check('direta', 'RUI > @eu');
check('responder', '> Responder <');
check('resposta', 'Para: @RUI');
assert.equal(state('respondida').meshTo, 0xB0B0);
assert.equal(state('respondida').meshLast, 'si');

// DEL volta a pagina anterior (Mensagens -> Inicio).
check('inicio', 'Inicio');
assert.equal(state('inicio').screen, 'Meshtastic');
check('nomeCurto', '> Nome curto <');
check('editarNome', 'Nome curto');
check('editarNome', 'CARD');
check('nomeGravado', 'Nome gravado.');
check('nomeGravado', 'Cardputer (PM)');

// Memoria: numeros do aparelho e limpeza.
check('memoria', 'Memoria');
check('memoria', 'RAM livre: 71 KB de 300 KB');
check('memoria', 'Nos: 3/80');
check('memoria', 'Mensagens: 6/12 RAM, no microSD');
check('memoria', 'Mapa PNG: ok  HTTPS: ok');
check('apagarMsgs', '> Apagar mensagens <');
check('msgsApagadas', 'Mensagens apagadas.');
check('msgsApagadas', 'Mensagens: 0/12');
check('apagarNos', '> Apagar nos <');
check('confirmar', 'Apagar todos os nos?');
check('nosApagados', 'Lista de nos apagada.');
check('nosApagados', 'Nos: 1/80');
check('voltaInicio', 'Inicio');

// Sem CAP: recusa o envio.
check('semCap', 'Radio: indisponivel');
check('semCap', 'CAP LoRa indisponivel');
check('recusaSemCap', 'Radio indisponivel ou TX desativada.');
check('radarSemGps', 'Sem posicao propria.');
check('radarSemGps', 'Satelites em vista: 0');
check('down', 'Core Meshtastic indisponivel.');
assert.equal(state('sair').screen, 'Menu');

check('subghz', 'SUB-GHZ | ESPECTRO');
check('subghz', 'Ant433');
assert.equal(state('subghz').screen, 'SubGhz');
check('subghzPico', '> 433.9');
assert.equal(state('subghzSair').screen, 'Menu');
check('subghzLoRa', 'Cap LoRa ligado: troque pelo CC1101.');
assert.equal(state('subghzFim').screen, 'Menu');

console.log('PASS: emulador Mesh Kit (regiao, envio, rececao, destino, canais, mensagem direta, nome, radar, mapa, memoria, sem CAP, Sub-GHz)');
