#pragma once
#include <cstddef>
#include <cstdint>

// Sons do Meshtastic: mensagem recebida e mensagem enviada, gravados por idioma no
// microSD (pasta /sons/<idioma>/recebida.wav e enviada.wav, PCM 8 kHz 16 bits mono).
// Sem ficheiro (ou sem SD), toca o tom de reserva da interface.
// A escolha (ligado/desligado) fica na NVS, na chave "snd_mesh".
namespace CardputerOS {
namespace MeshSounds {

enum class Evento : uint8_t { Recebida, Enviada };

bool enabled();
void setEnabled(bool on);

// Inicia o som do evento (interrompe o anterior). Nao bloqueia.
void play(Evento evento);

// Alimenta o altifalante com o proximo bloco do WAV. Chamar em cada ciclo do loop.
void update();

// Para o som em curso e fecha o ficheiro.
void stop();

// Caminho do ficheiro usado para um evento no idioma atual (para diagnostico e testes).
void pathFor(Evento evento, char* out, size_t capacity);

}  // namespace MeshSounds
}  // namespace CardputerOS
