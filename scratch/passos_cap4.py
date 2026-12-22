src = open("d:/cardputer/scratch/passos_i2c.py", encoding="utf-8").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer()
tecla("6", 3.0); captura("cap4_1_mesh")
log = ler(1.0)
p.write(b"@@PROC\n"); print(ler(1.5)[-600:])
p.close()
