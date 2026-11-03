#include "civic/obd_codec.h"

#include <cstdio>
#include <cstring>

namespace civic {

namespace {

constexpr size_t kMaxText = 96;

// Copia em maiusculas mantendo apenas letras, digitos e '.'. Retorna o tamanho.
size_t normalize(const char* in, char* out, size_t cap) {
  size_t n = 0;
  if (!in) {
    out[0] = '\0';
    return 0;
  }
  for (; *in && n + 1 < cap; ++in) {
    char c = *in;
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.') out[n++] = c;
  }
  out[n] = '\0';
  return n;
}

int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

ParseStatus classifyKeyword(const char* t) {
  if (strstr(t, "UNABLETOCONNECT")) return ParseStatus::UnableToConnect;
  if (strstr(t, "NODATA")) return ParseStatus::NoData;
  if (strstr(t, "STOPPED")) return ParseStatus::Stopped;
  if (strstr(t, "CANERROR") || strstr(t, "BUSERROR") || strstr(t, "BUSBUSY") || strstr(t, "FBERROR") ||
      strstr(t, "DATAERROR") || strstr(t, "BUFFERFULL") || strstr(t, "BUSINIT"))
    return ParseStatus::BusError;
  if (strstr(t, "ERROR")) return ParseStatus::AdapterError;
  return ParseStatus::Invalid;
}

}  // namespace

const char* parseStatusName(ParseStatus s) {
  switch (s) {
    case ParseStatus::Ok: return "ok";
    case ParseStatus::NoData: return "sem dados (NO DATA)";
    case ParseStatus::UnableToConnect: return "sem conexão com a ECU";
    case ParseStatus::Stopped: return "interrompido";
    case ParseStatus::BusError: return "erro de barramento";
    case ParseStatus::AdapterError: return "erro do adaptador";
    case ParseStatus::Incomplete: return "resposta incompleta";
    case ParseStatus::Invalid: return "resposta inválida";
  }
  return "?";
}

PidResponse parsePidResponse(const char* text, uint8_t pid, uint8_t min_bytes) {
  PidResponse r;
  char t[kMaxText];
  const size_t n = normalize(text, t, sizeof t);
  if (n == 0) return r;  // vazio -> Invalid

  char header[5];
  snprintf(header, sizeof header, "41%02X", pid);
  const char* h = strstr(t, header);
  if (!h) {
    r.status = classifyKeyword(t);
    return r;
  }

  const char* p = h + 4;
  while (r.len < sizeof r.data) {
    const int hi = hexVal(p[0]);
    if (hi < 0) break;
    const int lo = hexVal(p[1]);
    if (lo < 0) break;
    r.data[r.len++] = (uint8_t)((hi << 4) | lo);
    p += 2;
  }
  if (r.len >= min_bytes) {
    r.status = ParseStatus::Ok;
  } else if (*p == '\0' || (hexVal(p[0]) >= 0 && p[1] == '\0')) {
    r.status = ParseStatus::Incomplete;  // terminou antes dos bytes esperados
  } else {
    r.status = ParseStatus::Invalid;  // caractere nao hexadecimal no meio dos dados
  }
  return r;
}

ParseStatus parseSupportedBitmap(const char* text, uint8_t base_pid, uint32_t& bitmap) {
  const PidResponse r = parsePidResponse(text, base_pid, 4);
  if (r.status != ParseStatus::Ok) return r.status;
  bitmap = ((uint32_t)r.data[0] << 24) | ((uint32_t)r.data[1] << 16) | ((uint32_t)r.data[2] << 8) | r.data[3];
  return ParseStatus::Ok;
}

bool bitmapSupports(uint32_t bitmap, uint8_t base_pid, uint8_t pid) {
  if (pid <= base_pid || pid > (uint8_t)(base_pid + 0x20)) return false;
  const unsigned idx = (unsigned)(pid - base_pid);  // 1..32
  return ((bitmap >> (32u - idx)) & 1u) != 0;
}

bool parseAtrv(const char* text, float& volts) {
  char t[kMaxText];
  normalize(text, t, sizeof t);
  const char* p = t;
  if (strncmp(p, "ATRV", 4) == 0) p += 4;  // eco do comando
  if (*p < '0' || *p > '9') return false;
  float v = 0.0f;
  while (*p >= '0' && *p <= '9') v = v * 10.0f + (float)(*p++ - '0');
  if (*p == '.') {
    ++p;
    float scale = 0.1f;
    while (*p >= '0' && *p <= '9') {
      v += (float)(*p++ - '0') * scale;
      scale *= 0.1f;
    }
  }
  if (*p != 'V') return false;  // exige a unidade
  if (v < 1.0f || v > 40.0f) return false;
  volts = v;
  return true;
}

void formatQuery(char* buf, size_t n, uint8_t pid, bool with_response_count) {
  snprintf(buf, n, with_response_count ? "01%02X1" : "01%02X", pid);
}

}  // namespace civic
