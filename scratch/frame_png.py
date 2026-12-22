import time, serial, base64, zlib, struct, re, sys
p = serial.Serial("COM7", 115200, timeout=0.3)
time.sleep(5); p.reset_input_buffer()
p.write(b"@@HELLO\n"); time.sleep(0.5)
p.write(b"@@FRAME\n")
end = time.time() + 6; buf = b""
while time.time() < end: buf += p.read(65536)
p.close()
lines = buf.decode("utf-8", errors="replace").splitlines()
fbs = [l for l in lines if l.startswith("@@FB ")]
print("cabecalhos @@FB:", fbs[-2:] if fbs else "nenhum")
W, H = 240, 135
# ultimo frame completo: reconstruir a partir de todas as linhas @@FR desse seq
frames = {}
cur = None
for l in lines:
    if l.startswith("@@FB "):
        parts = l.split(" "); cur = parts[1]; frames.setdefault(cur, {"w": int(parts[2]), "h": int(parts[3]), "bpp": 1 if (len(parts) > 5 and parts[5] == "332") else 2, "rows": {}, "end": False})
    elif l.startswith("@@FR ") and cur in frames:
        parts = l.split(" ", 4); y = int(parts[2]); mode = parts[3]; data = base64.b64decode(parts[4]) if len(parts) > 4 else b""
        f = frames[cur]; bpp = f["bpp"]; w = f["w"]
        if mode == "P": px = data
        else:
            px = bytearray(); i = 0; step = 1 + bpp
            while i + step <= len(data): px += data[i+1:i+step] * data[i]; i += step
            px = bytes(px)
        f["rows"][y] = px
    elif l.startswith("@@FE ") and cur in frames: frames[cur]["end"] = True
if not frames: print("sem frames"); sys.exit()
seq = max(frames, key=lambda s: int(s)); f = frames[seq]
print(f"frame {seq}: {f['w']}x{f['h']} bpp={f['bpp']} linhas={len(f['rows'])} fim={f['end']}")
def to_rgb(pix, bpp):
    if bpp == 2:
        v = (pix[0] << 8) | pix[1]
        r, g, b = ((v >> 11) & 31) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31
    else:
        r, g, b = ((pix[0] >> 5) & 7) * 255 // 7, ((pix[0] >> 2) & 7) * 255 // 7, (pix[0] & 3) * 255 // 3
    return bytes((r, g, b))
raw = bytearray()
for y in range(f["h"]):
    row = f["rows"].get(y, b"\x00" * (f["w"] * f["bpp"]))
    raw += b"\x00"
    bp = f["bpp"]
    for x in range(f["w"]):
        raw += to_rgb(row[x*bp:(x+1)*bp] if bp == 2 else row[x:x+1], bp)
def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", f["w"], f["h"], 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b"")
open("scratch/ecra_aparelho.png", "wb").write(png)
print("png: scratch/ecra_aparelho.png", len(png), "bytes")
