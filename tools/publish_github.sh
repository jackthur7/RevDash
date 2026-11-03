#!/usr/bin/env bash
# Cria o repositorio PRIVADO "civic-dashboard" na SUA conta do GitHub e envia o historico.
# Requer o GitHub CLI (https://cli.github.com). Autentique-se uma vez pelo navegador:
#     gh auth login        (nao cole tokens em chats nem em arquivos do projeto)
set -euo pipefail
cd "$(dirname "$0")/.."

command -v gh >/dev/null || { echo "Instale o GitHub CLI: https://cli.github.com"; exit 1; }
gh auth status >/dev/null 2>&1 || { echo "Voce ainda nao esta autenticado. Rode:  gh auth login"; exit 1; }

OWNER="$(gh api user --jq .login)"
if gh repo view "$OWNER/civic-dashboard" >/dev/null 2>&1; then
  echo "O repositorio $OWNER/civic-dashboard JA EXISTE. Nada foi alterado."
  echo "Confira o conteudo (gh repo view $OWNER/civic-dashboard --web) antes de decidir como enviar."
  exit 1
fi

gh repo create "$OWNER/civic-dashboard" --private --source=. --remote=origin --push \
  --description "Painel automotivo ESP32-2432S028R (Honda Civic 2019): firmware, simulador LVGL e testes"
echo "Repositorio privado criado e enviado:"
gh repo view "$OWNER/civic-dashboard" --json url,visibility --jq '.url + "  (" + .visibility + ")"'
