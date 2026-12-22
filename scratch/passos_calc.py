import sys
sys.argv = ["x"]
src = open("scratch/passos.py").read().split("p.reset_input_buffer()")[0]
exec(src)
p.reset_input_buffer(); p.write(b"@@REBOOT\n"); ler(9)
p.write(b"@@HELLO\n"); ler(1.0)
tecla("e", 1.2); captura("c1_calc")
for c in "145000": tecla(c, 0.3)
p.write(b"@@SPECIAL ENTER\n"); ler(1.0); captura("c2_145000")
tecla("p", 0.6)
for c in "100": tecla(c, 0.3)
p.write(b"@@SPECIAL ENTER\n"); ler(1.0); captura("c3_100mW")
p.close()
