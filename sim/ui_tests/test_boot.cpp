// Apresentacao inicial Honda + Gengar (UI real em framebuffer, tempo virtual).
#include <doctest/doctest.h>

#include "helpers.h"

using namespace uitest;
using civic::View;
using civic::Scenario;

TEST_CASE("boot: mostra SOMENTE as duas imagens - sem texto, indicador ou barra") {
  sim::HeadlessRig rig(Scenario::Drive);
  rig.advance(200);
  REQUIRE(rig.app().view() == View::Boot);
  lv_obj_t* scr = lv_screen_active();
  CHECK(countLabels(scr) == 0);                      // nenhum texto
  CHECK(lv_obj_get_child_count(scr) == 2);           // apenas Honda e Gengar (cada imagem dentro de sua caixa)
  for (uint32_t i = 0; i < lv_obj_get_child_count(scr); ++i) {
    lv_obj_t* box = lv_obj_get_child(scr, (int32_t)i);
    REQUIRE(lv_obj_get_child_count(box) == 1);
    CHECK(lv_obj_check_type(lv_obj_get_child(box, 0), &lv_image_class));
  }
  // nada na camada superior (aviso de troca, etc.) aparece durante a apresentacao
  lv_obj_t* top = lv_layer_top();
  for (uint32_t i = 0; i < lv_obj_get_child_count(top); ++i) CHECK_FALSE(visible(lv_obj_get_child(top, (int32_t)i)));
  // fundo escuro
  CHECK(rig.pixel(2, 2) == rig.pixel(317, 237));
  CHECK(((rig.pixel(2, 2) >> 11) & 0x1F) < 6);
}

TEST_CASE("boot: dura 2,5 s por padrao e abre o painel mesmo sem conexao OBD") {
  sim::HeadlessRig rig(Scenario::AdapterNoEcu);
  rig.advance(2400);
  CHECK(rig.app().view() == View::Boot);
  rig.advance(200);
  CHECK(rig.app().pageId() == "painel");
  CHECK(rig.app().boot().reason() == civic::BootSequence::EndReason::Timeout);
}

TEST_CASE("boot: um toque em qualquer ponto encerra imediatamente") {
  sim::HeadlessRig rig(Scenario::Drive);
  rig.advance(500);
  REQUIRE(rig.app().view() == View::Boot);
  rig.press(250, 40);
  rig.advance(60);
  CHECK(rig.app().pageId() == "painel");
  CHECK(rig.app().boot().reason() == civic::BootSequence::EndReason::Touch);
  rig.release();
}

TEST_CASE("boot: o toque que pula a apresentacao e consumido e nao aciona o botao do painel") {
  sim::HeadlessRig rig(Scenario::Drive);
  rig.advance(500);
  rig.press(kDashDiag[0], kDashDiag[1]);  // exatamente onde fica o botao "Diag." do painel
  rig.advance(120);
  rig.release();
  rig.advance(120);
  CHECK(rig.app().pageId() == "painel");  // nao abriu o diagnostico
  tap(rig, kDashDiag);                         // um novo toque funciona normalmente
  CHECK(rig.app().view() == View::Diagnostics);
}

TEST_CASE("boot: a conexao OBD inicia em segundo plano durante a apresentacao") {
  sim::HeadlessRig rig(Scenario::Drive);
  rig.advance(1200);
  REQUIRE(rig.app().view() == View::Boot);
  const civic::Snapshot s = rig.core().store.snapshot(rig.now());
  CHECK(s.connect_attempts >= 1);
  CHECK(s.link != civic::LinkState::Disconnected);
}

TEST_CASE("boot: nao se repete em reconexoes") {
  sim::HeadlessRig rig(Scenario::Reconnect);  // enlace cai de 6 s a 14 s e volta
  bool saw_boot_again = false;
  bool was_dashboard = false;
  bool saw_disconnect = false;
  for (int i = 0; i < 2400; ++i) {  // 24 s
    rig.advance(10);
    if (rig.app().pageId() == "painel") was_dashboard = true;
    if (was_dashboard && rig.app().view() == View::Boot) saw_boot_again = true;
    if (rig.core().store.snapshot(rig.now()).link == civic::LinkState::Disconnected) saw_disconnect = true;
  }
  CHECK(was_dashboard);
  CHECK(saw_disconnect);
  CHECK_FALSE(saw_boot_again);
  CHECK(rig.core().store.snapshot(rig.now()).link == civic::LinkState::EcuOk);
}
