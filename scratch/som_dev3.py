exec(open("scratch/passos.py").read().split("p.reset_input_buffer()")[0])
p.reset_input_buffer(); p.write(b"@@REBOOT\n"); ler(9)
p.write(b"@@HELLO\n"); ler(1.0)
tecla("s", 1.5)
for i in range(3):
    ler(1.2); captura(f"somS{i}")
p.close()
