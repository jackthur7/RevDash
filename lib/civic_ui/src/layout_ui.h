#pragma once
// Renderizador de paginas do layout: cria os widgets LVGL de cada instrumento e os atualiza com os dados.
#include <memory>
#include <vector>

#include "civic/frame_selector.h"
#include "civic/layout.h"
#include "civic_ui/app.h"
#include "ui_common.h"

namespace civic {

struct UiCtx {
  const Snapshot* snap = nullptr;  // inclui itens calculados/RevDash (fillDerived)
  uint32_t now = 0;
  const Settings* settings = nullptr;
  ShiftResult shift;
  bool rpm_valid = false;
  float rpm = 0.0f;
  const Layout* layout = nullptr;
  App* app = nullptr;
};

struct WidgetRt {
  virtual ~WidgetRt() = default;
  virtual void update(const UiCtx& c) = 0;
  virtual lv_obj_t* primaryLabel() { return nullptr; }
  virtual bool isRpmAnim() const { return false; }
  virtual uint8_t frameIndex() const { return 0; }
  virtual bool frameNeutral() const { return false; }
};

struct App::PageRt {
  lv_obj_t* scr = nullptr;
  std::vector<std::unique_ptr<WidgetRt>> widgets;
  lv_obj_t* rpm_label = nullptr;  // primeiro valor de RPM (testes)
  WidgetRt* anim = nullptr;
};

// Cria a tela (nao a carrega). O chamador carrega com lv_screen_load e descarta a anterior.
std::unique_ptr<App::PageRt> buildLayoutPage(App& app, const Layout& l, const Page& p);

// Registra o driver de arquivos "R:" (LVGL) sobre o IFileStore (imagens .bin do usuario, lidas sob demanda).
void registerMediaFs(IFileStore* fs);

// Texto e cor do estado da conexao (compartilhado com as paginas internas).
const char* linkText(LinkState s);
uint32_t linkColor(LinkState s);

}  // namespace civic
