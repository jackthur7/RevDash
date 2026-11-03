#include "civic/params.h"

namespace civic {

namespace {
// id, nome, unidade, origem, fonte, pid, bytes, queried, periodo, stale, casas
const ParamInfo kTable[kParamCount] = {
    {Param::Rpm, "Rotação", "rpm", "01 0C", Source::Ecu, 0x0C, 2, true, 0, 1000, 0},
    {Param::Coolant, "Temp. do líquido", "°C", "01 05", Source::Ecu, 0x05, 1, true, 2000, 8000, 0},
    {Param::EcuVoltage, "Tensão (ECU)", "V", "01 42", Source::Ecu, 0x42, 2, true, 2000, 8000, 1},
    {Param::AdapterVoltage, "Tensão (adapt.)", "V", "AT RV", Source::Adapter, 0x00, 0, true, 3000, 10000, 1},
    {Param::Speed, "Velocidade", "km/h", "01 0D", Source::Ecu, 0x0D, 1, true, 600, 3000, 0},
    {Param::IntakeAir, "Ar de admissão", "°C", "01 0F", Source::Ecu, 0x0F, 1, true, 3000, 10000, 0},
    {Param::Map, "MAP", "kPa", "01 0B", Source::Ecu, 0x0B, 1, true, 600, 3000, 0},
    {Param::FuelTrimShort, "Correção curta B1", "%", "01 06", Source::Ecu, 0x06, 1, true, 1500, 6000, 1},
    {Param::FuelTrimLong, "Correção longa B1", "%", "01 07", Source::Ecu, 0x07, 1, true, 1500, 6000, 1},
    {Param::LambdaWide, "Lambda medida WB", "", "01 24", Source::Ecu, 0x24, 4, true, 800, 4000, 3},
    {Param::LambdaWideVolt, "Tensão sonda WB", "V", "01 24", Source::Ecu, 0x24, 4, false, 800, 4000, 2},
    {Param::CmdEquivRatio, "Lambda comandada", "", "01 44", Source::Ecu, 0x44, 2, true, 1500, 6000, 3},
    {Param::NarrowVolt, "Sonda estreita B1", "V", "01 14", Source::Ecu, 0x14, 2, true, 1500, 6000, 2},
};
}  // namespace

const ParamInfo& paramInfo(Param p) { return kTable[static_cast<int>(p)]; }

bool decodeParam(Param p, const uint8_t* d, uint8_t len, float& out, float& out2, bool& has2) {
  has2 = false;
  const ParamInfo& info = paramInfo(p);
  if (info.source != Source::Ecu || len < info.data_bytes) return false;
  const float ab = (float)((d[0] << 8) | d[1]);
  switch (p) {
    case Param::Rpm:
      out = ab / 4.0f;
      return out <= 12000.0f;  // acima disso e ruido/valor implausivel
    case Param::Coolant:
    case Param::IntakeAir:
      out = (float)d[0] - 40.0f;
      return true;
    case Param::EcuVoltage:
      out = ab / 1000.0f;
      return out <= 40.0f;
    case Param::Speed:
    case Param::Map:
      out = (float)d[0];
      return true;
    case Param::FuelTrimShort:
    case Param::FuelTrimLong:
      out = (float)d[0] * 100.0f / 128.0f - 100.0f;
      return true;
    case Param::LambdaWide: {  // 0x24: A,B = relacao de equivalencia; C,D = tensao
      out = ab * 2.0f / 65536.0f;
      out2 = (float)((d[2] << 8) | d[3]) * 8.0f / 65536.0f;
      has2 = true;
      return true;
    }
    case Param::CmdEquivRatio:
      out = ab * 2.0f / 65536.0f;
      return true;
    case Param::NarrowVolt:  // 0x14: A = tensao (V*200); B = correcao (0xFF quando nao usada)
      out = (float)d[0] / 200.0f;
      return true;
    default:
      return false;
  }
}

}  // namespace civic
