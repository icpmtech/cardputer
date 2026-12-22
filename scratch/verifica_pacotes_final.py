src = open("d:/cardputer/scratch/passos_i2c.py", encoding="utf-8").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer()
p.write(b"@@REBOOT\n"); ler(16)
p.write(b"@@HELLO\n"); ler(1.0)
tecla("6", 3.0); captura("vf_1_mesh")
for i in range(6):
    especial("RIGHT", 1.3)
captura("vf_2_pacotes")
ler(20.0); captura("vf_3_pacotes_20s")
p.close()
