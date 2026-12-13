#pragma once
#include <cstddef>

// Leitura minima de JSON por chave, sem construir uma arvore em memoria.
// Nao conhece o formato da Yahoo Finance nem de nenhum fornecedor: e um
// utilitario generico (responsabilidade unica), reutilizavel por qualquer
// modulo que precise de ler um campo de um JSON pequeno.
namespace CardputerOS {
namespace MarketJson {

// Primeiro "key": numero encontrado no texto. false se a chave faltar,
// o valor for "null" ou nao for um numero.
bool findNumber(const char* json, const char* key, double* out);

// Primeiro "key": true/false encontrado no texto.
bool findBool(const char* json, const char* key, bool* out);

// Primeiro "key": "..." encontrado no texto. Descodifica \", \\, \/ e \uXXXX
// (substituido por espaco acima de ASCII); \n, \t e \r tornam-se espaco.
// Copia ate capacity-1 bytes e termina sempre com '\0'.
bool findString(const char* json, const char* key, char* out, size_t capacity);

// Primeiro "key": [ ... ] encontrado no texto. Preenche out com os numeros
// do array, ignorando "null"; devolve quantos foram copiados (ate capacity).
size_t findNumberArray(const char* json, const char* key, double* out, size_t capacity);

// Devolve o inicio e o comprimento do objeto {...} de indice "index" dentro
// do array "key": [ {...}, {...} ]. nullptr se nao existir esse indice.
const char* nthObject(const char* json, const char* key, size_t index, size_t* outLength);

}
}
