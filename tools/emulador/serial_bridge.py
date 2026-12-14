"""Ponte serie do espelho de depuracao (tools/emulador/server.js).

Le linhas da porta serie USB do Cardputer e escreve-as no stdout; escreve na
porta serie cada linha recebida no stdin. Usa o pyserial que ja vem com o
PlatformIO (~/.platformio/penv), por isso nao precisa de instalar nada.

Uso:
  python serial_bridge.py --list            lista as portas em JSON
  python serial_bridge.py COM5              liga a porta

A ponte nunca mexe em DTR/RTS depois de abrir a porta: no Cardputer ADV
(ESP32-S3 com USB-Serial-JTAG) um reinicio por RTS deixa o chip no modo de
gravacao. Para reiniciar, o servidor envia "@@REBOOT" ao firmware.

Linhas de estado proprias comecam por "@@BRIDGE ". Se a porta desaparecer
(por exemplo, quando o ESP32-S3 reinicia e o USB volta a enumerar), a ponte
tenta voltar a abri-la a cada 500 ms, sem terminar.
"""
import json
import os
import sys
import threading
import time

import serial
import serial.tools.list_ports

ESPRESSIF_VID = 0x303A

# O servidor (device.js) le o stdout em UTF-8. No Windows o stdout de um
# processo filho usa a pagina de codigo do sistema (cp1252) e qualquer
# caracter fora dela (os registos do Meshtastic trazem, por exemplo, U+FFFD)
# matava a thread de leitura com UnicodeEncodeError.
for _stream in (sys.stdout, sys.stderr):
    try:
        _stream.reconfigure(encoding="utf-8", errors="replace")
    except AttributeError:
        pass


def emit(text):
    try:
        sys.stdout.write(text + "\n")
        sys.stdout.flush()
    except (OSError, ValueError):
        # O servidor que lancou a ponte desapareceu (stdout partido): sai ja,
        # para o sistema fechar a porta COM em vez de a deixar presa por um
        # processo orfao.
        os._exit(0)


def list_ports():
    ports = []
    for port in serial.tools.list_ports.comports():
        ports.append({
            "device": port.device,
            "description": port.description,
            "vid": port.vid,
            "pid": port.pid,
            "espressif": port.vid == ESPRESSIF_VID,
        })
    ports.sort(key=lambda p: (not p["espressif"], p["device"]))
    print(json.dumps(ports))


def open_port(name):
    port = serial.Serial()
    port.port = name
    port.baudrate = 115200  # ignorado pelo USB CDC do ESP32-S3
    port.timeout = 0.2
    # Sem tempo limite, uma escrita que o aparelho nao aceita (aplicacao
    # encravada sem ler a porta) prende o processo no driver USB do Windows
    # e a porta fica ocupada ate se desligar o cabo.
    port.write_timeout = 0.5
    # DTR e RTS inativos: o USB-Serial-JTAG do ESP32-S3 (ARDUINO_USB_MODE=1)
    # nao precisa de DTR para enviar dados, e qualquer combinacao com DTR
    # ativo durante um reinicio deixaria o chip no modo de gravacao.
    port.dtr = False
    port.rts = False
    port.open()
    return port


class Bridge:
    def __init__(self, name):
        self.name = name
        self.port = None
        self.lock = threading.Lock()
        self.running = True

    def ensure_open(self):
        while self.running and self.port is None:
            try:
                port = open_port(self.name)
                with self.lock:
                    self.port = port
                emit("@@BRIDGE connected " + self.name)
            except (serial.SerialException, OSError) as error:
                emit("@@BRIDGE waiting " + str(error).replace("\n", " ")[:160])
                time.sleep(0.5)

    def drop(self, error):
        with self.lock:
            port, self.port = self.port, None
        if port is not None:
            try:
                port.close()
            except Exception:  # noqa: BLE001 - a porta pode ja ter desaparecido
                pass
            emit("@@BRIDGE disconnected " + str(error).replace("\n", " ")[:160])

    def read_loop(self):
        pending = b""
        while self.running:
            self.ensure_open()
            try:
                chunk = self.port.read(4096)
            except (serial.SerialException, OSError, AttributeError) as error:
                self.drop(error)
                pending = b""
                time.sleep(0.5)
                continue
            if not chunk:
                continue
            pending += chunk
            while b"\n" in pending:
                line, pending = pending.split(b"\n", 1)
                emit(line.rstrip(b"\r").decode("utf-8", "replace"))
            if len(pending) > 65536:
                emit(pending.decode("utf-8", "replace"))
                pending = b""

    def write_loop(self):
        for line in sys.stdin:
            line = line.rstrip("\r\n")
            with self.lock:
                port = self.port
            if port is None:
                continue
            try:
                port.write((line + "\n").encode("utf-8"))
            except serial.SerialTimeoutException:
                emit("@@BRIDGE write-timeout")
                try:
                    port.cancel_write()
                    port.reset_output_buffer()
                except Exception:  # noqa: BLE001 - so limpeza
                    pass
            except (serial.SerialException, OSError) as error:
                self.drop(error)
        self.running = False


def main():
    if len(sys.argv) >= 2 and sys.argv[1] == "--list":
        list_ports()
        return
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(2)
    bridge = Bridge(sys.argv[1])
    reader = threading.Thread(target=bridge.read_loop, daemon=True)
    reader.start()
    bridge.write_loop()
    # stdin fechado (@@BYE ou servidor terminado): fecha a porta e sai sem
    # esperar pela thread de leitura.
    bridge.drop("stdin fechado")
    os._exit(0)


if __name__ == "__main__":
    main()
