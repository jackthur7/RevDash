#pragma once
// Persistencia do tema: gravacao atomica (layout.tmp -> layout.json), copia de seguranca (layout.bak),
// restauracao do padrao e perfis. Nunca grava durante a edicao: so em "Salvar e aplicar".
#include <string>
#include <vector>

#include "civic/file_store.h"
#include "civic/layout.h"

namespace civic {

constexpr int kMaxProfiles = 6;

class LayoutStore {
 public:
  enum class Source { Default, Saved, Backup };

  explicit LayoutStore(IFileStore& fs, int builtin_frames = 6) : fs_(fs), builtin_frames_(builtin_frames) {}

  // Tema ativo: layout.json valido; senao layout.bak; senao o padrao embutido (nunca falha).
  Layout load(Source* src = nullptr, Report* rep = nullptr);

  // Valida e grava de forma atomica. Se qualquer etapa falhar, o tema anterior continua intacto.
  bool save(const std::string& json, Layout* parsed, Report& rep);

  // Valida sem gravar (editor: "Validar"/"Pre-visualizar").
  bool validate(const std::string& json, Layout* parsed, Report& rep) const;

  // Volta ao tema padrao (nao depende de nenhum tema importado nem de arquivos do usuario).
  bool restoreDefault();

  // Perfis visuais salvos (nome: [a-z0-9_-]{1,16}).
  std::vector<std::string> profiles();
  bool saveProfile(const std::string& name, const std::string& json, Report& rep);
  bool readProfile(const std::string& name, std::string& json);
  bool deleteProfile(const std::string& name);

  // Arquivos de midia referenciados por um layout (para impedir apagar o que esta em uso).
  static std::vector<std::string> referencedFiles(const Layout& l);

  ValidateCtx ctx() const;

 private:
  IFileStore& fs_;
  int builtin_frames_;
};

}  // namespace civic
