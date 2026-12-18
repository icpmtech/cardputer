import re,io
p='D:/cardputer/tools/emulador/voz.js'
s=io.open(p,encoding='utf-8').read()
def rep(a,b,n=1):
    global s
    assert s.count(a)==n, (s.count(a), a[:60])
    s=s.replace(a,b)
rep("""function mudaSinal(estado, de) {
  sinal = { estado, desde: Date.now(), de: de || '' };""","""// motivo: porque acabou a chamada (recusada, nao_atendida, sem_resposta, cancelada,
// recusada_aparelho) ou '' quando nao ha motivo.
function mudaSinal(estado, de, motivo) {
  sinal = { estado, desde: Date.now(), de: de || '', motivo: motivo || '' };""")
rep("""let sinal = { estado: 'livre', desde: Date.now(), de: '' };""","""let sinal = { estado: 'livre', desde: Date.now(), de: '', motivo: '' };""")
rep("""      && Date.now() - sinal.desde > RING_TIMEOUT_MS) mudaSinal('livre');""","""      && Date.now() - sinal.desde > RING_TIMEOUT_MS) {
    // Sem resposta: o PC chamou e o aparelho nao atendeu, ou o aparelho chamou e o PC nao atendeu.
    mudaSinal('livre', '', sinal.estado === 'pc_liga_aparelho' ? 'sem_resposta' : 'nao_atendida');
  }""")
rep("""    sendJson(res, { estado: sinalAtual().estado, de: sinalAtual().de });""","""    sendJson(res, { estado: sinalAtual().estado, de: sinalAtual().de, motivo: sinalAtual().motivo });""")
rep("""  if (req.method === 'POST' && url === '/voz/desligar') {
    mudaSinal('livre');
    sendJson(res, sinalAtual());
    return true;
  }""","""  // PC desliga: se o aparelho estava a chamar, o PC recusou a chamada.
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
  }""")
io.open(p,'w',encoding='utf-8',newline='').write(s)
print('ok')
