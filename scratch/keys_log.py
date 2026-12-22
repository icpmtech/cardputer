import time, serial
p = serial.Serial("COM7", 115200, timeout=0.3)
p.reset_input_buffer()
allog = []
def ler(t):
    end = time.time() + t; buf = b""
    while time.time() < end: buf += p.read(65536)
    s = buf.decode("utf-8", errors="replace"); allog.extend(l for l in s.splitlines() if l.startswith(("[I]","[E]","[W]","@@")) and not l.startswith("@@HB") and not l.startswith("@@FB") and not l.startswith("@@FR") and not l.startswith("@@FE"))
p.write(b"@@HELLO\n"); ler(1.0)
for c in ["e", "q"]:
    p.write(("@@KEY " + c + "\n").encode()); ler(1.0)
p.write(b"@@FRAME\n"); ler(2.0)
p.close()
print("\n".join(allog[-15:]))
