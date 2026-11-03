#pragma once
// Transporte REAL: ELM327 por Bluetooth Classic (SPP) usando BluetoothSerial + ELMduino.
// ELMduino faz o enquadramento e o timeout da resposta (sendCommand/get_response, nao bloqueantes).
// NAO usamos ELM327::begin()/initializeELM() (bloqueantes, ate 30 s): a inicializacao do adaptador
// e a descoberta de PIDs sao conduzidas por civic::ObdSession, que e testada no PC.
#include <BluetoothSerial.h>
#include <ELMduino.h>

#include "civic/obd_adapter.h"

class ElmduinoAdapter : public civic::IObdAdapter {
 public:
  ElmduinoAdapter(const char* name, const char* mac, const char* pin);
  ~ElmduinoAdapter() override = default;

  void connect(uint32_t now_ms) override;  // bloqueia somente a tarefa OBD (SerialBT.connect)
  void disconnect() override;
  void release() override;  // encerra a pilha Bluetooth (libera memoria); connect() a reinicia
  civic::AdapterLink link() override;
  bool start(const char* cmd, uint32_t timeout_ms, uint32_t now_ms) override;
  civic::ReqState poll(uint32_t now_ms) override;
  const char* text() const override { return elm_.payload ? elm_.payload : ""; }
  uint32_t latencyMs() const override { return latency_ms_; }

  void requestScan() { scan_requested_ = true; }  // executado em connect(), com o enlace desconectado

 private:
  void startBluetooth();
  void doScan();

  BluetoothSerial bt_;
  ELM327 elm_;
  String name_, mac_, pin_;
  bool bt_started_ = false;
  civic::AdapterLink link_ = civic::AdapterLink::Disconnected;
  bool pending_ = false;
  uint32_t start_ms_ = 0;
  uint32_t latency_ms_ = 0;
  uint8_t consecutive_failures_ = 0;
  volatile bool scan_requested_ = false;
};
