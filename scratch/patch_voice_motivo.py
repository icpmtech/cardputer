import io
p='D:/cardputer/CardputerOS/Voice.cpp'
s=io.open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert s.count(a)==1, (s.count(a), a[:70])
    s=s.replace(a,b)
rep("""uint8_t vozPisca = 0;
""","""uint8_t vozPisca = 0;
// Motivo do fim da chamada (vem do servidor) e aviso mostrado no ecra de chamada.
char vozMotivo[24] = "";
char vozAviso[24] = "";
uint32_t vozAvisoAte = 0;
""")
rep("""  if (std::strstr(corpo, "pc_liga_aparelho")) return "pc_liga_aparelho";""","""  vozMotivo[0] = '\\0';
  const char* mot = std::strstr(corpo, "\\"motivo\\":\\"");
  if (mot) {
    const char* ini = mot + 10;
    const char* fim = std::strchr(ini, '"');
    if (fim && fim > ini) {
      std::snprintf(vozMotivo, sizeof(vozMotivo), "%.*s", static_cast<int>(min(static_cast<size_t>(fim - ini), sizeof(vozMotivo) - 1)), ini);
    }
  }
  if (std::strstr(corpo, "pc_liga_aparelho")) return "pc_liga_aparelho";""")
rep("""void update() {
#ifdef ARDUINO
  if (WiFi.status() != WL_CONNECTED) return;
""","""// Aviso no ecra de chamada quando o PC recusa ou nao atende a chamada do aparelho.
void vozAvisoDeMotivo() {
  const char* texto = "";
  if (std::strcmp(vozMotivo, "recusada") == 0) texto = "Recusada pelo PC";
  else if (std::strcmp(vozMotivo, "nao_atendida") == 0) texto = "Nao atendida";
  else if (std::strcmp(vozMotivo, "sem_resposta") == 0) texto = "Sem resposta";
  std::snprintf(vozAviso, sizeof(vozAviso), "%s", texto);
  vozAvisoAte = millis() + 4000;
}

void update() {
#ifdef ARDUINO
  if (WiFi.status() != WL_CONNECTED) return;
  if (vozAvisoAte && millis() >= vozAvisoAte) {
    vozAvisoAte = 0;
    vozAviso[0] = '\\0';
    if (view == View::Call) draw();
  }
""")
rep("""  if (std::strcmp(sinal, "livre") == 0) {
    call = CallState::Idle;  // PC desligou, recusou ou o toque expirou""","""  if (std::strcmp(sinal, "livre") == 0) {
    if (call == CallState::Calling) vozAvisoDeMotivo();
    call = CallState::Idle;  // PC desligou, recusou ou o toque expirou""")
rep("""  d.printf("Transporte: %s", transportName());""","""  d.printf("Transporte: %s", transportName());""")
rep("""  d.setCursor(56, 66);
  d.print(state);""","""  d.setCursor(56, 66);
  d.print(vozAvisoAte && vozAviso[0] ? vozAviso : state);""")
rep("""  if (call != CallState::Idle && transport == Transport::Wifi) vozPost("/voz/desligar");""","""  if (call != CallState::Idle && transport == Transport::Wifi) vozPost("/voz/aparelho/desligar");""")
io.open(p,'w',encoding='utf-8',newline='').write(s)
print('ok')
