#include <cassert>
#include <cstring>
#include <string>
#include <SD.h>

#include "../../CardputerOS/WifiVault.cpp"

// Cofre de redes Wi-Fi: formato, cifra autenticada (fake do GCM no PC) e
// regras de gravacao. No ESP32 a cifra e o AES-256-GCM real do mbedTLS.
int main() {
  using namespace CardputerOS::WifiVault;
  Network list[MAX_NETWORKS];
  size_t count = 0;

  // Sem cartao / sem ficheiro.
  assert(load(list, MAX_NETWORKS, count) == Result::NoCard);
  SD.present = true;
  testMillis += 20000; // passa o intervalo do SdBus apos a falha
  assert(load(list, MAX_NETWORKS, count) == Result::NoFile);

  // Guardar e ler de volta.
  assert(remember("casa", "segredo-123") == Result::Ok);
  assert(load(list, MAX_NETWORKS, count) == Result::Ok && count == 1);
  assert(std::strcmp(list[0].ssid, "casa") == 0);
  assert(std::strcmp(list[0].password, "segredo-123") == 0);

  // O ficheiro nao contem a palavra-passe em claro.
  const std::string& raw = SD.files[VAULT_PATH]->content;
  assert(raw.compare(0, 4, "CPWV") == 0);
  assert(raw.find("segredo-123") == std::string::npos);
  assert(raw.find("casa") == std::string::npos);

  // A mais recente fica primeiro, sem duplicados; no maximo MAX_NETWORKS.
  assert(remember("trabalho", "x") == Result::Ok);
  assert(remember("casa", "nova-pass") == Result::Ok);
  assert(load(list, MAX_NETWORKS, count) == Result::Ok && count == 2);
  assert(std::strcmp(list[0].ssid, "casa") == 0 && std::strcmp(list[0].password, "nova-pass") == 0);
  assert(std::strcmp(list[1].ssid, "trabalho") == 0);
  for (int i = 0; i < 8; ++i) {
    char ssid[16];
    std::snprintf(ssid, sizeof(ssid), "rede-%d", i);
    assert(remember(ssid, "p") == Result::Ok);
  }
  assert(load(list, MAX_NETWORKS, count) == Result::Ok && count == MAX_NETWORKS);
  assert(std::strcmp(list[0].ssid, "rede-7") == 0);
  Network found;
  assert(find("rede-5", found) && std::strcmp(found.password, "p") == 0);
  assert(!find("casa", found)); // saiu da lista (mais antiga)

  // Rede aberta (sem palavra-passe) e limites.
  assert(remember("aberta", "") == Result::Ok);
  assert(find("aberta", found) && found.password[0] == '\0');
  assert(remember("", "x") == Result::WriteFailed);
  assert(remember("ssid-com-mais-de-trinta-e-dois-caracteres", "x") == Result::WriteFailed);

  // Ficheiro adulterado: recusado (nao devolve dados errados).
  std::string& content = SD.files[VAULT_PATH]->content;
  const std::string good = content;
  content[content.size() - 1] ^= 0x01;
  assert(load(list, MAX_NETWORKS, count) == Result::Corrupt && count == 0);
  content = good;
  content[8] ^= 0x01; // IV
  assert(load(list, MAX_NETWORKS, count) == Result::Corrupt);
  content = good;
  content[4] = 9; // versao desconhecida
  assert(load(list, MAX_NETWORKS, count) == Result::Corrupt);
  content = good;
  assert(load(list, MAX_NETWORKS, count) == Result::Ok);

  // Chave errada (ficheiro copiado de outro aparelho): recusado.
  uint8_t otherKey[32] = {1, 2, 3};
  uint8_t plain[512];
  bool authentic = true;
  assert(open(otherKey, reinterpret_cast<const uint8_t*>(good.data()), good.size(), plain,
              sizeof(plain), authentic) == 0 && !authentic);

  // Formato: pack/unpack e dados truncados.
  Network pair[2];
  std::strcpy(pair[0].ssid, "a");
  std::strcpy(pair[0].password, "1");
  std::strcpy(pair[1].ssid, "b");
  uint8_t packed[64];
  const size_t packedLength = pack(pair, 2, packed, sizeof(packed));
  assert(packedLength == 1 + 2 + 1 + 1 + 2 + 1);
  Network back[2];
  assert(unpack(packed, packedLength, back, 2) == 2);
  assert(std::strcmp(back[1].ssid, "b") == 0 && back[1].password[0] == '\0');
  assert(unpack(packed, packedLength - 3, back, 2) == 0);

  // Esquecer: apaga o ficheiro e a chave.
  assert(forgetAll() == Result::Ok);
  assert(SD.files.count(VAULT_PATH) == 0);
  assert(load(list, MAX_NETWORKS, count) == Result::NoFile);
  // Um ficheiro antigo sem a chave ja nao se le; gravar recomeca do zero.
  SD.files[VAULT_PATH] = std::make_shared<TestFileNode>();
  SD.files[VAULT_PATH]->content = good;
  assert(load(list, MAX_NETWORKS, count) == Result::NoKey);
  assert(remember("nova", "n") == Result::Ok);
  assert(load(list, MAX_NETWORKS, count) == Result::Ok && count == 1);
  return 0;
}
