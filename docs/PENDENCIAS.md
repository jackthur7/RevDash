# Pendências físicas (o que só a placa, o adaptador e o carro podem confirmar)

Tudo abaixo está **não verificado**. O que foi verificado fica no README (testes automatizados e simulador **no computador**).

## Display e toque
- [ ] **Variante da placa** (ILI9341 v1, ILI9341 v2 com init próprio, ST7789 v3): só o teste de cores confirma.
- [ ] Orientação horizontal: 90° vs 270° (`CIVIC_ROTATION`), espelhamento do display e do toque.
- [ ] Precisão do toque resistivo (XPT2046) e necessidade de calibração; limiar de pressão (`XPT2046_Z_THRESHOLD=600` nas definições de placa); toques fantasmas com a tela suja/vibração do carro; toque com luvas/unha.
- [ ] Rolagem/arraste não é usada de propósito (botões grandes). Tamanho dos botões com o dedo em movimento no carro.
- [ ] **Integração `esp32-smartdisplay` 2.1.1 × ESP-IDF 5.5:** compila com 4 ajustes (ver `lib/esp32_smartdisplay/VENDORED.md`), mas **não foi executada**. Se o display não inicializar, essa é a primeira suspeita (alternativa: plataforma com IDF 5.3/5.4 e a biblioteca sem ajustes).

## Brilho
- [ ] PWM do backlight a 400 Hz/8 bits: ausência de flicker, nível mínimo (10 %) legível, brilho sob sol, consumo e temperatura.
- [ ] Sensor de luz (LDR no GPIO 34) **não é usado** nesta versão.

## Bluetooth e ELM327
- [ ] Subtipo do adaptador: **Classic SPP** (suportado) ou BLE (não suportado). Nome, MAC e PIN **ainda não identificados**.
- [ ] `SerialBT.connect()` como mestre: tempo de conexão, comportamento quando o adaptador some, reconexão automática e a recuperação (reinício da pilha após 4 falhas) — **nenhum desses foi exercitado em hardware**.
- [ ] Sequência de init (`ATZ ATE0 ATL0 ATS0 ATH0 ATAT1 ATSP0`) no seu clone; consultas com contador de respostas (`010C1`): se o clone responder erro, defina `CIVIC_ELM_RESPONSE_COUNT 0`.
- [ ] Tempo da busca automática de protocolo (timeout de 20 s na primeira consulta) e qual protocolo o Civic usa (esperado: CAN 11 bits/500 kbit/s, **não confirmado**).
- [ ] Coexistência/alcance Bluetooth dentro do carro.

## Leituras da ECU
- [ ] **Quais PIDs o Civic 2019 realmente suporta** (o bitmap `01 00/20/40` decide; o painel já trata `N/SUP.`). Na exportação do Car Scanner só apareceram temperatura, MAP e correções com a ignição ligada; o adaptador já funcionou com o motor ligado.
- [ ] **Lambda medida (PID 01 24) nunca foi demonstrada** neste carro; relação comandada (01 44) e sondas (01 14) idem.
- [ ] Precisão e unidades de cada PID, e plausibilidade (RPM > 12000 é descartado como ruído).
- [ ] Tensão: comparar `01 42` (ECU) e `AT RV` (adaptador) com multímetro; **não se presume precisão**.
- [ ] Frequência efetiva (Hz por leitura) e latências (adaptador e ECU) **reais** — hoje só o modelo do simulador (30–60 ms) existe.

## Memória, estabilidade e partida
- [ ] Heap livre/mínimo com Bluetooth + LVGL ativos (comando `status`), fragmentação ao longo de horas, pilha da tarefa OBD (8 kB) e IRAM em 91 % no `real`.
- [ ] Teste de longa duração (≥ 1 h): watchdog, vazamentos, reconexões repetidas.
- [ ] **Comportamento durante a partida:** queda de tensão no carregador/porta USB reinicia a placa? A apresentação reaparece (esperado). "Iniciar com a chave" depende de a alimentação ser pós-chave.
- [ ] Tempo entre energizar e a apresentação aparecer; tempo até o painel responder ao toque.

## Conteúdo
- [ ] Artes finais da apresentação (Honda e Gengar **são placeholders**) e da animação (os quadros são figuras-palito demonstrativas); faixas de RPM dos quadros e limite de troca **demonstrativos** (5000 rpm, não validado para o Civic).
- [ ] Escala da barra de RPM (8000 rpm) é apenas visual.
- [ ] Texto/legibilidade ao sol e à noite; contraste das cores.

## Personalização (editor web) — só a placa confirma
- [ ] **Wi-Fi AP real** do ESP32-2432S028R: alcance dentro do carro, celulares que recusam redes sem internet, senha digitada na tela de 320×240.
- [ ] **Memória com Wi-Fi + Bluetooth**: os limiares (≥ 70 kB livres, bloco ≥ 40 kB) e o "custo" de 60 pontos por página são estimativas; medir com `status`.
- [ ] **Coexistência Bluetooth/Wi-Fi**: a política padrão pausa o OBD; "Manter OBD ativo" (experimental) pode piorar latência/estabilidade — medir antes de confiar.
- [ ] **LittleFS**: tempo de gravação, desgaste, comportamento sem energia no meio de "Salvar" (a gravação é atômica no nível dos arquivos; o teste de queda de energia não foi feito).
- [ ] Leitura de imagens `.bin` do LittleFS sem copiar para a RAM: verificada no simulador (RGB565); confirmar no ESP32 e o caso RGB565+alfa.
- [ ] **Animação GIF/vídeo e rotação na placa:** a animação em sequência (até 24 quadros × 96 kB lidos da flash a ≤ 15 q/s) e o giro de instrumentos (camada temporária; imagem de arquivo girada é lida inteira para a RAM, ≤ 64 kB) foram validados **no simulador**; fluidez, uso de heap e efeito na latência OBD **não foram medidos na placa**. Calibrar `kMaxRotArea`, `kMaxRotImgArea`, `kMaxSeqFps` e `kMaxSplashCost`.
- [ ] Importação de mídia: GIF e WebP animado funcionam em qualquer navegador (decodificadores próprios); APNG exige `ImageDecoder` (Chrome/Edge/Safari recentes); MP4/MOV dependem do codec do navegador (HEVC/H.265 e ProRes frequentemente não abrem). Testado só no Chromium (Playwright) — **Safari e Firefox reais não foram testados**; se falhar, o editor mostra o motivo e a alternativa (`ffmpeg` / `tools/video2frames.py`).
- [ ] Desempenho do desenho de imagens do usuário e da animação por arquivos (SPI + leitura da flash) — fluidez e impacto na latência OBD.
- [ ] Compatibilidade do editor em navegadores de celular (testado só em Chromium desktop com Playwright; importação de vídeo depende do codec do navegador).
- [ ] Prévia web × LVGL: diferenças conferidas apenas no simulador (docs/screens/comparacao_previa_lvgl.png).
