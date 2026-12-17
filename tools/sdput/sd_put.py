"""Copia um ficheiro do PC para o microSD do Cardputer (firmware de depuracao).

Protocolo (DebugMirror.cpp). Cada resposta leva a epoca da transferencia:
  @@SDRESET                -> @@SDOK <E> reset   (inicia a epoca E)
  @@SDMKDIR /pasta         -> @@SDOK <E> mkdir /pasta
  @@SDPUT /caminho <bytes> -> @@SDOK <E> aberto /caminho <bytes>
  @@SDDATA <base64>        -> @@SDACK <E> <bytes acumulados>   (por bloco)
  @@SDEND <sha256 hex>     -> @@SDOK <E> <bytes>   ou @@SDERR <E> <motivo>
O PC ignora respostas de outra epoca (restos de execucoes anteriores).

A ponte do emulador (tools/emulador/server.js) tem de estar desligada, porque
o script abre a porta serie COM diretamente.

Uso:
  python sd_put.py COM7 ficheiro-local.bin /pasta/nome.bin
"""
import base64
import hashlib
import sys
import time

import serial

BLOCK = 60          # bytes por linha (base64 com 80 caracteres + prefixo < 96)
TIMEOUT = 15.0      # segundos a esperar por uma resposta


def open_port(name):
    # Mesma configuracao da ponte (tools/emulador/serial_bridge.py): DTR e RTS
    # inativos, senao o ESP32-S3 entra no modo de gravacao.
    port = serial.Serial()
    port.port = name
    port.baudrate = 115200
    port.timeout = 0.2
    port.write_timeout = 0.5
    port.dtr = False
    port.rts = False
    port.open()
    return port


def send(port, line):
    port.write((line + "\n").encode("ascii"))
    port.flush()


def wait_reply(port, kind, epoch, word=None, timeout=TIMEOUT):
    """Le ate a resposta `kind` (@@SDOK/@@SDACK/@@SDERR) da epoca `epoch`.
    Com `word`, a resposta tem de ter essa palavra no terceiro campo.
    Respostas de outra epoca sao descartadas; um erro desta epoca interrompe."""
    end = time.time() + timeout
    while time.time() < end:
        raw = port.readline()
        if not raw:
            continue
        tokens = raw.decode("utf-8", "replace").strip().split()
        if len(tokens) < 2 or not tokens[0].startswith("@@SD"):
            continue
        if tokens[1] != str(epoch):
            continue
        if tokens[0] == "@@SDERR":
            raise RuntimeError(" ".join(tokens))
        if tokens[0] != kind:
            continue
        if word is not None and (len(tokens) < 3 or tokens[2] != word):
            continue
        return tokens
    raise TimeoutError("sem resposta do aparelho: %s %s" % (kind, word or ""))


def start_epoch(port):
    """Reinicia o aparelho para uma epoca nova e devolve o numero dessa epoca."""
    send(port, "@@SDRESET")
    end = time.time() + TIMEOUT
    while time.time() < end:
        raw = port.readline()
        if not raw:
            continue
        tokens = raw.decode("utf-8", "replace").strip().split()
        if len(tokens) == 3 and tokens[0] == "@@SDOK" and tokens[2] == "reset":
            return int(tokens[1])
    raise TimeoutError("sem resposta ao @@SDRESET")


def put(port_name, local_path, remote_path):
    data = open(local_path, "rb").read()
    digest = hashlib.sha256(data).hexdigest()
    with open_port(port_name) as port:
        epoch = start_epoch(port)
        print("epoca", epoch, flush=True)
        folder = remote_path.rsplit("/", 1)[0]
        current = ""
        for part in [p for p in folder.split("/") if p]:
            current += "/" + part
            send(port, "@@SDMKDIR " + current)
            wait_reply(port, "@@SDOK", epoch, "mkdir")
        send(port, "@@SDPUT %s %d" % (remote_path, len(data)))
        wait_reply(port, "@@SDOK", epoch, "aberto")
        t0 = time.time()
        sent = 0
        for offset in range(0, len(data), BLOCK):
            chunk = data[offset:offset + BLOCK]
            send(port, "@@SDDATA " + base64.b64encode(chunk).decode("ascii"))
            sent += len(chunk)
            ack = wait_reply(port, "@@SDACK", epoch)
            if int(ack[2]) != sent:
                raise RuntimeError("confirmacao inesperada: " + " ".join(ack))
            if (offset // BLOCK) % 256 == 255:
                print("  %d / %d bytes" % (sent, len(data)), flush=True)
        send(port, "@@SDEND " + digest)
        ok = wait_reply(port, "@@SDOK", epoch, timeout=60)
        seconds = time.time() - t0
        print("OK: %s (%s bytes, sha256 %s) em %.1f s" % (remote_path, ok[2], digest[:16], seconds))


if __name__ == "__main__":
    if len(sys.argv) != 4:
        print(__doc__)
        sys.exit(2)
    put(sys.argv[1], sys.argv[2], sys.argv[3])
