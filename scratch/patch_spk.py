import io
def patch(p, a, b):
    s = io.open(p, encoding='utf-8').read()
    assert s.count(a) == 1, (p, s.count(a))
    io.open(p, 'w', encoding='utf-8', newline='').write(s.replace(a, b))
    print('ok', p)
CFG = """  // Tarefa do altifalante (M5Unified): pilha = 1536 + dma_buf_len*4. Com 256 estourava
  // ao escrever um log (canario, PANIC). 512 x 4 da pilha maior e a mesma memoria DMA.
  auto speakerCfg = M5Cardputer.Speaker.config();
  speakerCfg.dma_buf_len = 512;
  speakerCfg.dma_buf_count = 4;
  M5Cardputer.Speaker.config(speakerCfg);
"""
patch('D:/cardputer/CardputerOS/Sound.cpp',
      "  speakerReady = M5Cardputer.Speaker.begin();",
      CFG + "  speakerReady = M5Cardputer.Speaker.begin();")
patch('D:/cardputer/CardputerOS/Voice.cpp',
      "  if (!M5Cardputer.Mic.begin() || !M5Cardputer.Speaker.begin()) return false;",
      CFG.replace("\n  ", "\n  ").replace("  // Tarefa", "  // Tarefa", 1) + "  if (!M5Cardputer.Mic.begin() || !M5Cardputer.Speaker.begin()) return false;")
