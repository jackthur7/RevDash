#pragma once
// Maquina de estados da aquisicao OBD: conexao, inicializacao do ELM327, descoberta de PIDs,
// consultas priorizadas (uma pendente por vez), deteccao de perda da ECU/adaptador e reconexao.
// Nao bloqueia: service() e chamado em laco e apenas avanca o estado.
#include <atomic>
#include <cstdint>

#include "civic/link_state.h"
#include "civic/obd_adapter.h"
#include "civic/obd_codec.h"
#include "civic/poll_scheduler.h"
#include "civic/vehicle_store.h"

namespace civic {

struct SessionConfig {
  bool response_count = true;            // "010C1": limita respostas e acelera o ELM327
  uint32_t query_timeout_ms = 1000;      // consulta de PID / AT RV
  uint32_t at_timeout_ms = 2500;         // comandos AT de configuracao
  uint32_t reset_timeout_ms = 6000;      // ATZ
  uint32_t discover_timeout_ms = 20000;  // 0100 (inclui a busca automatica de protocolo)
  uint32_t rediscover_interval_ms = 4000;
  uint32_t ecu_lost_after_ms = 2500;     // sem resposta valida da ECU por este tempo...
  uint8_t ecu_lost_failures = 3;         // ...e ao menos este numero de falhas seguidas
  uint8_t adapter_dead_timeouts = 3;     // timeouts seguidos => enlace considerado morto
};

class ObdSession {
 public:
  enum class State : uint8_t { WaitReconnect, BtConnecting, Init, Discover, Running, Paused };

  ObdSession(IObdAdapter& adapter, VehicleStore& store, const SessionConfig& cfg = SessionConfig());

  void begin(uint32_t now_ms);
  void service(uint32_t now_ms);          // chamar com frequencia; nao bloqueia
  void requestReconnect(uint32_t now_ms); // acao do usuario / reinicio da conexao

  // Itens necessarios as telas/funcoes (mascara de bits por indice de Param). Seguro entre threads.
  void setWantedMask(uint64_t m) { wanted_.store(m | 1ull); }
  // Pausa/retoma a aquisicao (desconecta o adaptador SEM alterar a configuracao Bluetooth). Seguro entre threads.
  void setPaused(bool p) { pause_req_.store(p); }

  State state() const { return state_; }
  bool ecuOk() const { return ecu_ok_; }
  const PollScheduler& scheduler() const { return sched_; }

 private:
  enum class Req : uint8_t { None, Init, Discover, Query };

  void setLink(LinkState l, uint32_t now_ms);
  void startInit(uint32_t now_ms);
  void startDiscover(uint32_t now_ms);
  void scheduleNext(uint32_t now_ms);
  bool send(const char* cmd, uint32_t timeout_ms, uint32_t now_ms);
  void handleDone(uint32_t now_ms);
  void handleTimeout(ReqState rs, uint32_t now_ms);
  void handleQuery(uint32_t now_ms);
  void handleDiscover(uint32_t now_ms);
  void finishDiscovery(uint32_t now_ms);
  void discoveryFailed(uint32_t now_ms);
  void queryFailed(Param p, ParseStatus st, uint32_t now_ms);
  void ecuLost(uint32_t now_ms);
  void linkLost(uint32_t now_ms);
  void connectFailed(uint32_t now_ms);
  void invalidateReadings(bool ecu_only);
  void countCompletion(uint32_t now_ms);

  IObdAdapter& adapter_;
  VehicleStore& store_;
  SessionConfig cfg_;
  PollScheduler sched_;
  ReconnectPolicy reconnect_;

  State state_ = State::WaitReconnect;
  Req req_ = Req::None;
  Param req_param_ = Param::Rpm;
  uint8_t init_step_ = 0;
  uint8_t init_retries_ = 0;
  uint8_t discover_base_ = 0;
  uint32_t bitmap_[3] = {0, 0, 0};
  bool have_bitmap_[3] = {false, false, false};
  bool ecu_ok_ = false;
  uint32_t next_discover_ms_ = 0;
  uint32_t last_ecu_ok_ms_ = 0;
  uint8_t ecu_fail_streak_ = 0;
  uint8_t timeout_streak_ = 0;
  uint32_t rate_start_ms_ = 0;
  uint32_t rate_count_ = 0;
  std::atomic<uint64_t> wanted_{~0ull};
  std::atomic<bool> pause_req_{false};
};

}  // namespace civic
