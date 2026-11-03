#pragma once
// Modelo de layout do RevDash: paginas, instrumentos (widgets), estilo e apresentacao.
// A MESMA definicao (JSON versionado) e usada pelo editor web, pelo simulador e pelo firmware.
// Nenhuma parte do layout executa codigo: so dados validados (tipos, faixas, ids, referencias a arquivos).
#include <cstdint>
#include <string>
#include <vector>

namespace civic {

constexpr int kScreenW = 320;
constexpr int kScreenH = 240;
constexpr int kLayoutVersion = 1;

// Limites baseados na capacidade da placa (ESP32 sem PSRAM, LVGL em heap). Estimativas: ver docs/PERSONALIZAR.md.
constexpr int kMaxPages = 8;
constexpr int kMaxWidgetsPerPage = 24;     // cada pagina e construida sob demanda; so a atual ocupa RAM
constexpr int kMaxWidgetsTotal = 64;
constexpr int kMaxCostPerPage = 60;        // "pontos" de objetos LVGL por pagina (ver widgetCost)
constexpr int kMaxImagesPerPage = 4;
constexpr size_t kMaxLayoutJsonBytes = 16384;
constexpr int kMaxAnimFrames = 24;
constexpr int kMaxZones = 4;
constexpr int kMaxSplashWidgets = 12;
constexpr int kMaxSplashCost = 40;
constexpr int kMaxRotArea = 9000;    // texto/valores girados usam camada temporaria (4 B/px): limita a area
constexpr int kMaxSeqFps = 15;
constexpr int kMaxRotImgArea = 20000;  // imagem/animacao de ARQUIVO girada e lida inteira para a RAM: limita a caixa (px)
constexpr size_t kMaxRotImgBytes = 65536;

constexpr int32_t kInherit = -1;  // cor herdada do estilo/pagina

enum class WType : uint8_t { Value, Bar, Gauge, Text, Image, Status, Button, RpmAnim, Seq };
const char* wtypeKey(WType t);
bool wtypeFromKey(const char* k, WType& out);

// Tamanhos de texto permitidos: sao as fontes ja embutidas no firmware (nada e baixado em uso).
//  0=12px 1=16px 2=20px 3=28px (texto/numeros) | 4=36px 5=72px (somente digitos e sinais)
constexpr int kFontSizes = 6;
constexpr int kFontPx[kFontSizes] = {12, 16, 20, 28, 36, 72};
inline bool fontIsDigitsOnly(int size) { return size >= 4; }

struct Zone {
  float upto = 0;
  int32_t color = kInherit;  // cor aplicada ate este valor
};

struct Widget {
  WType type = WType::Value;
  int x = 0, y = 0, w = 80, h = 40;
  std::string item;        // key do catalogo ("obd.rpm"); vazio para texto/imagem/botao
  std::string label;       // rotulo (value/gauge/bar/status/button) ou texto estatico (text)
  std::string unit;        // unidade exibida; vazio = a do catalogo
  bool unit_none = false;  // true: nao mostrar unidade
  int decimals = -1;       // -1 = do catalogo
  float scale = 1.0f;      // transformacao do usuario: exibido = valor*scale + offset
  float offset = 0.0f;
  uint8_t size = 1;        // indice de fonte (acima)
  uint8_t align = 0;       // 0 esquerda, 1 centro, 2 direita
  int32_t color = kInherit;   // texto
  int32_t bg = kInherit;      // fundo do instrumento (kInherit = transparente)
  int32_t accent = kInherit;  // barra/arco/destaque
  float min = 0, max = 100;
  bool vertical = false;
  bool marker_shift = false;  // marca o limite do shift light na barra (escala em RPM)
  bool shift_colors = false;  // cor da barra segue o estado do shift light
  bool show_state = false;    // mostra "sem dados / nao suportado / dado antigo" sob o valor
  bool show_src = false;      // itens calculados: mostra de onde veio o valor, ex.: "(ECU)"
  std::vector<Zone> zones;    // faixas de cor (barra/mostrador), crescentes
  std::string src;            // image: "builtin:honda" | "builtin:gengar" | "file:img_nome.bin"
  std::string action;         // button: "page:<id>" | "home" | "diag" | "settings" | "brightness" | "reconnect"
  // rpmAnim: sequencia de quadros guiada pelo RPM
  std::string anim_src = "builtin";   // "builtin" ou "files" (anim_00.bin, anim_01.bin, ...)
  std::vector<uint16_t> bounds;       // N-1 fronteiras em rpm
  uint16_t hyst = 100;                // histerese em rpm
  uint8_t frames = 0;                 // quantidade de quadros (0 = builtin)
  std::string anim_name = "anim";    // prefixo dos arquivos <nome>_NN.bin (rpmanim 'files' e seq)
  uint8_t fps = 10;                   // seq: quadros por segundo
  int rot = 0;                        // rotacao em graus (0..359), em torno do centro do instrumento
};

struct Page {
  std::string id;     // [a-z0-9_-]{1,16}
  std::string title;  // ate 24 caracteres
  int32_t bg = kInherit;
  std::vector<Widget> widgets;  // ordem = sobreposicao (o ultimo fica por cima)
};

struct Style {
  uint32_t bg = 0x0B0E14, panel = 0x161C28, panel_hi = 0x252F42, text = 0xFFFFFF, dim = 0x9AA5B8;
  uint32_t ok = 0x2ECC71, warn = 0xFFB300, err = 0xFF4538, info = 0x4DAAFF, accent = 0x19D3F5;
};

// Apresentacao inicial: uma "pagina" estatica montada com imagem, texto e animacao (GIF/video convertidos).
struct Splash {
  uint32_t ms = 2500;
  int32_t bg = kInherit;            // fundo (padrao: fundo do estilo)
  std::vector<Widget> widgets;      // somente image, text e seq
};

struct Layout {
  int version = kLayoutVersion;
  std::string name = "RevDash padrão";
  Style style;
  Splash splash;
  std::string start = "painel";  // pagina inicial apos a apresentacao
  std::vector<Page> pages;

  const Page* findPage(const std::string& id) const;
  int pageIndex(const std::string& id) const;
};

// Tema inicial: reproduz o painel e a animacao da versao anterior.
Layout defaultLayout();

// ---------------------------------------------------------------------------------- relatorio
struct Issue {
  bool error = true;
  std::string path;  // ex.: "pages[1].widgets[3].item"
  std::string msg;   // em portugues, compreensivel
};
struct Report {
  std::vector<Issue> issues;
  void error(const std::string& path, const std::string& msg) { issues.push_back({true, path, msg}); }
  void warn(const std::string& path, const std::string& msg) { issues.push_back({false, path, msg}); }
  bool ok() const {
    for (const auto& i : issues) if (i.error) return false;
    return true;
  }
  int errors() const {
    int n = 0;
    for (const auto& i : issues) n += i.error ? 1 : 0;
    return n;
  }
};

// ---------------------------------------------------------------------------------- JSON
// Leitura estrutural (tipos, faixas numericas, formatos). Erros vao para 'rep'; retorna false se nao ha como continuar.
bool parseLayout(const std::string& json, Layout& out, Report& rep);
std::string serializeLayout(const Layout& l);

// Dados externos necessarios a validacao semantica.
class IFileExists {
 public:
  virtual ~IFileExists() = default;
  virtual bool fileExists(const std::string& name) const = 0;
};
struct ValidateCtx {
  const IFileExists* files = nullptr;  // nullptr: nao confere arquivos
  int builtin_frames = 6;              // quadros da animacao embutida (kRpmFrameCount)
};
void validateLayout(const Layout& l, const ValidateCtx& ctx, Report& rep);

// Utilidades compartilhadas com o renderizador.
bool isSafeFileName(const std::string& name);                 // "img_x.bin": sem barras/pontos duplos
bool isValidId(const std::string& id);                        // [a-z0-9_-]{1,16}
bool animNameOk(const std::string& n);                        // [a-z0-9-]{1,12}
std::string seqFileName(const std::string& name, int i);      // "<nome>_NN.bin"
void rotatedBounds(const Widget& w, int& x0, int& y0, int& x1, int& y1);
int widgetCost(const Widget& w);                              // pontos de objetos LVGL
double contrastRatio(uint32_t a, uint32_t b);                 // WCAG
uint32_t effectiveBg(const Layout& l, const Page& p, const Widget& w);
uint32_t effectiveText(const Layout& l, const Widget& w);
std::string colorToHex(uint32_t rgb);
bool colorFromHex(const std::string& s, uint32_t& out);

}  // namespace civic
