#!/usr/bin/env bash
# Abre o simulador do RevDash (Linux, macOS ou WSL2). Instala dependencias, compila e executa.
# Uso:  tools/run_sim.sh [opcoes do revdash_sim]   ex.: tools/run_sim.sh --zoom 2 --scenario sweep
set -euo pipefail
cd "$(dirname "$0")/.."

need_install=0
command -v cmake >/dev/null && command -v c++ >/dev/null || need_install=1
if command -v pkg-config >/dev/null && pkg-config --exists sdl2; then :; elif command -v sdl2-config >/dev/null; then :; else need_install=1; fi

if [ "$need_install" = 1 ]; then
  echo ">> Instalando dependencias (cmake, compilador, SDL2)..."
  case "$(uname -s)" in
    Darwin)
      command -v brew >/dev/null || { echo "Instale o Homebrew (https://brew.sh) e rode de novo."; exit 1; }
      brew install cmake sdl2 pkg-config ;;
    Linux)
      if command -v apt-get >/dev/null; then sudo apt-get update && sudo apt-get install -y build-essential cmake libsdl2-dev pkg-config git
      elif command -v dnf >/dev/null; then sudo dnf install -y gcc-c++ cmake SDL2-devel git
      elif command -v pacman >/dev/null; then sudo pacman -S --needed --noconfirm base-devel cmake sdl2 git
      else echo "Distribuicao nao reconhecida: instale cmake, compilador C++ e SDL2 (dev) manualmente."; exit 1; fi ;;
    *) echo "Sistema nao suportado por este script. No Windows use WSL2 (veja README)."; exit 1 ;;
  esac
fi

echo ">> Compilando (a 1a vez baixa o LVGL 9.2.2 e leva alguns minutos)..."
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)" --target revdash_sim

echo ">> Abrindo o simulador (mouse = toque; teclas 1..= trocam o cenario; q sai)"
exec ./build/sim/revdash_sim "$@"
