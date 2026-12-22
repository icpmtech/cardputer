src = open("d:/cardputer/scratch/passos_i2c.py", encoding="utf-8").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer()
tecla("y", 14.0); captura("rest_1_depois_y")
p.write(b"@@HELLO\n"); ler(1.0)
tecla("6", 3.0); captura("rest_2_app6")
p.close()
