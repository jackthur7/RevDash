#include "elmduino_adapter.h"

#include <Arduino.h>

using civic::AdapterLink;
using civic::ReqState;

namespace {
constexpr uint16_t kPayloadLen = 128;
}

ElmduinoAdapter::ElmduinoAdapter(const char* name, const char* mac, const char* pin)
    : name_(name), mac_(mac), pin_(pin) {
  elm_.payload = nullptr;  // so passa a existir em startBluetooth() (sem usar ELM327::begin)
}

void ElmduinoAdapter::startBluetooth() {
  if (bt_started_) return;
  // PIN legado (pareamento sem SSP): precisa ser definido antes de begin().
  if (pin_.length()) bt_.setPin(pin_.c_str(), (uint8_t)pin_.length());
  // Mestre (cliente SPP) e sem BLE: libera a memoria do controlador BLE.
  bt_started_ = bt_.begin("RevDash", /*isMaster=*/true, /*disableBLE=*/true);
  if (bt_started_ && !elm_.payload) {
    // Inicializa o ELMduino sem chamar begin(): ele tentaria initializeELM() (bloqueante).
    elm_.elm_port = &bt_;
    elm_.PAYLOAD_LEN = kPayloadLen;
    elm_.payload = (char*)malloc(kPayloadLen + 1);
    if (elm_.payload) memset(elm_.payload, 0, kPayloadLen + 1);
    elm_.debugMode = false;
    elm_.timeout_ms = 1000;
  }
}

void ElmduinoAdapter::doScan() {
  scan_requested_ = false;
  Serial.println(F("[bt] procurando dispositivos Bluetooth Classic (10 s)..."));
  BTScanResults* res = bt_.discover(10000);
  if (!res || res->getCount() == 0) {
    Serial.println(F("[bt] nenhum dispositivo encontrado (ligue o ELM327 e deixe-o visivel)"));
    return;
  }
  for (int i = 0; i < res->getCount(); ++i) {
    BTAdvertisedDevice* d = res->getDevice(i);
    Serial.printf("[bt] #%d nome=\"%s\" mac=%s rssi=%d\n", i, d->getName().c_str(), d->getAddress().toString().c_str(),
                  d->getRSSI());
  }
  Serial.println(F("[bt] copie nome/MAC para include/secrets.h"));
}

void ElmduinoAdapter::connect(uint32_t) {
  startBluetooth();
  if (!bt_started_) {
    link_ = AdapterLink::Disconnected;
    return;
  }
  if (scan_requested_) {
    doScan();
    link_ = AdapterLink::Disconnected;
    return;
  }
  if (mac_.isEmpty() && name_.isEmpty()) {
    Serial.println(F("[bt] adaptador nao configurado: defina CIVIC_ELM_MAC/CIVIC_ELM_NAME em include/secrets.h"));
    link_ = AdapterLink::Disconnected;
    return;
  }
  link_ = AdapterLink::Connecting;
  bool ok;
  if (mac_.length()) {
    BTAddress addr(mac_);
    ok = bt_.connect(addr);  // bloqueia ate conectar ou falhar (somente esta tarefa)
  } else {
    ok = bt_.connect(name_);
  }
  if (ok) {
    consecutive_failures_ = 0;
    link_ = AdapterLink::Connected;
    pending_ = false;
    Serial.println(F("[bt] conectado ao adaptador"));
  } else {
    link_ = AdapterLink::Disconnected;
    // Apos varias falhas seguidas reinicia a pilha Bluetooth (recuperacao de estado preso).
    if (++consecutive_failures_ >= 4) {
      consecutive_failures_ = 0;
      bt_.end();
      bt_started_ = false;
      Serial.println(F("[bt] reiniciando a pilha Bluetooth"));
    }
  }
}

void ElmduinoAdapter::disconnect() {
  pending_ = false;
  if (bt_started_) bt_.disconnect();
  link_ = AdapterLink::Disconnected;
}

void ElmduinoAdapter::release() {
  pending_ = false;
  if (bt_started_) {
    bt_.end();
    bt_started_ = false;
  }
  link_ = AdapterLink::Disconnected;
}

AdapterLink ElmduinoAdapter::link() {
  if (link_ == AdapterLink::Connected && !bt_.connected(0)) {
    link_ = AdapterLink::Disconnected;
    pending_ = false;
    Serial.println(F("[bt] enlace perdido"));
  }
  return link_;
}

bool ElmduinoAdapter::start(const char* cmd, uint32_t timeout_ms, uint32_t now_ms) {
  if (link_ != AdapterLink::Connected || pending_ || !elm_.payload) return false;
  elm_.timeout_ms = (uint16_t)(timeout_ms > 65000 ? 65000 : timeout_ms);
  elm_.sendCommand(cmd);  // limpa o buffer de entrada e envia "cmd\r"
  start_ms_ = now_ms;
  pending_ = true;
  return true;
}

ReqState ElmduinoAdapter::poll(uint32_t now_ms) {
  if (!pending_) return ReqState::Done;
  // get_response() consome um caractere por chamada: drena o que ja chegou.
  int8_t st = ELM_GETTING_MSG;
  for (int i = 0; i < 160; ++i) {
    st = elm_.get_response();
    if (st != ELM_GETTING_MSG || !bt_.available()) break;
  }
  if (st == ELM_GETTING_MSG) return ReqState::Pending;
  pending_ = false;
  latency_ms_ = now_ms - start_ms_;
  if (st == ELM_TIMEOUT) return ReqState::Timeout;
  if (st == ELM_BUFFER_OVERFLOW) return ReqState::Overflow;
  // Qualquer outro resultado (sucesso, NO DATA, UNABLE TO CONNECT, ERROR...) traz texto: o codec classifica.
  return ReqState::Done;
}
