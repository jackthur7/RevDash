#include "civic/params.h"

#include <cstring>

namespace civic {

namespace {
// id, key, nome, unidade, origem, fonte, pid, bytes, bytes do valor, consultado, periodo, stale, casas, escala, offset, max, faixa tipica, doc
const ParamInfo kTable[kParamCount] = {
    {Param::Rpm, "obd.rpm", "Rotação", "rpm", "01 0C", Source::Ecu, 0x0C, 2, 2, true, 0, 1000, 0, 0.25f, 0.0f, 12000.0f, 0.0f, 8000.0f, "Rotação do motor (SAE J1979 PID 0C)"},
    {Param::Coolant, "obd.coolant", "Temp. do líquido", "°C", "01 05", Source::Ecu, 0x05, 1, 1, true, 2000, 8000, 0, 1.0f, -40.0f, 1000000000.0f, 40.0f, 120.0f, "Temperatura do líquido de arrefecimento (PID 05)"},
    {Param::EcuVoltage, "obd.ecu_voltage", "Tensão (ECU)", "V", "01 42", Source::Ecu, 0x42, 2, 2, true, 2000, 8000, 1, 0.001f, 0.0f, 40.0f, 10.0f, 16.0f, "Tensão do módulo de controle, informada pela ECU (PID 42)"},
    {Param::AdapterVoltage, "adapter.voltage", "Tensão (adapt.)", "V", "AT RV", Source::Adapter, 0x00, 0, 0, true, 3000, 10000, 1, 1.0f, 0.0f, 1000000000.0f, 10.0f, 16.0f, "Tensão medida pelo adaptador ELM327 (comando AT RV); não é a da ECU"},
    {Param::Speed, "obd.speed", "Velocidade", "km/h", "01 0D", Source::Ecu, 0x0D, 1, 1, true, 600, 3000, 0, 1.0f, 0.0f, 1000000000.0f, 0.0f, 200.0f, "Velocidade do veículo (PID 0D)"},
    {Param::IntakeAir, "obd.intake_temp", "Ar de admissão", "°C", "01 0F", Source::Ecu, 0x0F, 1, 1, true, 3000, 10000, 0, 1.0f, -40.0f, 1000000000.0f, 0.0f, 80.0f, "Temperatura do ar de admissão (PID 0F)"},
    {Param::Map, "obd.map", "MAP", "kPa", "01 0B", Source::Ecu, 0x0B, 1, 1, true, 600, 3000, 0, 1.0f, 0.0f, 1000000000.0f, 0.0f, 255.0f, "Pressão absoluta do coletor (PID 0B)"},
    {Param::FuelTrimShort, "obd.stft_b1", "Correção curta B1", "%", "01 06", Source::Ecu, 0x06, 1, 1, true, 1500, 6000, 1, 0.78125f, -100.0f, 1000000000.0f, -25.0f, 25.0f, "Correção de combustível de curto prazo, banco 1 (PID 06)"},
    {Param::FuelTrimLong, "obd.ltft_b1", "Correção longa B1", "%", "01 07", Source::Ecu, 0x07, 1, 1, true, 1500, 6000, 1, 0.78125f, -100.0f, 1000000000.0f, -25.0f, 25.0f, "Correção de combustível de longo prazo, banco 1 (PID 07)"},
    {Param::LambdaWide, "obd.lambda_wb", "Lambda medida WB", "", "01 24", Source::Ecu, 0x24, 4, 2, true, 800, 4000, 3, 3.0517578125e-05f, 0.0f, 1000000000.0f, 0.7f, 1.3f, "Lambda MEDIDA pela sonda wideband (PID 24, bytes A-B). Não é AFR"},
    {Param::LambdaWideVolt, "obd.wb_volt", "Tensão sonda WB", "V", "01 24", Source::Ecu, 0x24, 4, 2, false, 800, 4000, 2, 0.0001220703125f, 0.0f, 1000000000.0f, 0.0f, 5.0f, "Tensão da sonda wideband (PID 24, bytes C-D)"},
    {Param::CmdEquivRatio, "obd.cmd_equiv", "Lambda comandada", "", "01 44", Source::Ecu, 0x44, 2, 2, true, 1500, 6000, 3, 3.0517578125e-05f, 0.0f, 1000000000.0f, 0.7f, 1.3f, "Relação de equivalência COMANDADA pela ECU (PID 44); não é medida"},
    {Param::NarrowVolt, "obd.narrow_volt", "Sonda estreita B1", "V", "01 14", Source::Ecu, 0x14, 2, 1, true, 1500, 6000, 2, 0.005f, 0.0f, 1000000000.0f, 0.0f, 1.2f, "Tensão da sonda de oxigênio B1S1 (PID 14); não é lambda"},
    {Param::EngineLoad, "obd.load", "Carga do motor", "%", "01 04", Source::Ecu, 0x04, 1, 1, true, 1000, 5000, 0, 0.39215686274509803f, 0.0f, 1000000000.0f, 0.0f, 100.0f, "Carga calculada do motor (PID 04)"},
    {Param::FuelPressure, "obd.fuel_pressure", "Pressão combustível", "kPa", "01 0A", Source::Ecu, 0x0A, 1, 1, true, 2000, 8000, 0, 3.0f, 0.0f, 1000000000.0f, 0.0f, 765.0f, "Pressão do combustível, manométrica (PID 0A)"},
    {Param::TimingAdvance, "obd.timing", "Avanço de ignição", "°", "01 0E", Source::Ecu, 0x0E, 1, 1, true, 1000, 5000, 1, 0.5f, -64.0f, 1000000000.0f, -10.0f, 50.0f, "Avanço de ignição antes do PMS (PID 0E)"},
    {Param::Maf, "obd.maf", "Fluxo de ar (MAF)", "g/s", "01 10", Source::Ecu, 0x10, 2, 2, true, 1000, 5000, 1, 0.01f, 0.0f, 1000000000.0f, 0.0f, 300.0f, "Taxa de fluxo de massa de ar (PID 10)"},
    {Param::Throttle, "obd.throttle", "Acelerador", "%", "01 11", Source::Ecu, 0x11, 1, 1, true, 800, 4000, 0, 0.39215686274509803f, 0.0f, 1000000000.0f, 0.0f, 100.0f, "Posição absoluta do acelerador (PID 11)"},
    {Param::RunTime, "obd.runtime", "Tempo de motor", "s", "01 1F", Source::Ecu, 0x1F, 2, 2, true, 5000, 20000, 0, 1.0f, 0.0f, 1000000000.0f, 0.0f, 3600.0f, "Tempo desde a partida do motor (PID 1F)"},
    {Param::EgrCmd, "obd.egr_cmd", "EGR comandada", "%", "01 2C", Source::Ecu, 0x2C, 1, 1, true, 2000, 8000, 0, 0.39215686274509803f, 0.0f, 1000000000.0f, 0.0f, 100.0f, "EGR comandada (PID 2C)"},
    {Param::FuelLevel, "obd.fuel_level", "Nível de combustível", "%", "01 2F", Source::Ecu, 0x2F, 1, 1, true, 5000, 20000, 0, 0.39215686274509803f, 0.0f, 1000000000.0f, 0.0f, 100.0f, "Nível do tanque (PID 2F)"},
    {Param::Baro, "obd.baro", "Pressão barométrica", "kPa", "01 33", Source::Ecu, 0x33, 1, 1, true, 5000, 20000, 0, 1.0f, 0.0f, 1000000000.0f, 60.0f, 110.0f, "Pressão barométrica absoluta (PID 33)"},
    {Param::CatTemp, "obd.cat_temp", "Temp. catalisador B1S1", "°C", "01 3C", Source::Ecu, 0x3C, 2, 2, true, 3000, 12000, 0, 0.1f, -40.0f, 1000000000.0f, 0.0f, 900.0f, "Temperatura do catalisador B1S1 (PID 3C)"},
    {Param::AbsLoad, "obd.abs_load", "Carga absoluta", "%", "01 43", Source::Ecu, 0x43, 2, 2, true, 1000, 5000, 0, 0.39215686274509803f, 0.0f, 1000000000.0f, 0.0f, 200.0f, "Valor de carga absoluta (PID 43)"},
    {Param::RelThrottle, "obd.rel_throttle", "Acelerador relativo", "%", "01 45", Source::Ecu, 0x45, 1, 1, true, 800, 4000, 0, 0.39215686274509803f, 0.0f, 1000000000.0f, 0.0f, 100.0f, "Posição relativa do acelerador (PID 45)"},
    {Param::AmbientTemp, "obd.ambient_temp", "Temp. ambiente", "°C", "01 46", Source::Ecu, 0x46, 1, 1, true, 5000, 20000, 0, 1.0f, -40.0f, 1000000000.0f, -10.0f, 50.0f, "Temperatura ambiente (PID 46)"},
    {Param::PedalD, "obd.pedal_d", "Pedal D", "%", "01 49", Source::Ecu, 0x49, 1, 1, true, 800, 4000, 0, 0.39215686274509803f, 0.0f, 1000000000.0f, 0.0f, 100.0f, "Posição do pedal do acelerador D (PID 49)"},
    {Param::PedalE, "obd.pedal_e", "Pedal E", "%", "01 4A", Source::Ecu, 0x4A, 1, 1, true, 800, 4000, 0, 0.39215686274509803f, 0.0f, 1000000000.0f, 0.0f, 100.0f, "Posição do pedal do acelerador E (PID 4A)"},
    {Param::ThrottleCmd, "obd.throttle_cmd", "Atuador acel. comandado", "%", "01 4C", Source::Ecu, 0x4C, 1, 1, true, 1000, 5000, 0, 0.39215686274509803f, 0.0f, 1000000000.0f, 0.0f, 100.0f, "Atuador do acelerador comandado (PID 4C)"},
    {Param::Ethanol, "obd.ethanol", "Teor de etanol", "%", "01 52", Source::Ecu, 0x52, 1, 1, true, 5000, 20000, 0, 0.39215686274509803f, 0.0f, 1000000000.0f, 0.0f, 100.0f, "Percentual de etanol no combustível (PID 52)"},
    {Param::PedalRel, "obd.pedal_rel", "Pedal relativo", "%", "01 5A", Source::Ecu, 0x5A, 1, 1, true, 800, 4000, 0, 0.39215686274509803f, 0.0f, 1000000000.0f, 0.0f, 100.0f, "Posição relativa do pedal (PID 5A)"},
    {Param::OilTemp, "obd.oil_temp", "Temp. do óleo", "°C", "01 5C", Source::Ecu, 0x5C, 1, 1, true, 3000, 12000, 0, 1.0f, -40.0f, 1000000000.0f, 40.0f, 150.0f, "Temperatura do óleo do motor (PID 5C)"},
    {Param::FuelRate, "obd.fuel_rate", "Consumo (taxa)", "L/h", "01 5E", Source::Ecu, 0x5E, 2, 2, true, 1500, 6000, 1, 0.05f, 0.0f, 1000000000.0f, 0.0f, 50.0f, "Taxa de combustível do motor (PID 5E)"},
    {Param::LinkStateItem, "rev.link", "Estado da conexão", "", "RevDash", Source::System, 0, 0, 0, false, 0, 0, 0, 1.0f, 0.0f, 1000000000.0f, 0.0f, 3.0f, "0 desconectado, 1 conectando, 2 adaptador sem ECU, 3 ECU comunicando"},
    {Param::QueriesPerSec, "rev.qps", "Consultas por segundo", "/s", "RevDash", Source::System, 0, 0, 0, false, 0, 0, 1, 1.0f, 0.0f, 1000000000.0f, 0.0f, 30.0f, "Consultas concluídas por segundo (taxa efetiva, não de desenho)"},
    {Param::EcuLatency, "rev.lat_ecu", "Latência da ECU", "ms", "RevDash", Source::System, 0, 0, 0, false, 0, 0, 0, 1.0f, 0.0f, 1000000000.0f, 0.0f, 300.0f, "Média móvel do tempo consulta→resposta de PID"},
    {Param::AdapterLatency, "rev.lat_adapter", "Latência do adaptador", "ms", "RevDash", Source::System, 0, 0, 0, false, 0, 0, 0, 1.0f, 0.0f, 1000000000.0f, 0.0f, 300.0f, "Média móvel do tempo do AT RV (enlace Bluetooth, sem ECU)"},
    {Param::HeapFree, "rev.heap", "Memória livre", "kB", "RevDash", Source::System, 0, 0, 0, false, 0, 0, 0, 1.0f, 0.0f, 1000000000.0f, 0.0f, 200.0f, "Heap livre do firmware (indisponível no simulador)"},
    {Param::VoltageBest, "calc.voltage", "Tensão (ECU ou adapt.)", "V", "calculado", Source::Calculated, 0, 0, 0, false, 0, 0, 1, 1.0f, 0.0f, 1000000000.0f, 10.0f, 16.0f, "CALCULADO: tensão da ECU (01 42) se válida; senão a do adaptador (AT RV)"},
};
}  // namespace

const ParamInfo& paramInfo(Param p) { return kTable[static_cast<int>(p)]; }

int paramIndexByKey(const char* key) {
  if (!key) return -1;
  for (int i = 0; i < kParamCount; ++i) {
    if (strcmp(kTable[i].key, key) == 0) return i;
  }
  return -1;
}

bool decodeParam(Param p, const uint8_t* d, uint8_t len, float& out, float& out2, bool& has2) {
  has2 = false;
  const ParamInfo& info = paramInfo(p);
  if (info.source != Source::Ecu || len < info.data_bytes || info.data_bytes == 0) return false;
  if (p == Param::LambdaWide) {  // 0x24: A,B = relacao de equivalencia; C,D = tensao da sonda
    out = (float)((d[0] << 8) | d[1]) * info.scale;
    out2 = (float)((d[2] << 8) | d[3]) * paramInfo(Param::LambdaWideVolt).scale;
    has2 = true;
    return true;
  }
  const float raw = info.val_bytes == 2 ? (float)((d[0] << 8) | d[1]) : (float)d[0];
  out = raw * info.scale + info.offset;  // formulas lineares do SAE J1979 (ver catalogo)
  return out <= info.max_valid;
}

}  // namespace civic
