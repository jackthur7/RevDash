// Modelo de layout: JSON versionado, validacao semantica, tema padrao.
#include <doctest/doctest.h>

#include <set>
#include <string>

#include "civic/layout.h"
#include "civic/params.h"

using namespace civic;

namespace {
struct Files : IFileExists {
  std::set<std::string> names;
  bool fileExists(const std::string& n) const override { return names.count(n) > 0; }
};
Report check(const Layout& l, const Files* f = nullptr) {
  Report r;
  ValidateCtx ctx;
  ctx.files = f;
  validateLayout(l, ctx, r);
  return r;
}
bool hasError(const Report& r, const std::string& needle) {
  for (const auto& i : r.issues)
    if (i.error && (i.path.find(needle) != std::string::npos || i.msg.find(needle) != std::string::npos)) return true;
  return false;
}
}  // namespace

TEST_CASE("layout: o tema padrao e valido, sem avisos") {
  const Layout l = defaultLayout();
  const Report r = check(l);
  for (const auto& i : r.issues) MESSAGE(i.path << ": " << i.msg);
  CHECK(r.ok());
  CHECK(r.issues.empty());
  CHECK(l.pages.size() == 2);
  CHECK(l.findPage("painel") != nullptr);
  CHECK(l.start == "painel");
}

TEST_CASE("layout: serializa e le de volta sem perder nada") {
  const Layout a = defaultLayout();
  const std::string json = serializeLayout(a);
  CHECK(json.size() < 6000);
  Layout b;
  Report r;
  REQUIRE(parseLayout(json, b, r));
  CHECK(serializeLayout(b) == json);  // ida e volta estavel
  CHECK(b.pages[0].widgets.size() == a.pages[0].widgets.size());
  CHECK(b.pages[1].widgets[1].bounds == a.pages[1].widgets[1].bounds);
  CHECK(check(b).ok());
}

TEST_CASE("layout: JSON invalido, tipos errados e valores fora da faixa") {
  Layout l;
  Report r;
  CHECK_FALSE(parseLayout("{nao e json", l, r));
  CHECK(hasError(r, "JSON inválido"));

  Report r2;
  CHECK_FALSE(parseLayout("[1,2]", l, r2));
  Report r3;
  CHECK_FALSE(parseLayout("{\"name\":\"x\",\"pages\":[]}", l, r3));  // sem versao
  Report r4;
  parseLayout("{\"v\":1,\"pages\":[{\"id\":\"a\",\"title\":\"A\",\"w\":[{\"t\":\"value\",\"x\":\"dez\",\"y\":0,\"w\":20,\"h\":20}]}]}", l, r4);
  CHECK(hasError(r4, "x"));
  Report r5;
  parseLayout("{\"v\":1,\"pages\":[{\"id\":\"a\",\"title\":\"A\",\"w\":[{\"t\":\"value\",\"x\":0,\"y\":0,\"w\":20,\"h\":20,\"scale\":1e30}]}]}", l, r5);
  CHECK(hasError(r5, "scale"));
  Report r6;
  parseLayout("{\"v\":1,\"pages\":[{\"id\":\"a\",\"title\":\"A\",\"w\":[{\"t\":\"foguete\",\"x\":0,\"y\":0,\"w\":20,\"h\":20}]}]}", l, r6);
  CHECK(hasError(r6, "desconhecido"));
  Report r7;
  parseLayout("{\"v\":1,\"pages\":[{\"id\":\"a\",\"title\":\"A\",\"bg\":\"vermelho\"}]}", l, r7);
  CHECK(hasError(r7, "cor inválida"));
  Report r8;
  CHECK_FALSE(parseLayout(std::string(kMaxLayoutJsonBytes + 1, ' '), l, r8));
  CHECK(hasError(r8, "grande demais"));
}

TEST_CASE("layout: campos desconhecidos sao ignorados (compatibilidade futura)") {
  Layout l = defaultLayout();
  std::string json = serializeLayout(l);
  json.insert(json.size() - 1, ",\"futuro\":{\"x\":1}");
  Layout out;
  Report r;
  CHECK(parseLayout(json, out, r));
}

TEST_CASE("layout: versao mais nova que a suportada e rejeitada com mensagem clara") {
  Layout l = defaultLayout();
  l.version = kLayoutVersion + 1;
  const Report r = check(l);
  CHECK_FALSE(r.ok());
  CHECK(hasError(r, "mais novo"));
}

TEST_CASE("layout: posicao, tamanho e referencias") {
  Layout l = defaultLayout();
  l.pages[0].widgets[1].x = 300;  // barra passa de 320
  CHECK(hasError(check(l), "fora da tela"));

  l = defaultLayout();
  l.pages[0].widgets[3].item = "obd.nao_existe";
  CHECK(hasError(check(l), "desconhecida"));

  l = defaultLayout();
  l.pages[1].id = "painel";  // repetido
  CHECK(hasError(check(l), "repetido"));

  l = defaultLayout();
  l.start = "sumiu";
  CHECK(hasError(check(l), "inicial"));

  l = defaultLayout();
  l.pages[0].widgets[5].action = "page:nao_existe";
  CHECK(hasError(check(l), "ação inválida"));

  l = defaultLayout();
  l.pages[0].widgets[2].w = 4;
  CHECK(hasError(check(l), "pequeno demais"));

  l = defaultLayout();
  l.pages[0].id = "Painel Principal!";
  CHECK(hasError(check(l), "identificador"));
}

TEST_CASE("layout: arquivos de imagem - caminhos inseguros e inexistentes sao rejeitados") {
  for (const char* bad : {"file:../etc/passwd", "file:/littlefs/layout.json", "file:a/b.bin", "file:imagem.png",
                          "file:IMG.bin", "file:.bin", "file:..bin", "file:a b.bin", "file:aaaaaaaaaaaaaaaaaaaaaaaaaaaa.bin", "http://x/y.bin", "foto"}) {
    Layout l = defaultLayout();
    Widget w;
    w.type = WType::Image;
    w.x = 10; w.y = 10; w.w = 40; w.h = 40;
    w.src = bad;
    l.pages[0].widgets.push_back(w);
    CHECK_MESSAGE(hasError(check(l), "src"), bad);
  }
  Layout l = defaultLayout();
  Widget w;
  w.type = WType::Image;
  w.x = 10; w.y = 100; w.w = 40; w.h = 40;
  w.src = "file:logo.bin";
  l.pages[0].widgets.push_back(w);
  Files f;
  CHECK(hasError(check(l, &f), "não existe"));
  f.names.insert("logo.bin");
  CHECK(check(l, &f).ok());
  CHECK(isSafeFileName("anim_00.bin"));
  CHECK_FALSE(isSafeFileName("../x.bin"));
}

TEST_CASE("layout: limites da placa com mensagem compreensivel") {
  Layout l = defaultLayout();
  Page& p = l.pages[0];
  for (int i = 0; i < 30; ++i) {
    Widget t;
    t.type = WType::Text;
    t.label = "x";
    t.x = 0; t.y = 0; t.w = 20; t.h = 14;
    p.widgets.push_back(t);
  }
  const Report r = check(l);
  CHECK(hasError(r, "demais nesta página"));

  l = defaultLayout();
  for (int i = 0; i < kMaxPages; ++i) {  // paginas demais
    Page q = l.pages[1];
    q.id = "p" + std::to_string(i);
    l.pages.push_back(q);
  }
  CHECK(hasError(check(l), "páginas demais"));

  l = defaultLayout();
  for (int i = 0; i < 9; ++i) {
    Widget g;
    g.type = WType::Gauge;
    g.item = "obd.rpm";
    g.x = 0; g.y = 0; g.w = 40; g.h = 40;
    l.pages[0].widgets.push_back(g);  // custo alto
  }
  CHECK(hasError(check(l), "complexa demais"));
}

TEST_CASE("layout: legibilidade - contraste insuficiente e fontes numericas") {
  Layout l = defaultLayout();
  l.pages[0].widgets[3].color = (int32_t)0x1A2030;  // texto quase igual ao fundo do cartao
  CHECK(hasError(check(l), "contraste"));

  l = defaultLayout();
  l.pages[0].bg = (int32_t)0xFFFFFF;  // fundo branco com texto branco
  CHECK_FALSE(check(l).ok());

  l = defaultLayout();
  l.pages[0].widgets[5].size = 5;  // botao com fonte so de digitos
  CHECK(hasError(check(l), "dígitos"));

  CHECK(contrastRatio(0xFFFFFF, 0x000000) > 20.9);
  CHECK(contrastRatio(0x777777, 0x777777) == doctest::Approx(1.0));
}

TEST_CASE("layout: animacao - fronteiras crescentes, quadros e histerese") {
  Layout l = defaultLayout();
  Widget& a = l.pages[1].widgets[1];
  a.bounds = {1200, 2200, 2250, 4200, 5200};  // 2200 e 2250 colidem com histerese 100
  CHECK(hasError(check(l), "próximas"));
  a.bounds = {3000, 2000, 4000, 5000, 6000};
  CHECK(hasError(check(l), "crescentes"));
  l = defaultLayout();
  l.pages[1].widgets[1].bounds = {1200, 2200};  // builtin tem 6 quadros
  CHECK(hasError(check(l), "5 fronteiras"));

  l = defaultLayout();
  Widget& b = l.pages[1].widgets[1];
  b.anim_src = "files";
  b.frames = 3;
  b.bounds = {1500, 3500};
  Files f;
  CHECK(hasError(check(l, &f), "quadro ausente"));
  f.names = {"anim_00.bin", "anim_01.bin", "anim_02.bin"};
  CHECK(check(l, &f).ok());
  b.frames = 40;
  CHECK(hasError(check(l, &f), "quantidade de quadros"));
}

TEST_CASE("layout: apresentacao - duracao, instrumentos, tipos permitidos") {
  Layout l = defaultLayout();
  l.splash.ms = 100;
  CHECK(hasError(check(l), "duração"));
  l = defaultLayout();
  l.splash.widgets.clear();
  CHECK(hasError(check(l), "ao menos um instrumento"));
  l = defaultLayout();
  l.splash.widgets.pop_back();  // so uma imagem e permitido
  CHECK(check(l).ok());
  // texto e permitido na apresentacao
  Widget t;
  t.type = WType::Text;
  t.x = 10; t.y = 10; t.w = 200; t.h = 30;
  t.label = "RevDash";
  l.splash.widgets.push_back(t);
  CHECK(check(l).ok());
  // instrumentos de dados nao
  Widget v;
  v.type = WType::Value;
  v.item = "obd.rpm";
  l.splash.widgets.push_back(v);
  CHECK(hasError(check(l), "não é permitido na apresentação"));
  // limite de imagens
  l = defaultLayout();
  Widget im = l.splash.widgets[0];
  for (int i = 0; i < 4; ++i) l.splash.widgets.push_back(im);
  CHECK(hasError(check(l), "demais na apresentação"));
}

TEST_CASE("layout: formato antigo da apresentacao (left/right) e convertido") {
  const char* js = R"({"v":1,"name":"x","start":"p","splash":{"ms":2000,"left":"builtin:honda","right":""},
    "pages":[{"id":"p","title":"P","w":[{"t":"text","x":0,"y":0,"w":100,"h":20,"label":"a"}]}]})";
  Layout l;
  Report r;
  REQUIRE(parseLayout(js, l, r));
  REQUIRE(l.splash.widgets.size() == 1);
  CHECK(l.splash.widgets[0].type == WType::Image);
  CHECK(l.splash.widgets[0].src == "builtin:honda");
  CHECK(check(l).ok());
}

TEST_CASE("layout: rotacao - limites da tela, area e custo") {
  Layout l = defaultLayout();
  Widget t;
  t.type = WType::Text;
  t.x = 100; t.y = 100; t.w = 80; t.h = 20;
  t.label = "girado";
  t.rot = 90;
  int x0, y0, x1, y1;
  rotatedBounds(t, x0, y0, x1, y1);
  CHECK(x1 - x0 == 20);  // vira 20 x 80 em torno do centro
  CHECK(y1 - y0 == 80);
  l.pages[0].widgets.clear();
  l.pages[0].widgets.push_back(t);
  CHECK(check(l).ok());
  // sai da tela depois de girar
  l.pages[0].widgets[0].x = 0; l.pages[0].widgets[0].y = 0; l.pages[0].widgets[0].w = 200; l.pages[0].widgets[0].h = 20;
  l.pages[0].widgets[0].rot = 90;
  CHECK(hasError(check(l), "sai da tela"));
  // area maxima para texto girado
  l.pages[0].widgets[0].x = 0; l.pages[0].widgets[0].y = 40; l.pages[0].widgets[0].w = 120; l.pages[0].widgets[0].h = 100;
  l.pages[0].widgets[0].rot = 10;
  CHECK(hasError(check(l), "grande demais"));
  // imagens giram sem esse limite
  Widget im;
  im.type = WType::Image;
  im.src = "builtin:honda";
  im.x = 80; im.y = 40; im.w = 160; im.h = 160;
  im.rot = 45;
  l.pages[0].widgets = {im};
  const Report rr = check(l);
  CHECK_FALSE(hasError(rr, "grande demais"));
  // imagem de arquivo girada precisa caber no buffer da placa; a embutida nao tem esse limite
  Widget big = im;
  big.src = "file:img_x.bin";
  big.x = 60; big.y = 20; big.w = 200; big.h = 200;
  big.rot = 10;
  l.pages[0].widgets = {big};
  Files ff;
  ff.names = {"img_x.bin"};
  CHECK(hasError(check(l, &ff), "grande demais"));
  big.rot = 0;
  l.pages[0].widgets = {big};
  CHECK(check(l, &ff).ok());
  // custo extra para nao-imagem girado
  Widget a = t; a.rot = 0;
  CHECK(widgetCost(t) > widgetCost(a));
  // ida e volta no JSON
  Layout l2 = defaultLayout();
  l2.pages[0].widgets[0].rot = 270;
  Layout l3;
  Report r3;
  REQUIRE(parseLayout(serializeLayout(l2), l3, r3));
  CHECK(l3.pages[0].widgets[0].rot == 270);
  // fora da faixa
  Layout l4 = defaultLayout();
  l4.pages[0].widgets[0].rot = 400;
  CHECK(hasError(check(l4), "rotação"));
}

TEST_CASE("layout: animacao em sequencia (GIF/video) - quadros, fps e arquivos") {
  Layout l = defaultLayout();
  Widget s;
  s.type = WType::Seq;
  s.x = 100; s.y = 40; s.w = 96; s.h = 136;
  s.anim_name = "gato";
  s.frames = 16;
  s.fps = 10;
  l.splash.widgets = {s};
  Files f;
  for (int i = 0; i < 16; ++i) f.names.insert(seqFileName("gato", i));
  CHECK(check(l, &f).ok());
  CHECK(seqFileName("gato", 3) == "gato_03.bin");
  f.names.erase("gato_07.bin");
  CHECK(hasError(check(l, &f), "quadro ausente"));
  f.names.insert("gato_07.bin");
  l.splash.widgets[0].fps = 30;
  CHECK(hasError(check(l, &f), "quadros por segundo"));
  l.splash.widgets[0].fps = 10;
  l.splash.widgets[0].frames = 40;
  CHECK(hasError(check(l, &f), "quantidade de quadros"));
  l.splash.widgets[0].frames = 16;
  l.splash.widgets[0].anim_name = "Gato!";
  CHECK(hasError(check(l, &f), "nome da animação"));
  // JSON
  l.splash.widgets[0].anim_name = "gato";
  Layout l2;
  Report r;
  REQUIRE(parseLayout(serializeLayout(l), l2, r));
  CHECK(l2.splash.widgets[0].type == WType::Seq);
  CHECK(l2.splash.widgets[0].anim_name == "gato");
  CHECK(l2.splash.widgets[0].frames == 16);
  CHECK(l2.splash.widgets[0].fps == 10);
}

TEST_CASE("catalogo: chaves estaveis, unicas e coerentes") {
  std::set<std::string> keys;
  for (int i = 0; i < kParamCount; ++i) {
    const ParamInfo& pi = paramInfo(i);
    CHECK(keys.insert(pi.key).second);  // sem repeticao
    CHECK(paramIndexByKey(pi.key) == i);
    CHECK(std::string(pi.name).size() > 0);
    CHECK(std::string(pi.origin).size() > 0);
    if (pi.source == Source::Ecu && pi.queried) {
      CHECK(pi.pid != 0);
      CHECK(pi.data_bytes >= pi.val_bytes);
      CHECK(pi.period_ms <= 20000);
    }
  }
  CHECK(paramIndexByKey("obd.rpm") == (int)Param::Rpm);  // chaves antigas nao mudam
  CHECK(paramIndexByKey("nao.existe") == -1);
  CHECK(paramIndexByKey(nullptr) == -1);
}
