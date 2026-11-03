#pragma once
// Catalogo dos parametros lidos do veiculo (somente consultas de diagnostico, modo 01 e AT RV).
#include <cstdint>

#include "civic/reading.h"

namespace civic {

enum class Param : uint8_t {
  Rpm = 0,
  Coolant,          // 0x05 temperatura do liquido de arrefecimento
  EcuVoltage,       // 0x42 tensao do modulo de controle (informada pela ECU)
  AdapterVoltage,   // AT RV tensao medida pelo proprio adaptador (nao e da ECU)
  Speed,            // 0x0D
  IntakeAir,        // 0x0F
  Map,              // 0x0B
  FuelTrimShort,    // 0x06 correcao de combustivel curta, banco 1
  FuelTrimLong,     // 0x07 correcao de combustivel longa, banco 1
  LambdaWide,       // 0x24 lambda MEDIDA (sonda wideband), bytes A,B
  LambdaWideVolt,   // 0x24 tensao da sonda wideband, bytes C,D (mesma consulta)
  CmdEquivRatio,    // 0x44 relacao de equivalencia COMANDADA (nao e medida)
  NarrowVolt,       // 0x14 tensao da sonda de oxigenio B1S1 (estreita; NAO e lambda)
  Count
};

constexpr int kParamCount = static_cast<int>(Param::Count);

enum class Source : uint8_t { Ecu, Adapter };

struct ParamInfo {
  Param id;
  const char* name;      // nome em portugues (UI)
  const char* unit;      // unidade
  const char* origin;    // origem mostrada no diagnostico (ex.: "01 0C")
  Source source;
  uint8_t pid;           // PID do modo 01 (0 para AT RV)
  uint8_t data_bytes;    // bytes de dados esperados na resposta
  bool queried;          // false = obtido de outra consulta (ex.: 0x24 fornece 2 parametros)
  uint32_t period_ms;    // periodo alvo de atualizacao (0 = o mais rapido possivel)
  uint32_t stale_ms;     // idade maxima para ainda ser considerado atual
  uint8_t decimals;      // casas decimais para exibir
};

const ParamInfo& paramInfo(Param p);
inline const ParamInfo& paramInfo(int i) { return paramInfo(static_cast<Param>(i)); }

// Decodifica os bytes de dados (A,B,C,D) de uma resposta do modo 01 para o parametro.
// 'out2' recebe o segundo valor quando a consulta fornece dois (0x24). Retorna false se
// o parametro nao e decodificavel por bytes (AT RV) ou se o valor e implausivel.
bool decodeParam(Param p, const uint8_t* data, uint8_t len, float& out, float& out2, bool& has2);

}  // namespace civic
