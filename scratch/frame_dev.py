import time, serial, re
p = serial.Serial("COM7", 115200, timeout=0.3)
def ler(t):
    end = time.time() + t; buf = b""
    while time.time() < end: buf += p.read(65536)
    return buf.decode(errors="replace")
ler(1)
p.write(b"@@FRAME\n"); out = ler(3)
txt = re.findall(r'"text":"([^"]*)"', out)
print("frames linhas:", len(out.splitlines()), "| textos:", txt[:40])
print("amostra:", out[:300].replace("\n"," | "))
p.close()
