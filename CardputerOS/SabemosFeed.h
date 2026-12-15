#pragma once

#include <cstddef>

namespace CardputerOS {
namespace Sabemos {
constexpr size_t MAX_SABEMOS_ITEMS = 8;
constexpr size_t SABEMOS_TITLE_CAPACITY = 120;
constexpr size_t SABEMOS_DESCRIPTION_CAPACITY = 256;
constexpr size_t SABEMOS_CATEGORY_CAPACITY = 24;
constexpr size_t SABEMOS_AUTHOR_CAPACITY = 40;
constexpr size_t SABEMOS_IMAGE_CAPACITY = 176;
struct SabemosItem {
  char title[SABEMOS_TITLE_CAPACITY];
  char description[SABEMOS_DESCRIPTION_CAPACITY];
  char category[SABEMOS_CATEGORY_CAPACITY];
  char author[SABEMOS_AUTHOR_CAPACITY];
  // URL da imagem do item (media:thumbnail, media:content ou enclosure de
  // imagem); vazio se o feed nao traz imagem.
  char image[SABEMOS_IMAGE_CAPACITY];
};
size_t parseSabemosRss(const char* xml, SabemosItem* items, size_t capacity);
int wrapSabemosText(const char* text, char lines[][40], int capacity);
}
}
