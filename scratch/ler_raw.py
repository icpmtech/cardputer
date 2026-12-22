import time, serial
p = serial.Serial("COM7", 115200, timeout=0.5)
p.dtr = False; p.rts = False
time.sleep(0.3)
buf = b""
t0 = time.time()
while time.time() - t0 < 4:
    buf += p.read(4096)
print("arranque bytes:", len(buf)); print(buf[-600:].decode(errors="replace"))
for cmd in ["@@HELLO", "@@MEM", "@@PROC"]:
    p.write((cmd + "\n").encode()); time.sleep(1.5)
    out = p.read(8192).decode(errors="replace")
    print(f"--- {cmd}:"); print("\n".join(l for l in out.splitlines() if "@@" in l or "[E]" in l)[:1200] or out[-300:])
p.close()
