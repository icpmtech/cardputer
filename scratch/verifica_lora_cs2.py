src = open("d:/cardputer/scratch/passos_i2c.py", encoding="utf-8").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer()
p.write(b"@@HELLO\n"); ler(1.0)
p.write(b"@@SDDIAG\n"); d = ler(14.0)
print("\n".join(l for l in d.splitlines() if "sd-diag" in l)[-900:] or d[-300:])
p.close()
