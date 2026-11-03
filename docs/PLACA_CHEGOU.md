# Guia curto: a placa chegou

Faça nesta ordem. Cada etapa tem um critério de sucesso; **se falhar, pare e anote** (isso vira dado para ajustar o projeto).

## 0. Preparar o computador (uma vez)
```bash
pip install platformio
git clone <seu repositório>   # ou use a pasta do projeto
cd civic-dashboard
```
Linux: adicione seu usuário ao grupo `dialout` (`sudo usermod -aG dialout $USER`, relogar). Windows/macOS: a placa costuma usar o conversor USB-serial **CH340** (às vezes CP2102); instale o driver se a porta não aparecer.

## 1. Conexão USB e identificação da porta
Conecte a placa por USB (use um cabo **de dados**, não só de carga). Depois:
```bash
pio device list
```
Procure `/dev/ttyUSB0` (Linux), `/dev/cu.usbserial-*` (macOS) ou `COMx` (Windows). Se não aparecer: outro cabo/porta, driver.

## 2. Descobrir a variante da placa
A ESP32-2432S028R existe em 3 variantes (veja a tabela no README): `real` (1 USB micro, ILI9341), `-v2` (USB-C, ILI9341 com init diferente), `-v3` (USB-C + micro USB, ST7789, caixa marcada "7789"). A pista final é o **teste de display** abaixo: se as cores saírem trocadas/invertidas, o espelhamento estiver errado ou a tela ficar branca, troque de variante e regrave.

## 3. Gravar o teste de hardware (cores, toque, calibração)
```bash
pio run -e hwtest -t upload --upload-port <PORTA>      # variantes: hwtest-v2, hwtest-v3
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
