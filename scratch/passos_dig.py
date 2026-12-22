src = open("d:/cardputer/scratch/passos_i2c.py", encoding="utf-8").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer()
p.write(b"@@REBOOT\n"); ler(9)
p.write(b"@@HELLO\n"); ler(1.0)
tecla("3", 2.0); captura("dig_3_sobre")
p.write(b"@@SPECIAL DEL\n"); ler(1.5)
tecla("9", 3.0); captura("dig_9_gps")
p.close()
