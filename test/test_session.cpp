// Testes de integracao da aquisicao: ObdSession + PollScheduler + codec + SimAdapter,
// com relogio virtual (deterministico). Nao exercitam Bluetooth nem ELM327/ECU reais.
#include <doctest/doctest.h>

#include "civic/catalog.h"
#include "civic/obd_session.h"
#include "civic/sim_adapter.h"

using namespace civic;

namespace {

// Encaminha para o SimAdapter e conta usos indevidos (consulta enviada com outra pendente).
class CountingAdapter : public IObdAdapter {
 public:
  SimAdapter sim;
  int rejected_starts = 0;
  int starts = 0;
  bool outstanding = false;
  void connect(uint32_t n) override { sim.connect(n); }
  void disconnect() override { sim.disconnect(); outstanding = false; }
  AdapterLink link() override { return sim.link(); }
  bool start(const char* c, uint32_t t, uint32_t n) override {
    const bool ok = sim.start(c, t, n);
    if (ok) {
      if (outstanding) rejected_starts++;  // nunca deve ocorrer
      outstanding = true;
      starts++;
    } else if (sim.link() == AdapterLink::Connected) {
      rejected_starts++;
    }
    return ok;
  }
  ReqState poll(uint32_t n) override {
    const ReqState r = sim.poll(n);
    if (r != ReqState::Pending) outstanding = false;
    return r;
  }
  const char* text() const override { return sim.text(); }
  uint32_t latencyMs() const override { return sim.latencyMs(); }
};

struct Rig {
  CountingAdapter ad;
  VehicleStore store;
  ObdSession session;
  uint32_t now = 0;
  explicit Rig(Scenario s, SessionConfig cfg = SessionConfig()) : session(ad, store, cfg) {
    ad.sim.setScenario(s, 0);
    session.begin(0);
  }
  void run(uint32_t ms) {
    const uint32_t end = now + ms;
    while (now < end) {
      ad.sim.tick(now);
      session.service(now);
      now += 5;
    }
  }
  Snapshot snap() { return store.snapshot(now); }
  Quality q(const Snapshot& s, Param p) { return s.readings[(int)p].quality(now, paramInfo(p).stale_ms); }
};

}  // namespace

TEST_CASE("sessao: marcha lenta - conecta, descobre PIDs e comunica com a ECU") {
  Rig r(Scenario::Idle);
  r.run(8000);
  const Snapshot s = r.snap();
  CHECK(s.link == LinkState::EcuOk);
  CHECK(r.q(s, Param::Rpm) == Quality::Valid);
  CHECK(s.readings[(int)Param::Rpm].value == doctest::Approx(850.0f).epsilon(0.05));
  CHECK(r.q(s, Param::Coolant) == Quality::Valid);
  CHECK(r.q(s, Param::Map) == Quality::Valid);
  CHECK(r.q(s, Param::FuelTrimShort) == Quality::Valid);
  CHECK(r.session.state() == ObdSession::State::Running);
  CHECK(r.ad.rejected_starts == 0);  // so uma consulta pendente por vez
}

TEST_CASE("sessao: tensao da ECU e do adaptador sao leituras separadas") {
  Rig r(Scenario::Idle);
  r.run(8000);
  const Snapshot s = r.snap();
  REQUIRE(r.q(s, Param::EcuVoltage) == Quality::Valid);
  REQUIRE(r.q(s, Param::AdapterVoltage) == Quality::Valid);
  // o simulador usa valores deliberadamente diferentes para provar que nao se confundem
  CHECK(s.readings[(int)Param::EcuVoltage].value != doctest::Approx(s.readings[(int)Param::AdapterVoltage].value));
  CHECK(paramInfo(Param::EcuVoltage).source == Source::Ecu);
  CHECK(paramInfo(Param::AdapterVoltage).source == Source::Adapter);
}

TEST_CASE("sessao: perfil padrao nao tem lambda; nenhum valor e inventado") {
  Rig r(Scenario::Idle);
  r.run(8000);
  const Snapshot s = r.snap();
  CHECK(r.q(s, Param::LambdaWide) == Quality::Unsupported);
  CHECK(r.q(s, Param::NarrowVolt) == Quality::Unsupported);
  CHECK(s.readings[(int)Param::LambdaWide].samples == 0);
  // relacao comandada (0x44) e outra grandeza: suportada aqui e nao se confunde com a medida
  CHECK(r.q(s, Param::CmdEquivRatio) == Quality::Valid);
}

TEST_CASE("sessao: cenario com todos os parametros decodifica lambda e sondas separadamente") {
  Rig r(Scenario::AllParams);
  r.run(10000);
  const Snapshot s = r.snap();
  CHECK(r.q(s, Param::LambdaWide) == Quality::Valid);
  CHECK(r.q(s, Param::LambdaWideVolt) == Quality::Valid);  // mesma consulta 0x24, bytes C-D
  CHECK(r.q(s, Param::NarrowVolt) == Quality::Valid);
  CHECK(s.readings[(int)Param::LambdaWide].value == doctest::Approx(1.0f).epsilon(0.08));
  CHECK(s.readings[(int)Param::NarrowVolt].value <= 1.3f);  // tensao, nao lambda
}

TEST_CASE("sessao: RPM valido igual a zero nao vira 'sem dados'") {
  Rig r(Scenario::RpmZero);
  r.run(8000);
  const Snapshot s = r.snap();
  CHECK(r.q(s, Param::Rpm) == Quality::Valid);
  CHECK(s.readings[(int)Param::Rpm].value == 0.0f);
  CHECK(s.readings[(int)Param::Rpm].has_value);
}

TEST_CASE("sessao: parametro nao suportado e marcado e nunca consultado") {
  Rig r(Scenario::Unsupported);
  r.run(10000);
  const Snapshot s = r.snap();
  CHECK(r.q(s, Param::Map) == Quality::Unsupported);
  CHECK(r.q(s, Param::IntakeAir) == Quality::Unsupported);
  CHECK(s.readings[(int)Param::Map].errors == 0);  // nao gerou consultas com erro
  CHECK(s.readings[(int)Param::Map].samples == 0);
  CHECK(r.q(s, Param::Rpm) == Quality::Valid);     // o painel segue funcionando
}

TEST_CASE("sessao: adaptador conectado sem resposta da ECU") {
  Rig r(Scenario::AdapterNoEcu);
  r.run(15000);
  const Snapshot s = r.snap();
  CHECK(s.link == LinkState::AdapterOnly);
  CHECK(r.q(s, Param::Rpm) == Quality::NoData);
  CHECK(r.q(s, Param::AdapterVoltage) == Quality::Valid);  // o adaptador responde
  CHECK(r.ad.rejected_starts == 0);
}

TEST_CASE("sessao: ECU deixa de responder - dado antigo nao parece atual; depois recupera") {
  Rig r(Scenario::EcuDropout);  // NO DATA de 5 s a 14 s do cenario
  r.run(4500);
  CHECK(r.snap().link == LinkState::EcuOk);
  CHECK(r.q(r.snap(), Param::Rpm) == Quality::Valid);
  CHECK(r.snap().readings[(int)Param::Rpm].value > 0);

  r.run(6500);  // ~11 s: dentro da queda
  Snapshot s = r.snap();
  CHECK(s.link == LinkState::AdapterOnly);
  CHECK(r.q(s, Param::Rpm) == Quality::Stale);  // ultimo valor retido, mas marcado como antigo
  CHECK(r.q(s, Param::Coolant) == Quality::Stale);
  const float frozen = s.readings[(int)Param::Rpm].value;  // ultimo valor retido
  r.run(1500);
  CHECK(r.snap().readings[(int)Param::Rpm].value == frozen);  // nao muda sem amostra nova
  CHECK(r.q(r.snap(), Param::Rpm) == Quality::Stale);

  r.run(15000);  // ~26 s: ECU de volta
  s = r.snap();
  CHECK(s.link == LinkState::EcuOk);
  CHECK(r.q(s, Param::Rpm) == Quality::Valid);
}

TEST_CASE("sessao: adaptador mudo gera timeouts, derruba o enlace e reconecta sozinho") {
  Rig r(Scenario::AdapterStall);  // silencio de 5 s a 12 s
  r.run(4500);
  CHECK(r.snap().link == LinkState::EcuOk);
  r.run(5000);  // ~9,5 s: varios timeouts seguidos
  Snapshot s = r.snap();
  CHECK(s.timeouts >= 3);
  CHECK(s.link != LinkState::EcuOk);
  CHECK(r.q(s, Param::Rpm) != Quality::Valid);
  r.run(25000);
  s = r.snap();
  CHECK(s.link == LinkState::EcuOk);
  CHECK(s.connect_attempts >= 2);
  CHECK(r.q(s, Param::Rpm) == Quality::Valid);
}

TEST_CASE("sessao: queda e retorno do Bluetooth - desconectado, intervalo entre tentativas, reconecta") {
  Rig r(Scenario::Reconnect);  // enlace cai de 6 s a 14 s
  r.run(5500);
  CHECK(r.snap().link == LinkState::EcuOk);
  r.run(3500);  // ~9 s
  Snapshot s = r.snap();
  CHECK((s.link == LinkState::Disconnected || s.link == LinkState::Connecting));
  CHECK(r.q(s, Param::Rpm) == Quality::Stale);
  // ha intervalo entre tentativas: em ~8 s de queda nao pode haver tentativas em laco apertado
  r.run(5000);  // ~14 s
  CHECK(r.snap().connect_attempts <= 6);
  r.run(15000);
  s = r.snap();
  CHECK(s.link == LinkState::EcuOk);
  CHECK(r.q(s, Param::Rpm) == Quality::Valid);
}

TEST_CASE("sessao: pedido de reconexao do usuario reinicia a conexao") {
  Rig r(Scenario::Idle);
  r.run(6000);
  REQUIRE(r.snap().link == LinkState::EcuOk);
  const uint32_t attempts = r.snap().connect_attempts;
  r.session.requestReconnect(r.now);
  CHECK(r.snap().link == LinkState::Disconnected);
  r.run(8000);
  CHECK(r.snap().link == LinkState::EcuOk);
  CHECK(r.snap().connect_attempts == attempts + 1);
}

TEST_CASE("sessao: frequencia efetiva e latencias medidas") {
  Rig r(Scenario::Idle);
  r.run(15000);
  const Snapshot s = r.snap();
  const Reading& rpm = s.readings[(int)Param::Rpm];
  const float hz = rpm.rateHz(r.now, paramInfo(Param::Rpm).stale_ms);
  CHECK(hz > 4.0f);   // RPM alterna com as demais consultas (~60 ms cada)
  CHECK(hz < 20.0f);
  CHECK(s.queries_per_s > 8.0f);
  CHECK(s.ecu_latency.ema_ms > 30.0f);
  CHECK(s.ecu_latency.ema_ms < 80.0f);
  CHECK(s.adapter_latency.count > 0);
  CHECK(s.adapter_latency.ema_ms > 20.0f);
  CHECK(s.queries_ok > 100);
}

TEST_CASE("sessao: RPM atualiza bem mais rapido que parametros lentos") {
  Rig r(Scenario::Idle);
  r.run(20000);
  const Snapshot s = r.snap();
  CHECK(s.readings[(int)Param::Rpm].samples > 5 * s.readings[(int)Param::Coolant].samples);
}

// ------------------------------------------------------------ consultas sob demanda e pausa
TEST_CASE("sessao: so consulta os itens que alguma tela usa (mascara de itens desejados)") {
  Rig r(Scenario::AllParams);
  r.session.setWantedMask(itemBit(Param::Coolant));  // RPM entra sempre
  r.run(15000);
  const Snapshot s = r.snap();
  CHECK(s.readings[(int)Param::Rpm].samples > 20);
  CHECK(s.readings[(int)Param::Coolant].samples > 2);
  CHECK(s.readings[(int)Param::Map].samples == 0);      // suportado, mas nenhuma tela pede
  CHECK(s.readings[(int)Param::Throttle].samples == 0);
  CHECK(s.readings[(int)Param::Map].errors == 0);
  // pedir depois passa a consultar
  r.session.setWantedMask(itemBit(Param::Coolant) | itemBit(Param::Throttle));
  r.run(8000);
  CHECK(r.snap().readings[(int)Param::Throttle].samples > 2);
}

TEST_CASE("sessao: o mesmo item em varios instrumentos gera uma unica consulta") {
  // a mascara e por item: dois instrumentos com 'obd.coolant' marcam o mesmo bit
  uint64_t m = 0;
  m |= itemBit(Param::Coolant);
  m |= itemBit(Param::Coolant);
  CHECK(m == itemBit(Param::Coolant));
  Rig r(Scenario::Idle);
  r.session.setWantedMask(m);
  r.run(20000);
  const Snapshot s = r.snap();
  // periodo do liquido: 2 s => cerca de 9 consultas em ~18 s uteis, nunca uma por instrumento/atualizacao de tela
  CHECK(s.readings[(int)Param::Coolant].samples <= 12);
  CHECK(s.readings[(int)Param::Coolant].samples >= 5);
}

TEST_CASE("sessao: dependencias de itens calculados sao incluidas") {
  const uint64_t m = withDependencies(itemBit(Param::VoltageBest));
  CHECK((m & itemBit(Param::EcuVoltage)) != 0);
  CHECK((m & itemBit(Param::AdapterVoltage)) != 0);
  CHECK((m & itemBit(Param::Rpm)) != 0);
}

TEST_CASE("sessao: pausa desconecta sem consultar e retoma sozinha") {
  Rig r(Scenario::Idle);
  r.run(8000);
  REQUIRE(r.snap().link == LinkState::EcuOk);
  CHECK(r.snap().discovered);
  r.session.setPaused(true);
  r.run(100);
  Snapshot s = r.snap();
  CHECK(s.paused);
  CHECK(s.link == LinkState::Disconnected);
  CHECK(r.q(s, Param::Rpm) == Quality::Stale);  // nao parece atual
  const uint32_t total = s.queries_total;
  r.run(5000);
  CHECK(r.snap().queries_total == total);        // nenhuma consulta durante a pausa
  CHECK(r.session.state() == ObdSession::State::Paused);
  r.session.setPaused(false);
  r.run(9000);
  s = r.snap();
  CHECK_FALSE(s.paused);
  CHECK(s.link == LinkState::EcuOk);
  CHECK(r.q(s, Param::Rpm) == Quality::Valid);
}

TEST_CASE("catalogo: disponibilidade - nao verificado, disponivel e nao suportado") {
  Snapshot s;
  CHECK(availability(s, Param::Rpm) == Availability::Unverified);  // sem descoberta
  CHECK(availability(s, Param::LinkStateItem) == Availability::Available);
  CHECK(availability(s, Param::VoltageBest) == Availability::Available);
  s.discovered = true;
  s.readings[(int)Param::Map].unsupported = true;
  CHECK(availability(s, Param::Map) == Availability::Unsupported);
  CHECK(availability(s, Param::Rpm) == Availability::Available);
  CHECK(availability(s, Param::HeapFree) == Availability::Unsupported);  // sem leitura de memoria (simulador)
  fillDerived(s, 1000, DerivedExtras{123});
  CHECK(availability(s, Param::HeapFree) == Availability::Available);
  Rig r(Scenario::Unsupported);
  r.run(10000);
  Snapshot sn = r.snap();
  CHECK(availability(sn, Param::Map) == Availability::Unsupported);
  CHECK(availability(sn, Param::Rpm) == Availability::Available);
  CHECK(availability(sn, Param::Throttle) == Availability::Unsupported);  // PID nao suportado neste perfil
}

TEST_CASE("catalogo: tensao calculada usa a ECU e cai para o adaptador, identificando a origem") {
  Snapshot s;
  const uint32_t now = 5000;
  s.readings[(int)Param::AdapterVoltage].addSample(13.5f, now, 20);
  fillDerived(s, now, DerivedExtras{});
  CHECK(s.readings[(int)Param::VoltageBest].value == doctest::Approx(13.5f));
  CHECK(s.readings[(int)Param::VoltageBest].via == (uint8_t)Param::AdapterVoltage);
  s.readings[(int)Param::EcuVoltage].addSample(14.1f, now, 20);
  fillDerived(s, now, DerivedExtras{});
  CHECK(s.readings[(int)Param::VoltageBest].value == doctest::Approx(14.1f));
  CHECK(s.readings[(int)Param::VoltageBest].via == (uint8_t)Param::EcuVoltage);
  // ambas antigas: sem valor (nao mantem um numero velho como se fosse atual)
  fillDerived(s, now + 60000, DerivedExtras{});
  CHECK_FALSE(s.readings[(int)Param::VoltageBest].has_value);
}

TEST_CASE("catalogo: PIDs adicionais decodificam pelas formulas do SAE J1979") {
  float a, b;
  bool h;
  const uint8_t one[] = {0x80};
  decodeParam(Param::EngineLoad, one, 1, a, b, h);
  CHECK(a == doctest::Approx(50.2f).epsilon(0.01));
  decodeParam(Param::TimingAdvance, one, 1, a, b, h);
  CHECK(a == doctest::Approx(0.0f));            // 0x80/2-64
  decodeParam(Param::OilTemp, one, 1, a, b, h);
  CHECK(a == doctest::Approx(88.0f));
  decodeParam(Param::FuelPressure, one, 1, a, b, h);
  CHECK(a == doctest::Approx(384.0f));
  const uint8_t two[] = {0x01, 0x2C};
  decodeParam(Param::Maf, two, 2, a, b, h);
  CHECK(a == doctest::Approx(3.0f));            // 300/100
  decodeParam(Param::FuelRate, two, 2, a, b, h);
  CHECK(a == doctest::Approx(15.0f));           // 300/20
  decodeParam(Param::CatTemp, two, 2, a, b, h);
  CHECK(a == doctest::Approx(-10.0f));          // 300/10-40
  decodeParam(Param::Ethanol, one, 1, a, b, h);
  CHECK(a == doctest::Approx(50.2f).epsilon(0.01));
}
