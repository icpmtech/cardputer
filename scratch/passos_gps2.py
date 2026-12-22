import sys
src = open("d:/cardputer/scratch/passos_i2c.py", encoding="utf-8").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer()
p.write(b"@@REBOOT\n"); ler(9)
p.write(b"@@HELLO\n"); ler(1.0)
tecla("9", 2.5); captura("gps_4_tecla9")
ler(5.0); captura("gps_5_5s")
mem("MEM gps")
especial("DEL", 1.5)
mem("MEM menu")
p.close()
