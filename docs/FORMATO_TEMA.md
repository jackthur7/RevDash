# Formato do tema (JSON v1)

Validado por `civic::parseLayout` + `civic::validateLayout` (firmware, simulador e testes). Campos desconhecidos são ignorados.
Cores são `"#RRGGBB"`; ausente/`""` = herdar.

```jsonc
{
  "v": 1,                              // versão do formato (o firmware rejeita versão mais nova)
  "name": "Meu tema",                  // até 32 caracteres
  "start": "painel",                   // página inicial após a apresentação
  "style": { "bg":"#0B0E14", "panel":"#161C28", "panelHi":"#252F42", "text":"#FFFFFF", "dim":"#9AA5B8",
             "ok":"#2ECC71", "warn":"#FFB300", "err":"#FF4538", "info":"#4DAAFF", "accent":"#19D3F5" },
  "splash": { "ms": 2500, "bg": "#0B0E14",                      // tela ao ligar: 500–10000 ms; bg opcional
              "w": [ { "t":"image", "x":5,  "y":45, "w":150, "h":150, "src":"builtin:honda" },       // só image | text | seq
                     { "t":"image", "x":165,"y":45, "w":150, "h":150, "src":"builtin:gengar" } ] },  // (formato antigo left/right ainda é lido)
  "pages": [{
    "id": "painel", "title": "Painel", "bg": "#000000",          // id: [a-z0-9_-]{1,16}; título 1–24
    "w": [                                                       // instrumentos; o último fica por cima
      { "t":"value", "x":0,"y":46,"w":320,"h":90,                // t: value|bar|gauge|text|image|seq|status|button|rpmanim
        "item":"obd.rpm", "label":"", "unit":"", "nounit":false, // item = chave do catálogo
        "dec":0, "scale":1, "off":0,                             // exibido = valor*scale + off (somente números)
        "size":5, "align":1,                                     // size: 0..5 -> 12,16,20,28,36,72 px (36/72: só dígitos)
        "color":"#FFFFFF", "bg":"#161C28", "accent":"#19D3F5",
        "min":0, "max":8000, "vert":false, "marker":true, "shiftc":true,   // barra/mostrador
        "state":true, "srcl":false,
        "rot":90,                                                // rotação em graus (0–359, horário, em torno do centro)
        "zones":[{"to":105,"color":"#FFFFFF"},{"to":1000,"color":"#FF4538"}],   // até 4, limites crescentes
        "src":"file:img_logo.bin", "action":"page:animacao",     // imagem / botão (home|diag|settings|brightness|reconnect|page:<id>)
        "anim":{"src":"files","name":"anim","n":6,"hyst":100,"bounds":[1200,2200,3200,4200,5200]} },  // rpmanim: N quadros <name>_00.bin…, N-1 fronteiras
      { "t":"seq", "x":112,"y":24,"w":96,"h":136,
        "anim":{"name":"gato","n":20,"fps":8} }                  // seq (GIF/vídeo convertidos): <name>_00.bin…<name>_19.bin tocam em repetição
    ]
  }]
}
```

**Inicialização (`splash`)** é uma página como as outras, com regras próprias: 1–12 instrumentos, **só `image`, `text` e `seq`**
(nada que dependa de dados do carro), custo ≤ 40, ≤ 4 imagens/animações, duração 500–10000 ms, fundo opcional. Um toque encerra
a apresentação; ela não se repete em reconexões.

**Rotação (`rot`)**: vale para qualquer instrumento; a caixa girada precisa caber na tela (o editor e o firmware calculam a caixa ocupada).
Imagens e animações giram sem custo extra de camada; para o resto o firmware usa uma camada temporária (área ≤ 9000 px, custo +4).
Imagem/animação **de arquivo** girada é lida inteira para a RAM (≤ 64 kB por quadro; caixa ≤ 20000 px); acima disso o firmware desenha sem girar.

**Animação `seq`**: `anim.name` (`[a-z0-9-]{1,12}`), `anim.n` (2–24 quadros), `anim.fps` (1–15). Os quadros são os arquivos `<name>_NN.bin`
(`NN` com dois dígitos); o quadro mostrado depende só do tempo (`(t·fps) mod n`).

Regras principais (mensagens em português no editor): 1–8 páginas com ids únicos e página inicial existente; ≤ 24 instrumentos por página e 64 no tema;
custo ≤ 60 por página; instrumento dentro de 320×240 e ≥ 16×8; `item` existente no catálogo; arquivos `file:` somente na raiz, nome `[a-z0-9_-]{1,20}.bin`
(sem `/`, `..`, extensões estranhas) e existentes; animação com fronteiras crescentes separadas por mais de 2×histerese; contraste ≥ 3:1; ≤ 16 kB.

Arquivo de imagem `.bin` (LVGL 9.2): cabeçalho de 12 bytes (`0x19`, formato `0x12`=RGB565 ou `0x14`=RGB565+A8, flags 0, largura, altura, stride=2×largura) + pixels (+ plano alfa). Gerado pelo editor.

Pacote (`*.revdash.json`): `{"format":"revdash-theme","version":1,"app":"RevDash","created":"…","layout":{…},"files":{"img_x.bin":"<base64>"}}`.
