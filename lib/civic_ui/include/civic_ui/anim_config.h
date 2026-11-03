#pragma once
// Configuracao da animacao por RPM e da barra de RPM. Edite aqui para ajustar as faixas.
// ATENCAO: os valores abaixo sao DEMONSTRATIVOS (nao foram validados para o Civic).
#include <cstdint>

namespace civic {

// Fronteiras (rpm) entre quadros consecutivos, em ordem crescente. Com N quadros em
// assets/rpm_frames/ sao necessarias N-1 fronteiras. (6 quadros demonstrativos -> 5 fronteiras)
constexpr uint16_t kAnimBounds[] = {1200, 2200, 3200, 4200, 5200};
constexpr uint8_t kAnimBoundCount = sizeof(kAnimBounds) / sizeof(kAnimBounds[0]);

// Histerese: o quadro so muda apos ultrapassar a fronteira por este valor, em qualquer sentido.
constexpr uint16_t kAnimHysteresisRpm = 100;

// Fundo de escala da barra de RPM (nao e um limite do motor).
constexpr uint16_t kRpmBarMax = 8000;

}  // namespace civic
