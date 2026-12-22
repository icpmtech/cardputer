import time, serial, sys
p = serial.Serial("COM7", 115200, timeout=0.3)
end = time.time() + float(sys.argv[1]); buf = b""
while time.time() < end: buf += p.read(65536)
txt = buf.decode(errors="replace")
lines = [l for l in txt.splitlines() if l.strip()]
print(f"linhas: {len(lines)}")
for l in lines[:70]: print(l[:160])
p.close()
