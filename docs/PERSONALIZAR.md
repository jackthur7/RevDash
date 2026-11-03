# Personalizar o RevDash (editor web)

O RevDash monta cada página a partir de um **tema** (JSON versionado). O editor roda no navegador do celular ou do computador;
o ESP32 só recebe o tema e as imagens já preparadas. Nada de C++ ou recompilação para mudanças visuais.

## Abrir o editor e fazer a primeira personalização

**Na placa**
1. No painel: **Ajustes → Personalizar**. A tela mostra o nome da rede Wi-Fi (`RevDash-XXXX`), a **senha** (aleatória, nova a cada abertura, nunca gravada) e o endereço.
2. No celular/PC: conecte à rede `RevDash-XXXX` (sem internet, é normal) e abra **http://192.168.4.1**.
3. Durante a edição a aquisição OBD fica **pausada** (a tela avisa) e volta sozinha ao sair. O interruptor "Manter OBD ativo" é experimental (veja *Wi-Fi e Bluetooth*).
4. **Sair da personalização** (na tela ou no editor) desliga o servidor e o Wi-Fi.

**No simulador (sem placa)**
```bash
tools/run_sim.sh --editor          # abre a janela e o editor em http://127.0.0.1:8765
# ou, pela própria tela do simulador: Ajustes -> Personalizar
```

**Primeira mudança (2 minutos)**
1. Aba **Páginas** → botão **+ Valor**: aparece um instrumento na prévia.
2. No painel direito clique em **Dado**, digite `óleo` e escolha *Temp. do óleo* (a lista mostra se o item está *Disponível*, *Não verificado* ou *Não suportado*).
3. Digite o **Rótulo**, escolha o **Tamanho do texto** e a **Unidade** (°C/°F), arraste o instrumento na prévia e redimensione pelas alças.
4. **Pré-visualizar no RevDash** mostra na tela real sem gravar; **Salvar e aplicar** grava e aplica; **Cancelar alterações** descarta.
5. Errou? **Restaurar padrão** volta ao tema embutido (não depende de nenhum tema importado nem de imagens enviadas).

## Conceitos

* **Catálogo de informações** (`lib/civic_core/src/params.cpp`): cada item tem chave estável (`obd.rpm`), nome, unidade, origem, formato e faixa típica. O editor lista **todo** o catálogo (hoje 20+ PIDs padrão do modo 01, AT RV, informações do RevDash como estado da conexão, consultas/s, latências e memória livre, e itens calculados). **Acrescentar um PID documentado é uma linha na tabela**; nenhuma tela muda.
  * **Disponível**: a ECU declarou suporte na descoberta de PIDs (ou é informação do próprio RevDash). **Não verificado**: ainda sem descoberta nesta sessão (ex.: carro desligado/OBD pausado). **Não suportado**: a ECU declarou que não tem. Usar um item não verificado/não suportado é permitido; o instrumento mostra "sem dados"/"não suportado" — **nunca inventa valor**.
  * No simulador/DEMO a disponibilidade vem do simulador e o editor avisa: **não são dados do carro**.
  * Itens **calculados** são sempre identificados (ex.: *Tensão (ECU ou adapt.)* usa a da ECU e, se ausente, a do adaptador; o instrumento pode mostrar a origem). Transformações do usuário (fator/deslocamento/unidade) aparecem marcadas como "valor transformado".
  * Lambda: *medida* (PID 24), *comandada* (44) e *tensão de sonda* (14/24) são itens separados; **não há conversão para AFR** (carro flex).
* **Páginas e instrumentos**: criar/duplicar/renomear/ordenar/excluir páginas; definir a página inicial (★); adicionar/duplicar/remover instrumentos; mover, redimensionar e alinhar em grade (1/4/8 px); ordem de sobreposição (▲z/▼z). Teclado: setas movem, Shift = 1 px, Delete remove, Ctrl+D duplica.
  Componentes: **Valor** (rótulo + número + unidade), **Barra** (horizontal/vertical, faixas de cor, marca do shift light), **Mostrador** circular, **Texto**, **Imagem**, **Estado** (conexão ou indicador por faixa), **Botão** (navegação/ação) e **Animação RPM**.
* **Cores e estilo**: estilo global (10 cores) com substituição por instrumento. Fontes: apenas as **embutidas** no firmware (12/16/20/28 px com acentos; 36/72 px só dígitos) — nada é baixado em uso. Contraste texto/fundo é validado (mín. 3:1 bloqueia; < 4,5:1 avisa).
* **Funções de fundo** não dependem do layout: o **shift light** (aviso sobre qualquer página, com histerese, desligado se o RPM estiver antigo) e o selo **SIMULAÇÃO** ficam fora do tema. O RPM é sempre consultado.

## Limites reais da placa (mensagens claras no editor)

| Limite | Valor | Por quê |
|---|---|---|
| Páginas por tema | 8 | RAM/flash do tema |
| Instrumentos por página / no tema | 24 / 64 | cada página é construída só quando aberta; só a atual ocupa RAM |
| "Complexidade" por página | 60 pontos (valor 3–5, barra 2–3, mostrador 4, texto 1, imagem 2, estado 3, botão 3, animação 4–5) | estimativa do nº de objetos LVGL (≈150–200 B cada); **a calibrar na placa** |
| Imagens por página | 4 | RAM durante o desenho |
| Tamanho do tema | 16 kB de JSON | heap durante a leitura |
| Arquivo de imagem | 96 kB, ≤ 320×240, RGB565 (2 B/px) ou RGB565+alfa | formato .bin do LVGL; lido do armazenamento por linha, sem copiar para a RAM* |
| Quadros da animação | 24 | espaço do armazenamento |
| Perfis salvos | 6 | |
| Armazenamento do usuário | 1 MiB (LittleFS) ≈ 1 MiB − temas ≈ 18 quadros de 150×170 | partição `spiffs` |

\* verificado no simulador para RGB565 (a memória do LVGL não cresce com o tamanho da imagem); imagens com alfa podem ser decodificadas parcialmente em RAM — **a confirmar na placa**.

## Prévia, aplicação e persistência
* **Pré-visualizar no RevDash** aplica temporariamente (não grava); **Salvar e aplicar** grava de forma **atômica** (`layout.tmp` → confere → `layout.json`, com cópia `layout.bak`). Se a gravação falhar (sem espaço, erro de escrita) o tema anterior continua intacto e o editor avisa. Se `layout.json` estiver corrompido, o painel usa `layout.bak` e, por fim, o tema padrão.
* Nada é gravado durante o arraste: o estado fica no navegador até **Salvar**. Sair da personalização descarta a prévia.
* O tema é **validado antes de aplicar** (tipos, faixas, posições dentro de 320×240, ids, páginas/ações existentes, limites, contraste, referências a arquivos). A mesma validação roda no firmware e no simulador.
* Trocar de layout **não reinicia a conexão com o carro**; só muda o conjunto de itens consultados (sob demanda: cada item é consultado uma vez, mesmo usado em vários instrumentos; o diagnóstico consulta todos enquanto aberto).
* **A prévia web é aproximada**: veja [`screens/comparacao_previa_lvgl.png`](screens/comparacao_previa_lvgl.png). Diferenças conferidas: fonte (o navegador usa a fonte do sistema; o firmware, Montserrat), espaçamentos de texto de 1–3 px, serrilhado, arte da animação embutida (a prévia mostra uma figura genérica) e o selo SIMULAÇÃO/aviso de troca (globais, só na tela). Use **Pré-visualizar no RevDash** para a conferência final.

## Inicialização, animação e vídeo
* **Inicialização**: continua só imagens (sem texto/indicadores), fundo escuro, 2,5 s por padrão (0,5–10 s no editor), um toque pula e consome o toque, conexão em segundo plano, não repete em reconexões. Substitua a imagem esquerda/direita enviando um PNG/JPG: o **navegador** converte para RGB565 (com alfa se houver transparência) e reduz até caber em 96 kB.
* **Animação RPM**: troque a sequência por imagens (2–24 arquivos, em ordem alfabética/numérica) ou por **vídeo**; ajuste as fronteiras de RPM e a histerese. Histerese e estado neutro (RPM inválido/antigo) são preservados. Cada quadro tem o tamanho do instrumento.
* **Vídeo — o que é e o que não é**: o RevDash **não reproduz MP4**. O navegador abre o arquivo (MP4/WebM conforme o navegador), extrai N quadros espaçados (padrão 8) para canvas, converte e envia como sequência, que avança com o RPM (não é reprodução no tempo). Testado aqui com WebM/VP8 gerado no próprio Chromium. Limites: ≤ 24 quadros, ≤ 96 kB por quadro, espaço livre do armazenamento (o editor calcula antes de enviar), sem som, sem alfa nos quadros (fundo do estilo).
* Enviar uma sequência nova **substitui** `anim_00.bin…`. Cada arquivo é gravado como `.part` e só vira definitivo depois de conferido; se o envio for interrompido no meio da sequência, alguns quadros podem ser novos e outros antigos até você repetir o envio. O tema **só é aplicado quando você salva**, e a validação do firmware exige todos os quadros.

## Temas compartilháveis
* **Perfis**: salvar o tema atual com um nome (até 6) e carregá-lo depois no editor.
* **Exportar pacote** (`*.revdash.json`): layout + imagens usadas. Nunca contém PIN Bluetooth, MAC, nome do adaptador, SSID ou senha do Wi-Fi (esses ficam em `include/secrets.h`/NVS e fora do tema).
* **Importar pacote**: o navegador valida formato, versão (rejeita pacote mais novo que o firmware), nomes de arquivo (rejeita caminhos/`..`/barras) e lista **sensores ausentes** (desconhecidos nesta versão, não suportados ou não verificados neste carro). Colisão de nome de arquivo com conteúdo diferente gera um nome novo. O tema importado vai para o editor **sem ser aplicado**; o firmware valida de novo ao salvar.

## Wi-Fi e Bluetooth (honesto)
* O Wi-Fi do editor só existe enquanto a tela "Personalizar" está aberta. WPA2, senha aleatória, no máximo 2 clientes, **somente local**.
* O ESP32 divide o rádio e a memória entre Bluetooth Classic e Wi-Fi. **Política padrão (segura): pausar o OBD** ao abrir o editor (desconecta o adaptador e libera a pilha Bluetooth) e retomar ao sair; a configuração Bluetooth (MAC/PIN em `secrets.h`) **não é alterada**. Antes de subir o Wi-Fi o firmware confere a memória (≥ 70 kB livres e bloco ≥ 40 kB — limiares conservadores **ainda não medidos na placa**); se não houver, mostra o motivo e **não** pausa o OBD.
* "Manter OBD ativo" (experimental) religa o OBD durante a edição; recusa-se sozinho se a memória estiver abaixo do limiar. A latência/estabilidade com os dois rádios **não foi medida** (precisa da placa).
* O editor **não** envia comandos ao carro (nenhuma rota de comando/ATxx/DTC) e **não** atualiza firmware (não há OTA).

## API local (para curiosos)
`GET /api/info|catalog|values|layout|files|profiles` · `POST /api/layout/{validate,preview,save,revert,default}` · `POST /api/file?name=&offset=&total=` (pedaços em base64, retomável) · `GET /api/file?name=&offset=` · `POST /api/file/delete` · `GET|POST /api/profile`, `POST /api/profile/delete` · `POST /api/exit`. Código: `lib/civic_core/src/api.cpp` (testado sem rede).

## Estender
* **Novo PID/informação**: acrescente uma linha em `lib/civic_core/src/params.cpp` (+ enumerador em `params.h`; teste de chaves únicas já cobre). Aparece no editor, no diagnóstico e na consulta sob demanda.
* **Novo tipo de instrumento**: `WType` em `layout.h` + validação em `layout.cpp` + widget em `lib/civic_ui/src/layout_ui.cpp` + painel em `web/editor.html` (depois `python tools/build_web.py`).
