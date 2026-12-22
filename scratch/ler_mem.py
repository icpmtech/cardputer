import sys, time, serial
p = serial.Serial("COM7", 115200, timeout=0.3)
time.sleep(0.5); p.reset_input_buffer()
for cmd in ["@@MEM", "@@PROC", "@@MEM"]:
    p.write((cmd + "\n").encode()); time.sleep(1.0)
    out = p.read(p.in_waiting or 4096).decode(errors="replace")
    for line in out.splitlines():
        if "@@MEM" in line or "@@PROC" in line: print(line.strip())
    if not any(("@@MEM" in l or "@@PROC" in l) for l in out.splitlines()):
        print(f"(sem resposta a {cmd}) ultimas linhas:", out.strip().splitlines()[-3:])
p.close()
