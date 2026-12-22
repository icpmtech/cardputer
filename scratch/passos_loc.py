import time, serial, base64, zlib, struct, sys
p = serial.Serial("COM7", 115200, timeout=0.3)
def ler(t):
    end = time.time() + t; buf = b""
    while time.time() < end: buf += p.read(65536)
    return buf.decode("utf-8", errors="replace")
def png_de(lines, out):
    frames = {}; cur = None
    for l in lines:
        if l.startswith("@@FB "):
            q = l.split(" "); cur = q[1]; frames[cur] = {"w": int(q[2]), "h": int(q[3]), "bpp": 1 if (len(q) > 5 and q[5] == "332") else 2, "rows": {}}
        elif l.startswith("@@FR ") and cur in frames:
            q = l.split(" ", 4); y = int(q[2]); mode = q[3]; data = base64.b64decode(q[4]); f = frames[cur]; bpp = f["bpp"]
            if mode == "P": px = data
            else:
                px = bytearray(); i = 0
                while i + 1 + bpp <= len(data): px += data[i+1:i+1+bpp] * data[i]; i += 1 + bpp
                px = bytes(px)
            f["rows"][y] = px
    if not frames: return False
    seq = max(frames, key=lambda s: int(s)); f = frames[seq]
    raw = bytearray()
    for y in range(f["h"]):
        row = f["rows"].get(y, b"\x00" * (f["w"] * f["bpp"])); raw += b"\x00"
        for x in range(f["w"]):
            if f["bpp"] == 2:
                v = (row[x*2] << 8) | row[x*2+1]; raw += bytes((((v>>11)&31)*255//31, ((v>>5)&63)*255//63, (v&31)*255//31))
            else:
                b = row[x]; raw += bytes((((b>>5)&7)*255//7, ((b>>2)&7)*255//7, (b&3)*255//3))
    def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    open(out, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", f["w"], f["h"], 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b""))
    return True
def captura(nome):
    p.write(b"@@FRAME\n"); time.sleep(0.2)
    out = ler(2.5).splitlines()
    ok = png_de(out, f"scratch/passo_{nome}.png"); print(nome, "ok" if ok else "sem frame")
def tecla(c, t=1.0):
    p.write(("@@KEY " + c + "\n").encode()); ler(t)
p.reset_input_buffer(); p.write(b"@@REBOOT\n"); ler(9)
p.write(b"@@HELLO\n"); ler(1.0)
captura("1_menu")
tecla("q", 1.2); captura("3_localizador")
tecla("I", 0.4); tecla("M", 0.4); tecla("9", 0.4); tecla("8", 0.4); captura("4_digitado_A")
p.write(b"@@SPECIAL ENTER\n"); ler(1.0); tecla("I", 0.4); tecla("M", 0.4); tecla("5", 0.4); tecla("8", 0.4); p.write(b"@@SPECIAL ENTER\n"); ler(1.2); captura("5_resultado")
p.close()
