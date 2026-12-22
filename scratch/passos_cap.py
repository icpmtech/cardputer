src = open("d:/cardputer/scratch/passos_i2c.py", encoding="utf-8").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer()
p.write(b"@@REBOOT\n"); ler(12)
p.write(b"@@HELLO\n"); ler(1.0)
tecla("9", 3.0); captura("cap_1_gps")
ler(15.0); captura("cap_2_gps_15s")
tecla("m", 2.0); captura("cap_3_gps_mapa")
p.close()
