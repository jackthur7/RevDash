#pragma once
// Leitura individual de um parametro, com qualidade explicita.
// Distingue: valor valido (inclusive zero), sem dado, nao suportado e dado antigo.
#include <cstdint>

namespace civic {

enum class Quality : uint8_t {
  Unsupported,  // a ECU informou (bitmap de PIDs) que nao suporta o parametro
  NoData,       // nenhuma amostra valida ainda (ou a ultima foi invalidada)
  Valid,        // amostra recente
  Stale,        // houve amostra, mas esta antiga demais para ser mostrada como atual
};

struct Reading {
  float value = 0.0f;           // so tem significado se has_value
  uint32_t updated_ms = 0;      // instante da ultima amostra valida
  bool has_value = false;
  bool unsupported = false;
  bool invalidated = false;     // perda de comunicacao: valor antigo nunca parece atual
  uint32_t samples = 0;         // amostras validas recebidas
  uint32_t errors = 0;          // respostas invalidas, NO DATA ou timeouts
  float interval_ema_ms = 0.0f; // media movel do intervalo entre amostras validas
  uint16_t latency_ms = 0;      // ultima latencia consulta->resposta (ms)
  uint8_t via = 0xFF;           // itens calculados: indice do item de origem efetivamente usado (0xFF = nenhum)

  Quality quality(uint32_t now_ms, uint32_t stale_after_ms) const {
    if (unsupported) return Quality::Unsupported;
    if (!has_value) return Quality::NoData;
    if (invalidated) return Quality::Stale;
    return (uint32_t)(now_ms - updated_ms) > stale_after_ms ? Quality::Stale : Quality::Valid;
  }

  uint32_t ageMs(uint32_t now_ms) const { return has_value ? (uint32_t)(now_ms - updated_ms) : 0; }

  // Frequencia efetiva de atualizacao (Hz) medida entre amostras recebidas.
  float rateHz(uint32_t now_ms, uint32_t stale_after_ms) const {
    if (samples < 2 || interval_ema_ms <= 0.0f) return 0.0f;
    if (quality(now_ms, stale_after_ms) != Quality::Valid) return 0.0f;
    return 1000.0f / interval_ema_ms;
  }

  void addSample(float v, uint32_t now_ms, uint16_t lat_ms) {
    if (has_value && !invalidated) {
      const float dt = (float)(uint32_t)(now_ms - updated_ms);
      interval_ema_ms = (interval_ema_ms <= 0.0f) ? dt : (0.75f * interval_ema_ms + 0.25f * dt);
    } else {
      interval_ema_ms = 0.0f;  // recomeca a medicao apos perda de comunicacao
    }
    value = v;
    updated_ms = now_ms;
    has_value = true;
    invalidated = false;
    latency_ms = lat_ms;
    samples++;
  }
};

}  // namespace civic
