import time, serial, sys
p = serial.Serial("COM7", 115200, timeout=0.3)
def ler(t):
    end = time.time() + t; buf = b""
    while time.time() < end: buf += p.read(65536)
    return buf.decode("utf-8", errors="replace")
p.reset_input_buffer(); p.write(b"@@REBOOT\n"); ler(9)
def k(s, t=0.35):
    for c in s:
        p.write(("@@KEY " + ("\r" if c == "\n" else c) + "\n").encode()); ler(t)
k("e", 1.0)            # pagina 2
k("q", 1.0)            # Localizador
k("IM98"); k("\n", 0.8)
k("IM58"); k("\n", 1.0)
p.close()
