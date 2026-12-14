#!/usr/bin/env python3
"""Generate the reflowable EPUB from the book's Markdown sources."""

import argparse
import re
import zipfile
from datetime import datetime, timezone
from html import escape
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread
from urllib.parse import quote, urlsplit
from xml.etree import ElementTree as ET

import markdown
from playwright.sync_api import sync_playwright


ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / "docs"
OUTPUT = DOCS / "aprender-cardputer.epub"
TITLE = "Aprender Cardputer: do primeiro programa ao nosso OS"
AUTHOR = "Dr. Pedro Martins"
CHAPTERS = sorted((DOCS / "capitulos").glob("*/README.md"))
EXPECTED_CHAPTERS = 24
# Capa e contracapa: geradas por scripts/Generate-Capas.py.
COVER_SVG = DOCS / "imagens" / "capa.svg"
BACK_COVER_SVG = DOCS / "imagens" / "contracapa.svg"
STYLE = """
body { font-family: serif; line-height: 1.5; margin: 5%; }
h1, h2, h3 { line-height: 1.2; page-break-after: avoid; }
img { max-width: 100%; height: auto; }
pre { white-space: pre-wrap; overflow-wrap: anywhere; font-size: .85em; }
code { font-family: monospace; }
table { border-collapse: collapse; font-size: .85em; }
th, td { border: 1px solid #888; padding: .3em; vertical-align: top; }
figure { margin: 1em 0; }
.cover { text-align: center; }
"""


def xhtml(title, body):
    return (
        '<?xml version="1.0" encoding="utf-8"?>\n'
        '<!DOCTYPE html>\n'
        '<html xmlns="http://www.w3.org/1999/xhtml" lang="pt" xml:lang="pt">'
        '<head><title>' + escape(title) + '</title>'
        '<link rel="stylesheet" type="text/css" href="style.css" /></head>'
        '<body>' + body + '</body></html>'
    ).encode("utf-8")


def title_of(path):
    first = path.read_text(encoding="utf-8").splitlines()[0]
    if not first.startswith("# "):
        raise ValueError(f"Titulo em falta: {path}")
    return first[2:].strip()


def rewrite_link(href, source, chapters):
    parsed = urlsplit(href)
    if parsed.scheme or href.startswith("#"):
        return href
    target = (source.parent / parsed.path).resolve()
    if target in chapters:
        return chapters[target] + (("#" + parsed.fragment) if parsed.fragment else "")
    if target == (ROOT / "README.md").resolve() and parsed.fragment == "livro-aprender-cardputer":
        return "livro.xhtml"
    if target == (DOCS / "LIVRO.md").resolve():
        return "livro.xhtml" + (("#" + parsed.fragment) if parsed.fragment else "")
    if not target.is_relative_to(ROOT):
        raise ValueError(f"Link fora do projeto: {href} em {source}")
    kind = "tree" if target.is_dir() else "blob"
    result = "https://github.com/icpmtech/cardputer/" + kind + "/main/" + quote(target.relative_to(ROOT).as_posix())
    return result + (("#" + parsed.fragment) if parsed.fragment else "")


def raster_svg(page, path):
    page.goto(path.as_uri(), wait_until="load")
    svg = page.locator("svg").first
    if svg.count() != 1:
        raise ValueError(f"SVG nao encontrado: {path}")
    return svg.screenshot(animations="disabled")


def load_image(page, path):
    # Ilustracoes vetoriais (SVG) sao rasterizadas via browser; imagens
    # ja rasterizadas (PNG/JPEG, por exemplo fotografias ou ilustracoes
    # geradas) sao incluidas tal como estao.
    if path.suffix.lower() in (".png", ".jpg", ".jpeg"):
        return path.read_bytes()
    return raster_svg(page, path)


def render_mermaid(page, source, number):
    page.evaluate(
        """async ({source, number}) => {
          const result = await window.epubMermaid.render('epub-diagram-' + number, source);
          document.body.innerHTML = '<div id="epub-diagram"></div>';
          document.getElementById('epub-diagram').innerHTML = result.svg;
        }""",
        {"source": source, "number": number},
    )
    return page.locator("#epub-diagram svg").screenshot(animations="disabled")


def convert(path, chapters, image_page, diagram_page, assets, diagram_number):
    text = path.read_text(encoding="utf-8")
    if path == DOCS / "LIVRO.md":
        text = re.sub(r"No leitor web, escolha \*\*Modo livro\*\*.*?\n", "", text)
        text = re.sub(r"\[Descarregar o livro em EPUB\].*?\n", "", text)
        text = re.sub(r"- Para atualizar o EPUB apos alterar o livro,.*?\n", "", text)
        # A capa e a contracapa ja sao paginas proprias do EPUB.
        text = re.sub(r"!\[Capa de Aprender Cardputer[^\n]*\n", "", text)
        text = re.sub(r"!\[Contracapa[^\n]*\n", "", text)
        text = text.replace(
            "cada capitulo tem uma pasta com o seu README, navegacao, exercicios, um diagrama Mermaid e uma ilustracao SVG original.",
            "cada capitulo inclui explicacoes, exercicios, um diagrama e uma ilustracao original.",
        )
        text = text.replace(
            "As ilustracoes SVG ficam em [imagens](imagens) e nao dependem de servidores externos.",
            "As ilustracoes e diagramas estao incluidos nesta edicao e podem ser vistos sem Internet.",
        )
        text = text.replace(
            "Os diagramas Mermaid sao apresentados por visualizadores compativeis, incluindo o GitHub. Se o editor mostrar o codigo do diagrama, use tambem a ilustracao local e o texto explicativo.",
            "Os diagramas foram incluidos como imagens nesta edicao EPUB.",
        )
        text = text.replace(
            "O livro e para leitura no computador. O leitor TXT do Cardputer nao apresenta Markdown, SVG ou Mermaid.",
            "Esta edicao pode ser lida em leitores EPUB. O leitor TXT do Cardputer nao apresenta EPUB.",
        )
    rendered = markdown.markdown(text, extensions=["extra", "sane_lists", "toc"], output_format="xhtml")
    root = ET.fromstring("<div>" + rendered + "</div>")
    for parent in root.iter():
        for element in list(parent):
            if element.tag == "pre" and len(element) == 1 and element[0].get("class") == "language-mermaid":
                diagram_number += 1
                source = "".join(element[0].itertext())
                filename = f"diagrama-{diagram_number:02}.png"
                assets[filename] = render_mermaid(diagram_page, source, diagram_number)
                element.clear()
                element.tag = "p"
                ET.SubElement(element, "img", {"src": "images/" + filename, "alt": "Diagrama: " + source.strip()})
            elif element.tag == "img":
                src = element.attrib["src"]
                if src.startswith("images/") and src.removeprefix("images/") in assets:
                    continue
                original = (path.parent / src).resolve()
                if not original.is_relative_to(DOCS / "imagens") or not original.is_file():
                    raise ValueError(f"Imagem nao encontrada: {original}")
                filename = original.stem + ".png"
                if filename not in assets:
                    assets[filename] = load_image(image_page, original)
                element.set("src", "images/" + filename)
            elif element.tag == "a" and element.get("href"):
                element.set("href", rewrite_link(element.get("href"), path, chapters))
    body = "".join(ET.tostring(child, encoding="unicode", method="xml") for child in root)
    return xhtml(title_of(path), body), diagram_number


def generate():
    if len(CHAPTERS) != EXPECTED_CHAPTERS:
        raise ValueError(f"Esperados {EXPECTED_CHAPTERS} capitulos; encontrados {len(CHAPTERS)}")
    chapters = {path.resolve(): f"capitulo-{i:02}.xhtml" for i, path in enumerate(CHAPTERS, 1)}
    assets = {}
    documents = {}

    class QuietHandler(SimpleHTTPRequestHandler):
        def __init__(self, *args, **kwargs):
            super().__init__(*args, directory=str(DOCS), **kwargs)

        def log_message(self, format, *args):
            pass

    server = ThreadingHTTPServer(("127.0.0.1", 0), QuietHandler)
    thread = Thread(target=server.serve_forever, daemon=True)
    thread.start()
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(channel="msedge", headless=True)
            try:
                image_page = browser.new_page(viewport={"width": 1600, "height": 1200}, device_scale_factor=1)
                diagram_page = browser.new_page(viewport={"width": 1600, "height": 1200}, device_scale_factor=1)
                diagram_page.goto(f"http://127.0.0.1:{server.server_port}/", wait_until="domcontentloaded")
                diagram_page.evaluate("""async () => {
                    window.epubMermaid = (await import('https://cdn.jsdelivr.net/npm/mermaid@10/dist/mermaid.esm.min.mjs')).default;
                    window.epubMermaid.initialize({startOnLoad: false, theme: 'default'});
                }""")
                assets["capa.png"] = raster_svg(image_page, COVER_SVG)
                assets["contracapa.png"] = raster_svg(image_page, BACK_COVER_SVG)
                count = 0
                documents["livro.xhtml"], count = convert(DOCS / "LIVRO.md", chapters, image_page, diagram_page, assets, count)
                for path, name in chapters.items():
                    documents[name], count = convert(path, chapters, image_page, diagram_page, assets, count)
            finally:
                browser.close()
    finally:
        server.shutdown()
        server.server_close()
        thread.join()
    if count != len(CHAPTERS):
        raise ValueError(f"Esperado um diagrama por capitulo; encontrados {count}")

    cover = xhtml("Capa", '<div class="cover"><img src="images/capa.png" alt="Capa de Aprender Cardputer" /></div>')
    back_cover = xhtml("Contracapa", '<div class="cover"><img src="images/contracapa.png" alt="Contracapa de Aprender Cardputer" /></div>')
    entries = [("livro.xhtml", "Indice e apresentacao")] + [
        (chapters[path.resolve()], title_of(path)) for path in CHAPTERS
    ]
    nav_items = "".join('<li><a href="' + name + '">' + escape(title) + "</a></li>" for name, title in entries)
    nav = xhtml("Indice", '<nav xmlns:epub="http://www.idpf.org/2007/ops" epub:type="toc" id="toc"><h1>Indice</h1><ol>' + nav_items + "</ol></nav>")
    manifest = [
        '<item id="nav" href="nav.xhtml" media-type="application/xhtml+xml" properties="nav"/>',
        '<item id="cover-page" href="capa.xhtml" media-type="application/xhtml+xml"/>',
        '<item id="style" href="style.css" media-type="text/css"/>',
    ]
    spine = ['<itemref idref="cover-page"/>', '<itemref idref="nav"/>']
    for i, (name, _) in enumerate(entries):
        manifest.append(f'<item id="document-{i}" href="{name}" media-type="application/xhtml+xml"/>')
        spine.append(f'<itemref idref="document-{i}"/>')
    manifest.append('<item id="back-cover-page" href="contracapa.xhtml" media-type="application/xhtml+xml"/>')
    spine.append('<itemref idref="back-cover-page"/>')
    for i, name in enumerate(sorted(assets)):
        cover_property = ' properties="cover-image"' if name == "capa.png" else ""
        manifest.append(f'<item id="image-{i}" href="images/{name}" media-type="image/png"{cover_property}/>')
    modified = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    package = (
        '<?xml version="1.0" encoding="utf-8"?>'
        '<package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="book-id">'
        '<metadata xmlns:dc="http://purl.org/dc/elements/1.1/">'
        '<dc:identifier id="book-id">https://livro.sabemos.app/</dc:identifier>'
        '<dc:title>' + escape(TITLE) + '</dc:title><dc:language>pt</dc:language>'
        '<dc:creator>' + escape(AUTHOR) + '</dc:creator>'
        '<meta property="dcterms:modified">' + modified + '</meta></metadata>'
        '<manifest>' + "".join(manifest) + '</manifest><spine>' + "".join(spine) + '</spine></package>'
    ).encode("utf-8")
    container = (
        '<?xml version="1.0" encoding="utf-8"?>'
        '<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">'
        '<rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/>'
        '</rootfiles></container>'
    ).encode("utf-8")
    with zipfile.ZipFile(OUTPUT, "w") as archive:
        archive.writestr("mimetype", "application/epub+zip", compress_type=zipfile.ZIP_STORED)
        archive.writestr("META-INF/container.xml", container, compress_type=zipfile.ZIP_DEFLATED)
        for name, content in [("content.opf", package), ("nav.xhtml", nav), ("capa.xhtml", cover), ("contracapa.xhtml", back_cover),
                              ("style.css", STYLE.encode("utf-8")), *documents.items()]:
            archive.writestr("OEBPS/" + name, content, compress_type=zipfile.ZIP_DEFLATED)
        for name, content in assets.items():
            archive.writestr("OEBPS/images/" + name, content, compress_type=zipfile.ZIP_DEFLATED)
    print(f"Criado {OUTPUT}: {len(CHAPTERS)} capitulos, {count} diagramas, {len(assets)} imagens")


if __name__ == "__main__":
    argparse.ArgumentParser(description=__doc__).parse_args()
    generate()
