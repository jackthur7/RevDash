#pragma once
// Disponibilidade e valores derivados do catalogo (params.h): itens do RevDash, calculados e dependencias.
#include <cstdint>

#include "civic/params.h"
#include "civic/vehicle_store.h"

namespace civic {

enum class Availability : uint8_t {
  Available,    // a ECU/adaptador informou que existe (ou e uma informacao propria do RevDash)
  Unverified,   // ainda nao verificado nesta sessao (sem conexao/descoberta concluida)
  Unsupported,  // a ECU informou que NAO suporta
};

const char* availabilityName(Availability a);
Availability availability(const Snapshot& s, Param p);

struct DerivedExtras {
  int heap_free_kb = -1;  // < 0: indisponivel (simulador)
};

// Preenche os itens System e Calculated do snapshot (somente a copia local da UI/API; o armazenamento
// compartilhado so contem leituras OBD/adaptador).
void fillDerived(Snapshot& s, uint32_t now_ms, const DerivedExtras& ex);

// Acrescenta as dependencias de consulta de um item (ex.: VoltageBest precisa de EcuVoltage e AdapterVoltage).
uint64_t withDependencies(uint64_t mask);
inline uint64_t itemBit(Param p) { return 1ull << static_cast<int>(p); }

// Stale (ms) efetivo do item para classificar a leitura.
inline uint32_t staleMs(Param p) {
  const uint32_t s = paramInfo(p).stale_ms;
  return s ? s : 1500;  // System/Calculated sao recalculados a cada atualizacao
}

}  // namespace civic
