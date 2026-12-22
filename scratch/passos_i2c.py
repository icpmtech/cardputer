import time, serial, base64, zlib, struct

p = serial.Serial("COM7", 115200, timeout=0.3)

def ler(t):
    end = time.time() + t
    buf = b""
    while time.time() < end:
        buf += p.read(65536)
    return buf.decode("utf-8", errors="replace")

def png_de(lines, out):
    frames = {}
    cur = None
    for l in lines:
        if l.startswith("@@FB "):
            q = l.split(" ")
            cur = q[1]
            frames[cur] = {"w": int(q[2]), "h": int(q[3]),
                           "bpp": 1 if (len(q) > 5 and q[5] == "332") else 2, "rows": {}}
        elif l.startswith("@@FR ") and cur in frames:
            q = l.split(" ", 4)
            y = int(q[2]); mode = q[3]; data = base64.b64decode(q[4]); f = frames[cur]; bpp = f["bpp"]
            if mode == "P":
                px = data
            else:
                px = bytearray(); i = 0
                while i + 1 + bpp <= len(data):
                    px += data[i+1:i+1+bpp] * data[i]
                    i += 1 + bpp
                px = bytes(px)
            f["rows"][y] = px
    if not frames:
        return False
    seq = max(frames, key=lambda s: int(s))
    f = frames[seq]
    # Frames so enviam as linhas alteradas: junta-as por ordem de sequencia (a mais recente ganha).
    acumulado = {}
    for s in sorted(frames, key=lambda s: int(s)):
        acumulado.update(frames[s]["rows"])
    f = dict(f); f["rows"] = acumulado
    raw = bytearray()
    for y in range(f["h"]):
        row = f["rows"].get(y, b"\x00" * (f["w"] * f["bpp"]))
        raw += b"\x00"
        for x in range(f["w"]):
            if f["bpp"] == 2:
                v = (row[x*2] << 8) | row[x*2+1]
                raw += bytes((((v >> 11) & 31) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31))
            else:
                b = row[x]
                raw += bytes((((b >> 5) & 7) * 255 // 7, ((b >> 2) & 7) * 255 // 7, (b & 3) * 255 // 3))
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    open(out, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", f["w"], f["h"], 8, 2, 0, 0, 0))
                          + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b""))
    return True

def captura(nome):
    p.write(b"@@FRAME\n")
    time.sleep(0.2)
    out = ler(2.5).splitlines()
    ok = png_de(out, f"d:/cardputer/scratch/passo_{nome}.png")
    print(nome, "ok" if ok else "sem frame")

def tecla(c, t=1.0):
    p.write(("@@KEY " + c + "\n").encode())
    ler(t)

def especial(nome, t=1.0):
    p.write(("@@SPECIAL " + nome + "\n").encode())
    ler(t)

def mem(nome):
    p.write(b"@@MEM\n")
    resposta = ler(1.0)
    linhas = [l for l in resposta.splitlines() if "heap=" in l]
    print(nome, linhas[-1] if linhas else resposta[-200:])

p.reset_input_buffer()
p.write(b"@@REBOOT\n"); ler(9)
p.write(b"@@HELLO\n"); ler(1.0)
captura("i2c_1_menu")
mem("MEM menu")

# Nivel (IMU) em tarefa propria
tecla("n", 2.0); captura("i2c_2_nivel")
tecla("p", 0.6); captura("i2c_3_nivel_pico")
tecla("z", 0.8); captura("i2c_4_nivel_zero")
mem("MEM nivel")
especial("DEL", 1.5)
captura("i2c_5_menu_depois_nivel")

# Bateria (tarefa propria)
tecla("b", 4.0); captura("i2c_6_bateria")
especial("DEL", 1.5)
captura("i2c_7_menu_depois_bateria")

# Ultrassom (tarefa propria; sem sensor no G2 => 'Sem eco' esperado)
tecla("u", 3.0); captura("i2c_8_ultrassom")
tecla("z", 0.6); tecla("u", 0.6); captura("i2c_9_ultrassom_unidade")
especial("DEL", 1.5)
captura("i2c_10_menu_final")
mem("MEM final")
p.close()
