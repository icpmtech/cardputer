#!/usr/bin/env python3
"""Gera /mapa-europa.bin (formato MAP2, em tiles) a partir do OpenStreetMap.

Dados: fronteiras administrativas (admin_level=2) e linha de costa (natural=coastline),
obtidos por Overpass em tiles de 10 graus (as respostas ficam em cache/, para nao
repetir pedidos). © OpenStreetMap contributors (ODbL).

Formato MAP2 (little-endian):
  cabecalho : "MAP2", uint32 numero_de_tiles
  indice    : por tile: int32 lat_min, lon_min, lat_max, lon_max (x1e5),
              uint32 offset (desde o inicio do ficheiro), uint32 numero_de_segmentos
  dados     : por tile, segmentos de 16 bytes: int32 lat1, lon1, lat2, lon2 (x1e5)
Cada segmento aparece em todos os tiles cuja caixa ele toca (pode repetir-se nas
fronteiras entre tiles; o desenho ignora a repeticao).

Uso: python gerar_mapa_europa.py [tolerancia_graus]   (omissao 0.003)
"""
import json
import os
import struct
import sys
import time
import urllib.parse
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
CACHE = os.path.join(HERE, "cache")
SAIDA = os.path.join(HERE, "mapa-europa.bin")
TOLERANCIA = float(sys.argv[1]) if len(sys.argv) > 1 else 0.003

# Europa: lat 34..74, lon -25..45, tiles de 10 graus.
LATS = [34, 44, 54, 64]          # inicio de cada linha (fim = +10)
LONS = [-25, -15, -5, 5, 15, 25, 35]  # inicio de cada coluna (fim = +10)

MIRRORS = [
    "https://overpass-api.de/api/interpreter",
    "https://maps.mail.ru/osm/tools/overpass/api/interpreter",
]
UA = "cardputer-mapa/1.0"


def consulta(lat0, lon0):
    lat1, lon1 = lat0 + 10, lon0 + 10
    bbox = f"{lat0},{lon0},{lat1},{lon1}"
    return (
        "[out:json][timeout:300];("
        f'way["boundary"="administrative"]["admin_level"="2"]({bbox});'
        f'way["natural"="coastline"]({bbox});'
        ");out geom;"
    )


def pedir(lat0, lon0):
    ficheiro = os.path.join(CACHE, f"t_{lat0}_{lon0}.json")
    if os.path.exists(ficheiro) and os.path.getsize(ficheiro) > 1000:
        with open(ficheiro, "r", encoding="utf-8") as f:
            return json.load(f)
    dados = urllib.parse.urlencode({"data": consulta(lat0, lon0)}).encode()
    for tentativa in range(3):
        for url in MIRRORS:
            try:
                pedido = urllib.request.Request(url, data=dados, headers={"User-Agent": UA})
                with urllib.request.urlopen(pedido, timeout=420) as r:
                    corpo = r.read()
                obj = json.loads(corpo.decode("utf-8"))
                os.makedirs(CACHE, exist_ok=True)
                with open(ficheiro, "w", encoding="utf-8") as f:
                    json.dump(obj, f)
                print(f"  tile {lat0},{lon0}: {len(obj.get('elements', []))} vias via {url}")
                return obj
            except Exception as e:  # 504/502/timeout: tenta o outro espelho
                print(f"  tile {lat0},{lon0}: falhou em {url} ({e})")
        time.sleep(10 * (tentativa + 1))
    raise RuntimeError(f"tile {lat0},{lon0} sem resposta")


def dp(pontos, tol):
    """Douglas-Peucker iterativo sobre [(lat, lon), ...]."""
    if len(pontos) < 3:
        return pontos
    manter = [False] * len(pontos)
    manter[0] = manter[-1] = True
    pilha = [(0, len(pontos) - 1)]
    while pilha:
        a, b = pilha.pop()
        (la, oa), (lb, ob) = pontos[a], pontos[b]
        dx, dy = lb - la, ob - oa
        comp = (dx * dx + dy * dy) ** 0.5
        maior, idx = -1.0, -1
        for i in range(a + 1, b):
            lp, op = pontos[i]
            if comp == 0:
                d = ((lp - la) ** 2 + (op - oa) ** 2) ** 0.5
            else:
                d = abs(dy * (lp - la) - dx * (op - oa)) / comp
            if d > maior:
                maior, idx = d, i
        if maior > tol and idx != -1:
            manter[idx] = True
            pilha.append((a, idx))
            pilha.append((idx, b))
    return [p for p, k in zip(pontos, manter) if k]


def e5(v):
    return int(round(v * 1e5))


def main():
    tiles = []  # (lat0, lon0, segmentos[(la1,lo1,la2,lo2)])
    total_vias = 0
    for lat0 in LATS:
        for lon0 in LONS:
            obj = pedir(lat0, lon0)
            segs = []
            for el in obj.get("elements", []):
                if el.get("type") != "way" or "geometry" not in el:
                    continue
                pts = [(g["lat"], g["lon"]) for g in el["geometry"]]
                pts = dp(pts, TOLERANCIA)
                for (a, b) in zip(pts, pts[1:]):
                    segs.append((a[0], a[1], b[0], b[1]))
                total_vias += 1
            tiles.append((lat0, lon0, segs))
            time.sleep(2)  # educacao com o servidor

    # Atribui cada segmento a todos os tiles cuja caixa toca o segmento.
    grelha = []
    for lat0, lon0, _ in tiles:
        grelha.append([])
    dados_tiles = [[] for _ in tiles]
    for i, (lat0, lon0, segs) in enumerate(tiles):
        lat1, lon1 = lat0 + 10, lon0 + 10
        for (la1, lo1, la2, lo2) in segs:
            sla, sla2 = min(la1, la2), max(la1, la2)
            slo, slo2 = min(lo1, lo2), max(lo1, lo2)
            if sla2 < lat0 or sla > lat1 or slo2 < lon0 or slo > lon1:
                continue
            dados_tiles[i].append((la1, lo1, la2, lo2))

    # Escreve MAP2
    n = len(tiles)
    cabecalho = 8 + 24 * n
    indice = b""
    corpo = b""
    for i, (lat0, lon0, _) in enumerate(tiles):
        segs = dados_tiles[i]
        offset = cabecalho + len(corpo)
        indice += struct.pack(
            "<iiiiII", e5(lat0), e5(lon0), e5(lat0 + 10), e5(lon0 + 10), offset, len(segs)
        )
        for (la1, lo1, la2, lo2) in segs:
            corpo += struct.pack("<iiii", e5(la1), e5(lo1), e5(la2), e5(lo2))
    with open(SAIDA, "wb") as f:
        f.write(b"MAP2" + struct.pack("<I", n) + indice + corpo)

    total_segs = sum(len(s) for s in dados_tiles)
    print(f"vias={total_vias} segmentos_gravados={total_segs} tiles={n}")
    print(f"ficheiro: {SAIDA} ({os.path.getsize(SAIDA)} bytes)")


if __name__ == "__main__":
    main()
