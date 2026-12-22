exec(open("scratch/passos.py").read().split("p.reset_input_buffer()")[0])
for i in range(3):
    ler(1.5); captura(f"som_t{i}")
p.close()
