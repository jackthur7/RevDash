#pragma once
// Escolhe o quadro da animacao conforme o RPM, com histerese nas fronteiras.
// bounds[k] separa o quadro k do quadro k+1 (crescente). Com RPM invalido/antigo o estado
// e neutro (quadro 0 + indicacao de perda de dados) e nada e inventado.
#include <cstdint>

namespace civic {

class FrameSelector {
 public:
  // 'bounds' tem count-1 fronteiras crescentes (nao copiado: deve ter vida longa).
  void configure(const uint16_t* bounds, uint8_t count, uint16_t hysteresis_rpm) {
    bounds_ = bounds;
    count_ = count == 0 ? 1 : count;
    hyst_ = hysteresis_rpm;
    index_ = 0;
    locked_ = false;
    neutral_ = true;
    changes_ = 0;
  }

  // Retorna o indice do quadro atual.
  uint8_t update(bool rpm_valid, float rpm) {
    if (!rpm_valid) {
      neutral_ = true;
      locked_ = false;
      index_ = 0;
      return index_;
    }
    neutral_ = false;
    const uint8_t before = index_;
    if (!locked_) {  // primeiro dado valido: posiciona sem histerese
      uint8_t i = 0;
      while (i + 1 < count_ && rpm >= (float)bounds_[i]) ++i;
      index_ = i;
      locked_ = true;
    } else {
      while (index_ + 1 < count_ && rpm >= (float)bounds_[index_] + (float)hyst_) ++index_;
      while (index_ > 0 && rpm < (float)bounds_[index_ - 1] - (float)hyst_) --index_;
    }
    if (index_ != before) changes_++;
    return index_;
  }

  uint8_t index() const { return index_; }
  bool neutral() const { return neutral_; }
  uint8_t count() const { return count_; }
  uint32_t changes() const { return changes_; }  // trocas de quadro (para testes/diagnostico)

 private:
  const uint16_t* bounds_ = nullptr;
  uint8_t count_ = 1;
  uint16_t hyst_ = 0;
  uint8_t index_ = 0;
  bool locked_ = false;
  bool neutral_ = true;
  uint32_t changes_ = 0;
};

}  // namespace civic
