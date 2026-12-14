#pragma once
#include <cstddef>
#include <cstdint>

// Redes Wi-Fi guardadas no microSD, CIFRADAS (AES-256-GCM).
//
// - A chave (32 bytes aleatorios) e criada no primeiro uso e fica na NVS do
//   proprio ESP32, nunca no cartao: o ficheiro sozinho nao revela nada.
// - O GCM autentica o conteudo: um ficheiro alterado ou de outro aparelho e
//   recusado (Result::Corrupt), em vez de dar dados errados.
// - Ficheiro /wifi-redes.bin: "CPWV" | versao | IV(12) | etiqueta(16) |
//   tamanho(2) | dados cifrados. Um IV novo em cada gravacao.
namespace CardputerOS {
namespace WifiVault {

constexpr size_t MAX_NETWORKS = 5;
constexpr size_t SSID_CAPACITY = 32;
constexpr size_t PASSWORD_CAPACITY = 63;
constexpr const char* VAULT_PATH = "/wifi-redes.bin";

struct Network {
  char ssid[SSID_CAPACITY + 1] = {};
  char password[PASSWORD_CAPACITY + 1] = {};
};

enum class Result { Ok, NoCard, NoFile, NoKey, Corrupt, WriteFailed };
const char* describe(Result result);

// Guarda (ou atualiza) a rede e poe-na em primeiro lugar (a mais recente).
Result remember(const char* ssid, const char* password);
// Le as redes guardadas, a mais recente primeiro.
Result load(Network* out, size_t capacity, size_t& count);
// Procura a palavra-passe guardada de uma rede.
bool find(const char* ssid, Network& out);
// Apaga o ficheiro e a chave (as redes deixam de poder ser lidas).
Result forgetAll();

// --- Formato (puro, testavel) ---
size_t pack(const Network* networks, size_t count, uint8_t* out, size_t capacity);
size_t unpack(const uint8_t* data, size_t length, Network* out, size_t capacity);
// Cifra/decifra o ficheiro completo com a chave dada.
size_t seal(const uint8_t key[32], const uint8_t iv[12], const uint8_t* plain, size_t length,
            uint8_t* out, size_t capacity);
size_t open(const uint8_t key[32], const uint8_t* file, size_t length, uint8_t* plain,
            size_t capacity, bool& authentic);

}
}
