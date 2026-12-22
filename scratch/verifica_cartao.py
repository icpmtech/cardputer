src = open("d:/cardputer/scratch/passos_i2c.py", encoding="utf-8").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer()
p.write(b"@@REBOOT\n"); r = ler(16)
print("\n".join(l for l in r.splitlines() if ("sdcard_mount" in l or "preferencia" in l or "mensagens recuperadas" in l or "GO_IDLE" in l or "crc" in l))[:1200] or "sem linhas")
p.write(b"@@HELLO\n"); ler(1.0)
captura("ver_1_menu")
tecla("6", 3.0); captura("ver_2_mesh")
for i in range(6):
    especial("RIGHT", 1.2)
captura("ver_3_pacotes")
ler(8.0); captura("ver_4_pacotes_8s")
p.close()
