#include <doctest/doctest.h>

#include "civic/reading.h"

using namespace civic;

TEST_CASE("reading: qualidade") {
  Reading r;
  CHECK(r.quality(1000, 500) == Quality::NoData);

  r.addSample(0.0f, 1000, 40);  // zero e valido
  CHECK(r.quality(1000, 500) == Quality::Valid);
  CHECK(r.value == 0.0f);
  CHECK(r.quality(1500, 500) == Quality::Valid);   // exatamente no limite
  CHECK(r.quality(1501, 500) == Quality::Stale);   // passou do limite
  CHECK(r.ageMs(1501) == 501);

  r.addSample(5.0f, 2000, 40);
  CHECK(r.quality(2000, 500) == Quality::Valid);
  r.invalidated = true;  // perda de comunicacao
  CHECK(r.quality(2001, 500) == Quality::Stale);
  r.addSample(6.0f, 2100, 40);  // nova amostra volta a ser atual
  CHECK(r.quality(2100, 500) == Quality::Valid);

  r.unsupported = true;
  CHECK(r.quality(2100, 500) == Quality::Unsupported);
}

TEST_CASE("reading: contador de tempo com estouro de uint32") {
  Reading r;
  const uint32_t t = 0xFFFFFF00u;
  r.addSample(1.0f, t, 10);
  CHECK(r.quality(t + 100, 500) == Quality::Valid);  // cruza zero: now = 0x64
  CHECK(r.quality(t + 600, 500) == Quality::Stale);
}

TEST_CASE("reading: frequencia efetiva medida entre amostras") {
  Reading r;
  CHECK(r.rateHz(0, 1000) == 0.0f);
  for (int i = 0; i < 20; ++i) r.addSample((float)i, 1000 + i * 100, 40);  // 10 Hz
  const uint32_t now = 1000 + 19 * 100;
  CHECK(r.rateHz(now, 1000) == doctest::Approx(10.0f).epsilon(0.02));
  CHECK(r.rateHz(now + 5000, 1000) == 0.0f);  // dado antigo: sem taxa
  CHECK(r.samples == 20);
}
