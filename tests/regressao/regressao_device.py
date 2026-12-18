"""Bateria de regressao no aparelho real (Cardputer OS, build de depuracao).

Pre-requisitos:
  - servidor do emulador a correr (tools/emulador/server.js, porta 4181);
  - aparelho ligado a ponte (POST /device/connect) e com Wi-Fi guardado;
  - o aparelho no Menu quando a bateria arranca.

Cada cenario marca a posicao no registo do aparelho, executa as teclas e so
procura padroes DEPOIS dessa posicao. Resultado: PASS/FAIL por cenario,
gravado em tests/regressao/resultados/<data-hora>.json e .md.

Uso:
  python tests/regressao/regressao_device.py            # tudo
  python tests/regressao/regressao_device.py tempo sd   # so alguns cenarios
"""
import base64
import datetime
import glob
import hashlib
import json
import os
import re
import sys
import time
import urllib.request

API = "http://localhost:4181"
LOG_DIR = os.path.join(os.path.dirname(__file__), "..", "..", ".pio", "device-logs")
RESULTS_DIR = os.path.join(os.path.dirname(__file__), "resultados")
PROOF_FILE = os.path.join(os.path.dirname(__file__), "dados", "teste-4k.bin")


def post(path, body):
    req = urllib.request.Request(API + path, data=json.dumps(body).encode(),
                                 headers={"Content-Type": "application/json"})
    return urllib.request.urlopen(req, timeout=15).read()


def key(char):
    post("/device/send", {"type": "key", "value": char})


def special(name):
    post("/device/send", {"type": "special", "value": name})


def type_text(text):
    for char in text:
        key(char)
        time.sleep(0.8)


def current_log():
    files = sorted(glob.glob(os.path.join(LOG_DIR, "device-*.log")), key=os.path.getmtime)
    return files[-1]


def mark():
    path = current_log()
    with open(path, "rb") as f:
        return path, sum(1 for _ in f)


def lines_since(marker):
    path, start = marker
    with open(path, "rb") as f:
        lines = f.read().decode("utf-8", "replace").replace("\r", "").splitlines()
    return lines[start:]


def wait_for(marker, needles, timeout=60):
    """Espera ate aparecer uma das linhas pedidas; devolve as linhas do cenario."""
    end = time.time() + timeout
    while time.time() < end:
        lines = lines_since(marker)
        if any(n in line for line in lines for n in needles):
            return lines
        time.sleep(2)
    return lines_since(marker)


def has(lines, needle):
    return any(needle in line for line in lines)


def bad(lines):
    """Erros que nunca devem aparecer num cenario saudavel."""
    return [line for line in lines if "PANIC" in line or "assert failed" in line
            or "Guru Meditation" in line]


# ---- cenarios --------------------------------------------------------------

def ir_ao_menu():
    """Volta ao Menu (FN+Backspace), repetindo ate o registo mostrar 'Ecra -> Menu'."""
    for _ in range(4):
        m = mark()
        special("FN_DEL")
        if has(wait_for(m, ["Ecra -> Menu"], timeout=6), "Ecra -> Menu"):
            time.sleep(1.5)
            return True
        time.sleep(1.0)
    return False


def abrir_app(teclas, ecra, tentativas=2):
    """Abre uma app pelas teclas do Menu e confirma 'Ecra -> <ecra>' no registo."""
    for _ in range(tentativas):
        if not ir_ao_menu():
            continue
        m = mark()
        for tecla in teclas:
            key(tecla)
            time.sleep(0.6)
        if has(wait_for(m, ["Ecra -> " + ecra], timeout=8), "Ecra -> " + ecra):
            return True
    return False


def cenario_arranque(_):
    m = mark()
    lines = wait_for(m, ["@@HB"], timeout=20)
    ok = has(lines, "@@HB") and not bad(lines)
    return ok, {"batimentos": sum(1 for line in lines if "@@HB" in line),
                "erros_fatais": bad(lines)[:3]}


def cenario_tempo(_):
    if not abrir_app(["t"], "Tempo"):
        return False, {"erro": "nao consegui abrir a Tempo"}
    m = mark()
    lines = wait_for(m, ["Lisboa:", "Sem Wi-Fi"], timeout=90)
    ok = has(lines, "Lisboa:") and has(lines, "sendRequest code=200") and not bad(lines)
    return ok, {"resultado": [l for l in lines if "Lisboa:" in l or "Sem Wi-Fi" in l][:2],
                "codigos_200": sum(1 for l in lines if "sendRequest code=200" in l),
                "erros_fatais": bad(lines)[:3]}


def cenario_sabemos(_):
    if not abrir_app(["5"], "Sabemos"):
        return False, {"erro": "nao consegui abrir a Sabemos"}
    m = mark()
    lines = wait_for(m, ["feed RSS: Sem memoria", "sendRequest code=200", "Falha HTTP", "ligacao falhou"], timeout=90)
    ok = has(lines, "sendRequest code=200") and not has(lines, "Sem memoria") and not bad(lines)
    return ok, {"codigos_200": sum(1 for l in lines if "sendRequest code=200" in l),
                "falhas": [l for l in lines if "feed RSS" in l or "ligacao falhou" in l][:2],
                "erros_fatais": bad(lines)[:3]}


def cenario_mercado(_):
    if not abrir_app(["e", "m"], "Market"):
        return False, {"erro": "nao consegui abrir o Mercado"}
    m = mark()
    special("DEL")  # limpa o campo de pesquisa, se houver texto
    time.sleep(1)
    special("DEL")  # limpa o campo de pesquisa, se houver texto
    time.sleep(1)
    type_text("intc")
    special("ENTER")
    lines = wait_for(m, ["Sem memoria para o pedido", "pesquisa falhou", "cotacao falhou",
                         "sendRequest code=200"], timeout=90)
    ok = (has(lines, "sendRequest code=200") and not has(lines, "Sem memoria para o pedido")
          and not has(lines, "pesquisa falhou") and not bad(lines))
    return ok, {"codigos_200": sum(1 for l in lines if "sendRequest code=200" in l),
                "falhas": [l for l in lines if "mercado" in l][:3],
                "erros_fatais": bad(lines)[:3]}


def cenario_sd(_):
    if not ir_ao_menu():
        return False, {"erro": "nao consegui voltar ao Menu"}
    m = mark()
    post("/device/send", {"type": "sddiag"})
    lines = wait_for(m, ["sd-diag: fim"], timeout=60)
    montados = [l for l in lines if "sd-diag:" in l and "montado, tipo" in l]
    falhados = [l for l in lines if "sd-diag:" in l and "falhou" in l]
    ok = len(montados) >= 3 and not falhados
    return ok, {"montados": len(montados), "falhados": len(falhados)}


def cenario_sd_escrita(_):
    """Escreve 4 KB pela ponte (/device/sdraw) e espera @@SDOK com o mesmo SHA-256."""
    with open(PROOF_FILE, "rb") as f:
        data = f.read()
    digest = hashlib.sha256(data).hexdigest()
    m = mark()
    post("/device/sdraw", {"line": "@@SDRESET"})
    time.sleep(1.5)
    post("/device/sdraw", {"line": "@@SDPUT /regressao.bin %d" % len(data)})
    time.sleep(2)
    for offset in range(0, len(data), 60):
        post("/device/sdraw", {"line": "@@SDDATA " + base64.b64encode(data[offset:offset + 60]).decode()})
        time.sleep(0.15)
    post("/device/sdraw", {"line": "@@SDEND " + digest})
    padrao = re.compile(r"@@SDOK \d+ %d\b" % len(data))
    lines = wait_for(m, ["@@SDERR"], timeout=60)
    ok = any(padrao.search(l) for l in lines) and not has(lines, "@@SDERR")
    return ok, {"bytes": len(data), "sha256": digest[:16],
                "respostas": [l for l in lines if "@@SD" in l][-3:]}


CENARIOS = {
    "arranque": cenario_arranque,
    "sd": cenario_sd,
    "sd_escrita": cenario_sd_escrita,
    "tempo": cenario_tempo,
    "sabemos": cenario_sabemos,
    "mercado": cenario_mercado,
}


def main(args):
    escolhidos = args or list(CENARIOS)
    os.makedirs(RESULTS_DIR, exist_ok=True)
    resultados = []
    for nome in escolhidos:
        if nome not in CENARIOS:
            print("cenario desconhecido:", nome)
            continue
        try:
            ok, detalhe = CENARIOS[nome](None)
        except Exception as erro:  # um cenario partido nao derruba a bateria
            ok, detalhe = False, {"excecao": str(erro)}
        resultados.append({"cenario": nome, "resultado": "PASS" if ok else "FAIL", "detalhe": detalhe})
        print("%-12s %s  %s" % (nome, "PASS" if ok else "FAIL", json.dumps(detalhe, ensure_ascii=False)[:160]))
    stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    with open(os.path.join(RESULTS_DIR, stamp + ".json"), "w", encoding="utf-8") as f:
        json.dump(resultados, f, ensure_ascii=False, indent=2)
    with open(os.path.join(RESULTS_DIR, stamp + ".md"), "w", encoding="utf-8") as f:
        f.write("# Regressao no aparelho, %s\n\n| Cenario | Resultado | Detalhe |\n|---|---|---|\n" % stamp)
        for r in resultados:
            f.write("| %s | %s | `%s` |\n" % (r["cenario"], r["resultado"],
                                             json.dumps(r["detalhe"], ensure_ascii=False)))
    falhas = [r for r in resultados if r["resultado"] != "PASS"]
    print("\n%d cenarios, %d falhas. Relatorio: tests/regressao/resultados/%s.md" % (len(resultados), len(falhas), stamp))
    return 1 if falhas else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
