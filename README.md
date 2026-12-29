# RevDash

Painel automotivo para um **Honda Civic Sport 2019 (2.0 Flex, manual)** em uma placa **ESP32-2432S028R** ("Cheap Yellow Display", tela TFT touch 2,8", 320 × 240 na horizontal). O ESP32 fala **direto com um ELM327 Bluetooth** (sem celular nem internet) e mostra RPM, temperatura, tensão, diagnóstico, uma animação guiada pelo RPM e um shift light. **O visual é configurável pelo navegador** (editor web local no celular ou PC): você escolhe quais informações exibir, como apresentá-las e como organizar as páginas, sem editar C++ nem recompilar.

> **Estado honesto:** tudo aqui foi **compilado e testado no computador** (testes automatizados + simulador). **Nada foi testado na placa nem no carro**: a placa chegou com defeito e foi devolvida. Compilar e simular **não provam** que o painel funciona no carro. Veja [`docs/PENDENCIAS.md`](docs/PENDENCIAS.md) para a lista do que só o hardware pode confirmar e [`docs/PLACA_CHEGOU.md`](docs/PLACA_CHEGOU.md) para o roteiro do primeiro dia.

## Por que criei

Quero ver informações do meu Civic ao vivo, como RPM e temperatura do motor.

## Situação atual

**Projeto pausado** até eu comprar outra placa. O painel funciona no simulador.

**Próximo passo:** medir tempos de aceleração, como 0–100 km/h. A ideia veio depois e ainda não foi implementada.

## Como usei IA

Defini o objetivo e as informações que queria ver. A programação foi feita com o Claude, por isso os commits aparecem no nome dele.

## O que existe

| Modo | Para quê | Comando |
|---|---|---|
| **REAL** (`pio run -e real`) | Firmware para o carro: ELM327 por Bluetooth Classic (SPP). **Nunca** inventa leituras ausentes. | `pio run -e real -t upload` |
| **DEMO** (`pio run -e demo`) | Mesmo painel na placa, sem carro: veículo e ELM327 **simulados** (marcado "SIMULAÇÃO" na tela). | `pio run -e demo -t upload` |
| **HWTEST** (`pio run -e hwtest`) | Teste de cores, toque e calibração de toque de 3 pontos. | `pio run -e hwtest -t upload` |
| **Simulador desktop** | A **mesma interface LVGL** numa janela 320×240 (ampliável), mouse = toque. | `./build/sim/revdash_sim` |

Telas: apresentação (logo Honda + Gengar por padrão — **editável como uma página**: imagens, textos e animações GIF/vídeo; 2,5 s ou toque) → páginas do **tema** (o tema padrão tem o painel com RPM, água, tensão, conexão, brilho e a página da animação por RPM) → diagnóstico (todo o catálogo: valor, origem, idade e Hz, latências) → ajustes (limite do shift light, aviso, brilho, reconectar, **Personalizar**). O aviso de troca e o selo SIMULAÇÃO aparecem sobre qualquer página, independentemente do tema.

## Personalizar (editor web)

Em **Ajustes → Personalizar** a placa cria uma rede Wi-Fi própria (WPA2, senha aleatória mostrada na tela) e serve o editor em `http://192.168.4.1` — local, sem internet, conta ou nuvem. No simulador: `tools/run_sim.sh --editor` (`http://127.0.0.1:8765`).

* Catálogo com **todas** as informações disponíveis (PIDs padrão do modo 01, tensão do adaptador, estado da conexão, taxa/latência, memória, itens calculados), com busca e etiquetas *Disponível / Não verificado / Não suportado*; nada é inventado.
* Páginas e instrumentos (valor, barra, mostrador, texto, imagem, estado, botão, animação RPM) arrastáveis e redimensionáveis em grade; cores, fontes embutidas, faixas e escalas; prévia em 320×240; **Pré-visualizar no RevDash** × **Salvar e aplicar**; **Restaurar padrão**.
* **Inicialização editável como página** (quantas imagens, textos e animações quiser), **rotação** de qualquer instrumento (campo ° junto de x, y, w, h), **animação a partir de GIF / WebP animado / MP4** (quadros convertidos no navegador ou por `tools/video2frames.py`), sequência por imagens e a aba **Animação RPM** revisada (quadros com faixa de RPM, teste ao vivo, validação)
* Durante a edição o OBD fica pausado por padrão (libera rádio e memória); gravação atômica com cópia de segurança.

Guia completo, limites reais e o que ainda depende da placa: [`docs/PERSONALIZAR.md`](docs/PERSONALIZAR.md) · formato do tema: [`docs/FORMATO_TEMA.md`](docs/FORMATO_TEMA.md) · antes × depois: [`docs/ANTES_DEPOIS.md`](docs/ANTES_DEPOIS.md).

Capturas (**do simulador**, 320×240 ampliadas 2×, geradas por `revdash_sim --shots`): [`docs/screens/`](docs/screens/).

## Instalação

Requisitos: Python 3.9+, Git, CMake ≥ 3.20, compilador C/C++ e SDL2 (só para o simulador/testes).

```bash
# Linux (Debian/Ubuntu)
sudo apt install build-essential cmake libsdl2-dev python3-pip
# macOS:   brew install cmake sdl2
# Windows: use WSL2 (Ubuntu) para o simulador; o PlatformIO funciona nativamente.

pip install platformio            # firmware (baixa plataforma/toolchain do GitHub na 1ª compilação)
```

## Abrir o simulador na sua máquina (início rápido)

**Linux, macOS ou Windows com WSL2** — um comando (instala dependências, compila e abre a janela):

```bash
git clone https://github.com/jackthur7/RevDash.git && cd RevDash
tools/run_sim.sh                  # opções: --zoom 2  --scenario sweep  --boot-ms 6000
```

* A 1ª compilação baixa o LVGL e leva alguns minutos; as seguintes abrem na hora.
* **Windows:** instale o WSL2 (`wsl --install` num PowerShell como administrador, reinicie, abra o Ubuntu) e rode os comandos acima dentro dele. No Windows 11 (WSLg) a janela aparece normalmente; no Windows 10 é preciso um servidor X (ex.: VcXsrv).
* **macOS:** precisa do [Homebrew](https://brew.sh); o script faz `brew install cmake sdl2`.
* Verificado: o script em Linux (clone limpo). macOS e WSL2 **não foram testados**.

## Simular (sem a placa)

```bash
cmake -S . -B build
cmake --build build -j
./build/sim/revdash_sim                      # janela 3×; --zoom 2, --scenario idle, --boot-ms 6000
./build/sim/revdash_sim --list               # cenários e teclas
```

Na janela, o **mouse é o toque**. Teclas escolhem o cenário reproduzível (religa o conjunto simulado):

| Tecla | Cenário | O que exercita |
|---|---|---|
| `1` | `drive` | ciclo de uso: marcha lenta → aceleração → retorno (padrão) |
| `2` | `idle` | marcha lenta estável |
| `3` | `sweep` | RPM sobe e desce (animação avança e retorna) |
| `4` | `osc-shift` | oscilação ±150 rpm no limite do shift light (histerese) |
| `5` | `osc-frames` | oscilação ±80 rpm em cada fronteira de quadro (histerese) |
| `6` | `rpm-zero` | RPM válido = 0 (motor desligado, ECU respondendo) |
| `7` | `ecu-dropout` | ECU responde NO DATA por 9 s: dado antigo, estado neutro |
| `8` | `adapter-stall` | adaptador mudo: timeouts, enlace derrubado, reconexão |
| `9` | `adapter-no-ecu` | adaptador conectado, ECU sem resposta |
| `0` | `reconnect` | Bluetooth cai por 8 s e volta |
| `-` | `unsupported` | MAP/IAT/relação comandada não suportados |
| `=` | `all-params` | ECU suporta lambda wideband e sonda estreita |
| `p` / `q` | captura PNG / sair | |

Apresentação inicial: ela termina por tempo (`--boot-ms`, padrão 2500) ou com um clique. As configurações (limite, brilho) podem persistir entre execuções com `--settings arquivo.txt`.

> **O simulador não testa** Bluetooth, o touch resistivo físico, o ELM327 nem a ECU reais. Ele roda a mesma UI (`lib/civic_ui`) e a mesma lógica de aquisição (`lib/civic_core`), alimentadas por um emulador **em nível de texto** do ELM327 (`SimAdapter`) com valores plausíveis. Os tempos de resposta simulados (30–60 ms) são parâmetros do modelo, **não medidas**.

## Ver como está (ao vivo)

* **No seu computador (recomendado):** instale as dependências (seção Instalação) e rode `./build/sim/revdash_sim`. A janela mostra a interface real; o mouse é o toque; as teclas `1`–`=` trocam o cenário. Qualquer mudança em `theme.h`, `page_*.cpp` ou nas artes aparece ao recompilar (`cmake --build build -j`).
* **Na placa:** `pio run -e demo -t upload` (sem carro) e `pio device monitor` para o console.
* **Sem instalar nada:** `docs/screens/` tem capturas do simulador e `revdash_sim --record DIR` + `python tools/make_gif.py DIR saida.gif` gera um GIF de um roteiro de uso.
* Uma janela em tempo real **não é possível** dentro da sessão em nuvem onde o projeto foi desenvolvido (sem tela acessível a você).

## Por que este simulador (e não outro)

* **LVGL + SDL2 (escolhido, verificado):** o LVGL 9.2.2 traz o driver `lv_sdl` (janela + mouse). Foi compilado e executado aqui (inclusive sob Xvfb, com clique do mouse pulando a apresentação). Executa a interface **real** com o mesmo `lv_conf.h` do firmware. Também há a plataforma *headless* com tempo virtual (testes e capturas reproduzíveis).
* **Wokwi:** **não avaliado** — os sites de documentação (wokwi.com / docs.wokwi.com e a página do simulador LVGL) não estavam acessíveis no ambiente em que o projeto foi desenvolvido, então não foi possível verificar o suporte atual a ESP32-2432S028R, XPT2046 ou Bluetooth. Só vale usá-lo se trouxer uma validação adicional concreta; não afirmamos que simule Bluetooth, touch físico ou ELM327.

## Testes

```bash
ctest --test-dir build --output-on-failure      # roda os dois executáveis abaixo
./build/test/civic_tests                         # lógica (codec, catálogo, layout/validação, armazenamento, API, sessão, shift light…)
./build/sim/civic_ui_tests                       # interface real em framebuffer com tempo virtual (layouts, persistência, mídia…)

# editor web de ponta a ponta (Chromium + Playwright contra o simulador; manual, não roda no CI):
npm i playwright && npx playwright install chromium
xvfb-run -a bash -c './build/sim/revdash_sim --editor --scenario all-params --data /tmp/rd --zoom 1 & sleep 3; node tools/e2e_editor.js; kill %1'
```

* **Lógica (`test/`)**: parser/codec do ELM327 (respostas válidas, incompletas e inválidas, NO DATA, UNABLE TO CONNECT, AT RV), decodificação dos PIDs, qualidade da leitura (zero válido × sem dado × não suportado × antigo, estouro do `millis`), escalonador (prioridade do RPM, períodos, recuo), política de reconexão, sessão completa contra o emulador (todos os cenários, uma consulta pendente por vez, frequência e latência medidas), shift light, seletor de quadros, apresentação, persistência.
* **Personalização (`test/test_layout.cpp`, `test_store_api.cpp`, `sim/ui_tests/test_layouts.cpp`, `tools/e2e_editor.js`)**: JSON inválido/tipos/faixas, versão futura, posição fora da tela, itens desconhecidos, caminhos inseguros, limites da placa, contraste, animação; gravação atômica com falha de escrita/renomeação/espaço, backup e restauração do padrão, perfis; API (sem rota de comandos ao carro); envio de imagens em pedaços (retomada, falta de espaço, arquivo inválido); layouts reais no LVGL, sensores ausentes/dado antigo, shift light após reorganizar páginas, consultas sob demanda, persistência após reinício, imagem do usuário renderizada, pausa/retomada do OBD ao personalizar; E2E do editor (adicionar instrumento, buscar dado, arrastar, salvar, prévia sem gravar, cancelar, imagem, animação por imagens e por vídeo, exportar/importar, restaurar, sair).
* **Interface (`sim/ui_tests/`)**: apresentação padrão com 2 imagens e sem texto; apresentação do tema com texto, imagem e animação em sequência (troca de quadro no tempo), toque que pula é consumido; rotação de imagem de arquivo e de instrumento de dados (pixels conferidos); encerra por tempo/toque; toque consumido (não aciona o botão de baixo); não repete em reconexões; valores do painel; dado antigo não aparece como atual; "SIMULAÇÃO" nas páginas funcionais; aviso de troca sobre a página animada sem capturar toque; histerese do shift light e dos quadros; estado neutro; persistência só quando muda.

Não há teste da biblioteca ELMduino (usada como está). O parser próprio (`lib/civic_core/src/obd_codec.cpp`) é totalmente testado.

## Compilar, gravar e monitorar a placa

```bash
pio run -e real            # firmware REAL     (também: demo, hwtest)
pio run -e real -t upload  # grava (detecta a porta; ou --upload-port /dev/ttyUSB0 | COM5)
pio device list            # descobrir a porta serial
pio device monitor -b 115200
```

Comandos no monitor serial (digite e Enter): `status` (link, leituras com idade, latências, heap livre/mínimo, pilha da tarefa OBD), `reconnect`, `scan` (REAL: lista dispositivos Bluetooth Classic com nome/MAC), `scenario <nome>` (DEMO).

**Variantes da placa** (confirme a sua — veja [`docs/PLACA_CHEGOU.md`](docs/PLACA_CHEGOU.md)):

| Ambientes | Placa | Controlador do display |
|---|---|---|
| `real`, `demo`, `hwtest` | `esp32-2432S028R` (1 USB micro) | ILI9341 |
| `real-v2`, `demo-v2`, `hwtest-v2` | `esp32-2432S028Rv2` (USB-C, init diferente) | ILI9341 |
| `real-v3`, `demo-v3`, `hwtest-v3` | `esp32-2432S028Rv3` (USB-C + micro USB, "7789") | ST7789 |

Em todas: touch **XPT2046** (SPI), ESP32-WROOM-32 com 4 MB de flash, **sem PSRAM** (não é usada). Pinagem (das definições da placa em `boards/`): display SCLK 14, MOSI 13, MISO 12, DC 2, CS 15, backlight 21 (PWM); touch CLK 25, MOSI 32, MISO 39, CS 33, IRQ 36. O painel nativo é 240×320 (retrato); o firmware gira 90° para 320×240 (`CIVIC_ROTATION` em `include/civic_config.h`; use `LV_DISPLAY_ROTATION_270` se a imagem ficar de cabeça para baixo).

### Configurar o adaptador ELM327

O MAC, nome, PIN e subtipo Bluetooth do seu adaptador **ainda não foram identificados**.

1. `pio run -e real -t upload` e abra o monitor; digite `scan` (adaptador ligado na porta OBD, ignição ligada).
2. `cp include/secrets.example.h include/secrets.h` e preencha `CIVIC_ELM_MAC` (preferível) ou `CIVIC_ELM_NAME`, e `CIVIC_ELM_PIN` (clones usam `1234` ou `0000`). `include/secrets.h` **não é versionado**.
3. Regrave. O painel conecta sozinho e reconecta com intervalo (4 s → 8 s → 15 s).

O firmware usa **Bluetooth Classic SPP** (`BluetoothSerial`, PIN legado via `setPin`, sem SSP). Adaptadores **BLE-only** não são suportados nesta versão.

## Substituir as artes

> **Sem recompilar:** use o editor web (Personalizar → Inicialização / Animação RPM). O que segue é só para trocar as artes **embutidas** (padrão de fábrica).

As artes embutidas vêm de PNGs em `assets/` convertidos para imagens LVGL **na flash** (nenhum quadro é descomprimido na RAM; só o quadro atual é referenciado):

```bash
pip install Pillow pypng lz4
python tools/make_placeholders.py   # (opcional) regenera os PLACEHOLDERS provisórios
python tools/build_assets.py        # PNG -> lib/civic_assets/src/images/*.c  (use após trocar os PNGs)
```

| Arquivo | Formato |
|---|---|
| `assets/boot/honda.png`, `assets/boot/gengar.png` | PNG com transparência, ≤ ~150 px de largura cada (ficam lado a lado em 320×240) |
| `assets/rpm_frames/frame_00.png … frame_NN.png` | PNG opaco **150×170** com fundo `#0B0E14`, em ordem crescente de rotação (RGB565: 51 kB cada) |

**Honda e Gengar atuais são placeholders** (um "H" geométrico e uma silhueta roxa genérica): coloque as artes finais. Os quadros atuais são figuras-palito demonstrativas com o número do quadro desenhado. As **faixas de RPM** ficam em `lib/civic_ui/include/civic_ui/anim_config.h` (`kAnimBounds`: N quadros → N−1 fronteiras, crescentes; `kAnimHysteresisRpm`). Os testes verificam essa coerência. Para fontes: `tools/build_fonts.sh` (Montserrat, SIL OFL, Latin-1 completo — acentos do português).

## Arquitetura

```
lib/civic_core/    lógica pura C++17 (sem Arduino/LVGL): reading, params, obd_codec, poll_scheduler,
                   obd_session (máquina de estados), sim_adapter (ELM327+veículo simulados), shift_light,
                   frame_selector, boot_sequence, settings, vehicle_store, catalog, layout (JSON), layout_store, file_store, media, api -> testada no PC
lib/civic_ui/      renderizador de páginas por layout (valor, barra, mostrador, texto, imagem, estado, botão, animação RPM), páginas internas, aviso de troca -> firmware E simulador
lib/civic_web/     editor web embutido (web/editor.html comprimido; tools/build_web.py)
lib/civic_assets/  fontes e imagens geradas (flash)
lib/esp32_smartdisplay/  driver do display/touch/backlight (vendorizado, com patches — veja VENDORED.md)
src/               só o que é de hardware: main, ElmduinoAdapter (BluetoothSerial + ELMduino), NVS, HWTEST
sim/               simulador SDL, plataforma headless (tempo virtual) e testes de UI
```

* **Aquisição independente da tela:** no firmware a `ObdSession` roda em uma tarefa FreeRTOS própria (núcleo 0, junto da pilha Bluetooth); o LVGL roda no `loop()` (núcleo 1). O estado compartilhado é um `VehicleStore` (mutex) lido por cópia. Desenhar a animação não atrasa as consultas.
* **Consultas:** uma pendente por vez; RPM nunca fica atrás de mais de uma consulta lenta; os demais por período (água 2 s, MAP/velocidade 0,6 s, tensão da ECU 2 s, AT RV 3 s…), com recuo após falhas; timeout por consulta; 3 timeouts seguidos derrubam o enlace e reconectam. PIDs suportados vêm de `01 00/20/40`; só estes são consultados.
* **Estados:** `Desconectado` → `Conectando` → `Adaptador sem ECU` (AT OK, ECU não responde) → `ECU comunicando`. Sem comunicação, valores viram "dado antigo" (diagnóstico mostra o último valor em âmbar com a idade; painel mostra `--`). Zero válido (RPM 0) é diferente de sem dado.
* **Tensão:** `01 42` (informada pela ECU) e `AT RV` (medida pelo adaptador) são leituras **separadas**; o painel prefere a da ECU e mostra a origem no título; não se presume precisão sem comparar com multímetro.
* **Lambda:** PID `01 24` = lambda **medida** (wideband, bytes A-B) e tensão da sonda (C-D); `01 44` = relação **comandada** (não é medida); `01 14` = tensão da sonda **estreita** B1S1. São linhas distintas no diagnóstico; nenhuma é convertida em AFR (flex: não se assume gasolina pura). Se não houver suporte, aparece `N/SUP.` e o painel segue normalmente. Lambda **ainda não foi demonstrada** neste carro.
* **Segurança do escopo:** só consultas do modo 01 e comandos AT de configuração (`ATZ ATE0 ATL0 ATS0 ATH0 ATAT1 ATSP0 ATRV`). Sem apagar falhas, remapear ou acionar componentes. Sem Spotify, GPS, marcha estimada, datalogger, OTA ou nuvem.
* **Configurações:** NVS, gravadas **somente quando mudam** (e 1,5 s após o último toque).

### Bibliotecas avaliadas

* **esp32-smartdisplay 2.1.1** (LVGL 9.2.2 + drivers CYD): **usada, vendorizada** em `lib/esp32_smartdisplay` porque (a) pede `lvgl/lvgl` ao registro do PlatformIO e (b) não compila no ESP-IDF 5.5 sem 4 ajustes pequenos (documentados em `VENDORED.md`). **A integração com o IDF 5.5 não foi validada em hardware.**
* **platformio-espressif32-sunton**: só as 3 definições de placa da 2432S028R, no commit fixado pela biblioteca (`boards/`).
* **ELMduino 3.4.1**: usada **só para o transporte** (`sendCommand`/`get_response` não bloqueantes e remontagem de respostas multilinha). `begin()/initializeELM()` não são usados (bloqueiam até 30 s com `delay()`), e o retorno de `batteryVoltage()` é 0,0 em caso de falha (confunde zero com indisponível); a sequência de init, o parser e a decodificação dos PIDs são próprios e testados.
* **Plataforma:** pioarduino 55.03.312 (Arduino-ESP32 3.3.12, IDF 5.5) por commit — todos os pacotes vêm de releases do GitHub (a plataforma oficial 6.x/Arduino 2.0 exige o registro do PlatformIO para o toolchain). `BluetoothSerial` emite um aviso de *deprecated* (sairá do padrão no Arduino 4.0).
* **Versões fixadas:** LVGL `v9.2.2`, ELMduino `3.4.1`, doctest `v2.4.12`, `lv_font_conv@1.5.3`, `LVGLImage.py` v9.2.2.

## Tamanho do firmware e memória (do **build**, não de medição em execução)

| Env | Flash usada | App partition (0x2E0000 = 3 014 656 B) | RAM estática (`.data`+`.bss`) | IRAM |
|---|---|---|---|---|
| `real` | 2 622 207 B | 87 % | 67 436 B (20,6 % dos 327 680 B reportados) | 123 059 / 131 072 B (**93,9 %**, folga 8 kB) |
| `demo` | 1 906 775 B | 63 % | 51 448 B | 87 647 B (66,9 %) |
| `real-v2` / `real-v3` | 2 623 175 B / 2 621 423 B | 87 % | — | — |
| `hwtest` | 623 263 B | 21 % | — | — |

`partitions.csv`: app 0x2E0000 (sem OTA nesta versão), **LittleFS 1 MiB** (temas, perfis e imagens do usuário), NVS, coredump. O `real` cresceu ~750 kB em relação à v0.1 (Wi-Fi + servidor web + ArduinoJson + LittleFS + renderizador de layouts); a **IRAM do `real` está quase cheia** (8 kB) — qualquer recurso novo que use IRAM pode estourar o link. Heap livre/mínimo em execução com Bluetooth ou Wi-Fi ativos, fragmentação e pilha das tarefas **não foram medidos** (comando `status` mostra isso na placa). Os números acima são do **build**, não de medições em execução.

## Latência ELM327 ↔ ESP32

O firmware mede e mostra no diagnóstico e no comando `status`:

* **Latência do adaptador** = ida e volta do `AT RV` (ESP32 → Bluetooth → ELM327 → ESP32, **sem ECU**): isola o enlace.
* **Latência da ECU** = ida e volta de uma consulta de PID (enlace + CAN + ECU). A diferença entre as duas é o custo da ECU/CAN.
* **Frequência efetiva** por leitura (Hz, média móvel do intervalo entre amostras recebidas) e consultas/s totais — não confundir com a taxa de desenho da tela.

Método: rodar `real` conectado ao carro, esperar 60 s e anotar `status`. **Valores reais: a medir** (o simulador usa 30–60 ms como parâmetro do modelo; não é medição).

## Iniciar junto com a chave

O painel liga quando recebe 5 V. Se o carregador automotivo é alimentado **pós-chave/acessório**, ele liga junto com a chave; se for permanente, o painel liga ao ser conectado e fica ligado. **Quedas de tensão durante a partida (motor de arranque) podem reiniciar a placa**: a apresentação reaparece e a conexão recomeça. Isso depende do carregador e do ponto de alimentação e **precisa ser verificado no carro**.

## Licenças

Código do projeto: sem licença definida (defina antes de publicar). Terceiros: LVGL e esp32-smartdisplay (MIT), ELMduino (MIT), Montserrat (SIL OFL), doctest (MIT), arduino-esp32/pioarduino (LGPL/Apache).
