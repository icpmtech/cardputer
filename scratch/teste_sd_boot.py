src = open("d:/cardputer/scratch/passos_i2c.py", encoding="utf-8").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer()
p.write(b"@@REBOOT\n"); r = ler(14)
print("\n".join(l for l in r.splitlines() if ("SD" in l or "sd" in l or "microSD" in l or "cart" in l.lower()) and "i2c" not in l)[:1500] or "sem linhas SD")
p.close()
