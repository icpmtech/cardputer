"""Converte a fronteira de Portugal (OSM, Overpass JSON) num mapa binario para o microSD.

Formato MAPA1 (little-endian):
  4 bytes "MAP1", uint32 numero de linhas, uint32 numero total de pontos
  por linha: uint16 n, depois n pares (int32 lat*1e5, int32 lon*1e5)
Ficam so os traços que tocam o continente (bbox), simplificados (Douglas-Peucker).
Uso: python gerar_mapa.py pt-fronteira.json /caminho/saida.bin
"""
import json
import struct
import sys

BBOX = (36.9, 42.2, -9.6, -6.1)   # lat min, lat max, lon min, lon max (continente)
TOLERANCIA = 0.0015               # graus (~160 m)


def dentro(lat, lon):
    return BBOX[0] <= lat <= BBOX[1] and BBOX[2] <= lon <= BBOX[3]


def simplifica(pontos, tol):
    if len(pontos) < 3:
        return pontos
    (la0, lo0), (la1, lo1) = pontos[0], pontos[-1]
    comp = ((la1 - la0) ** 2 + (lo1 - lo0) ** 2) ** 0.5 or 1e-12
    maximo, indice = 0.0, 0
    for i in range(1, len(pontos) - 1):
        la, lo = pontos[i]
        d = abs((la1 - la0) * (lo0 - lo) - (la0 - la) * (lo1 - lo0)) / comp
        if d > maximo:
            maximo, indice = d, i
    if maximo > tol:
        return simplifica(pontos[:indice + 1], tol)[:-1] + simplifica(pontos[indice:], tol)
    return [pontos[0], pontos[-1]]


def main():
    entrada, saida = sys.argv[1], sys.argv[2]
    dados = json.load(open(entrada, encoding="utf-8"))
    linhas = []
    vistos = set()
    for el in dados.get("elements", []):
        for membro in el.get("members", []):
            geom = membro.get("geometry")
            if not geom or membro.get("type") != "way":
                continue
            ident = membro.get("ref")
            if ident in vistos:
                continue
            vistos.add(ident)
            pontos = [(g["lat"], g["lon"]) for g in geom]
            if not any(dentro(la, lo) for la, lo in pontos):
                continue
            pontos = simplifica(pontos, TOLERANCIA)
            if len(pontos) >= 2:
                linhas.append(pontos)
    total = sum(len(l) for l in linhas)
    with open(saida, "wb") as f:
        f.write(b"MAP1" + struct.pack("<II", len(linhas), total))
        for l in linhas:
            f.write(struct.pack("<H", len(l)))
            for la, lo in l:
                f.write(struct.pack("<ii", round(la * 1e5), round(lo * 1e5)))
    print(f"linhas={len(linhas)} pontos={total} bytes={sum(2 + 8 * len(l) for l in linhas) + 12}")


if __name__ == "__main__":
    main()
