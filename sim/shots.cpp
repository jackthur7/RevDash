// Gera as capturas do simulador (headless, tempo virtual, reproduziveis).
#include <sys/stat.h>

#include <cstdio>
#include <string>

#include "civic/layout.h"
#include "headless.h"

namespace sim {

namespace {
using civic::Page;
using civic::Scenario;

// Posicoes dos botoes (coordenadas logicas 320x240).
constexpr int kNavDiag[2] = {42, 216}, kNavAnim[2] = {122, 216}, kNavAdj[2] = {202, 216};
constexpr int kBack[2] = {49, 217}, kDiagPage[2] = {158, 217};

bool shot(HeadlessRig& r, const std::string& dir, const char* name) {
  const std::string p = dir + "/" + name;
  const bool ok = r.savePng(p, 2);
  printf("%s %s\n", ok ? "ok  " : "ERRO", p.c_str());
  return ok;
}
void tap(HeadlessRig& r, const int (&xy)[2]) { r.tap(xy[0], xy[1]); }
bool waitFor(HeadlessRig& r, bool (*cond)(HeadlessRig&), uint32_t max_ms) {
  for (uint32_t t = 0; t < max_ms; t += 50) {
    if (cond(r)) return true;
    r.advance(50);
  }
  return false;
}
}  // namespace

int generateScreenshots(const std::string& dir) {
  mkdir(dir.c_str(), 0755);
  int fails = 0;
  {
    HeadlessRig r(Scenario::Drive);
    r.advance(400);
    fails += !shot(r, dir, "01_apresentacao.png");
    r.advance(6000);
    fails += !shot(r, dir, "02_painel.png");
    waitFor(r, [](HeadlessRig& x) { return x.app().shiftActive(); }, 40000);
    fails += !shot(r, dir, "03_painel_troca.png");
    r.advance(100);
    tap(r, kNavAnim);
    fails += !shot(r, dir, "04_animacao_troca.png");
    tap(r, kBack);
    waitFor(r, [](HeadlessRig& x) { return x.app().frameIndex() == 2 && !x.app().shiftActive(); }, 40000);
    tap(r, kNavDiag);
    fails += !shot(r, dir, "05_diagnostico_1.png");
    r.tap(kDiagPage[0], kDiagPage[1]);
    fails += !shot(r, dir, "06_diagnostico_2.png");
    tap(r, kBack);
    tap(r, kNavAnim);
    waitFor(r, [](HeadlessRig& x) { return x.app().frameIndex() == 3; }, 40000);
    fails += !shot(r, dir, "07_animacao.png");
    tap(r, kBack);
    tap(r, kNavAdj);
    fails += !shot(r, dir, "08_ajustes.png");
  }
  {
    HeadlessRig r(Scenario::AdapterNoEcu);
    r.advance(14000);
    fails += !shot(r, dir, "09_adaptador_sem_ecu.png");
  }
  {
    HeadlessRig r(Scenario::EcuDropout);
    r.advance(5000);
    r.advance(6000);  // dentro da queda: dado antigo
    fails += !shot(r, dir, "10_ecu_sem_dados.png");
    tap(r, kNavAnim);
    fails += !shot(r, dir, "11_animacao_neutra.png");
    tap(r, kBack);
    tap(r, kNavDiag);
    fails += !shot(r, dir, "12_diagnostico_dado_antigo.png");
  }
  {
    HeadlessRig r(Scenario::AllParams);
    r.advance(9000);
    tap(r, kNavDiag);
    r.tap(kDiagPage[0], kDiagPage[1]);
    fails += !shot(r, dir, "13_diagnostico_lambda.png");
  }
  {
    HeadlessRig r(Scenario::Unsupported);
    r.advance(9000);
    tap(r, kNavDiag);
    fails += !shot(r, dir, "14_diagnostico_nao_suportado.png");
  }
  {
    // tema personalizado (montado como o editor faria): mostrador de RPM, liquido, oleo e acelerador
    HeadlessRig r(Scenario::AllParams);
    civic::Layout l = civic::defaultLayout();
    l.name = "Esportivo";
    l.style.accent = 0xFF7A00;
    l.style.bg = 0x080808;
    civic::Page p;
    p.id = "painel";
    p.title = "Painel";
    civic::Widget g;
    g.type = civic::WType::Gauge; g.item = "obd.rpm"; g.x = 6; g.y = 30; g.w = 170; g.h = 170; g.min = 0; g.max = 8000; g.size = 3; g.label = "rpm";
    g.zones = {{5500, civic::kInherit}, {8000, (int32_t)0xFF4538}};
    p.widgets.push_back(g);
    auto val = [&](const char* item, const char* label, int y) {
      civic::Widget v;
      v.type = civic::WType::Value; v.item = item; v.label = label; v.x = 184; v.y = y; v.w = 130; v.h = 52; v.size = 3; v.bg = (int32_t)l.style.panel; v.decimals = 0;
      p.widgets.push_back(v);
    };
    val("obd.coolant", "Líquido", 30);
    val("obd.oil_temp", "Óleo", 88);
    val("obd.throttle", "Acelerador", 146);
    civic::Widget b;
    b.type = civic::WType::Button; b.label = "Menu"; b.action = "settings"; b.x = 4; b.y = 204; b.w = 100; b.h = 34;
    p.widgets.push_back(b);
    civic::Widget d = b;
    d.label = "Diag."; d.action = "diag"; d.x = 110;
    p.widgets.push_back(d);
    l.pages = {p};
    civic::HttpRequest rq;
    rq.method = "POST";
    rq.path = "/api/layout/save";
    rq.body = civic::serializeLayout(l);
    const civic::HttpResponse rs = r.api().handle(rq);
    if (rs.status != 200) { printf("ERRO tema personalizado: %s\n", rs.body.c_str()); ++fails; }
    r.advance(9000);
    fails += !shot(r, dir, "15_personalizado_esportivo.png");
  }
  {
    HeadlessRig r(Scenario::Idle);
    r.advance(6000);
    tap(r, kNavAdj);
    fails += !shot(r, dir, "16_ajustes_personalizar.png");
    r.tap(150, 218);
    r.advance(300);
    fails += !shot(r, dir, "17_personalizar_tela.png");
  }
  return fails ? 1 : 0;
}

// Grava quadros PNG (10 fps) de um roteiro de uso para montar um GIF (tools/make_gif.py).
int recordTour(const std::string& dir) {
  mkdir(dir.c_str(), 0755);
  HeadlessRig r(Scenario::Drive);
  struct Step { uint32_t t_ms; const int* xy; };
  const Step steps[] = {{9000, kNavAnim}, {22000, kBack}, {24000, kNavDiag}, {29000, kBack}, {31000, kNavAdj}};
  size_t next = 0;
  int frame = 0;
  for (uint32_t t = 0; t < 34000; t += 100) {
    if (next < sizeof steps / sizeof steps[0] && t >= steps[next].t_ms) {
      r.press(steps[next].xy[0], steps[next].xy[1]);
      r.advance(80);
      r.release();
      r.advance(20);
      ++next;
    } else {
      r.advance(100);
    }
    char name[64];
    snprintf(name, sizeof name, "/f_%04d.png", frame++);
    if (!r.savePng(dir + name, 1)) return 1;
  }
  printf("%d quadros em %s\n", frame, dir.c_str());
  return 0;
}

}  // namespace sim
