#include "civic/catalog.h"

namespace civic {

const char* availabilityName(Availability a) {
  switch (a) {
    case Availability::Available: return "disponivel";
    case Availability::Unverified: return "nao verificado";
    case Availability::Unsupported: return "nao suportado";
  }
  return "?";
}

Availability availability(const Snapshot& s, Param p) {
  const ParamInfo& pi = paramInfo(p);
  switch (pi.source) {
    case Source::System:
      if (p == Param::HeapFree) return s.readings[static_cast<int>(p)].has_value ? Availability::Available : Availability::Unsupported;
      return Availability::Available;
    case Source::Calculated:
      return Availability::Available;
    case Source::Adapter:
      // o AT RV so e conhecido apos falar com o adaptador
      return s.readings[static_cast<int>(p)].has_value || s.link == LinkState::AdapterOnly || s.link == LinkState::EcuOk
                 ? Availability::Available
                 : Availability::Unverified;
    case Source::Ecu:
      if (!s.discovered) return Availability::Unverified;
      return s.readings[static_cast<int>(p)].unsupported ? Availability::Unsupported : Availability::Available;
  }
  return Availability::Unverified;
}

namespace {
void setDerived(Reading& r, float v, uint32_t now) {
  r.value = v;
  r.has_value = true;
  r.invalidated = false;
  r.unsupported = false;
  r.updated_ms = now;
  r.samples++;
}
}  // namespace

void fillDerived(Snapshot& s, uint32_t now_ms, const DerivedExtras& ex) {
  auto at = [&](Param p) -> Reading& { return s.readings[static_cast<int>(p)]; };
  setDerived(at(Param::LinkStateItem), (float)static_cast<int>(s.link), now_ms);
  setDerived(at(Param::QueriesPerSec), s.queries_per_s, now_ms);
  if (s.ecu_latency.count) setDerived(at(Param::EcuLatency), s.ecu_latency.ema_ms, now_ms);
  if (s.adapter_latency.count) setDerived(at(Param::AdapterLatency), s.adapter_latency.ema_ms, now_ms);
  if (ex.heap_free_kb >= 0) setDerived(at(Param::HeapFree), (float)ex.heap_free_kb, now_ms);

  // tensao: ECU se valida; senao adaptador (o item de origem fica registrado em 'via')
  Reading& best = at(Param::VoltageBest);
  const Reading& e = at(Param::EcuVoltage);
  const Reading& a = at(Param::AdapterVoltage);
  if (e.quality(now_ms, staleMs(Param::EcuVoltage)) == Quality::Valid) {
    setDerived(best, e.value, now_ms);
    best.via = static_cast<uint8_t>(Param::EcuVoltage);
  } else if (a.quality(now_ms, staleMs(Param::AdapterVoltage)) == Quality::Valid) {
    setDerived(best, a.value, now_ms);
    best.via = static_cast<uint8_t>(Param::AdapterVoltage);
  } else {
    best.has_value = false;
    best.via = 0xFF;
  }
}

uint64_t withDependencies(uint64_t mask) {
  if (mask & itemBit(Param::VoltageBest)) mask |= itemBit(Param::EcuVoltage) | itemBit(Param::AdapterVoltage);
  if (mask & itemBit(Param::LambdaWideVolt)) mask |= itemBit(Param::LambdaWide);  // mesma consulta (PID 24)
  return mask | 1ull;
}

}  // namespace civic
