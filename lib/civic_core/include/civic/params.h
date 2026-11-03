#pragma once
// Catalogo de informacoes do RevDash. Cada item tem identificacao ESTAVEL (key), nome, unidade, origem e
// forma de obtencao. As telas escolhem itens pelo key: acrescentar um item aqui (uma linha em params.cpp)
// o torna disponivel no editor e no diagnostico sem alterar nenhuma tela.
//  - Obd:        PID do modo 01 consultado a ECU (somente se a ECU declarar suporte)
//  - Adapter:    leitura do proprio adaptador (AT RV)
//  - System:     informacao do proprio RevDash (conexao, taxa, latencia, memoria)
//  - Calculated: derivada de outros itens; sempre identificada como calculada
#include <cstdint>

#include "civic/reading.h"

namespace civic {

enum class Param : uint8_t {
  // --- OBD / adaptador (indices 0..12 sao os parametros originais da v0.1) ---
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
  EngineLoad,       // 0x04
  FuelPressure,     // 0x0A
  TimingAdvance,    // 0x0E
  Maf,              // 0x10
  Throttle,         // 0x11
  RunTime,          // 0x1F
  EgrCmd,           // 0x2C
  FuelLevel,        // 0x2F
  Baro,             // 0x33
  CatTemp,          // 0x3C
  AbsLoad,          // 0x43
  RelThrottle,      // 0x45
  AmbientTemp,      // 0x46
  PedalD,           // 0x49
  PedalE,           // 0x4A
  ThrottleCmd,      // 0x4C
  Ethanol,          // 0x52 teor de etanol
  PedalRel,         // 0x5A
  OilTemp,          // 0x5C
  FuelRate,         // 0x5E
  // --- informacoes do proprio RevDash ---
  LinkStateItem,    // estado da conexao (0..3)
  QueriesPerSec,    // consultas concluidas por segundo
  EcuLatency,       // latencia media consulta->resposta de PID
  AdapterLatency,   // latencia media do AT RV (enlace Bluetooth, sem ECU)
  HeapFree,         // memoria livre do firmware (indisponivel no simulador)
  // --- calculados ---
  VoltageBest,      // tensao da ECU (01 42) se valida; senao a do adaptador (AT RV)
  Count
};

constexpr int kParamCount = static_cast<int>(Param::Count);
static_assert(kParamCount <= 64, "mascaras de itens usam 64 bits");

enum class Source : uint8_t { Ecu, Adapter, System, Calculated };

struct ParamInfo {
  Param id;
  const char* key;       // identificador estavel usado nos layouts ("obd.rpm")
  const char* name;      // nome em portugues
  const char* unit;      // unidade
  const char* origin;    // origem mostrada ("01 0C", "AT RV", "RevDash", "calculado")
  Source source;
  uint8_t pid;           // PID do modo 01 (0 se nao se aplica)
  uint8_t data_bytes;    // bytes de dados exigidos na resposta
  uint8_t val_bytes;     // bytes usados no valor bruto: 1 (A) ou 2 (A,B)
  bool queried;          // false = obtido de outra consulta/derivado
  uint32_t period_ms;    // periodo alvo de atualizacao (0 = o mais rapido possivel)
  uint32_t stale_ms;     // idade maxima para ainda ser considerado atual
  uint8_t decimals;      // casas decimais sugeridas
  float scale;           // valor = bruto * scale + offset
  float offset;
  float max_valid;       // acima disso a resposta e descartada como implausivel
  float typ_min;         // faixa tipica sugerida para barras/mostradores
  float typ_max;
  const char* doc;       // descricao curta (SAE J1979 etc.)
};

const ParamInfo& paramInfo(Param p);
inline const ParamInfo& paramInfo(int i) { return paramInfo(static_cast<Param>(i)); }

// Procura por key estavel. Retorna -1 se desconhecido.
int paramIndexByKey(const char* key);

// Decodifica os bytes de dados (A,B,C,D) de uma resposta do modo 01. 'out2' recebe o segundo valor quando a
// consulta fornece dois (0x24). false se nao decodificavel por bytes ou se o valor e implausivel.
bool decodeParam(Param p, const uint8_t* data, uint8_t len, float& out, float& out2, bool& has2);

}  // namespace civic
