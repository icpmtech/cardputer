src = open("d:/cardputer/scratch/passos_i2c.py", encoding="utf-8").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer()
p.write(b"@@REBOOT\n"); ler(14)
p.write(b"@@HELLO\n"); ler(1.0)
tecla("6", 3.0); captura("mapa_0_mesh_home")
especial("ENTER", 1.5); captura("mapa_1_enter")
p.close()
