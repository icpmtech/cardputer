#!/usr/bin/env python3
"""Renderiza os JSON de captura da app Mercado (tests/host/ui_snapshot_tool.cpp)
em imagens PNG reais, para revisao visual sem precisar do hardware.

Cada JSON e uma lista ordenada de operacoes de desenho (ver
TestDisplay::DrawOp em tests/host/fakes/M5Cardputer.h): preenchimentos,
retangulos, linhas, circulos e texto, com as mesmas coordenadas e cores
(RGB565) que o ecra real do Cardputer usaria. Este script e so uma camada de
apresentacao: nao reinterpreta nem corrige nada da logica da app.

Uso:
    python scripts/Render-UiSnapshots.py <pasta-com-json> [--scale 4]

Gera, dentro da pasta de entrada, uma subpasta "png/" com um PNG por ecra e
um "index.html" com uma galeria para revisao rapida no browser.
"""
import argparse
import html
import json
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


def rgb565_to_rgb(value: int) -> tuple[int, int, int]:
    value &= 0xFFFF
    r5 = (value >> 11) & 0x1F
    g6 = (value >> 5) & 0x3F
    b5 = value & 0x1F
    return (r5 * 255 // 31, g6 * 255 // 63, b5 * 255 // 31)


def load_font(size: int) -> ImageFont.ImageFont:
    # Pillow >= 9.2 aceita "size" num fonte escalavel embutida, sem depender
    # de nenhum ficheiro .ttf do sistema (funciona em qualquer maquina).
    return ImageFont.load_default(size=size)


def render_snapshot(data: dict, scale: int) -> Image.Image:
    width = data["width"] * scale
    height = data["height"] * scale
    image = Image.new("RGB", (width, height), (0, 0, 0))
    draw = ImageDraw.Draw(image)
    # Altura de linha aproximada do font padrao do M5Cardputer (6x8 px a
    # tamanho 1); escalada pelo "size" de cada operacao de texto.
    base_char_width, base_line_height = 6, 8

    for op in data["ops"]:
        kind = op["kind"]
        color = rgb565_to_rgb(op["color"])
        if kind == "fillScreen":
            draw.rectangle([0, 0, width, height], fill=color)
        elif kind == "rect":
            x0, y0 = op["x"] * scale, op["y"] * scale
            x1, y1 = x0 + op["w"] * scale, y0 + op["h"] * scale
            draw.rectangle([x0, y0, max(x0, x1 - 1), max(y0, y1 - 1)], fill=color)
        elif kind == "roundRect":
            x0, y0 = op["x"] * scale, op["y"] * scale
            x1, y1 = x0 + op["w"] * scale, y0 + op["h"] * scale
            radius = max(1, op["radius"] * scale)
            draw.rounded_rectangle(
                [x0, y0, max(x0, x1 - 1), max(y0, y1 - 1)], radius=radius, fill=color
            )
        elif kind == "circle":
            cx, cy, r = op["x"] * scale, op["y"] * scale, op["radius"] * scale
            draw.ellipse([cx - r, cy - r, cx + r, cy + r], outline=color, width=max(1, scale // 2))
        elif kind == "line":
            x0, y0 = op["x"] * scale, op["y"] * scale
            x1, y1 = op["x2"] * scale, op["y2"] * scale
            draw.line([x0, y0, x1, y1], fill=color, width=max(1, scale // 2))
        elif kind == "text":
            size = max(1, op.get("size", 1))
            font = load_font(base_line_height * scale * size)
            bg = rgb565_to_rgb(op["bg"])
            x0, y0 = op["x"] * scale, op["y"] * scale
            text = op["text"]
            text_width = len(text) * base_char_width * scale * size
            text_height = base_line_height * scale * size
            draw.rectangle([x0, y0, x0 + text_width, y0 + text_height], fill=bg)
            draw.text((x0, y0), text, fill=color, font=font)
    return image


def build_gallery(json_dir: Path, png_names: list[str]) -> str:
    items = "\n".join(
        f'<figure><figcaption>{html.escape(name)}</figcaption>'
        f'<img src="png/{html.escape(name)}.png" alt="{html.escape(name)}"></figure>'
        for name in png_names
    )
    return f"""<!DOCTYPE html>
<html lang="pt">
<head>
<meta charset="utf-8">
<title>Cardputer OS - Capturas de ecra (Mercado)</title>
<style>
  body {{ font-family: sans-serif; background: #111; color: #eee; margin: 2rem; }}
  h1 {{ font-size: 1.3rem; }}
  .gallery {{ display: flex; flex-wrap: wrap; gap: 1.5rem; }}
  figure {{ margin: 0; background: #1b1b1b; padding: 0.75rem; border-radius: 8px; }}
  figcaption {{ margin-bottom: 0.5rem; font-size: 0.85rem; color: #9ad; }}
  img {{ image-rendering: pixelated; display: block; border: 1px solid #333; }}
</style>
</head>
<body>
<h1>Cardputer OS Lite - UI/UX de testes: app Mercado</h1>
<p>Gerado a partir do simulador de rede em host (sem hardware). Cada imagem
reproduz, pixel a pixel, o que a app desenharia no ecra real.</p>
<div class="gallery">
{items}
</div>
</body>
</html>
"""


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("json_dir", type=Path, help="Pasta com os ficheiros .json capturados")
    parser.add_argument("--scale", type=int, default=4, help="Fator de ampliacao (padrao: 4x)")
    args = parser.parse_args()

    json_dir: Path = args.json_dir
    png_dir = json_dir / "png"
    png_dir.mkdir(parents=True, exist_ok=True)

    names = []
    for json_path in sorted(json_dir.glob("*.json")):
        data = json.loads(json_path.read_text(encoding="utf-8"))
        image = render_snapshot(data, args.scale)
        png_path = png_dir / f"{json_path.stem}.png"
        image.save(png_path)
        names.append(json_path.stem)
        print(f"  {png_path}")

    gallery_path = json_dir / "index.html"
    gallery_path.write_text(build_gallery(json_dir, names), encoding="utf-8")
    print(f"Galeria: {gallery_path}")


if __name__ == "__main__":
    main()
