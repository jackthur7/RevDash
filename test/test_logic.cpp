#include <doctest/doctest.h>

#include <cmath>

#include "civic/boot_sequence.h"
#include "civic/frame_selector.h"
#include "civic/link_state.h"
#include "civic/poll_scheduler.h"
#include "civic/settings.h"
#include "civic/shift_light.h"

using namespace civic;

// ---------------------------------------------------------------- shift light
TEST_CASE("shift light: acende no limite e apaga so abaixo do limite - histerese") {
  ShiftLight s;
  ShiftParams p;
  p.shift_rpm = 5000;
  p.hysteresis_rpm = 200;
  CHECK_FALSE(s.update(p, true, 4999).active);
  CHECK(s.update(p, true, 5000).active);
  CHECK(s.update(p, true, 4850).active);   // dentro da faixa de histerese: continua aceso
  CHECK(s.update(p, true, 4800).active);   // limite - histerese ainda aceso
  CHECK_FALSE(s.update(p, true, 4799).active);
  CHECK_FALSE(s.update(p, true, 4950).active);  // nao reacende antes do limite
  CHECK(s.update(p, true, 5100).active);
}

TEST_CASE("shift light: oscilacao perto do limite nao pisca") {
  ShiftParams p;
  p.shift_rpm = 5000;
  int toggles_hyst = 0, toggles_none = 0;
  ShiftLight a, b;
  ShiftParams q = p;
  q.hysteresis_rpm = 0;
  bool la = false, lb = false;
  for (int i = 0; i < 200; ++i) {
    const float rpm = (i % 2) ? 5010.0f : 4990.0f;
    const bool na = a.update(p, true, rpm).active;
    const bool nb = b.update(q, true, rpm).active;
    toggles_hyst += (na != la);
    toggles_none += (nb != lb);
    la = na;
    lb = nb;
  }
  CHECK(toggles_hyst == 1);       // acende uma vez e permanece
  CHECK(toggles_none >= 199);     // sem histerese pisca a cada amostra
}

TEST_CASE("shift light: desativado com RPM invalido/antigo ou aviso desligado") {
  ShiftLight s;
  ShiftParams p;
  p.shift_rpm = 5000;
  CHECK(s.update(p, true, 5500).active);
  auto r = s.update(p, false, 5500);  // RPM antigo/invalido, mesmo com valor alto retido
  CHECK_FALSE(r.active);
  CHECK(r.suppressed);
  CHECK_FALSE(s.update(p, true, 4900).active);  // nao ficou "preso" aceso
  p.enabled = false;
  r = s.update(p, true, 6000);
  CHECK_FALSE(r.active);
  CHECK(r.suppressed);
}

TEST_CASE("barra de RPM") {
  CHECK(rpmBarFraction(0, 8000) == 0.0f);
  CHECK(rpmBarFraction(4000, 8000) == doctest::Approx(0.5f));
  CHECK(rpmBarFraction(9000, 8000) == 1.0f);
  CHECK(rpmBarFraction(-5, 8000) == 0.0f);
}

// -------------------------------------------------------------- frame selector
static const uint16_t kBounds[] = {1500, 2500, 3500};

TEST_CASE("quadros: faixas, zero valido e salto grande") {
  FrameSelector f;
  f.configure(kBounds, 4, 100);
  CHECK(f.update(true, 0) == 0);
  CHECK_FALSE(f.neutral());  // RPM zero VALIDO nao e perda de dados
  CHECK(f.update(true, 4000) == 3);  // sobe varios quadros de uma vez
  CHECK(f.update(true, 0) == 0);
}

TEST_CASE("quadros: histerese nas fronteiras") {
  FrameSelector f;
  f.configure(kBounds, 4, 100);
  CHECK(f.update(true, 1550) == 1);   // primeiro dado valido: posiciona sem histerese
  CHECK(f.update(true, 1450) == 1);   // abaixo da fronteira, mas dentro da histerese
  CHECK(f.update(true, 1401) == 1);
  CHECK(f.update(true, 1399) == 0);   // limite - histerese
  CHECK(f.update(true, 1550) == 0);   // acima da fronteira, ainda dentro da histerese
  CHECK(f.update(true, 1600) == 1);   // fronteira + histerese
}

TEST_CASE("quadros: oscilacao perto da fronteira nao alterna quadros") {
  FrameSelector f;
  f.configure(kBounds, 4, 100);
  f.update(true, 1480);
  const uint32_t base = f.changes();
  for (int i = 0; i < 500; ++i) f.update(true, (i % 2) ? 1520.0f : 1480.0f);
  CHECK(f.changes() == base);
  // sem histerese alternaria a cada amostra
  FrameSelector g;
  g.configure(kBounds, 4, 0);
  g.update(true, 1480);
  const uint32_t gb = g.changes();
  for (int i = 0; i < 500; ++i) g.update(true, (i % 2) ? 1520.0f : 1480.0f);
  CHECK(g.changes() - gb >= 499);
}

TEST_CASE("quadros: RPM invalido/antigo entra em estado neutro e reposiciona ao voltar") {
  FrameSelector f;
  f.configure(kBounds, 4, 100);
  f.update(true, 3000);
  CHECK(f.index() == 2);
  CHECK(f.update(false, 3000) == 0);
  CHECK(f.neutral());
  CHECK(f.update(true, 3000) == 2);  // volta direto ao quadro certo
  CHECK_FALSE(f.neutral());
}

// ---------------------------------------------------------------- boot
TEST_CASE("boot: termina por tempo") {
  BootSequence b(2500);
  CHECK(b.state() == BootSequence::State::NotStarted);
  b.start(1000);
  CHECK(b.showing());
  b.update(3499);
  CHECK(b.showing());
  b.update(3500);
  CHECK(b.done());
  CHECK(b.reason() == BootSequence::EndReason::Timeout);
}

TEST_CASE("boot: toque encerra imediatamente e e consumido uma unica vez") {
  BootSequence b(2500);
  CHECK_FALSE(b.onTouch());  // antes de iniciar: nada a consumir
  b.start(0);
  CHECK(b.onTouch());        // este toque pulou a apresentacao: deve ser consumido
  CHECK(b.done());
  CHECK(b.reason() == BootSequence::EndReason::Touch);
  CHECK_FALSE(b.onTouch());  // toques seguintes pertencem ao painel
}

TEST_CASE("boot: nunca repete (reconexoes Bluetooth nao reiniciam a apresentacao)") {
  BootSequence b(2500);
  b.start(0);
  b.update(2500);
  REQUIRE(b.done());
  b.start(100000);  // nova "partida" simulada por reconexao
  CHECK(b.done());
  CHECK_FALSE(b.showing());
}

TEST_CASE("boot: reiniciar start durante a exibicao nao zera o relogio") {
  BootSequence b(2500);
  b.start(0);
  b.start(2000);
  b.update(2500);
  CHECK(b.done());
}

// ------------------------------------------------------------ configuracoes
TEST_CASE("settings: padroes demonstrativos e saneamento") {
  MemorySettingsStore st;
  SettingsManager m(st);
  m.load();
  CHECK(m.get().shift_rpm == kDemoShiftRpm);
  CHECK_FALSE(m.get().shift_user_set);  // limite ainda e o demonstrativo

  Settings s;
  s.shift_rpm = 65000;
  s.brightness_pct = 0;
  sanitize(s);
  CHECK(s.shift_rpm == kShiftRpmMax);
  CHECK(s.brightness_pct == kBrightnessMin);
  s.shift_rpm = 10;
  sanitize(s);
  CHECK(s.shift_rpm == kShiftRpmMin);
  s.shift_rpm = 5030;
  sanitize(s);
  CHECK(s.shift_rpm == 5000);
  s.brightness_pct = 250;
  sanitize(s);
  CHECK(s.brightness_pct == kBrightnessMax);
}

TEST_CASE("settings: grava somente quando muda, com atraso de agrupamento") {
  MemorySettingsStore st;
  SettingsManager m(st, 1000);
  m.load();
  CHECK_FALSE(m.service(0));
  CHECK(st.saves() == 0);  // nada mudou: nada gravado

  m.setShiftRpm(6200, 100);
  CHECK(m.get().shift_user_set);
  m.setShiftRpm(6300, 600);
  CHECK_FALSE(m.service(1200));      // 600 ms desde a ultima alteracao
  CHECK(m.service(1600));            // 1000 ms desde a ultima alteracao
  CHECK(st.saves() == 1);
  CHECK_FALSE(m.service(5000));      // sem novas mudancas: nao regrava
  CHECK(st.saves() == 1);

  m.setShiftRpm(6300, 6000);         // mesmo valor: nao e mudanca
  CHECK_FALSE(m.dirty());
  m.setBrightness(40, 6100);
  CHECK(m.dirty());
  CHECK(m.service(7200));
  CHECK(st.saves() == 2);

  // persistencia: novo gerenciador carrega o que foi gravado
  SettingsManager m2(st);
  m2.load();
  CHECK(m2.get().shift_rpm == 6300);
  CHECK(m2.get().brightness_pct == 40);
  CHECK(m2.get().shift_user_set);
}

TEST_CASE("settings: dados salvos corrompidos sao corrigidos ao carregar") {
  MemorySettingsStore st;
  Settings bad;
  bad.shift_rpm = 123;
  bad.brightness_pct = 250;
  st.save(bad);
  SettingsManager m(st);
  m.load();
  CHECK(m.get().shift_rpm == kShiftRpmMin);
  CHECK(m.get().brightness_pct == kBrightnessMax);
}

// ------------------------------------------------------------ reconexao
TEST_CASE("politica de reconexao: intervalo entre tentativas e recuo") {
  ReconnectPolicy p;
  CHECK(p.due(0));  // primeira tentativa imediata
  p.noteAttempt();
  p.onFailure(1000);
  CHECK_FALSE(p.due(1000));
  CHECK(p.remainingMs(1000) == 4000);
  CHECK_FALSE(p.due(4999));
  CHECK(p.due(5000));
  for (int i = 0; i < 3; ++i) p.onFailure(5000);
  CHECK(p.intervalMs() == 8000);
  for (int i = 0; i < 4; ++i) p.onFailure(5000);
  CHECK(p.intervalMs() == 15000);
  p.reset();
  CHECK(p.due(0));
  CHECK(p.intervalMs() == 4000);
}

// ------------------------------------------------------------ escalonador
TEST_CASE("escalonador: RPM tem prioridade e nunca fica atras de duas consultas lentas") {
  PollScheduler s;
  s.setSupported(Param::Rpm, true);
  s.setSupported(Param::Coolant, true);
  s.setSupported(Param::Map, true);
  s.setSupported(Param::Speed, true);
  uint32_t now = 0;
  int since_rpm = 0, rpm_count = 0, max_gap = 0;
  for (int i = 0; i < 400; ++i) {
    Param p;
    REQUIRE(s.next(now, true, p));
    s.report(p, true, now);
    if (p == Param::Rpm) {
      rpm_count++;
      since_rpm = 0;
    } else {
      since_rpm++;
      if (since_rpm > max_gap) max_gap = since_rpm;
    }
    now += 60;
  }
  CHECK(max_gap <= 1);
  CHECK(rpm_count >= 190);  // ~metade das consultas
}

TEST_CASE("escalonador: parametros lentos respeitam o periodo") {
  PollScheduler s;
  s.setSupported(Param::Rpm, true);
  s.setSupported(Param::Coolant, true);  // periodo 2000 ms
  uint32_t now = 0;
  int coolant = 0;
  for (int i = 0; i < 500; ++i) {  // 30 s de consultas a 60 ms
    Param p;
    REQUIRE(s.next(now, true, p));
    s.report(p, true, now);
    if (p == Param::Coolant) coolant++;
    now += 60;
  }
  CHECK(coolant >= 14);
  CHECK(coolant <= 16);
}

TEST_CASE("escalonador: nao consulta parametro nao suportado nem derivado") {
  PollScheduler s;
  s.setSupported(Param::Rpm, true);
  s.setSupported(Param::LambdaWideVolt, true);  // derivado do 0x24: nunca consultado diretamente
  uint32_t now = 0;
  for (int i = 0; i < 100; ++i) {
    Param p;
    REQUIRE(s.next(now, true, p));
    CHECK(p != Param::Map);
    CHECK(p != Param::LambdaWideVolt);
    s.report(p, true, now);
    now += 60;
  }
}

TEST_CASE("escalonador: sem ECU consulta apenas o adaptador (AT RV)") {
  PollScheduler s;
  s.setSupported(Param::Rpm, true);
  uint32_t now = 0;
  Param p;
  REQUIRE(s.next(now, false, p));
  CHECK(p == Param::AdapterVoltage);
  s.report(p, true, now);
  CHECK_FALSE(s.next(now + 10, false, p));  // ainda nao venceu o periodo
  CHECK(s.next(now + 3000, false, p));
}

TEST_CASE("escalonador: recuo apos falhas repetidas e retorno apos sucesso") {
  PollScheduler s;
  s.setSupported(Param::Map, true);
  const uint32_t base = paramInfo(Param::Map).period_ms;
  CHECK(s.effectivePeriod(Param::Map) == base);
  for (int i = 0; i < 5; ++i) s.report(Param::Map, false, 0);
  CHECK(s.effectivePeriod(Param::Map) > base);
  CHECK(s.effectivePeriod(Param::Map) <= 10000);
  s.report(Param::Map, true, 0);
  CHECK(s.effectivePeriod(Param::Map) == base);
}
