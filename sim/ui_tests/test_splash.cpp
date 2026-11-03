// Apresentacao como pagina editavel (imagem, texto, animacao em sequencia) e rotacao de instrumentos.
#include <doctest/doctest.h>

#include "civic/file_store.h"
#include "civic/layout_store.h"
#include "helpers.h"

using namespace uitest;
using civic::Layout;
using civic::Scenario;
using civic::View;
using civic::WType;
using civic::Widget;

namespace {
bool isRed(uint16_t px) { return ((px >> 11) & 0x1F) >= 28 && ((px >> 5) & 0x3F) < 8 && (px & 0x1F) < 4; }
bool isGreen(uint16_t px) { return ((px >> 5) & 0x3F) >= 56 && ((px >> 11) & 0x1F) < 4 && (px & 0x1F) < 4; }
bool isBlue(uint16_t px) { return (px & 0x1F) >= 28 && ((px >> 11) & 0x1F) < 4 && ((px >> 5) & 0x3F) < 8; }

// Grava um tema no armazenamento antes de "ligar" o aparelho.
void seed(civic::MemoryFileStore& fs, const Layout& l) {
  const std::string j = civic::serializeLayout(l);
  REQUIRE(fs.write("layout.json", j.data(), j.size()));
}
}  // namespace

TEST_CASE("apresentacao: texto e imagem do tema aparecem; um toque encerra e e consumido") {
  civic::MemoryFileStore fs(256 * 1024);
  const std::string red = solidBin(80, 40, 0xF800);
  REQUIRE(fs.write("img_vermelho.bin", red.data(), red.size()));
  Layout l = civic::defaultLayout();
  l.splash.widgets.clear();
  Widget im;
  im.type = WType::Image;
  im.src = "file:img_vermelho.bin";
  im.x = 20; im.y = 20; im.w = 80; im.h = 40;
  Widget t;
  t.type = WType::Text;
  t.label = "OLA REVDASH";
  t.x = 20; t.y = 120; t.w = 280; t.h = 40;
  t.size = 3;
  l.splash.widgets = {im, t};
  seed(fs, l);
  sim::HeadlessRig rig(Scenario::Drive, "", 0, &fs);
  rig.advance(300);
  REQUIRE(rig.app().view() == View::Boot);
  CHECK(findLabel(lv_screen_active(), "OLA REVDASH"));
  CHECK(isRed(rig.pixel(60, 40)));
  rig.press(kDashDiag[0], kDashDiag[1]);
  rig.advance(120);
  rig.release();
  rig.advance(120);
  CHECK(rig.app().pageId() == "painel");
  CHECK(rig.app().view() == View::Layout);  // o toque nao acionou o botao "Diag."
}

TEST_CASE("apresentacao: animacao em sequencia troca de quadro com o tempo e dura o tempo configurado") {
  civic::MemoryFileStore fs(256 * 1024);
  const uint16_t cols[3] = {0xF800, 0x07E0, 0x001F};
  for (int i = 0; i < 3; ++i) {
    const std::string b = solidBin(60, 60, cols[i]);
    REQUIRE(fs.write(civic::seqFileName("cor", i), b.data(), b.size()));
  }
  Layout l = civic::defaultLayout();
  Widget s;
  s.type = WType::Seq;
  s.anim_name = "cor";
  s.frames = 3;
  s.fps = 5;  // 200 ms por quadro
  s.x = 130; s.y = 90; s.w = 60; s.h = 60;
  l.splash.widgets = {s};
  l.splash.ms = 3000;
  seed(fs, l);
  sim::HeadlessRig rig(Scenario::Drive, "", 0, &fs);
  rig.advance(40);
  REQUIRE(rig.app().view() == View::Boot);
  bool seen[3] = {false, false, false};
  for (int i = 0; i < 100; ++i) {  // 1,5 s
    rig.advance(15);
    const uint16_t px = rig.pixel(160, 120);
    if (isRed(px)) seen[0] = true;
    if (isGreen(px)) seen[1] = true;
    if (isBlue(px)) seen[2] = true;
  }
  CHECK(seen[0]);
  CHECK(seen[1]);
  CHECK(seen[2]);
  CHECK(rig.app().view() == View::Boot);
  rig.advance(2000);
  CHECK(rig.app().view() == View::Layout);
}

TEST_CASE("rotacao: imagem gira em torno do centro; instrumento de dados gira por recipiente") {
  civic::MemoryFileStore fs(256 * 1024);
  const std::string red = solidBin(100, 20, 0xF800);
  REQUIRE(fs.write("img_barra.bin", red.data(), red.size()));
  Layout l = civic::defaultLayout();
  Widget im;
  im.type = WType::Image;
  im.src = "file:img_barra.bin";
  im.x = 110; im.y = 110; im.w = 100; im.h = 20;
  im.rot = 90;
  l.splash.widgets = {im};
  seed(fs, l);
  sim::HeadlessRig rig(Scenario::Drive, "", 0, &fs);
  rig.advance(300);
  REQUIRE(rig.app().view() == View::Boot);
  CHECK(isRed(rig.pixel(160, 75)));          // virou vertical: ocupa acima do centro...
  CHECK(isRed(rig.pixel(160, 165)));         // ...e abaixo
  CHECK_FALSE(isRed(rig.pixel(120, 120)));   // onde ficava a ponta esquerda, agora vazio

  // Instrumento de dados com fundo, girado 90 graus numa pagina do tema
  Layout l2 = civic::defaultLayout();
  Widget v;
  v.type = WType::Value;
  v.item = "obd.rpm";
  v.x = 110; v.y = 105; v.w = 100; v.h = 30;
  v.size = 1;
  v.bg = 0xFF0000;
  v.rot = 90;
  l2.pages[0].widgets.clear();
  l2.pages[0].widgets.push_back(v);
  REQUIRE(post(rig, "/api/layout/save", civic::serializeLayout(l2)).status == 200);
  rig.advance(3500);
  REQUIRE(rig.app().view() == View::Layout);
  CHECK(isRed(rig.pixel(160, 70)));
  CHECK(isRed(rig.pixel(160, 165)));
  CHECK_FALSE(isRed(rig.pixel(115, 120)));
}

TEST_CASE("rotacao: animacao em sequencia girada e imagem embutida girada desenham sem falhar") {
  civic::MemoryFileStore fs(256 * 1024);
  for (int i = 0; i < 2; ++i) {
    const std::string b = solidBin(80, 20, i ? 0x07E0 : 0xF800);
    REQUIRE(fs.write(civic::seqFileName("giro", i), b.data(), b.size()));
  }
  Layout l = civic::defaultLayout();
  Widget s;
  s.type = WType::Seq;
  s.anim_name = "giro";
  s.frames = 2;
  s.fps = 5;
  s.x = 120; s.y = 110; s.w = 80; s.h = 20;
  s.rot = 90;
  Widget h = l.splash.widgets[0];
  h.x = 20; h.y = 80; h.w = 80; h.h = 80;
  h.rot = 30;
  l.splash.widgets = {h, s};
  l.splash.ms = 4000;
  seed(fs, l);
  sim::HeadlessRig rig(Scenario::Drive, "", 0, &fs);
  bool red = false, green = false;
  for (int i = 0; i < 80; ++i) {
    rig.advance(15);
    red |= isRed(rig.pixel(160, 100));    // barra vertical: acima do centro
    green |= isGreen(rig.pixel(160, 100));
  }
  CHECK(red);
  CHECK(green);
}
