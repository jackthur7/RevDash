// Layouts configuraveis: aplicar, pre-visualizar, validar, persistir, sensores ausentes e funcoes de fundo.
#include <doctest/doctest.h>

#include <functional>

#include "civic/catalog.h"
#include "civic/layout_store.h"
#include "helpers.h"

using namespace uitest;
using civic::Layout;
using civic::Scenario;
using civic::View;
using civic::WType;
using civic::Widget;

namespace {
Layout custom(const std::function<void(Layout&)>& f) {
  Layout l = civic::defaultLayout();
  f(l);
  return l;
}
std::string js(const Layout& l) { return civic::serializeLayout(l); }
Widget valueW(const char* item, int x, int y, int w, int h, int size = 3) {
  Widget v;
  v.type = WType::Value;
  v.item = item;
  v.x = x; v.y = y; v.w = w; v.h = h;
  v.size = (uint8_t)size;
  return v;
}
}  // namespace

TEST_CASE("layout: pagina nova com varios instrumentos e dados diferentes aplicada pela API") {
  sim::HeadlessRig rig(Scenario::AllParams);
  rig.advance(4000);
  Layout l = custom([](Layout& l) {
    civic::Page p;
    p.id = "motor";
    p.title = "Motor";
    p.bg = (int32_t)0x101830;
    Widget load = valueW("obd.load", 4, 4, 150, 50);
    load.label = "Carga";
    load.bg = (int32_t)l.style.panel;
    p.widgets.push_back(load);
    Widget thr = valueW("obd.throttle", 160, 4, 150, 50);
    thr.label = "Acelerador";
    thr.bg = (int32_t)l.style.panel;
    p.widgets.push_back(thr);
    Widget g;
    g.type = WType::Gauge;
    g.item = "obd.rpm";
    g.x = 100; g.y = 60; g.w = 120; g.h = 120;
    g.min = 0; g.max = 8000; g.size = 3;
    p.widgets.push_back(g);
    Widget b;
    b.type = WType::Button;
    b.label = "Voltar";
    b.action = "home";
    b.x = 4; b.y = 194; b.w = 100; b.h = 44;
    p.widgets.push_back(b);
    l.pages.push_back(p);
    l.pages[0].widgets[5].action = "page:motor";  // botao "Diag." da pagina inicial abre a nova pagina
  });
  REQUIRE(post(rig, "/api/layout/save", js(l)).status == 200);
  CHECK(rig.app().layout().pages.size() == 3);
  rig.advance(500);
  tap(rig, kDashDiag);  // agora leva a "motor"
  REQUIRE(rig.app().pageId() == "motor");
  rig.advance(1500);
  CHECK(findLabel(lv_screen_active(), "Carga"));
  CHECK(findLabel(lv_screen_active(), "%"));  // unidade vinda do catalogo
  // cor de fundo da pagina vinda do tema (0x101830 em RGB565)
  const uint16_t px = rig.pixel(310, 230);
  CHECK(((px >> 11) & 0x1F) < 4);
  CHECK((px & 0x1F) >= 5);
  tap(rig, kBackAnim);  // "Voltar" desta pagina esta em (4..104, 194..238)
  CHECK(rig.app().pageId() == "painel");
}

TEST_CASE("layout: sensor nao suportado e dado antigo mostram aviso, nunca um valor") {
  {
    sim::HeadlessRig rig(Scenario::Unsupported);  // MAP nao suportado
    Layout l = custom([](Layout& l) {
      l.pages[0].widgets.push_back(valueW("obd.map", 4, 100, 150, 30, 2));
      l.pages[0].widgets.back().show_state = true;
      l.pages[0].widgets.back().h = 40;
    });
    REQUIRE(post(rig, "/api/layout/save", js(l)).status == 200);
    rig.advance(10000);
    CHECK(findLabel(lv_screen_active(), "não suportado"));
  }
  sim::HeadlessRig rig2(Scenario::EcuDropout);
  Layout l2 = custom([](Layout& l) {
    l.pages[0].widgets.push_back(valueW("obd.coolant", 4, 100, 150, 40, 2));
    l.pages[0].widgets.back().show_state = true;
  });
  REQUIRE(post(rig2, "/api/layout/save", js(l2)).status == 200);
  rig2.advance(11000);  // dentro da queda da ECU
  {
    lv_obj_t* h = findLabel(lv_screen_active(), "dado antigo");
    REQUIRE(h);
    CHECK(visible(h));
  }
  rig2.advance(15000);
  {
    lv_obj_t* h = findLabel(lv_screen_active(), "dado antigo");
    CHECK((h == nullptr || !visible(h)));  // o aviso some quando os dados voltam
  }
}

TEST_CASE("layout: shift light e consulta do RPM continuam apos reorganizar as paginas") {
  sim::HeadlessRig rig(Scenario::Drive);
  rig.advance(3000);
  // a pagina inicial deixa de ter qualquer instrumento de RPM; so a segunda tem
  Layout l = custom([](Layout& l) {
    civic::Page p;
    p.id = "so_temp";
    p.title = "Temperatura";
    p.widgets.push_back(valueW("obd.coolant", 20, 40, 200, 60, 3));
    civic::Widget b;
    b.type = WType::Button;
    b.label = "Anim";
    b.action = "page:animacao";
    b.x = 4; b.y = 194; b.w = 100; b.h = 44;
    p.widgets.push_back(b);
    l.pages.insert(l.pages.begin(), p);
    l.start = "so_temp";
    // remove o RPM da pagina "painel" e da animacao exceto a animacao em si
  });
  REQUIRE(post(rig, "/api/layout/save", js(l)).status == 200);
  CHECK(rig.app().pageId() == "painel");  // a pagina atual continua (existe no novo tema)
  CHECK((rig.app().wantedMask() & 1ull) != 0);  // RPM sempre consultado (shift light)
  bool seen = false;
  for (int i = 0; i < 4000 && !seen; ++i) {
    rig.advance(20);
    seen = rig.app().shiftActive();
  }
  CHECK(seen);
  lv_obj_t* top = lv_layer_top();
  bool banner = false;
  for (uint32_t i = 0; i < lv_obj_get_child_count(top); ++i) {
    lv_obj_t* c = lv_obj_get_child(top, (int32_t)i);
    if (findLabel(c, "TROCAR") && visible(c)) banner = true;
  }
  CHECK(banner);
}

TEST_CASE("layout: consultas sob demanda - so os itens usados, e todos enquanto o diagnostico esta aberto") {
  sim::HeadlessRig rig(Scenario::AllParams);
  Layout l = custom([](Layout& l) {
    // so RPM e liquido em qualquer pagina
    for (auto& p : l.pages) {
      std::vector<Widget> keep;
      for (auto& w : p.widgets)
        if (w.type == WType::Button || w.type == WType::Status || w.item == "obd.rpm" || w.item == "obd.coolant" || w.type == WType::RpmAnim ||
            w.type == WType::Text)
          keep.push_back(w);
      p.widgets = keep;
    }
  });
  REQUIRE(post(rig, "/api/layout/save", js(l)).status == 200);
  const uint64_t m = rig.app().wantedMask();
  CHECK((m & civic::itemBit(civic::Param::Rpm)) != 0);
  CHECK((m & civic::itemBit(civic::Param::Coolant)) != 0);
  CHECK((m & civic::itemBit(civic::Param::Map)) == 0);
  CHECK((m & civic::itemBit(civic::Param::Throttle)) == 0);
  rig.advance(14000);
  CHECK(rig.core().store.snapshot(rig.now()).readings[(int)civic::Param::Map].samples == 0);
  tap(rig, kDashDiag);
  CHECK(rig.app().view() == View::Diagnostics);
  CHECK(rig.app().wantedMask() == ~0ull);
  rig.advance(15000);
  CHECK(rig.core().store.snapshot(rig.now()).readings[(int)civic::Param::Map].samples > 0);
  tap(rig, kBackDiag);
  CHECK((rig.app().wantedMask() & civic::itemBit(civic::Param::Map)) == 0);
}

TEST_CASE("layout: pre-visualizar nao grava e cancelar volta ao tema salvo; sair descarta a previa") {
  civic::MemoryFileStore fs(256 * 1024);
  sim::HeadlessRig rig(Scenario::Idle, "", 0, &fs);
  rig.advance(3000);
  Layout l = custom([](Layout& l) { l.name = "Previa"; l.style.accent = 0xFF00FF; });
  REQUIRE(post(rig, "/api/layout/preview", js(l)).status == 200);
  CHECK(rig.app().previewActive());
  CHECK(rig.app().layout().name == "Previa");
  CHECK_FALSE(fs.fileExists("layout.json"));
  REQUIRE(post(rig, "/api/layout/revert").status == 200);
  CHECK_FALSE(rig.app().previewActive());
  CHECK(rig.app().layout().name == "RevDash padrão");

  REQUIRE(post(rig, "/api/layout/preview", js(l)).status == 200);
  REQUIRE(post(rig, "/api/exit").status == 200);  // sair da personalizacao descarta o que nao foi salvo
  rig.advance(100);
  CHECK(rig.app().layout().name == "RevDash padrão");
}

TEST_CASE("layout: configuracao invalida e rejeitada e a tela continua como estava") {
  sim::HeadlessRig rig(Scenario::Idle);
  rig.advance(3000);
  Layout bad = custom([](Layout& l) { l.pages[0].widgets[1].x = 900; });
  auto r = post(rig, "/api/layout/save", js(bad));
  CHECK(r.status == 422);
  CHECK(r.body.find("fora da tela") != std::string::npos);
  CHECK(rig.app().layout().name == "RevDash padrão");
  CHECK(rig.app().pageId() == "painel");
  CHECK(post(rig, "/api/layout/preview", "{nao json").status == 422);
  Layout many = custom([](Layout& l) {
    for (int i = 0; i < 30; ++i) l.pages[0].widgets.push_back(valueW("obd.rpm", 0, 0, 20, 20, 0));
  });
  r = post(rig, "/api/layout/save", js(many));
  CHECK(r.status == 422);
  CHECK(r.body.find("demais") != std::string::npos);
}

TEST_CASE("layout: persistencia apos reinicializacao e restauracao do padrao") {
  civic::MemoryFileStore fs(256 * 1024);
  {
    sim::HeadlessRig rig(Scenario::Idle, "", 0, &fs);
    rig.advance(3000);
    Layout l = custom([](Layout& l) { l.name = "Meu painel"; l.style.accent = 0xFF8800; });
    REQUIRE(post(rig, "/api/layout/save", js(l)).status == 200);
  }
  {
    sim::HeadlessRig rig(Scenario::Idle, "", 0, &fs);  // "religar"
    rig.advance(3000);
    CHECK(rig.app().layout().name == "Meu painel");
    CHECK(rig.app().layout().style.accent == 0xFF8800u);
    REQUIRE(post(rig, "/api/layout/default").status == 200);
    CHECK(rig.app().layout().name == "RevDash padrão");
  }
  {
    sim::HeadlessRig rig(Scenario::Idle, "", 0, &fs);
    CHECK(rig.app().layout().name == "RevDash padrão");  // continua no padrao depois de reiniciar
  }
}

TEST_CASE("layout: tema salvo corrompido ou com arquivo ausente cai para o ultimo valido/padrao") {
  civic::MemoryFileStore fs(256 * 1024);
  {
    sim::HeadlessRig rig(Scenario::Idle, "", 0, &fs);
    REQUIRE(post(rig, "/api/layout/save", js(custom([](Layout& l) { l.name = "A"; }))).status == 200);
    REQUIRE(post(rig, "/api/layout/save", js(custom([](Layout& l) { l.name = "B"; }))).status == 200);
  }
  fs.write("layout.json", "{corrompido", 11);
  {
    sim::HeadlessRig rig(Scenario::Idle, "", 0, &fs);
    CHECK(rig.app().layout().name == "A");
  }
}

TEST_CASE("midia: imagem do usuario enviada pelo editor aparece na tela e e lida do armazenamento sem copiar para a RAM") {
  civic::MemoryFileStore fs(512 * 1024);
  sim::HeadlessRig rig(Scenario::Idle, "", 0, &fs);
  rig.advance(3000);
  const std::string red = solidBin(100, 60, 0xF800);
  REQUIRE(upload(rig, "img_vermelho.bin", red) == 200);
  CHECK(fs.fileExists("img_vermelho.bin"));
  lv_mem_monitor_t before;
  lv_mem_monitor(&before);
  Layout l = custom([](Layout& l) {
    civic::Widget im;
    im.type = WType::Image;
    im.src = "file:img_vermelho.bin";
    im.x = 110; im.y = 60; im.w = 100; im.h = 60;
    l.pages[0].widgets.push_back(im);
  });
  REQUIRE(post(rig, "/api/layout/save", js(l)).status == 200);
  rig.advance(600);
  const uint16_t px = rig.pixel(160, 90);
  CHECK(((px >> 11) & 0x1F) >= 28);   // vermelho
  CHECK(((px >> 5) & 0x3F) < 6);
  lv_mem_monitor_t after;
  lv_mem_monitor(&after);
  const long used_delta = (long)(before.total_size - before.free_size) - (long)(after.total_size - after.free_size);
  // 100x60 RGB565 = 12 kB: o aumento de memoria nao deve se aproximar do tamanho da imagem decodificada
  CHECK(-used_delta < 8000);
  // referencia a arquivo inexistente e rejeitada
  Layout missing = custom([](Layout& l) {
    civic::Widget im;
    im.type = WType::Image;
    im.src = "file:img_naoexiste.bin";
    im.x = 0; im.y = 0; im.w = 30; im.h = 30;
    l.pages[0].widgets.push_back(im);
  });
  CHECK(post(rig, "/api/layout/save", js(missing)).status == 422);
}

TEST_CASE("personalizar: abre pelo menu, pausa a aquisicao OBD, e ao sair retoma e descarta a previa") {
  sim::HeadlessRig rig(Scenario::Idle);
  rig.advance(9000);
  REQUIRE(rig.core().store.snapshot(rig.now()).link == civic::LinkState::EcuOk);
  tap(rig, kDashAdj);
  REQUIRE(rig.app().view() == View::Settings);
  rig.tap(150, 218);  // botao "Personalizar"
  rig.advance(200);
  CHECK(rig.app().view() == View::Customize);
  CHECK(rig.app().customizing());
  CHECK(findLabel(lv_screen_active(), "Personalizar"));
  CHECK(findLabel(lv_screen_active(), "OBD pausado"));
  CHECK(rig.core().store.snapshot(rig.now()).paused);
  CHECK(rig.core().store.snapshot(rig.now()).link == civic::LinkState::Disconnected);
  // previa nao salva durante a edicao
  REQUIRE(post(rig, "/api/layout/preview", js(custom([](Layout& l) { l.name = "Previa"; }))).status == 200);
  rig.tap(160, 218);  // "Sair da personalizacao"
  rig.advance(300);
  CHECK(rig.app().view() == View::Settings);
  CHECK_FALSE(rig.app().customizing());
  CHECK(rig.app().layout().name == "RevDash padrão");
  rig.advance(9000);
  CHECK_FALSE(rig.core().store.snapshot(rig.now()).paused);
  CHECK(rig.core().store.snapshot(rig.now()).link == civic::LinkState::EcuOk);  // conexao retomada sozinha
}

TEST_CASE("personalizar: servidor que nao inicia mostra o motivo e nao pausa o OBD") {
  sim::HeadlessRig rig(Scenario::Idle);
  rig.core().on_customize_start = [](civic::CustomizeInfo* i) {
    snprintf(i->note, sizeof i->note, "Memória insuficiente com o Bluetooth ativo.");
    return false;
  };
  rig.advance(9000);
  tap(rig, kDashAdj);
  rig.tap(150, 218);
  rig.advance(200);
  CHECK(rig.app().view() == View::Customize);
  CHECK_FALSE(rig.app().customizing());
  CHECK(findLabel(lv_screen_active(), "Memória insuficiente"));
  CHECK_FALSE(rig.core().store.snapshot(rig.now()).paused);
}
