import sys
exec(open("scratch/passos.py").read().split("p.reset_input_buffer()")[0])
p.reset_input_buffer(); p.write(b"@@REBOOT\n"); ler(9)
p.write(b"@@HELLO\n"); ler(1.0)
tecla("s", 1.5); captura("som_1")
ler(2.0); captura("som_2")
p.write(b"@@SPECIAL ENTER\n") if False else None
p.close()
