import sys
sys.argv = ["x"]
src = open("d:/cardputer/scratch/passos_i2c.py", encoding="utf-8").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer()
p.write(b"@@REBOOT\n"); ler(9)
p.write(b"@@HELLO\n"); ler(1.0)
mem("MEM menu")
tecla("9", 2.0); captura("gps_1_aberto")
mem("MEM gps aberto")
ler(5.0); captura("gps_2_apos_5s")
especial("DEL", 1.5); captura("gps_3_menu")
mem("MEM depois de fechar GPS")
p.close()
