# Guia curto: a placa chegou

Faça nesta ordem. Cada etapa tem um critério de sucesso; **se falhar, pare e anote** (isso vira dado para ajustar o projeto).

## 0. Preparar o computador (uma vez)

### macOS (passo a passo)
1. **Ferramentas de linha de comando da Apple** (trazem o `git`, necessário porque o PlatformIO baixa pacotes direto do GitHub):
   ```bash
   xcode-select --install
   ```
2. **Instalar o PlatformIO.** Qualquer um dos caminhos abaixo serve; o importante é o comando `pio` funcionar. Teste com `pio --version`.
   * Se você já instalou pelo `npm` e o `pio --version` responde, **está ok, siga para o passo 3** (não precisa reinstalar).
   * Alternativa recomendada, com o Homebrew ([brew.sh](https://brew.sh)): `brew install platformio`
   * Se `pio` der "command not found" depois de instalar: feche e abra o Terminal; se ainda assim não achar, use o caminho completo (`~/.platformio/penv/bin/pio`) ou adicione ao PATH: `echo 'export PATH="$HOME/.platformio/penv/bin:$PATH"' >> ~/.zshrc && source ~/.zshrc`
3. **Baixar o projeto:**
   ```bash
   git clone https://github.com/jackthur7/RevDash.git
   cd RevDash
   ```
   (o repositório é privado: o `git clone` pede login do GitHub — use um *Personal Access Token* no lugar da senha, ou `gh auth login` se tiver o GitHub CLI. Se a pasta `RevDash` já existir, só entre nela com `cd RevDash` e rode `git pull`.)
4. **Testar a compilação, ainda sem a placa** (a primeira vez baixa ~1 GB de ferramentas do ESP32 e leva **10 a 20 minutos**; é normal parecer parado):
   ```bash
   pio run -e hwtest
   ```
   Termina com `SUCCESS`. Se travar ou der erro, veja "Problemas comuns no macOS" abaixo.

### Windows (PowerShell, passo a passo)
1. Instale o **Git** ([git-scm.com](https://git-scm.com/download/win)) e o **Python 3.11 ou 3.12** ([python.org](https://www.python.org/downloads/), marque **"Add python.exe to PATH"** no instalador). Feche e abra o PowerShell.
2. Instale o PlatformIO e baixe o projeto:
   ```powershell
   python -m pip install -U platformio
   git clone https://github.com/jackthur7/RevDash.git
   cd RevDash
   pio --version
   ```
   Se `pio` não for reconhecido: `python -m platformio --version` (e use `python -m platformio` no lugar de `pio` nos comandos).
3. **Driver da porta USB.** Abra o *Gerenciador de Dispositivos* → *Portas (COM e LPT)* com a placa ligada. Deve aparecer algo como `USB-SERIAL CH340 (COM5)`. Se aparecer como dispositivo desconhecido, instale o driver **CH340** (WCH) ou **CP210x** (Silicon Labs) e reconecte. Anote o número da `COM`.
4. Compile e grave o teste de hardware (primeira vez: 10–20 min de download):
   ```powershell
   pio run -e hwtest -t upload --upload-port COM5
   ```
   (troque `COM5` pela sua porta). Se ficar em `Connecting...`, segure **BOOT**, toque em **RST** e solte o BOOT quando começar a gravar.
5. Siga a partir do passo 3 abaixo (tela de cores/toque). O Windows precisa de um **cabo de dados**; o Gerenciador de Dispositivos é o jeito mais rápido de saber se a placa foi detectada.

**Erros comuns no Windows:** `FileNotFoundError ... pkg-installing` (caminho longo demais) → use pastas curtas: `setx PLATFORMIO_CORE_DIR C:\pio` (reabra o PowerShell) e clone o projeto em `C:\RevDash`; `git config --global core.longpaths true` ajuda.

### Linux
```bash
pip install platformio
git clone https://github.com/jackthur7/RevDash.git && cd RevDash
```
Adicione seu usuário ao grupo `dialout` (`sudo usermod -aG dialout $USER`, relogar).

### Problemas comuns no macOS
| Sintoma | O que fazer |
|---|---|
| `pio: command not found` | Reabra o Terminal; senão adicione `~/.platformio/penv/bin` ao PATH (passo 2). |
| `SSL: CERTIFICATE_VERIFY_FAILED` ao baixar pacotes | Python do python.org sem certificados: rode `/Applications/Python\ 3.*/Install\ Certificates.command`. Com Homebrew: `brew reinstall python` e depois `pip3 install -U certifi`. |
| `git: command not found` / erro ao clonar dependência | Faça o passo 1 (`xcode-select --install`). |
| `Error: Could not find the package ... platform-espressif32` ou falha ao baixar o *platform* | Precisa de internet livre até `github.com` (VPN/proxy corporativo bloqueia). Tente de novo: `pio run -e hwtest`. Para recomeçar limpo: `rm -rf ~/.platformio/platforms ~/.platformio/packages` e rode de novo. |
| Falha com `tool-scons` ou `Package ... not found in registry` | Atualize o núcleo: `pio upgrade` (ou `brew upgrade platformio`) e rode de novo. Se persistir, copie o final da mensagem de erro e me mande. |
| Chip Apple Silicon (M1/M2/M3) avisando sobre Rosetta | Não é necessário; as ferramentas têm versão `arm64`. Se algum binário reclamar: `softwareupdate --install-rosetta --agree-to-license`. |
| Porta USB não aparece (passo 1 abaixo) | Troque o cabo (precisa ser de **dados**); macOS recentes já reconhecem os conversores CP210x/CH340 — se não aparecer em `ls /dev/cu.*`, instale o driver CH34x (fabricante WCH) ou CP210x (Silicon Labs) e **reinicie**. |
| Erro de permissão ao gravar | Feche outros programas que usem a porta (Arduino IDE, monitor serial aberto). |

## 1. Conexão USB e identificação da porta
Conecte a placa por USB (use um cabo **de dados**, não só de carga). Depois:
```bash
pio device list
```
Procure `/dev/ttyUSB0` (Linux), `/dev/cu.usbserial-*` ou `/dev/cu.wchusbserial*` (macOS; também dá para ver com `ls /dev/cu.*`) ou `COMx` (Windows). Se não aparecer: outro cabo/porta, driver.

## 2. Descobrir a variante da placa
A ESP32-2432S028R existe em 3 variantes (veja a tabela no README): `real` (1 USB micro, ILI9341), `-v2` (USB-C, ILI9341 com init diferente), `-v3` (USB-C + micro USB, ST7789, caixa marcada "7789"). A pista final é o **teste de display** abaixo: se as cores saírem trocadas/invertidas, o espelhamento estiver errado ou a tela ficar branca, troque de variante e regrave.

## 3. Gravar o teste de hardware (cores, toque, calibração)
```bash
pio run -e hwtest -t upload --upload-port <PORTA>      # macOS ex.: --upload-port /dev/cu.usbserial-1410 ; variantes: hwtest-v2, hwtest-v3
pio device monitor -b 115200
```
Se a gravação ficar em `Connecting...`: segure o botão **BOOT** da placa, aperte **RST**/reconecte o USB e solte o BOOT quando começar a gravar.

* **Aba "Cores"**: devem aparecer, da esquerda para a direita, **vermelho, verde, azul, branco, preto**, um degradê cinza e um quadrado **amarelo no canto superior esquerdo**. ✅ Se as cores estiverem invertidas/trocadas ou o quadrado estiver em outro canto, a variante (ou o espelhamento) está errada → tente outra variante.
* **Aba "Toque"**: encoste a ponta do dedo/unha: uma mira segue o toque e mostra `x=… y=…` (retrato, 240×320). Encoste nos quatro cantos: os valores devem ser ≈ (0,0), (240,0), (0,270), (240,270) e a mira deve ficar sob o dedo. ✅ Erro até ~8 px é aceitável.
* **Aba "Calibrar"** (se a mira estiver deslocada/espelhada): toque nos 3 alvos vermelhos, na ordem. A calibração é calculada, impressa no monitor serial e **gravada na NVS**; depois confira na aba "Toque". Os firmwares REAL/DEMO aplicam a calibração salva automaticamente.

## 4. Gravar o DEMO (sem carro)
```bash
pio run -e demo -t upload --upload-port <PORTA>
```
Deve aparecer **só Honda + Gengar (placeholders)** por 2,5 s (um toque pula) e depois o painel com a indicação **SIMULAÇÃO**. Confira: toque nos botões (Diag./Anim./Ajustes), brilho, limite de troca, rotação da tela na horizontal. Se a tela estiver de cabeça para baixo: `CIVIC_ROTATION` = `LV_DISPLAY_ROTATION_270` em `include/civic_config.h`. No monitor serial: `status` (memória livre), `scenario sweep`, `scenario ecu-dropout`…

## 5. Parear/identificar o ELM327 (REAL)
1. Ligue o adaptador na porta OBD do carro (ignição ligada) — ou em qualquer 12 V que o alimente.
2. `pio run -e real -t upload --upload-port <PORTA>` e abra o monitor serial.
3. Digite `scan`: o firmware procura por 10 s dispositivos **Bluetooth Classic** e imprime `nome=… mac=…`. Se o ELM327 não aparecer, ele pode ser **BLE-only** (não suportado) ou já estar conectado ao celular (desligue o Bluetooth do celular).
4. `cp include/secrets.example.h include/secrets.h` e preencha MAC/nome/PIN (`1234` ou `0000`; o PIN legado é enviado automaticamente). **Não versionar** `secrets.h` (já está no `.gitignore`).
5. Regrave. Esperado: `[bt] conectado ao adaptador` no monitor, estado **"Adaptador sem ECU"** (laranja) e depois **"ECU comunicando"** (verde) com ignição ligada. `status` mostra as latências e quais PIDs a ECU declarou suportar.
6. Pare e anote: tempo até "ECU comunicando", PIDs não suportados (`N/SUP.`), erros/timeouts, latências, se a reconexão automática funciona (desligue e ligue o adaptador).

## 6. No carro
Alimente por carregador USB 5 V. Compare a tensão do painel com um multímetro (a da ECU e a do adaptador). Observe o comportamento durante a partida (reinício da placa?). Defina o **seu** limite de troca em Ajustes (o valor inicial é demonstrativo).
