src = open("d:/cardputer/scratch/passos_i2c.py", encoding="utf-8").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer()
p.write(b"@@REBOOT\n"); ler(14)
p.write(b"@@HELLO\n"); ler(1.0)
tecla("6", 3.0)
for i in range(6):
    especial("RIGHT", 1.2)
captura("pac_1_pagina")
ler(20.0); captura("pac_2_depois_20s")
p.close()
