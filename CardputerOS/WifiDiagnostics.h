#pragma once
#include <cstdint>

namespace CardputerOS {
namespace WifiDiagnostics {

enum class Outcome { Connected, Timeout, InitFailed };
enum class LogResult { Written, NoCard, OpenFailed, WriteFailed };

LogResult record(Outcome outcome, uint32_t started, uint32_t elapsed,
                 int beginStatus, int finalStatus, int disconnectReason);
const char* message(LogResult result);

}
}
