#pragma once
// Codec das respostas de texto do ELM327 (apos a limpeza feita pelo transporte: sem espacos/CR).
// Tolerante a maiusculas/minusculas, espacos, ruido como "SEARCHING..." e eco do comando.
#include <cstddef>
#include <cstdint>

namespace civic {

enum class ParseStatus : uint8_t {
  Ok,
  NoData,           // "NO DATA": ECU nao respondeu a esse PID
  UnableToConnect,  // "UNABLE TO CONNECT": adaptador nao achou a ECU/protocolo
  Stopped,          // "STOPPED"
  BusError,         // CAN ERROR, BUS BUSY, BUS ERROR, FB ERROR, DATA ERROR, BUFFER FULL
  AdapterError,     // "ERROR" generico (comando rejeitado)
  Incomplete,       // cabecalho correto, mas bytes de dados a menos
  Invalid,          // lixo, nao hexadecimal ou cabecalho diferente do esperado
};

const char* parseStatusName(ParseStatus s);

struct PidResponse {
  ParseStatus status = ParseStatus::Invalid;
  uint8_t data[8] = {0};
  uint8_t len = 0;  // bytes de dados validos em 'data'
};

// Interpreta a resposta do modo 01 para 'pid'. Exige ao menos 'min_bytes' bytes de dados.
PidResponse parsePidResponse(const char* text, uint8_t pid, uint8_t min_bytes);

// Resposta de "01 00/20/40/60": mapa de suporte de 32 bits.
ParseStatus parseSupportedBitmap(const char* text, uint8_t base_pid, uint32_t& bitmap);
// 'pid' esta no intervalo (base, base+0x20] e marcado como suportado?
bool bitmapSupports(uint32_t bitmap, uint8_t base_pid, uint8_t pid);

// Resposta do "AT RV" (ex.: "12.4V"). Retorna false se nao for uma tensao plausivel.
bool parseAtrv(const char* text, float& volts);

// Monta "01XX" ou "01XX1" (o ultimo digito limita o numero de respostas e acelera o ELM327).
void formatQuery(char* buf, size_t n, uint8_t pid, bool with_response_count);

}  // namespace civic
