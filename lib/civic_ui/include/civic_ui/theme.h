#pragma once
// PERSONALIZACAO VISUAL do RevDash. Edite este arquivo para mudar cores e a apresentacao inicial;
// o layout das paginas (posicoes/tamanhos) fica em src/page_*.cpp. Veja docs/PERSONALIZAR.md.
#include <cstdint>

namespace civic {
namespace theme {

// ---- cores (RGB 0xRRGGBB) ------------------------------------------------------------------------
constexpr uint32_t kBg = 0x0B0E14;       // fundo
constexpr uint32_t kPanel = 0x161C28;    // cartoes
constexpr uint32_t kPanelHi = 0x252F42;  // botoes e trilhas
constexpr uint32_t kText = 0xFFFFFF;
constexpr uint32_t kDim = 0x9AA5B8;      // texto secundario
constexpr uint32_t kOk = 0x2ECC71;       // ECU comunicando
constexpr uint32_t kWarn = 0xFFB300;     // aviso / dado antigo / SIMULACAO
constexpr uint32_t kErr = 0xFF4538;      // erro / shift light
constexpr uint32_t kInfo = 0x4DAAFF;     // conectando
constexpr uint32_t kAccent = 0x19D3F5;   // barra de RPM

// ---- apresentacao inicial (somente as duas imagens, sem texto) ----------------------------------
constexpr uint32_t kSplashMs = 2500;     // duracao padrao; um toque encerra antes
constexpr int kSplashLeftX = -80;        // deslocamento horizontal (px) do 1o logo a partir do centro
constexpr int kSplashRightX = 80;        // idem para a 2a imagem
constexpr int kSplashY = 0;

}  // namespace theme
}  // namespace civic
