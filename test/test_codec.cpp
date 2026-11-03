#include <doctest/doctest.h>

#include <string>

#include "civic/obd_codec.h"
#include "civic/params.h"

using namespace civic;

TEST_CASE("codec: respostas validas") {
  auto r = parsePidResponse("410C1AF8", 0x0C, 2);
  CHECK(r.status == ParseStatus::Ok);
  CHECK(r.len == 2);
  CHECK(r.data[0] == 0x1A);
  CHECK(r.data[1] == 0xF8);

  // minusculas, espacos, CR e ruido antes do cabecalho
  CHECK(parsePidResponse("41 0c 1a f8\r", 0x0C, 2).status == ParseStatus::Ok);
  CHECK(parsePidResponse("SEARCHING...410C1AF8", 0x0C, 2).status == ParseStatus::Ok);
  // bytes extras (preenchimento CAN) sao ignorados
  auto e = parsePidResponse("410C1AF8FF", 0x0C, 2);
  CHECK(e.status == ParseStatus::Ok);
  CHECK(e.len == 3);
  // resposta de 1 byte
  auto c = parsePidResponse("41057B", 0x05, 1);
  CHECK(c.status == ParseStatus::Ok);
  CHECK(c.data[0] == 0x7B);
}

TEST_CASE("codec: respostas incompletas") {
  CHECK(parsePidResponse("410C1A", 0x0C, 2).status == ParseStatus::Incomplete);
  CHECK(parsePidResponse("410C1", 0x0C, 2).status == ParseStatus::Incomplete);
  CHECK(parsePidResponse("410C", 0x0C, 2).status == ParseStatus::Incomplete);
  CHECK(parsePidResponse("41", 0x0C, 2).status == ParseStatus::Invalid);
  CHECK(parsePidResponse("4124800020", 0x24, 4).status == ParseStatus::Incomplete);
}

TEST_CASE("codec: respostas invalidas e erros do ELM327") {
  CHECK(parsePidResponse(nullptr, 0x0C, 2).status == ParseStatus::Invalid);
  CHECK(parsePidResponse("", 0x0C, 2).status == ParseStatus::Invalid);
  CHECK(parsePidResponse("410CZZZZ", 0x0C, 2).status == ParseStatus::Invalid);
  CHECK(parsePidResponse("7F0112", 0x0C, 2).status == ParseStatus::Invalid);
  CHECK(parsePidResponse("410D1A", 0x0C, 2).status == ParseStatus::Invalid);  // PID diferente
  CHECK(parsePidResponse("NODATA", 0x0C, 2).status == ParseStatus::NoData);
  CHECK(parsePidResponse("NO DATA\r", 0x0C, 2).status == ParseStatus::NoData);
  CHECK(parsePidResponse("UNABLETOCONNECT", 0x0C, 2).status == ParseStatus::UnableToConnect);
  CHECK(parsePidResponse("STOPPED", 0x0C, 2).status == ParseStatus::Stopped);
  CHECK(parsePidResponse("CANERROR", 0x0C, 2).status == ParseStatus::BusError);
  CHECK(parsePidResponse("BUSBUSY", 0x0C, 2).status == ParseStatus::BusError);
  CHECK(parsePidResponse("ERROR", 0x0C, 2).status == ParseStatus::AdapterError);
  CHECK(parsePidResponse("\r\r", 0x0C, 2).status == ParseStatus::Invalid);  // so "?" removido pelo transporte
}

TEST_CASE("codec: mapa de PIDs suportados") {
  uint32_t bm = 0;
  CHECK(parseSupportedBitmap("4100BE3FA813", 0x00, bm) == ParseStatus::Ok);
  CHECK(bm == 0xBE3FA813u);
  CHECK(bitmapSupports(bm, 0x00, 0x01));
  CHECK_FALSE(bitmapSupports(bm, 0x00, 0x02));
  CHECK(bitmapSupports(bm, 0x00, 0x05));
  CHECK(bitmapSupports(bm, 0x00, 0x0C));
  CHECK(bitmapSupports(bm, 0x00, 0x20));  // existe o proximo bloco
  CHECK_FALSE(bitmapSupports(bm, 0x00, 0x21));  // fora do intervalo do bloco
  CHECK_FALSE(bitmapSupports(bm, 0x20, 0x20));
  CHECK(parseSupportedBitmap("4100BE3F", 0x00, bm) == ParseStatus::Incomplete);
  CHECK(parseSupportedBitmap("NODATA", 0x20, bm) == ParseStatus::NoData);
}

TEST_CASE("codec: AT RV") {
  float v = 0;
  CHECK(parseAtrv("12.4V", v));
  CHECK(v == doctest::Approx(12.4f));
  CHECK(parseAtrv("ATRV12.4V", v));
  CHECK(parseAtrv("14.2v", v));
  CHECK(v == doctest::Approx(14.2f));
  CHECK(parseAtrv("13V", v));
  CHECK(v == doctest::Approx(13.0f));
  CHECK_FALSE(parseAtrv("12.4", v));   // sem unidade
  CHECK_FALSE(parseAtrv("0.0V", v));   // nao plausivel
  CHECK_FALSE(parseAtrv("99.9V", v));
  CHECK_FALSE(parseAtrv("V", v));
  CHECK_FALSE(parseAtrv("", v));
  CHECK_FALSE(parseAtrv(nullptr, v));
  CHECK_FALSE(parseAtrv("NODATA", v));
}

TEST_CASE("codec: formato da consulta") {
  char q[8];
  formatQuery(q, sizeof q, 0x0C, true);
  CHECK(std::string(q) == "010C1");
  formatQuery(q, sizeof q, 0x0C, false);
  CHECK(std::string(q) == "010C");
  formatQuery(q, sizeof q, 0x42, true);
  CHECK(std::string(q) == "01421");
}

TEST_CASE("decodificacao dos parametros") {
  float a = 0, b = 0;
  bool has2 = false;
  const uint8_t rpm[] = {0x1A, 0xF8};
  CHECK(decodeParam(Param::Rpm, rpm, 2, a, b, has2));
  CHECK(a == doctest::Approx(1726.0f));
  const uint8_t zero[] = {0x00, 0x00};
  CHECK(decodeParam(Param::Rpm, zero, 2, a, b, has2));
  CHECK(a == 0.0f);  // zero e um valor valido
  const uint8_t crazy[] = {0xFF, 0xFF};
  CHECK_FALSE(decodeParam(Param::Rpm, crazy, 2, a, b, has2));  // 16383 rpm: implausivel
  const uint8_t one[] = {0x7B};
  CHECK(decodeParam(Param::Coolant, one, 1, a, b, has2));
  CHECK(a == doctest::Approx(83.0f));
  CHECK_FALSE(decodeParam(Param::Rpm, rpm, 1, a, b, has2));  // bytes a menos
  const uint8_t t0[] = {0x80}, tl[] = {0x00}, th[] = {0xFF};
  decodeParam(Param::FuelTrimShort, t0, 1, a, b, has2);
  CHECK(a == doctest::Approx(0.0f));
  decodeParam(Param::FuelTrimLong, tl, 1, a, b, has2);
  CHECK(a == doctest::Approx(-100.0f));
  decodeParam(Param::FuelTrimLong, th, 1, a, b, has2);
  CHECK(a == doctest::Approx(99.2f).epsilon(0.01));
  const uint8_t volt[] = {0x36, 0x00};
  decodeParam(Param::EcuVoltage, volt, 2, a, b, has2);
  CHECK(a == doctest::Approx(13.824f));
  const uint8_t wb[] = {0x80, 0x00, 0x20, 0x00};
  CHECK(decodeParam(Param::LambdaWide, wb, 4, a, b, has2));
  CHECK(has2);
  CHECK(a == doctest::Approx(1.0f));  // lambda = (A*256+B)*2/65536
  CHECK(b == doctest::Approx(1.0f));  // tensao = (C*256+D)*8/65536
  const uint8_t ce[] = {0x80, 0x00};
  decodeParam(Param::CmdEquivRatio, ce, 2, a, b, has2);
  CHECK(a == doctest::Approx(1.0f));
  CHECK_FALSE(has2);
  const uint8_t nb[] = {0x5A, 0xFF};
  decodeParam(Param::NarrowVolt, nb, 2, a, b, has2);
  CHECK(a == doctest::Approx(0.45f));
  // O AT RV nao se decodifica por bytes
  CHECK_FALSE(decodeParam(Param::AdapterVoltage, rpm, 2, a, b, has2));
}

TEST_CASE("catalogo: lambda medida, comandada e tensao de sonda sao parametros distintos") {
  CHECK(std::string(paramInfo(Param::LambdaWide).name) != std::string(paramInfo(Param::CmdEquivRatio).name));
  CHECK(std::string(paramInfo(Param::NarrowVolt).unit) == "V");
  CHECK(paramInfo(Param::EcuVoltage).source == Source::Ecu);
  CHECK(paramInfo(Param::AdapterVoltage).source == Source::Adapter);
}
