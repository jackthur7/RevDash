// civic-dashboard - firmware do painel (ESP32-2432S028R).
// Modos (um por ambiente do PlatformIO): REAL (ELM327 Bluetooth), DEMO (veiculo simulado) e HWTEST.
#include <Arduino.h>
#include <esp32_smartdisplay.h>

#include "civic_config.h"

#if defined(CIVIC_MODE_HWTEST)
// ----------------------------------------------------------------------------- HWTEST
void hwtestSetup();
void hwtestLoop();
void setup() {
  Serial.begin(115200);
  hwtestSetup();
}
void loop() { hwtestLoop(); }

#else
// ------------------------------------------------------------------------- REAL / DEMO
#include "civic/obd_session.h"
#include "civic/settings.h"
#include "civic/sim_adapter.h"
#include "civic/vehicle_store.h"
#include "civic_ui/app.h"
#include "nvs_store.h"

#if defined(CIVIC_MODE_REAL)
#include "elmduino_adapter.h"
static ElmduinoAdapter g_adapter(CIVIC_ELM_NAME, CIVIC_ELM_MAC, CIVIC_ELM_PIN);
static const char* kModeName = "REAL";
static constexpr bool kSimulated = false;
#elif defined(CIVIC_MODE_DEMO)
static civic::SimAdapter g_adapter;
static const char* kModeName = "DEMO (dados simulados)";
static constexpr bool kSimulated = true;
#else
#error "Defina CIVIC_MODE_REAL, CIVIC_MODE_DEMO ou CIVIC_MODE_HWTEST"
#endif

static civic::VehicleStore g_store;
static civic::SessionConfig makeSessionConfig() {
  civic::SessionConfig c;
  c.response_count = CIVIC_ELM_RESPONSE_COUNT != 0;
  return c;
}
static civic::ObdSession g_session(g_adapter, g_store, makeSessionConfig());
static NvsSettingsStore g_nvs;
static civic::SettingsManager g_settings(g_nvs);
static civic::App* g_app = nullptr;
static volatile bool g_reconnect = false;
static TaskHandle_t g_obd_task = nullptr;

static uint32_t tickCb() { return millis(); }
static uint32_t uiNow(void*) { return millis(); }
static void uiBacklight(void*, uint8_t pct) { smartdisplay_lcd_set_backlight((float)pct / 100.0f); }
static void uiReconnect(void*) { g_reconnect = true; }

// Aquisicao OBD independente da pagina aberta e do desenho da tela.
static void obdTask(void*) {
  g_session.begin(millis());
  for (;;) {
    const uint32_t now = millis();
    if (g_reconnect) {
      g_reconnect = false;
      g_session.requestReconnect(now);
    }
#if defined(CIVIC_MODE_DEMO)
    g_adapter.tick(now);
#endif
    g_session.service(now);
    vTaskDelay(1);
  }
}

static void printStatus() {
  const civic::Snapshot s = g_store.snapshot(millis());
  Serial.printf("[status] modo=%s link=%s tentativas=%u consultas ok=%u falhas=%u timeouts=%u %.1f cons/s\n", kModeName,
                civic::linkStateName(s.link), (unsigned)s.connect_attempts, (unsigned)s.queries_ok,
                (unsigned)s.queries_failed, (unsigned)s.timeouts, s.queries_per_s);
  Serial.printf("[status] latencia ECU %.0f ms (max %u) | adaptador %.0f ms (max %u)\n", s.ecu_latency.ema_ms,
                (unsigned)s.ecu_latency.max_ms, s.adapter_latency.ema_ms, (unsigned)s.adapter_latency.max_ms);
  for (int i = 0; i < civic::kParamCount; ++i) {
    const civic::ParamInfo& pi = civic::paramInfo(i);
    const civic::Reading& r = s.readings[i];
    const civic::Quality q = r.quality(s.now_ms, pi.stale_ms);
    const char* qn = q == civic::Quality::Valid ? "ok" : q == civic::Quality::Stale ? "ANTIGO" : q == civic::Quality::NoData ? "sem-dado" : "n/suportado";
    Serial.printf("  %-18s %8.*f %-4s %-11s idade=%ums amostras=%u erros=%u\n", pi.name, pi.decimals, r.value, pi.unit, qn,
                  (unsigned)r.ageMs(s.now_ms), (unsigned)r.samples, (unsigned)r.errors);
  }
  Serial.printf("[mem] heap livre=%u minimo=%u maior-bloco=%u | pilha OBD livre=%u bytes\n", (unsigned)ESP.getFreeHeap(),
                (unsigned)ESP.getMinFreeHeap(), (unsigned)ESP.getMaxAllocHeap(),
                g_obd_task ? (unsigned)(uxTaskGetStackHighWaterMark(g_obd_task) * sizeof(StackType_t)) : 0u);
}

static void handleSerial() {
  static char line[48];
  static uint8_t n = 0;
  while (Serial.available()) {
    const char c = (char)Serial.read();
    if (c == '\r' || c == '\n') {
      line[n] = '\0';
      n = 0;
      if (!line[0]) continue;
      if (!strcmp(line, "status")) printStatus();
      else if (!strcmp(line, "reconnect")) g_reconnect = true;
#if defined(CIVIC_MODE_REAL)
      else if (!strcmp(line, "scan")) g_adapter.requestScan();
#endif
#if defined(CIVIC_MODE_DEMO)
      else if (!strncmp(line, "scenario ", 9)) {
        civic::Scenario sc;
        if (civic::scenarioFromKey(line + 9, sc)) {
          g_adapter.setScenario(sc, millis());
          g_reconnect = true;
          Serial.printf("[demo] cenario: %s\n", civic::scenarioName(sc));
        } else {
          Serial.println(F("[demo] cenario desconhecido"));
        }
      }
#endif
      else Serial.println(F("comandos: status | reconnect | scan (REAL) | scenario <nome> (DEMO)"));
    } else if (n < sizeof line - 1) {
      line[n++] = c;
    }
  }
}

void setup() {
  Serial.begin(115200);
  Serial.printf("\ncivic-dashboard modo=%s\n", kModeName);

  g_settings.load();  // brilho e limite salvos
  smartdisplay_init();
  smartdisplay_lcd_set_backlight(0.0f);  // sem flash de tela antes da apresentacao
  touch_calibration_data_t cal;
  if (nvsLoadTouchCalibration(&cal)) touch_calibration_data = cal;  // gravada pelo firmware HWTEST
  lv_display_set_rotation(lv_display_get_default(), CIVIC_ROTATION);
  lv_tick_set_cb(tickCb);

  g_store.update([](civic::Snapshot& s) { s.simulated = kSimulated; });
  civic::UiServices svc;
  svc.now_ms = uiNow;
  svc.set_backlight = uiBacklight;
  svc.request_reconnect = uiReconnect;
  g_app = new civic::App(g_store, g_settings, svc, kSimulated, 2500);
  g_app->begin();  // mostra Honda + Gengar; o brilho salvo e aplicado aqui
  lv_timer_handler();
  lv_timer_handler();

  // A conexao OBD comeca em segundo plano, sem bloquear a apresentacao nem o toque.
  xTaskCreatePinnedToCore(obdTask, "obd", CIVIC_OBD_TASK_STACK, nullptr, CIVIC_OBD_TASK_PRIORITY, &g_obd_task,
                          CIVIC_OBD_TASK_CORE);
}

void loop() {
  lv_timer_handler();
  handleSerial();
  delay(2);
}
#endif
