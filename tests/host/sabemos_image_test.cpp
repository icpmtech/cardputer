// Testa a extracao de imagens e titulos do feed RSS (SabemosFeed.cpp) com
// exemplos reais: media:thumbnail do BBC, enclosure de imagem, enclosure de
// audio (ignorado), media:content de video (ignorado) e item sem imagem.
#include "SabemosFeed.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace CardputerOS::Sabemos;

int main() {
  const char* xml =
      "<rss><channel>"
      "<item><title>Primeira noticia</title>"
      "<description>Texto da primeira</description>"
      "<media:thumbnail width=\"240\" height=\"135\" url=\"https://ichef.bbci.co.uk/ace/standard/240/a/f1.jpg\"/>"
      "</item>"
      "<item><title>Com enclosure de imagem</title>"
      "<enclosure url=\"https://img.exemplo.pt/b.png\" type=\"image/png\" length=\"100\"/>"
      "</item>"
      "<item><title>So audio</title>"
      "<enclosure url=\"https://audio.exemplo.pt/c.mp3\" type=\"audio/mpeg\" length=\"100\"/>"
      "</item>"
      "<item><title>Video nao conta</title>"
      "<media:content url=\"https://video.exemplo.pt/d.mp4\" type=\"video/mp4\"/>"
      "</item>"
      "<item><title>Imagem no content</title>"
      "<media:content url=\"https://img.exemplo.pt/e.jpg\" type=\"image/jpeg\"/>"
      "</item>"
      "<item><title>Sem imagem</title><description>Nada</description></item>"
      "</channel></rss>";

  SabemosItem items[8] = {};
  const size_t count = parseSabemosRss(xml, items, 8);
  assert(count == 6);
  assert(std::strcmp(items[0].title, "Primeira noticia") == 0);
  assert(std::strcmp(items[0].image, "https://ichef.bbci.co.uk/ace/standard/240/a/f1.jpg") == 0);
  assert(std::strcmp(items[1].image, "https://img.exemplo.pt/b.png") == 0);
  assert(items[2].image[0] == '\0');       // audio: sem imagem
  assert(items[3].image[0] == '\0');       // video: sem imagem
  assert(std::strcmp(items[4].image, "https://img.exemplo.pt/e.jpg") == 0);
  assert(items[5].image[0] == '\0');       // sem imagem
  assert(std::strcmp(items[5].description, "Nada") == 0);

  // CDATA (formato do BBC): o envelope <![CDATA[...]]> nao pode aparecer no ecra.
  const char* cdataXml =
      "<rss><channel><item>"
      "<title><![CDATA[Burnham insists UK stance]]></title>"
      "<description><![CDATA[Former PM said it]]></description>"
      "<media:thumbnail url=\"https://ichef.bbci.co.uk/ace/standard/240/c.jpg\"/>"
      "</item></channel></rss>";
  SabemosItem cdata[2] = {};
  assert(parseSabemosRss(cdataXml, cdata, 2) == 1);
  assert(std::strcmp(cdata[0].title, "Burnham insists UK stance") == 0);
  assert(std::strcmp(cdata[0].description, "Former PM said it") == 0);
  assert(std::strcmp(cdata[0].image, "https://ichef.bbci.co.uk/ace/standard/240/c.jpg") == 0);

  std::printf("PASS: feed RSS (titulos, descricao, CDATA, imagens de thumbnail, enclosure e content)\n");
  return 0;
}
