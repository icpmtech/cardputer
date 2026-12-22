import time, serial
p = serial.Serial("COM7", 115200, timeout=0.3)
def ler(t):
    end = time.time() + t; buf = b""
    while time.time() < end: buf += p.read(65536)
    return buf.decode(errors="replace")
p.reset_input_buffer(); p.write(b"@@REBOOT\n"); ler(9)
def cmd(c, t=0.6):
    p.write((c + "\n").encode()); out = ler(t)
    return [l for l in out.splitlines() if l.startswith(("[I]", "[E]", "[W]", "@@MEM")) or "ham" in l]
print("reserva/wifi no arranque:", [l for l in cmd("@@MEM", 0.5)])
for c in ["q"]: print("q:", cmd("@@KEY " + c, 1.2))
for c in "IM98": cmd("@@KEY " + c, 0.3)
print("enter A:", cmd("@@KEY \r", 1.0))
for c in "IM58": cmd("@@KEY " + c, 0.3)
print("enter B:", cmd("@@KEY \r", 1.0))
print("mem:", cmd("@@MEM", 0.8))
p.close()
