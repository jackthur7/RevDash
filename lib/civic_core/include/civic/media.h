#pragma once
// Arquivos de imagem do usuario (formato binario do LVGL: .bin RGB565 ou RGB565A8, sem compressao) e utilidades
// de codificacao. A conversao PNG/video -> .bin acontece no NAVEGADOR; o ESP32 so valida e armazena.
#include <cstdint>
#include <string>

#include "civic/file_store.h"
#include "civic/layout.h"

namespace civic {

constexpr size_t kMaxMediaFileBytes = 96 * 1024;
constexpr int kBinHeaderBytes = 12;
constexpr uint8_t kBinMagic = 0x19;
constexpr uint8_t kBinRgb565 = 0x12;
constexpr uint8_t kBinRgb565A8 = 0x14;

struct BinInfo {
  int w = 0, h = 0, cf = 0;
  size_t expected_size = 0;
};

// Confere o cabecalho LVGL e o tamanho do arquivo. 'header' deve ter ao menos 12 bytes.
bool checkBinHeader(const uint8_t* header, size_t header_len, size_t file_size, BinInfo& info, std::string& why);
// Confere um arquivo ja gravado.
bool checkBinFile(IFileStore& fs, const std::string& name, BinInfo& info, std::string& why);

bool base64Decode(const std::string& in, std::string& out);
std::string base64Encode(const void* data, size_t n);

}  // namespace civic
