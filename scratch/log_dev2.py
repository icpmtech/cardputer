import time, serial, sys
p = serial.Serial("COM7", 115200, timeout=0.3)
time.sleep(0.5); p.reset_input_buffer()
p.write(b"@@REBOOT\n")
end = time.time() + float(sys.argv[1]); buf = b""
while time.time() < end: buf += p.read(65536)
lines = [l for l in buf.decode(errors="replace").splitlines() if l.strip() and "@@HB" not in l]
print(f"linhas: {len(lines)}")
for l in lines[:90]: print(l[:170])
p.close()
