#!/usr/bin/env python3
"""Gera a capa e a contracapa do livro (docs/imagens/capa.svg e contracapa.svg).

As capas sao SVG autonomos: as capturas de ecra (docs/imagens/ecras/*.png,
tiradas do emulador com o firmware real) sao embebidas em base64, para que o
leitor web e o EPUB as mostrem sem ficheiros externos.

Uso: python scripts/Generate-Capas.py
"""

import base64
from html import escape
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
IMAGES = ROOT / "docs" / "imagens"
SCREENS = IMAGES / "ecras"
W, H = 1600, 2400
FONT = "Arial, Helvetica, sans-serif"
EDITION = "2.ª edição"
CHAPTERS = 24


def screen(name):
    data = base64.b64encode((SCREENS / f"{name}.png").read_bytes()).decode("ascii")
    return "data:image/png;base64," + data


def text(x, y, value, size, color="#f3faf9", weight="normal", anchor="start", spacing=0):
    extra = f' letter-spacing="{spacing}"' if spacing else ""
    return (f'<text x="{x}" y="{y}" fill="{color}" font-size="{size}" font-weight="{weight}" '
            f'text-anchor="{anchor}"{extra}>{escape(value)}</text>')


def wrap(value, limit):
    lines, line = [], ""
    for word in value.split():
        if line and len(line) + 1 + len(word) > limit:
            lines.append(line)
            line = word
        else:
            line = (line + " " + word).strip()
    if line:
        lines.append(line)
    return lines


def paragraph(x, y, value, size, limit, color="#d5e6ee", leading=1.45):
    out = []
    for i, line in enumerate(wrap(value, limit)):
        out.append(text(x, int(y + i * size * leading), line, size, color))
    return "\n".join(out), int(y + len(wrap(value, limit)) * size * leading)


def background():
    return f"""
  <defs>
    <linearGradient id="fundo" x1="0" y1="0" x2="0.6" y2="1">
      <stop stop-color="#07111f"/>
      <stop offset=".55" stop-color="#0d2236"/>
      <stop offset="1" stop-color="#134451"/>
    </linearGradient>
    <pattern id="grelha" width="64" height="64" patternUnits="userSpaceOnUse">
      <path d="M64 0H0V64" fill="none" stroke="#7fe3cf" stroke-opacity=".07"/>
    </pattern>
    <radialGradient id="brilho" cx=".5" cy=".5" r=".5">
      <stop stop-color="#4fd8b8" stop-opacity=".28"/>
      <stop offset="1" stop-color="#4fd8b8" stop-opacity="0"/>
    </radialGradient>
    <filter id="sombra" x="-20%" y="-20%" width="140%" height="150%">
      <feDropShadow dx="0" dy="28" stdDeviation="30" flood-color="#000" flood-opacity=".55"/>
    </filter>
  </defs>
  <rect width="{W}" height="{H}" fill="url(#fundo)"/>
  <rect width="{W}" height="{H}" fill="url(#grelha)"/>"""


def device(x, y, width, screen_name, clip_id):
    """Cardputer estilizado: corpo, ecra com a captura e teclado 4x14."""
    sx, sy = x + 70, y + 60
    sw = width - 140
    sh = int(sw * 135 / 240)
    height = (sy - y) + sh + 60 + 4 * 58 + 50
    keys = []
    rows, cols = 4, 14
    top = sy + sh + 60
    key_w = (width - 120) / cols
    key_h = (y + height - 50 - top) / rows
    for r in range(rows):
        for c in range(cols):
            kx = x + 60 + c * key_w
            ky = top + r * key_h
            color = "#f08a3c" if (r, c) in {(0, 13), (2, 13), (3, 0)} else "#2a3442"
            keys.append(f'<rect x="{kx + 4:.1f}" y="{ky + 4:.1f}" width="{key_w - 8:.1f}" '
                        f'height="{key_h - 8:.1f}" rx="8" fill="{color}"/>')
    return f"""
  <g filter="url(#sombra)">
    <rect x="{x}" y="{y}" width="{width}" height="{height}" rx="48" fill="#1b222c"/>
    <rect x="{x + 6}" y="{y + 6}" width="{width - 12}" height="{height - 12}" rx="44" fill="none" stroke="#3b4757" stroke-width="3"/>
    <rect x="{sx - 18}" y="{sy - 18}" width="{sw + 36}" height="{sh + 36}" rx="18" fill="#05080d"/>
    <clipPath id="{clip_id}"><rect x="{sx}" y="{sy}" width="{sw}" height="{sh}" rx="8"/></clipPath>
    <image x="{sx}" y="{sy}" width="{sw}" height="{sh}" preserveAspectRatio="none" clip-path="url(#{clip_id})" href="{screen(screen_name)}"/>
    {''.join(keys)}
  </g>"""


def cover():
    chips = ["C++", "microSD", "Wi-Fi", "Meshtastic", "Sub-GHz"]
    chip_svg, cx = [], 120
    for chip in chips:
        width = 34 + len(chip) * 19
        chip_svg.append(f'<rect x="{cx}" y="836" width="{width}" height="56" rx="28" fill="#0f2a36" stroke="#5be0c1" stroke-opacity=".6" stroke-width="2"/>')
        chip_svg.append(text(cx + width // 2, 873, chip, 26, "#bff3e6", "bold", "middle"))
        cx += width + 18
    return f"""<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" role="img" aria-labelledby="t d">
  <title id="t">Cardputer ADV: do Zero ao Seu Próprio Sistema</title>
  <desc id="d">Capa do livro de Dr. Pedro Martins, com um Cardputer a mostrar o radar Wi-Fi CSI.</desc>
  {background()}
  <circle cx="800" cy="1300" r="720" fill="url(#brilho)"/>
  <g font-family="{FONT}">
    <path d="M120 200h120" stroke="#67e4c4" stroke-width="10" stroke-linecap="round"/>
    {text(120, 290, "UM GUIA PRÁTICO PARA INICIANTES", 34, "#8debd3", "bold", spacing=6)}
    {text(110, 430, "Cardputer ADV:", 142, weight="bold")}
    {text(110, 560, "do Zero ao", 112, weight="bold")}
    {text(110, 680, "Seu Próprio Sistema", 112, weight="bold")}
    {text(120, 760, "Um guia prático de programação,", 47, "#cfe7ef")}
    {text(120, 815, "aplicações, sensores e conectividade.", 47, "#cfe7ef")}
    {''.join(chip_svg)}
    {device(200, 960, 1200, "csi-radar-linha", "capaEcra")}
    <rect x="120" y="2040" width="1360" height="2" fill="#5be0c1" fill-opacity=".35"/>
    {text(120, 2140, "Dr. Pedro Martins", 64, weight="bold")}
    {text(120, 2210, "Solution Arquitecto", 38, "#9fc7d6")}
    <rect x="1130" y="2100" width="350" height="96" rx="48" fill="#f08a3c"/>
    {text(1305, 2160, f"{EDITION} | {CHAPTERS} cap.", 32, "#1b1206", "bold", "middle")}
    {text(120, 2320, "M5Stack Cardputer ADV  |  ESP32-S3  |  C++  |  firmware aberto", 30, "#7fa9b8")}
  </g>
</svg>
"""


def thumbnail(x, y, width, name, caption):
    height = int(width * 135 / 240)
    clip = "m" + name.replace("-", "")
    return f"""
    <clipPath id="{clip}"><rect x="{x}" y="{y}" width="{width}" height="{height}" rx="12"/></clipPath>
    <rect x="{x - 10}" y="{y - 10}" width="{width + 20}" height="{height + 20}" rx="18" fill="#05080d" stroke="#3b4757" stroke-width="2"/>
    <image x="{x}" y="{y}" width="{width}" height="{height}" preserveAspectRatio="none" clip-path="url(#{clip})" href="{screen(name)}"/>
    {text(x + width // 2, y + height + 52, caption, 28, "#bff3e6", "bold", "middle")}"""


def back_cover():
    blurb = ("Descubra o Cardputer ADV e aprenda a transformá-lo num laboratório de bolso. "
             "Dos primeiros passos em C++ à exploração do Cardputer OS, este guia junta "
             "explicações, exercícios e exemplos para aprender fazendo.")
    blurb_svg, after = paragraph(120, 520, blurb, 40, 62)
    bullets = [
        "Programar em C++ e conhecer o firmware",
        "Usar o ecrã, o teclado, os sensores e o microSD",
        "Explorar Wi-Fi, Meshtastic e Sub-GHz",
        "Conhecer apps, emulador e ferramentas de diagnóstico",
        "Testar com cuidado e evoluir os seus projetos",
    ]
    bullet_svg = []
    y = after + 90
    bullet_svg.append(text(120, y, "Neste livro vai:", 44, "#8debd3", "bold"))
    for item in bullets:
        y += 62
        bullet_svg.append(f'<circle cx="138" cy="{y - 13}" r="9" fill="#f08a3c"/>')
        bullet_svg.append(text(170, y, item, 34, "#e7f3f7"))
    grid_y = y + 90
    thumbs = [
        (150, grid_y, "menu-1", "Menu de aplicações"),
        (595, grid_y, "mercado-cotacao-alerta", "Mercado com alerta"),
        (1040, grid_y, "mesh-mapa", "Meshtastic: mapa"),
        (375, grid_y + 330, "csi-3d", "CSI em 3D"),
        (815, grid_y + 330, "sabemos-noticias", "Notícias do Sabemos"),
    ]
    thumb_svg = "".join(thumbnail(x, ty, 410, name, caption) for x, ty, name, caption in thumbs)
    return f"""<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" role="img" aria-labelledby="t d">
  <title id="t">Contracapa de Cardputer ADV: do Zero ao Seu Próprio Sistema</title>
  <desc id="d">Resumo do livro, o que vai aprender e cinco capturas das aplicacoes, incluindo o mapa Meshtastic.</desc>
  {background()}
  <g font-family="{FONT}">
    <path d="M120 200h120" stroke="#67e4c4" stroke-width="10" stroke-linecap="round"/>
    {text(120, 300, "Aprenda, experimente", 84, weight="bold")}
    {text(120, 400, "e crie com o Cardputer", 84, weight="bold")}
    {blurb_svg}
    {''.join(bullet_svg)}
    {thumb_svg}
    <rect x="120" y="2200" width="1360" height="2" fill="#5be0c1" fill-opacity=".35"/>
    {text(120, 2270, "Dr. Pedro Martins  |  Solution Arquitecto", 36, "#e7f3f7", "bold")}
    {text(120, 2330, "Leitura web e EPUB: livro.sabemos.app", 30, "#9fc7d6")}
    {text(1480, 2330, f"{EDITION} | {CHAPTERS} capítulos", 30, "#9fc7d6", anchor="end")}
  </g>
</svg>
"""


def main():
    (IMAGES / "capa.svg").write_text(cover(), encoding="utf-8")
    (IMAGES / "contracapa.svg").write_text(back_cover(), encoding="utf-8")
    print("Criadas docs/imagens/capa.svg e docs/imagens/contracapa.svg")


if __name__ == "__main__":
    main()
