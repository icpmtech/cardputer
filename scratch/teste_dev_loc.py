import time, serial
p = serial.Serial("COM7", 115200, timeout=0.3)
def ler(t):
    end = time.time() + t; buf = b""
    while time.time() < end: buf += p.read(65536)
    return buf.decode(errors="replace")
ler(6)  # arranque (a abertura da porta reinicia o aparelho)
log = []
def cmd(c, t=0.5):
    p.write((c + "\n").encode()); out = ler(t)
    log.extend(l for l in out.splitlines() if l.startswith(("[I]", "[E]", "[W]", "@@MEM", "@@BOOT")) or "PANIC" in l or "Guru" in l)
for c in "IM98": cmd("@@KEY " + c, 0.3)
cmd("@@KEY q", 1.0)
for c in "IM98": cmd("@@KEY " + c, 0.3)
cmd("@@KEY \r", 0.8)
for c in "IM58": cmd("@@KEY " + c, 0.3)
cmd("@@KEY \r", 1.0)
cmd("@@MEM", 1.0)
print("\n".join(log[-20:]))
p.close()
