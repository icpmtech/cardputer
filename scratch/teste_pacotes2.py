src = open("d:/cardputer/scratch/passos_i2c.py", encoding="utf-8").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer()
tecla("n", 1.5); captura("pac_3_cancelado")
especial("DEL", 1.5); captura("pac_4_del")
p.close()
