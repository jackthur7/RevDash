// Persistencia atomica do tema, midia e API do editor (sem rede: chamada direta).
#include <doctest/doctest.h>

#include <ArduinoJson.h>

#include "civic/api.h"
#include "civic/layout_store.h"
#include "civic/media.h"

using namespace civic;

namespace {

std::string makeBin(int w, int h, uint8_t cf = kBinRgb565, bool wrong_size = false) {
  std::string s(12, '\0');
  s[0] = (char)kBinMagic;
  s[1] = (char)cf;
  s[4] = (char)(w & 255); s[5] = (char)(w >> 8);
  s[6] = (char)(h & 255); s[7] = (char)(h >> 8);
  s[8] = (char)((w * 2) & 255); s[9] = (char)((w * 2) >> 8);
  size_t n = (size_t)w * 2 * h + (cf == kBinRgb565A8 ? (size_t)w * h : 0);
  if (wrong_size) n -= 3;
  s.append(n, '\x55');
  return s;
}

std::string mutateDefault(const std::function<void(Layout&)>& f) {
  Layout l = defaultLayout();
  f(l);
  return serializeLayout(l);
}

std::string mutateDefaultCanon(const char* name) {
  Layout l = defaultLayout();
  l.name = name;
  Layout back;
  Report r;
  parseLayout(serializeLayout(l), back, r);
  return serializeLayout(back);
}

struct FakeHost : ILayoutHost {
  int applies = 0, previews = 0, reverts = 0;
  std::string last_name;
  bool fail = false;
  bool applyLayout(const Layout& l, bool persistent, std::string& err) override {
    if (fail) { err = "falha simulada"; return false; }
    ++applies;
    if (!persistent) ++previews;
    last_name = l.name;
    return true;
  }
  void revertPreview() override { ++reverts; }
};

struct Rig {
  MemoryFileStore fs;
  LayoutStore layouts;
  VehicleStore store;
  FakeHost host;
  ApiService api;
  bool exited = false;
  Rig() : layouts(fs), api(makeDeps()) {}
  ApiDeps makeDeps() {
    ApiDeps d;
    d.store = &store;
    d.fs = &fs;
    d.layouts = &layouts;
    d.host = &host;
    d.info.mode = "teste";
    d.now_ms = [] { return 1000u; };
    d.on_exit = [this] { exited = true; };
    static const uint8_t html[] = "<html></html>";
    d.editor.data = html;
    d.editor.len = sizeof html - 1;
    return d;
  }
  HttpResponse call(const std::string& m, const std::string& path, const std::string& body = "", const std::string& q = "") {
    HttpRequest r;
    r.method = m;
    r.path = path;
    r.query = q;
    r.body = body;
    return api.handle(r);
  }
  JsonDocument parse(const HttpResponse& r) {
    JsonDocument d;
    deserializeJson(d, r.body);
    return d;
  }
};

}  // namespace

// --------------------------------------------------------------------------- LayoutStore
TEST_CASE("armazenamento: sem arquivo usa o tema padrao; salvar e recarregar") {
  MemoryFileStore fs;
  LayoutStore st(fs);
  LayoutStore::Source src;
  Layout l = st.load(&src);
  CHECK(src == LayoutStore::Source::Default);
  CHECK(l.pages.size() == 2);

  Layout custom = defaultLayout();
  custom.name = "Meu tema";
  Report rep;
  REQUIRE(st.save(serializeLayout(custom), nullptr, rep));
  l = st.load(&src);
  CHECK(src == LayoutStore::Source::Saved);
  CHECK(l.name == "Meu tema");
  CHECK_FALSE(fs.fileExists("layout.tmp"));  // nao deixa temporarios
}

TEST_CASE("armazenamento: segunda gravacao preserva a anterior em .bak e a corrompida cai para ela") {
  MemoryFileStore fs;
  LayoutStore st(fs);
  Report rep;
  Layout a = defaultLayout(); a.name = "A";
  Layout b = defaultLayout(); b.name = "B";
  REQUIRE(st.save(serializeLayout(a), nullptr, rep));
  REQUIRE(st.save(serializeLayout(b), nullptr, rep));
  CHECK(fs.fileExists("layout.bak"));
  CHECK(st.load().name == "B");
  fs.write("layout.json", "{lixo", 5);  // corrupcao do arquivo ativo
  LayoutStore::Source src;
  CHECK(st.load(&src).name == "A");
  CHECK(src == LayoutStore::Source::Backup);
  fs.write("layout.bak", "{lixo", 5);   // ambos corrompidos
  CHECK(st.load(&src).name == "RevDash padrão");
  CHECK(src == LayoutStore::Source::Default);
}

TEST_CASE("armazenamento: falha na gravacao preserva o ultimo tema valido") {
  MemoryFileStore fs;
  LayoutStore st(fs);
  Report rep;
  Layout a = defaultLayout(); a.name = "Valido";
  REQUIRE(st.save(serializeLayout(a), nullptr, rep));

  Layout b = defaultLayout(); b.name = "Novo";
  fs.fail_writes_after = fs.write_count;  // proxima escrita falha
  Report r2;
  CHECK_FALSE(st.save(serializeLayout(b), nullptr, r2));
  CHECK(r2.issues.back().msg.find("tema anterior") != std::string::npos);
  CHECK(st.load().name == "Valido");
  CHECK_FALSE(fs.fileExists("layout.tmp"));

  fs.fail_writes_after = -1;
  fs.fail_renames = true;  // falha ao trocar os arquivos
  Report r3;
  CHECK_FALSE(st.save(serializeLayout(b), nullptr, r3));
  CHECK(st.load().name == "Valido");

  fs.fail_renames = false;
  fs.setCapacity(fs.usedBytes() + 100);  // sem espaco
  Report r4;
  CHECK_FALSE(st.save(serializeLayout(b), nullptr, r4));
  CHECK(st.load().name == "Valido");
}

TEST_CASE("armazenamento: layout invalido nunca toca os arquivos") {
  MemoryFileStore fs;
  LayoutStore st(fs);
  Report rep;
  Layout a = defaultLayout(); a.name = "Valido";
  REQUIRE(st.save(serializeLayout(a), nullptr, rep));
  const int w = fs.write_count;
  Layout bad = defaultLayout();
  bad.pages[0].widgets[1].x = 5000;
  Report r;
  CHECK_FALSE(st.save(serializeLayout(bad), nullptr, r));
  CHECK_FALSE(st.save("{quebrado", nullptr, r));
  CHECK(fs.write_count == w);
  CHECK(st.load().name == "Valido");
}

TEST_CASE("armazenamento: restaurar padrao nao depende do tema salvo nem de arquivos do usuario") {
  MemoryFileStore fs;
  LayoutStore st(fs);
  fs.write("img_x.bin", makeBin(4, 4).data(), makeBin(4, 4).size());
  Layout l = defaultLayout();
  l.name = "Importado";
  l.splash.widgets[0].src = "file:img_x.bin";
  Report rep;
  REQUIRE(st.save(serializeLayout(l), nullptr, rep));
  CHECK(st.load().name == "Importado");
  fs.remove("img_x.bin");  // arquivo sumiu: o tema salvo deixa de ser valido
  LayoutStore::Source src;
  CHECK(st.load(&src).name == "RevDash padrão");
  CHECK(src == LayoutStore::Source::Default);
  CHECK(st.restoreDefault());
  CHECK_FALSE(fs.fileExists("layout.json"));
  CHECK_FALSE(fs.fileExists("layout.bak"));
}

TEST_CASE("perfis: salvar, listar, ler, apagar, limite e nomes invalidos") {
  MemoryFileStore fs;
  LayoutStore st(fs);
  Report rep;
  const std::string js = serializeLayout(defaultLayout());
  REQUIRE(st.saveProfile("noite", js, rep));
  REQUIRE(st.saveProfile("dia", js, rep));
  CHECK(st.profiles() == std::vector<std::string>{"dia", "noite"});
  std::string back;
  CHECK(st.readProfile("noite", back));
  CHECK(back == js);
  for (const char* bad : {"../x", "A B", "", "muito_longo_muito_longo", "a/b"}) {
    Report r;
    CHECK_FALSE(st.saveProfile(bad, js, r));
  }
  for (int i = 0; i < 10; ++i) {
    Report r;
    st.saveProfile("p" + std::to_string(i), js, r);
  }
  CHECK((int)st.profiles().size() == kMaxProfiles);
  CHECK(st.deleteProfile("dia"));
  CHECK_FALSE(st.deleteProfile("dia"));
  Report r;
  CHECK_FALSE(st.saveProfile("novo", "{x", r));  // perfil invalido nao e salvo
}

// ------------------------------------------------------------------------------- midia
TEST_CASE("midia: cabecalho .bin valido e rejeicoes") {
  BinInfo bi;
  std::string why;
  std::string ok = makeBin(40, 30);
  CHECK(checkBinHeader((const uint8_t*)ok.data(), ok.size(), ok.size(), bi, why));
  CHECK(bi.w == 40);
  CHECK(bi.h == 30);
  std::string alpha = makeBin(20, 20, kBinRgb565A8);
  CHECK(checkBinHeader((const uint8_t*)alpha.data(), alpha.size(), alpha.size(), bi, why));

  std::string bad = ok;
  bad[0] = 0;
  CHECK_FALSE(checkBinHeader((const uint8_t*)bad.data(), bad.size(), bad.size(), bi, why));
  CHECK(why.find("assinatura") != std::string::npos);
  std::string cf = makeBin(8, 8, 0x10);  // ARGB8888 nao suportado
  CHECK_FALSE(checkBinHeader((const uint8_t*)cf.data(), cf.size(), cf.size(), bi, why));
  std::string trunc = makeBin(40, 30, kBinRgb565, true);
  CHECK_FALSE(checkBinHeader((const uint8_t*)trunc.data(), trunc.size(), trunc.size(), bi, why));
  CHECK(why.find("tamanho") != std::string::npos);
  std::string big = makeBin(321, 10);
  CHECK_FALSE(checkBinHeader((const uint8_t*)big.data(), big.size(), big.size(), bi, why));
  CHECK_FALSE(checkBinHeader((const uint8_t*)"abc", 3, 3, bi, why));
  std::string flags = ok;
  flags[2] = 1;  // comprimido
  CHECK_FALSE(checkBinHeader((const uint8_t*)flags.data(), flags.size(), flags.size(), bi, why));
}

TEST_CASE("midia: base64 ida e volta e entradas invalidas") {
  std::string data;
  for (int i = 0; i < 300; ++i) data.push_back((char)(i * 7));
  for (size_t n : {0u, 1u, 2u, 3u, 100u, 300u}) {
    std::string enc = base64Encode(data.data(), n), dec;
    CHECK(base64Decode(enc, dec));
    CHECK(dec == data.substr(0, n));
  }
  std::string out;
  CHECK_FALSE(base64Decode("abc", out));
  CHECK_FALSE(base64Decode("ab!d", out));
  CHECK_FALSE(base64Decode("=abc", out));
}

// --------------------------------------------------------------------------------- API
TEST_CASE("api: o editor e servido e rotas desconhecidas dao 404; nao ha rota de comandos ao carro") {
  Rig r;
  CHECK(r.call("GET", "/").status == 200);
  CHECK(r.call("GET", "/api/nada").status == 404);
  for (const char* p : {"/api/obd", "/api/command", "/api/send", "/api/at", "/api/ota", "/api/update", "/api/dtc/clear"}) {
    CHECK(r.call("POST", p, "ATZ").status == 404);
    CHECK(r.call("GET", p).status == 404);
  }
  CHECK(r.call("GET", "/etc/passwd").status == 404);
}

TEST_CASE("api: catalogo lista todos os itens com disponibilidade e marca dados simulados") {
  Rig r;
  auto d = r.parse(r.call("GET", "/api/catalog"));
  CHECK(d["items"].size() == (size_t)kParamCount);
  CHECK(d["discovered"].as<bool>() == false);
  bool found_rpm = false, found_calc = false;
  for (JsonObject it : d["items"].as<JsonArray>()) {
    CHECK(std::string(it["key"].as<const char*>()).size() > 0);
    if (std::string(it["key"].as<const char*>()) == "obd.rpm") {
      found_rpm = true;
      CHECK(std::string(it["avail"].as<const char*>()) == "nao verificado");  // sem descoberta
    }
    if (std::string(it["key"].as<const char*>()) == "calc.voltage") {
      found_calc = true;
      CHECK(it["calc"].as<bool>());
    }
  }
  CHECK(found_rpm);
  CHECK(found_calc);

  r.store.update([](Snapshot& s) {
    s.discovered = true;
    s.simulated = true;
    s.readings[(int)Param::Map].unsupported = true;
  });
  d = r.parse(r.call("GET", "/api/catalog"));
  CHECK(d["simulated"].as<bool>());
  for (JsonObject it : d["items"].as<JsonArray>()) {
    const std::string k = it["key"].as<const char*>();
    if (k == "obd.map") CHECK(std::string(it["avail"].as<const char*>()) == "nao suportado");
    if (k == "obd.rpm") CHECK(std::string(it["avail"].as<const char*>()) == "disponivel");
  }
}

TEST_CASE("api: valores com validade, idade e origem do item calculado") {
  Rig r;
  r.store.update([](Snapshot& s) { s.readings[(int)Param::AdapterVoltage].addSample(13.4f, 900, 30); });
  auto d = r.parse(r.call("GET", "/api/values"));
  CHECK(std::string(d["items"]["adapter.voltage"]["q"].as<const char*>()) == "valid");
  CHECK(d["items"]["adapter.voltage"]["age"].as<int>() == 100);
  CHECK(std::string(d["items"]["obd.rpm"]["q"].as<const char*>()) == "nodata");
  CHECK_FALSE(d["items"]["obd.rpm"].containsKey("v"));  // nunca inventa valor
  CHECK(std::string(d["items"]["calc.voltage"]["via"].as<const char*>()) == "adapter.voltage");
}

TEST_CASE("api: validar, pre-visualizar (sem gravar) e salvar e aplicar") {
  Rig r;
  const std::string good = mutateDefault([](Layout& l) { l.name = "Teste"; });
  auto v = r.call("POST", "/api/layout/validate", good);
  CHECK(v.status == 200);

  auto pv = r.call("POST", "/api/layout/preview", good);
  CHECK(pv.status == 200);
  CHECK(r.host.previews == 1);
  CHECK_FALSE(r.fs.fileExists("layout.json"));  // pre-visualizar NAO grava
  CHECK(r.parse(r.call("GET", "/api/layout"))["layout"]["name"].as<std::string>() == "RevDash padrão");

  CHECK(r.call("POST", "/api/layout/revert").status == 200);
  CHECK(r.host.reverts == 1);

  auto sv = r.call("POST", "/api/layout/save", good);
  CHECK(sv.status == 200);
  CHECK(r.fs.fileExists("layout.json"));
  CHECK(r.host.last_name == "Teste");
  auto g = r.parse(r.call("GET", "/api/layout"));
  CHECK(g["layout"]["name"].as<std::string>() == "Teste");
  CHECK(std::string(g["source"].as<const char*>()) == "saved");
}

TEST_CASE("api: configuracao invalida e rejeitada com mensagens e nada muda") {
  Rig r;
  r.call("POST", "/api/layout/save", mutateDefault([](Layout& l) { l.name = "Bom"; }));
  const int applies = r.host.applies;
  auto bad = r.call("POST", "/api/layout/save", mutateDefault([](Layout& l) { l.pages[0].widgets[3].item = "obd.fantasma"; }));
  CHECK(bad.status == 422);
  auto d = r.parse(bad);
  CHECK(d["ok"].as<bool>() == false);
  CHECK(d["issues"].size() >= 1);
  CHECK(d["issues"][0]["path"].as<std::string>().find("item") != std::string::npos);
  CHECK(r.host.applies == applies);
  CHECK(r.parse(r.call("GET", "/api/layout"))["layout"]["name"].as<std::string>() == "Bom");
  CHECK(r.call("POST", "/api/layout/preview", "{ruim").status == 422);
  CHECK(r.call("POST", "/api/layout/save", std::string(20000, 'x')).status == 413);
}

TEST_CASE("api: restaurar padrao") {
  Rig r;
  r.call("POST", "/api/layout/save", mutateDefault([](Layout& l) { l.name = "Outro"; }));
  CHECK(r.call("POST", "/api/layout/default").status == 200);
  CHECK(r.parse(r.call("GET", "/api/layout"))["layout"]["name"].as<std::string>() == "RevDash padrão");
  CHECK(r.host.last_name == "RevDash padrão");
}

TEST_CASE("api: envio de imagem em pedacos, retomada e validacao") {
  Rig r;
  const std::string bin = makeBin(30, 20);
  auto send = [&](const std::string& name, size_t off, const std::string& data, size_t total) {
    return r.call("POST", "/api/file", base64Encode(data.data(), data.size()),
                  "name=" + name + "&offset=" + std::to_string(off) + "&total=" + std::to_string(total));
  };
  const size_t half = bin.size() / 2;
  CHECK(send("img_a.bin", 0, bin.substr(0, half), bin.size()).status == 200);
  CHECK_FALSE(r.fs.fileExists("img_a.bin"));       // incompleto: ainda nao existe
  CHECK(r.fs.fileExists("img_a.bin.part"));
  // envio interrompido e recomecado do zero: descarta o pedaco anterior
  CHECK(send("img_a.bin", 0, bin.substr(0, 100), bin.size()).status == 200);
  CHECK(send("img_a.bin", 100, bin.substr(100), bin.size()).status == 200);
  CHECK(r.fs.fileExists("img_a.bin"));
  CHECK_FALSE(r.fs.fileExists("img_a.bin.part"));
  auto files = r.parse(r.call("GET", "/api/files"));
  CHECK(files["files"].size() == 1);
  CHECK(files["files"][0]["size"].as<size_t>() == bin.size());

  // pedaco fora de ordem
  CHECK(send("img_b.bin", 0, bin.substr(0, 50), bin.size()).status == 200);
  CHECK(send("img_b.bin", 80, bin.substr(80, 20), bin.size()).status == 409);
  // arquivo que nao e imagem LVGL e rejeitado ao concluir e removido
  const std::string junk(200, 'z');
  CHECK(send("img_c.bin", 0, junk, junk.size()).status == 422);
  CHECK_FALSE(r.fs.fileExists("img_c.bin"));
  CHECK_FALSE(r.fs.fileExists("img_c.bin.part"));
  // nomes inseguros
  for (const char* n : {"../layout.json", "layout.json", "a/b.bin", "x.png", "..%2f.bin"}) CHECK(send(n, 0, "AAAA", 4).status == 400);
  // arquivo maior que o limite
  CHECK(send("img_d.bin", 0, "AAAA", kMaxMediaFileBytes + 1).status == 413);
}

TEST_CASE("api: falta de espaco e falha de gravacao nao destroem arquivos validos") {
  Rig r;
  const std::string bin = makeBin(30, 20);
  r.fs.write("img_ok.bin", bin.data(), bin.size());
  r.fs.setCapacity(r.fs.usedBytes() + 2000);  // quase cheio
  auto resp = r.call("POST", "/api/file", base64Encode(bin.data(), 100), "name=img_n.bin&offset=0&total=" + std::to_string(bin.size()));
  CHECK(resp.status == 507);
  CHECK(r.fs.fileExists("img_ok.bin"));

  r.fs.setCapacity(1u << 20);
  r.fs.fail_writes_after = r.fs.write_count;  // a gravacao do pedaco falha
  resp = r.call("POST", "/api/file", base64Encode(bin.data(), 100), "name=img_n.bin&offset=0&total=" + std::to_string(bin.size()));
  CHECK(resp.status == 507);
  CHECK_FALSE(r.fs.fileExists("img_n.bin.part"));
  CHECK(r.fs.fileExists("img_ok.bin"));
}

TEST_CASE("api: apagar arquivo em uso pelo tema ativo e recusado") {
  Rig r;
  const std::string bin = makeBin(30, 20);
  r.fs.write("img_logo.bin", bin.data(), bin.size());
  r.fs.write("img_solta.bin", bin.data(), bin.size());
  const std::string js = mutateDefault([](Layout& l) { l.splash.widgets[0].src = "file:img_logo.bin"; });
  REQUIRE(r.call("POST", "/api/layout/save", js).status == 200);
  CHECK(r.call("POST", "/api/file/delete", "", "name=img_logo.bin").status == 409);
  CHECK(r.fs.fileExists("img_logo.bin"));
  CHECK(r.call("POST", "/api/file/delete", "", "name=img_solta.bin").status == 200);
  CHECK_FALSE(r.fs.fileExists("img_solta.bin"));
  CHECK(r.call("POST", "/api/file/delete", "", "name=../layout.json").status == 400);
  CHECK(r.call("POST", "/api/file/delete", "", "name=img_nao.bin").status == 404);
  // layout.json e perfis nunca aparecem como arquivos de midia
  auto files = r.parse(r.call("GET", "/api/files"));
  for (JsonObject f : files["files"].as<JsonArray>()) CHECK(std::string(f["name"].as<const char*>()).find("layout") == std::string::npos);
}

TEST_CASE("api: perfis, sair da personalizacao e informacoes de limites") {
  Rig r;
  const std::string js = mutateDefault([](Layout& l) { l.name = "Perfil"; });
  CHECK(r.call("POST", "/api/profile", js, "name=noite").status == 200);
  CHECK(r.call("POST", "/api/profile", js, "name=../x").status == 422);
  auto lst = r.parse(r.call("GET", "/api/profiles"));
  CHECK(lst["profiles"].size() == 1);
  CHECK(r.call("GET", "/api/profile", "", "name=noite").body == mutateDefaultCanon("Perfil"));
  CHECK(r.call("GET", "/api/profile", "", "name=nada").status == 404);
  CHECK(r.call("POST", "/api/profile/delete", "", "name=noite").status == 200);

  auto inf = r.parse(r.call("GET", "/api/info"));
  CHECK(inf["limits"]["pages"].as<int>() == kMaxPages);
  CHECK(inf["screen"]["w"].as<int>() == 320);
  CHECK(inf["fonts"].size() == (size_t)kFontSizes);

  CHECK_FALSE(r.exited);
  CHECK(r.call("POST", "/api/exit").status == 200);
  CHECK(r.exited);
  CHECK(r.host.reverts >= 1);  // sair descarta previa nao salva
}
