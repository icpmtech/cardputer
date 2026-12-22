src = open("d:/cardputer/scratch/passos_i2c.py", encoding="utf-8").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer()
p.write(b"@@REBOOT\n"); ler(14)
p.write(b"@@HELLO\n"); ler(1.0)
tecla("6", 3.0); captura("pp_0_home")
for i in range(1, 7):
    especial("RIGHT", 1.5); captura(f"pp_{i}")
p.close()
