#pragma once
// Fronteira com o transporte do ELM327. Interface em nivel de texto, nao bloqueante:
//  - firmware REAL: ElmduinoAdapter (ELMduino + BluetoothSerial) em src/
//  - DEMO / simulador / testes: SimAdapter (civic_core), que emula as respostas do ELM327
#include <cstdint>

namespace civic {

enum class AdapterLink : uint8_t { Disconnected, Connecting, Connected };
enum class ReqState : uint8_t { Pending, Done, Timeout, Overflow };

class IObdAdapter {
 public:
  virtual ~IObdAdapter() = default;

  // Inicia a conexao com o adaptador. Pode ser assincrona (link()==Connecting) ou, em
  // transportes bloqueantes, retornar apos concluir; o resultado e lido por link().
  virtual void connect(uint32_t now_ms) = 0;
  virtual void disconnect() = 0;
  // Libera recursos do radio/pilha (usado ao pausar para liberar memoria ao Wi-Fi do editor). Reconecta em connect().
  virtual void release() {}
  virtual AdapterLink link() = 0;

  // Envia um comando ("ATZ", "010C1", "ATRV"...). false se ocupado ou sem enlace.
  virtual bool start(const char* cmd, uint32_t timeout_ms, uint32_t now_ms) = 0;
  // Avanca a recepcao. Pending enquanto aguarda; Done/Timeout/Overflow ao concluir.
  virtual ReqState poll(uint32_t now_ms) = 0;
  // Texto limpo da ultima resposta concluida (sem espacos/CR).
  virtual const char* text() const = 0;
  // Tempo entre o envio e a resposta completa (ms) da ultima requisicao concluida.
  virtual uint32_t latencyMs() const = 0;
};

}  // namespace civic
