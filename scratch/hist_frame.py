import time, serial, base64, collections
p = serial.Serial("COM7", 115200, timeout=0.3)
time.sleep(3); p.reset_input_buffer(); p.write(b"@@FRAME\n")
end = time.time() + 5; buf = b""
while time.time() < end: buf += p.read(65536)
p.close()
lines = buf.decode("utf-8", errors="replace").splitlines()
hist = collections.Counter(); modes = collections.Counter(); nrows = 0; sample = None
for l in lines:
    if l.startswith("@@FR "):
        parts = l.split(" ", 4); modes[parts[3]] += 1; data = base64.b64decode(parts[4])
        nrows += 1
        if parts[3] == "P": hist.update(data)
        else:
            i = 0
            while i + 2 <= len(data): hist[data[i+1]] += data[i]; i += 2
        if sample is None: sample = (parts[2], parts[3], len(data), data[:12].hex())
print("linhas:", nrows, "modos:", dict(modes))
print("valores de pixel mais frequentes:", hist.most_common(6))
print("amostra:", sample)
