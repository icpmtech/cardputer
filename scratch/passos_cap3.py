src = open("d:/cardputer/scratch/passos_i2c.py", encoding="utf-8").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer()
tecla("9", 3.0); captura("cap3_1_gps")
ler(10.0); captura("cap3_2_gps_10s")
p.close()
