import time, serial
p = serial.Serial("COM7", 115200, timeout=0.3)
time.sleep(4); p.reset_input_buffer(); p.write(b"@@HELLO\n")
end = time.time() + 4; buf = b""
while time.time() < end: buf += p.read(65536)
p.close()
hb = [l for l in buf.decode("utf-8", errors="replace").splitlines() if l.startswith("@@HB") or "@@INFO" in l or "espelho" in l]
for l in hb[-3:]: print(l[:260])
