import time, serial
p = serial.Serial("COM7", 115200, timeout=0.3)
def ler(t):
    end = time.time() + t; buf = b""
    while time.time() < end: buf += p.read(65536)
    return buf.decode("utf-8", errors="replace")
p.reset_input_buffer()
p.write(b"@@KEY 3\n"); ler(0.8)   # tecla que muda de ecra (Sobre) no menu, se estiver na pagina 1
p.write(b"@@HELLO\n"); ler(0.5)
hb = [l for l in ler(2.0).splitlines() if l.startswith("@@HB")]
print(hb[-1][:240] if hb else "sem HB")
p.write(b"@@FRAME\n"); out = ler(2.0)
p.close()
print([l[:60] for l in out.splitlines() if l.startswith("@@FB")][-1:])
