#include "civic/media.h"

#include <cstring>

namespace civic {

bool checkBinHeader(const uint8_t* h, size_t hl, size_t file_size, BinInfo& info, std::string& why) {
  if (hl < (size_t)kBinHeaderBytes) {
    why = "arquivo menor que o cabeçalho de imagem (12 bytes)";
    return false;
  }
  if (h[0] != kBinMagic) {
    why = "não é uma imagem binária do LVGL (assinatura 0x19 ausente); converta pelo editor";
    return false;
  }
  const int cf = h[1];
  const int flags = h[2] | (h[3] << 8);
  const int w = h[4] | (h[5] << 8);
  const int hh = h[6] | (h[7] << 8);
  const int stride = h[8] | (h[9] << 8);
  if (cf != kBinRgb565 && cf != kBinRgb565A8) {
    why = "formato de cor não suportado (use RGB565 ou RGB565 com transparência)";
    return false;
  }
  if (flags != 0) {
    why = "imagens comprimidas ou com opções especiais não são suportadas";
    return false;
  }
  if (w < 1 || hh < 1 || w > kScreenW || hh > kScreenH) {
    why = "dimensões fora do limite (1×1 a 320×240 pixels)";
    return false;
  }
  if (stride != w * 2) {
    why = "alinhamento (stride) inválido";
    return false;
  }
  size_t expect = (size_t)kBinHeaderBytes + (size_t)stride * (size_t)hh;
  if (cf == kBinRgb565A8) expect += (size_t)w * (size_t)hh;
  if (file_size != expect) {
    why = "tamanho do arquivo não confere com o cabeçalho (esperado " + std::to_string(expect) + " bytes, recebido " +
          std::to_string(file_size) + "): envio incompleto?";
    return false;
  }
  if (file_size > kMaxMediaFileBytes) {
    why = "arquivo grande demais (" + std::to_string(file_size) + " bytes; máximo " + std::to_string(kMaxMediaFileBytes) + ")";
    return false;
  }
  info.w = w;
  info.h = hh;
  info.cf = cf;
  info.expected_size = expect;
  return true;
}

bool checkBinFile(IFileStore& fs, const std::string& name, BinInfo& info, std::string& why) {
  auto r = fs.open(name);
  if (!r) {
    why = "arquivo não encontrado";
    return false;
  }
  uint8_t hdr[kBinHeaderBytes];
  const size_t n = r->readAt(0, hdr, sizeof hdr);
  return checkBinHeader(hdr, n, r->size(), info, why);
}

bool base64Decode(const std::string& in, std::string& out) {
  static int8_t tab[256];
  static bool init = false;
  if (!init) {
    memset(tab, -1, sizeof tab);
    const char* a = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (int i = 0; i < 64; ++i) tab[(uint8_t)a[i]] = (int8_t)i;
    init = true;
  }
  out.clear();
  if (in.size() % 4 != 0) return false;
  out.reserve(in.size() / 4 * 3);
  for (size_t i = 0; i < in.size(); i += 4) {
    int v[4];
    int pad = 0;
    for (int k = 0; k < 4; ++k) {
      const char c = in[i + k];
      if (c == '=') {
        if (i + 4 != in.size() || k < 2) return false;
        v[k] = 0;
        ++pad;
      } else {
        if (pad) return false;
        v[k] = tab[(uint8_t)c];
        if (v[k] < 0) return false;
      }
    }
    const uint32_t x = ((uint32_t)v[0] << 18) | ((uint32_t)v[1] << 12) | ((uint32_t)v[2] << 6) | (uint32_t)v[3];
    out.push_back((char)(x >> 16));
    if (pad < 2) out.push_back((char)(x >> 8));
    if (pad < 1) out.push_back((char)x);
  }
  return true;
}

std::string base64Encode(const void* data, size_t n) {
  static const char* a = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  const uint8_t* p = (const uint8_t*)data;
  std::string o;
  for (size_t i = 0; i < n; i += 3) {
    const uint32_t x = ((uint32_t)p[i] << 16) | (i + 1 < n ? (uint32_t)p[i + 1] << 8 : 0) | (i + 2 < n ? p[i + 2] : 0);
    o.push_back(a[(x >> 18) & 63]);
    o.push_back(a[(x >> 12) & 63]);
    o.push_back(i + 1 < n ? a[(x >> 6) & 63] : '=');
    o.push_back(i + 2 < n ? a[x & 63] : '=');
  }
  return o;
}

}  // namespace civic
