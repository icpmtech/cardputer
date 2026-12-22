src = open("d:/cardputer/scratch/passos_i2c.py", encoding="utf-8").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer()
p.write(b"@@REBOOT\n"); r = ler(16)
print("\n".join(l for l in r.splitlines() if ("sdcard_mount" in l or "GO_IDLE" in l or "preferencia" in l or "recuperada" in l or "crc" in l))[:1000] or "sem linhas SD")
p.write(b"@@SDDIAG\n"); d = ler(14.0)
print("\n".join(l for l in d.splitlines() if "sd-diag" in l and ("MISO" in l or "montado" in l or "normal" in l or "responde" in l))[-700:])
p.close()
