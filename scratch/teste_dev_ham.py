import time, serial
p = serial.Serial("COM7", 115200, timeout=0.3)
def ler(t=1.5):
    end = time.time() + t; buf = b""
    while time.time() < end: buf += p.read(8192)
    return buf.decode(errors="replace")
time.sleep(4); ler(3)
def cmd(c, t=1.2):
    p.write((c + "\n").encode()); out = ler(t)
    return [l for l in out.splitlines() if l.startswith(("[I]", "[E]", "[W]", "@@MEM", "@@BOOT", "@@HB"))]
print("ARRANQE:", [l for l in cmd("@@HELLO", 2) if "@@BOOT" in l or "[E]" in l][:2])
print("MEM:", cmd("@@MEM", 1)[:1])
print("CALC abrir:", cmd("@@KEY e", 1.5))
for c in "145000": cmd("@@KEY " + c, 0.4)
print("ENTER:", cmd("@@KEY \x0d", 1) or "(ver @@HB)")
print("MEM apos calc:", cmd("@@MEM", 1)[:1])
print("LOC abrir:", cmd("@@KEY q", 1.0))
p.close()
