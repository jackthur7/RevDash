// Paginas, shift light, animacao, configuracoes e indicacao de simulacao (UI real, tempo virtual).
#include <doctest/doctest.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "civic_ui/anim_config.h"
#include "helpers.h"

using namespace uitest;
using civic::View;
using civic::Scenario;

TEST_CASE("painel: RPM numerico em marcha lenta") {
  sim::HeadlessRig rig(Scenario::Idle);
  rig.advance(9000);
  REQUIRE(rig.app().pageId() == "painel");
  const int rpm = rpmValue(rig);
  CHECK(rpm > 780);
  CHECK(rpm < 920);
  CHECK(findLabel(lv_screen_active(), "ECU comunicando"));
  CHECK(findLabel(lv_screen_active(), "Tensão (ECU)"));  // origem da tensao identificada
}

TEST_CASE("painel: RPM valido igual a zero aparece como 0, nao como sem dados") {
  sim::HeadlessRig rig(Scenario::RpmZero);
  rig.advance(9000);
  CHECK(std::string(rig.app().rpmText()) == "0");
}

TEST_CASE("painel: adaptador sem ECU - RPM indisponivel, tensao do adaptador identificada") {
  sim::HeadlessRig rig(Scenario::AdapterNoEcu);
  rig.advance(14000);
  CHECK(std::string(rig.app().rpmText()) == "----");
  CHECK(findLabel(lv_screen_active(), "Adaptador sem ECU"));
  CHECK(findLabel(lv_screen_active(), "SEM DADOS DE RPM"));
  CHECK(findLabel(lv_screen_active(), "Tensão (adapt.)"));  // origem do valor identificada
}

TEST_CASE("painel: dado antigo nao fica parecendo atual apos perda de comunicacao") {
  sim::HeadlessRig rig(Scenario::EcuDropout);  // NO DATA de 5 s a 14 s do cenario
  rig.advance(4500);
  CHECK(rpmValue(rig) > 0);
  rig.advance(6500);
  CHECK(std::string(rig.app().rpmText()) == "----");
  lv_obj_t* temp = findLabel(lv_screen_active(), "--");
  CHECK(temp != nullptr);  // temperatura tambem deixa de mostrar o ultimo valor
  rig.advance(14000);
  CHECK(rpmValue(rig) > 0);  // recuperou
}

TEST_CASE("simulacao: indicada nas paginas funcionais, ausente na apresentacao") {
  sim::HeadlessRig rig(Scenario::Drive);
  rig.advance(300);
  {
    lv_obj_t* l = findLabel(lv_layer_top(), "SIMULAÇÃO");  // o selo fica na camada superior, fora do controle do tema
    REQUIRE(l);
    CHECK_FALSE(visible(l));  // oculto durante a apresentacao
  }
  rig.advance(3000);
  auto badge_visible = [&] {
    lv_obj_t* l = findLabel(lv_layer_top(), "SIMULAÇÃO");
    return l && visible(l);
  };
  CHECK(badge_visible());                      // painel
  tap(rig, kDashDiag);
  CHECK(rig.app().view() == View::Diagnostics);
  CHECK(badge_visible());
  tap(rig, kBackDiag);
  tap(rig, kDashAnim);
  CHECK(rig.app().pageId() == "animacao");
  CHECK(badge_visible());
  tap(rig, kBackAnim);
  tap(rig, kDashAdj);
  CHECK(rig.app().view() == View::Settings);
  CHECK(badge_visible());
}

TEST_CASE("navegacao por toque entre as paginas") {
  sim::HeadlessRig rig(Scenario::Idle);
  rig.advance(3000);
  tap(rig, kDashDiag);
  CHECK(rig.app().view() == View::Diagnostics);
  tap(rig, kBackDiag);
  CHECK(rig.app().pageId() == "painel");
  tap(rig, kDashAnim);
  CHECK(rig.app().pageId() == "animacao");
  tap(rig, kBackAnim);
  tap(rig, kDashAdj);
  CHECK(rig.app().view() == View::Settings);
  tap(rig, kBackAnim);
  CHECK(rig.app().pageId() == "painel");
}

TEST_CASE("brilho: botao percorre os niveis e atualiza o backlight") {
  sim::HeadlessRig rig(Scenario::Idle);
  rig.advance(3000);
  CHECK(rig.core().backlightPct() == 70);
  tap(rig, kDashBright);
  CHECK(rig.core().backlightPct() == 80);
  tap(rig, kDashBright);
  CHECK(rig.core().backlightPct() == 100);
  tap(rig, kDashBright);
  CHECK(rig.core().backlightPct() == 20);
  CHECK(findLabel(lv_screen_active(), "20%"));
}

TEST_CASE("diagnostico: origem, idade, dado antigo e nao suportado") {
  sim::HeadlessRig rig(Scenario::Unsupported);
  rig.advance(10000);
  tap(rig, kDashDiag);
  lv_obj_t* scr = lv_screen_active();
  CHECK(findLabel(scr, "01 0C"));        // origem do RPM
  CHECK(findLabel(scr, "AT RV"));         // origem da tensao do adaptador
  CHECK(findLabel(scr, "Lat. ECU"));      // latencia medida
  CHECK(findLabel(scr, "cons./s"));       // taxa efetiva
  CHECK_FALSE(findLabel(scr, "N/SUP.")); // itens suportados vem primeiro; os nao suportados ficam nas ultimas paginas
  bool saw_unsup = false, saw_lambda = false;
  for (int i = 0; i < 8 && !(saw_unsup && saw_lambda); ++i) {
    tap(rig, kPageBtn);
    saw_unsup |= findLabel(scr, "N/SUP.") != nullptr;   // MAP/IAT/lambda wideband: nao suportados neste perfil
    saw_lambda |= findLabel(scr, "Lambda medida") != nullptr;
  }
  CHECK(saw_unsup);
  CHECK(saw_lambda);
}

TEST_CASE("diagnostico: dado antigo aparece com valor retido e idade, nunca como atual") {
  sim::HeadlessRig rig(Scenario::EcuDropout);
  rig.advance(11000);
  tap(rig, kDashDiag);
  lv_obj_t* scr = lv_screen_active();
  lv_obj_t* name = findLabel(scr, "Rotação");
  REQUIRE(name);
  CHECK(findLabel(scr, "Adaptador sem ECU"));
  // a linha do RPM mostra valor antigo em amarelo e idade > 1 s
  bool found_old = false;
  const uint32_t n = lv_obj_get_child_count(scr);
  for (uint32_t i = 0; i < n; ++i) {
    lv_obj_t* c = lv_obj_get_child(scr, (int32_t)i);
    if (lv_obj_check_type(c, &lv_label_class)) {
      const char* t = lv_label_get_text(c);
      if (t && std::string(t).find(" rpm") != std::string::npos) found_old = true;
    }
  }
  CHECK(found_old);
}

TEST_CASE("diagnostico: botao Reconectar solicita nova conexao e o painel se recupera") {
  sim::HeadlessRig rig(Scenario::Idle);
  rig.advance(8000);
  tap(rig, kDashDiag);
  REQUIRE(rig.core().store.snapshot(rig.now()).link == civic::LinkState::EcuOk);
  tap(rig, kReconnDiag);
  CHECK(rig.core().reconnectRequests() == 1);
  CHECK(rig.core().store.snapshot(rig.now()).link != civic::LinkState::EcuOk);
  rig.advance(9000);
  CHECK(rig.core().store.snapshot(rig.now()).link == civic::LinkState::EcuOk);
}

// ------------------------------------------------------------------------ shift light
TEST_CASE("shift light: histerese na pratica - oscilacao em torno do limite nao pisca") {
  sim::HeadlessRig rig(Scenario::OscShift);  // +/-150 rpm em torno do limite (histerese 200)
  rig.advance(6000);
  int transitions = 0;
  bool last = rig.app().shiftActive();
  int active_samples = 0, total = 0;
  for (int i = 0; i < 1500; ++i) {  // 30 s
    rig.advance(20);
    const bool a = rig.app().shiftActive();
    transitions += (a != last);
    last = a;
    active_samples += a;
    total++;
  }
  CHECK(transitions <= 2);
  CHECK(active_samples > total / 2);  // aceso a maior parte do tempo, sem piscar
}

TEST_CASE("shift light: desativado quando o RPM esta antigo ou invalido") {
  sim::HeadlessRig rig(Scenario::Drive);
  bool seen = false;
  for (int i = 0; i < 4000 && !seen; ++i) {
    rig.advance(20);
    seen = rig.app().shiftActive();
  }
  REQUIRE(seen);  // ciclo de uso passa do limite demonstrativo
  rig.core().setScenario(Scenario::AdapterNoEcu, rig.now());
  rig.advance(6000);
  CHECK_FALSE(rig.app().shiftActive());
}

TEST_CASE("shift light: aviso destacado aparece sobre a pagina animada e nao captura toques") {
  sim::HeadlessRig rig(Scenario::Drive);
  rig.advance(3000);
  tap(rig, kDashAnim);
  REQUIRE(rig.app().pageId() == "animacao");
  bool seen = false;
  for (int i = 0; i < 4000 && !seen; ++i) {
    rig.advance(20);
    seen = rig.app().shiftActive();
  }
  REQUIRE(seen);
  lv_obj_t* top = lv_layer_top();
  bool banner_shown = false;
  for (uint32_t i = 0; i < lv_obj_get_child_count(top); ++i) {
    lv_obj_t* c = lv_obj_get_child(top, (int32_t)i);
    CHECK_FALSE(lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE));  // nao intercepta o toque
    if (findLabel(c, "TROCAR") && visible(c)) banner_shown = true;
  }
  CHECK(banner_shown);
  tap(rig, kBackAnim);  // o botao Voltar continua funcionando com o aviso aceso
  CHECK(rig.app().pageId() == "painel");
}

// -------------------------------------------------------------------------- animacao
TEST_CASE("animacao: o quadro acompanha a rotacao, avancando e retornando") {
  sim::HeadlessRig rig(Scenario::Sweep);  // 800 -> 6800 -> 800 rpm
  rig.advance(3000);
  tap(rig, kDashAnim);
  std::vector<int> seq;
  for (int i = 0; i < 1500; ++i) {  // 30 s: dois ciclos
    rig.advance(20);
    const int f = rig.app().frameIndex();
    if (seq.empty() || seq.back() != f) seq.push_back(f);
  }
  const int last_idx = (int)(sizeof(civic::kAnimBounds) / sizeof(civic::kAnimBounds[0]));
  int maxf = 0, minf = 99;
  for (int f : seq) {
    maxf = f > maxf ? f : maxf;
    minf = f < minf ? f : minf;
  }
  CHECK(maxf == last_idx);           // chega ao ultimo quadro
  CHECK(minf <= 1);                  // e volta aos primeiros
  bool went_up = false, went_down = false;
  for (size_t i = 1; i < seq.size(); ++i) {
    went_up |= seq[i] > seq[i - 1];
    went_down |= seq[i] < seq[i - 1];
    CHECK(std::abs(seq[i] - seq[i - 1]) <= 1);  // varredura suave: um quadro por vez
  }
  CHECK(went_up);
  CHECK(went_down);
}

TEST_CASE("animacao: oscilacao perto das fronteiras troca bem menos de quadros que sem histerese") {
  sim::HeadlessRig rig(Scenario::OscFrames);  // +/-80 rpm em torno de cada fronteira (histerese 100)
  rig.advance(6000);
  tap(rig, kDashAnim);
  int changes = 0, naive_changes = 0;
  int last = rig.app().frameIndex();
  auto naive = [](float rpm) {
    int i = 0;
    while (i < civic::kAnimBoundCount && rpm >= civic::kAnimBounds[i]) ++i;
    return i;
  };
  int nlast = -1;
  for (int i = 0; i < 1500; ++i) {  // 30 s
    rig.advance(20);
    const int f = rig.app().frameIndex();
    changes += (f != last);
    last = f;
    const civic::Snapshot s = rig.core().store.snapshot(rig.now());
    const civic::Reading& r = s.readings[(int)civic::Param::Rpm];
    if (r.has_value) {
      const int n = naive(r.value);
      if (nlast >= 0) naive_changes += (n != nlast);
      nlast = n;
    }
  }
  CHECK(naive_changes > 30);               // sem histerese haveria dezenas de trocas
  CHECK(changes <= 12);                    // so acompanha a mudanca de fronteira a cada 5 s
}

TEST_CASE("animacao: RPM antigo/invalido entra em estado neutro e indica perda de dados") {
  sim::HeadlessRig rig(Scenario::EcuDropout);
  rig.advance(11000);
  tap(rig, kDashAnim);
  REQUIRE(rig.app().pageId() == "animacao");
  rig.advance(300);
  CHECK(rig.app().frameNeutral());
  CHECK(rig.app().frameIndex() == 0);
  CHECK(findLabel(lv_screen_active(), "SEM DADOS"));
  CHECK(findLabel(lv_screen_active(), "----"));  // nunca inventa rotacao
  rig.advance(15000);                            // ECU volta
  CHECK_FALSE(rig.app().frameNeutral());
}

// ---------------------------------------------------------------------------- ajustes
TEST_CASE("ajustes: limite de troca configuravel, persistente e gravado so quando muda") {
  const std::string file = "/tmp/civic_ui_test_settings.txt";
  std::remove(file.c_str());
  {
    sim::HeadlessRig rig(Scenario::Idle, file);
    rig.advance(3000);
    tap(rig, kDashAdj);
    REQUIRE(rig.app().view() == View::Settings);
    CHECK(findLabel(lv_screen_active(), "DEMONSTRATIVO"));  // valor demonstrativo identificado
    CHECK(rig.core().settings.get().shift_rpm == civic::kDemoShiftRpm);
    rig.advance(3000);
    CHECK(rig.app().settingsSaveCount() == 0);  // nada alterado: nada gravado
    tap(rig, kShiftPlus);
    tap(rig, kShiftPlus);
    tap(rig, kShiftPlus);
    CHECK(rig.core().settings.get().shift_rpm == civic::kDemoShiftRpm + 300);
    CHECK(rig.core().settings.get().shift_user_set);
    CHECK(findLabel(lv_screen_active(), "5300"));
    CHECK_FALSE(findLabel(lv_screen_active(), "DEMONSTRATIVO"));
    CHECK(rig.app().settingsSaveCount() == 0);  // ainda dentro do atraso de agrupamento
    rig.advance(2500);
    CHECK(rig.app().settingsSaveCount() == 1);  // gravou uma unica vez
    rig.advance(5000);
    CHECK(rig.app().settingsSaveCount() == 1);
  }
  {
    sim::HeadlessRig rig2(Scenario::Idle, file);  // "religar": configuracao persistida
    CHECK(rig2.core().settings.get().shift_rpm == civic::kDemoShiftRpm + 300);
    CHECK(rig2.core().settings.get().shift_user_set);
  }
  std::remove(file.c_str());
}

TEST_CASE("ajustes: botao Reconectar OBD") {
  sim::HeadlessRig rig(Scenario::Idle);
  rig.advance(8000);
  tap(rig, kDashAdj);
  tap(rig, kReconnSettings);
  CHECK(rig.core().reconnectRequests() == 1);
}

// ----------------------------------------------------------------- configuracao da animacao
#include "civic_assets/assets.h"

TEST_CASE("configuracao: fronteiras da animacao crescentes e coerentes com a quantidade de quadros") {
  const int n_bounds = civic::kAnimBoundCount;
  CHECK((int)kRpmFrameCount == n_bounds + 1);  // N quadros => N-1 fronteiras (veja anim_config.h)
  for (int i = 1; i < n_bounds; ++i) CHECK(civic::kAnimBounds[i] > civic::kAnimBounds[i - 1]);
  // a histerese nao pode fundir fronteiras vizinhas
  for (int i = 1; i < n_bounds; ++i)
    CHECK(civic::kAnimBounds[i] - civic::kAnimBounds[i - 1] > 2 * civic::kAnimHysteresisRpm);
}
