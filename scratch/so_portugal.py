import re
p = "CardputerOS/Gps.cpp"
s = open(p, encoding="utf-8").read()

# 1) constantes: so Portugal
s = s.replace('constexpr char MAPA_EUROPA[] = "/mapa-europa.bin";    // MAP2: tiles de 10 graus (OSM)\n', '')
s = s.replace('constexpr char MAPA_PORTUGAL[] = "/mapa-portugal.bin";  // MAP1: formato antigo (reserva)',
              'constexpr char MAPA_PORTUGAL[] = "/mapa-portugal.bin";  // MAP1: linhas do OSM (fronteira e costa)')

# 2) zoom inicial de Portugal
s = s.replace('float mapaZoom = 4.0f;  // pixels por grau de latitude (4 mostra a Europa; + aproxima)',
              'float mapaZoom = 18.0f;  // pixels por grau de latitude (18 mostra Portugal inteiro)')

# 3) remover o leitor MAP2 (tiles) e reescrever desenharMapa
a = s.index("// Formato MAP2 (tiles)")
b = s.index("void desenharMapa() {")
s = s[:a] + s[b:]
a = s.index("void desenharMapa() {")
b = s.index("}  // namespace", a)
novo = '''void desenharMapa() {
  Ui::frame("GPS | MAPA DE PORTUGAL", "M: GPS  +/-: zoom  BACKSPACE: menu");
  auto& d = M5Cardputer.Display;
  d.fillRect(0, MAPA_TOP, 240, MAPA_ALTURA, 0x0000);
  double lat0 = 39.6;  // centro de Portugal quando nao ha posicao
  double lon0 = -8.0;
  double lat = 0.0;
  double lon = 0.0;
  const bool tem = posicaoAtual(lat, lon);
  if (tem) {
    lat0 = lat;
    lon0 = lon;
  }
  const VistaMapa vista{lat0, lon0, std::cos(lat0 * 3.14159265358979 / 180.0), mapaZoom,
                        120, MAPA_TOP + MAPA_ALTURA / 2, &d};
  d.setClipRect(0, MAPA_TOP, 240, MAPA_ALTURA);
  bool lido = false;
  File f = SD.open(MAPA_PORTUGAL, FILE_READ);
  if (f) {
    uint8_t cabecalho[12];
    if (f.read(cabecalho, sizeof(cabecalho)) == sizeof(cabecalho) &&
        std::memcmp(cabecalho, "MAP1", 4) == 0) {
      lido = true;
      const uint32_t linhas = le32Mapa(cabecalho + 4);
      for (uint32_t i = 0; i < linhas && f.available(); ++i) {
        uint8_t contagem[2];
        if (f.read(contagem, 2) != 2) break;
        const uint16_t n = static_cast<uint16_t>(contagem[0] | (contagem[1] << 8));
        double pla = 0.0;
        double plo = 0.0;
        bool anterior = false;
        for (uint16_t k = 0; k < n; ++k) {
          uint8_t par[8];
          if (f.read(par, sizeof(par)) != sizeof(par)) break;
          const double la = static_cast<int32_t>(le32Mapa(par)) / 1e5;
          const double lo = static_cast<int32_t>(le32Mapa(par + 4)) / 1e5;
          if (anterior) desenharSegmento(vista, pla, plo, la, lo);
          pla = la;
          plo = lo;
          anterior = true;
        }
      }
    }
    f.close();
  }
  d.clearClipRect();
  d.setTextColor(0xFFFF, 0x0000);
  if (!lido) {
    d.setCursor(3, MAPA_TOP + 6);
    d.print("Sem /mapa-portugal.bin no cartao.");
  } else {
    d.setCursor(3, MAPA_TOP + MAPA_ALTURA - 10);
    d.print("(c) OpenStreetMap contributors");
  }
  if (tem) {
    d.fillCircle(vista.cx, vista.cy, 3, MAPA_POSICAO);
  } else {
    d.setCursor(150, MAPA_TOP + 6);
    d.print("Sem GPS");
  }
}
'''
s = s[:a] + novo + s[b:]

# 4) zoom minimo para Portugal
s = s.replace("if (mapaZoom < 1.5f) mapaZoom = 1.5f;", "if (mapaZoom < 4.0f) mapaZoom = 4.0f;")
open(p, "w", encoding="utf-8", newline="\n").write(s)
print("ok", "MAP2" in s, "MAPA_EUROPA" in s, "desenharMap2" in s)
