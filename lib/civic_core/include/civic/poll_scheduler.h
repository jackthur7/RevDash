#pragma once
// Escolhe qual parametro consultar a seguir. Uma consulta por vez (quem chama garante).
// Politica: RPM tem prioridade (nunca fica mais de uma consulta lenta entre duas de RPM);
// os demais sao consultados por prazo (period_ms) e recuam quando a ECU nao responde.
#include <cstdint>

#include "civic/params.h"

namespace civic {

class PollScheduler {
 public:
  PollScheduler();

  // Reinicia estado de consulta (nova sessao/redescoberta). Mantem o mapa de suporte.
  void reset();

  // Parametros que o ELM/ECU declarou suportar. O AT RV e sempre elegivel.
  void setSupported(Param p, bool supported);
  bool isSupported(Param p) const { return supported_[idx(p)]; }
  // Marca todos os parametros ECU como nao suportados e depois habilita os do mapa.
  void clearSupport();

  // Proximo parametro a consultar, ou false se nada elegivel. 'include_ecu' = false limita ao
  // adaptador (ex.: ECU sem resposta: so o AT RV).
  bool next(uint32_t now_ms, bool include_ecu, Param& out);

  // Resultado da consulta de 'p' (sucesso ou falha) para recuo/prazos.
  void report(Param p, bool ok, uint32_t now_ms);

  // Itens que alguma tela/funcao precisa (bit i = item i). O RPM e sempre consultado (shift light e animacao).
  // Itens nao desejados nao sao consultados: varios instrumentos com o mesmo item geram UMA consulta.
  void setWantedMask(uint64_t m) { wanted_ = m | 1ull; }
  uint64_t wantedMask() const { return wanted_; }

  uint32_t effectivePeriod(Param p) const;
  uint8_t failures(Param p) const { return fail_[idx(p)]; }

 private:
  static int idx(Param p) { return static_cast<int>(p); }
  bool eligible(Param p, bool include_ecu) const;

  bool supported_[kParamCount];
  uint32_t last_query_ms_[kParamCount];
  bool queried_once_[kParamCount];
  uint8_t fail_[kParamCount];
  bool last_was_rpm_ = false;
  uint64_t wanted_ = ~0ull;
};

}  // namespace civic
