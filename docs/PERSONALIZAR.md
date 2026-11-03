# Personalizar o RevDash

O projeto foi organizado para que cada pessoa possa trocar a aparência sem mexer na lógica de aquisição.

## O que já é personalizável (edite e recompile)

| O quê | Onde | Depois de mudar |
|---|---|---|
| **Splash (apresentação)**: imagens | `assets/boot/honda.png`, `assets/boot/gengar.png` | `python tools/build_assets.py` |
| Splash: duração e posição das imagens | `lib/civic_ui/include/civic_ui/theme.h` (`kSplashMs`, `kSplashLeftX/RightX/Y`) | recompilar |
| **Cores** (fundo, cartões, avisos, barra de RPM…) | `theme.h` | recompilar |
| Quadros da animação por RPM | `assets/rpm_frames/frame_NN.png` + faixas em `anim_config.h` | `python tools/build_assets.py` |
| Escala da barra de RPM, histerese dos quadros | `anim_config.h` | recompilar |
| Limite de troca, aviso, brilho | na tela (Ajustes); gravados na placa | — |
| Fontes/tamanhos | `tools/build_fonts.sh` | rodar o script |
| Layout das páginas (posição/tamanho dos widgets) | `lib/civic_ui/src/page_dashboard.cpp`, `page_diag.cpp`, `page_anim_settings.cpp` | recompilar |
| Rotação da tela | `include/civic_config.h` (`CIVIC_ROTATION`) | recompilar |

Cada alteração pode ser vista **antes de gravar na placa** no simulador (`./build/sim/revdash_sim`).

## O que ainda não existe (ideias para o futuro)
- Temas/layouts carregados de arquivo (JSON) ou de cartão SD, escolhidos em tempo de execução, sem recompilar.
- Painéis (widgets) selecionáveis pelo usuário: escolher quais parâmetros aparecem e onde.
- Splash animado ou escolhida entre várias.

Para chegar lá o caminho natural é transformar as constantes de `theme.h` e as posições dos `page_*.cpp` em dados (tabela de widgets). A lógica (`lib/civic_core`) já é independente da interface, então isso não afeta a aquisição.

## Antes de tornar o repositório público
- Não há licença definida: **escolha uma** (ex.: MIT/Apache-2.0) e adicione `LICENSE`.
- Troque os placeholders de Honda/Gengar por artes que você tenha direito de publicar (logos e personagens são marcas/obras protegidas; as imagens atuais são só placeholders genéricos).
- `include/secrets.h` já é ignorado pelo Git; confira que MAC/PIN do seu adaptador não estão em nenhum arquivo versionado.
- A fonte Montserrat (SIL OFL) e as bibliotecas de terceiros têm licenças próprias (README, seção Licenças).
