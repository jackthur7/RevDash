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
  "splash": { "ms": 2500, "left": "builtin:honda", "right": "builtin:gengar" },  // ou "file:img_nome.bin"; right pode ser ""
  "pages": [{
    "id": "painel", "title": "Painel", "bg": "#000000",          // id: [a-z0-9_-]{1,16}; título 1–24
    "w": [                                                       // instrumentos; o último fica por cima
      { "t":"value", "x":0,"y":46,"w":320,"h":90,                // t: value|bar|gauge|text|image|status|button|rpmanim
        "item":"obd.rpm", "label":"", "unit":"", "nounit":false, // item = chave do catálogo
        "dec":0, "scale":1, "off":0,                             // exibido = valor*scale + off (somente números)
        "size":5, "align":1,                                     // size: 0..5 -> 12,16,20,28,36,72 px (36/72: só dígitos)
        "color":"#FFFFFF", "bg":"#161C28", "accent":"#19D3F5",
        "min":0, "max":8000, "vert":false, "marker":true, "shiftc":true,   // barra/mostrador
        "state":true, "srcl":false,
        "zones":[{"to":105,"color":"#FFFFFF"},{"to":1000,"color":"#FF4538"}],   // até 4, limites crescentes
        "src":"file:img_logo.bin", "action":"page:animacao",     // imagem / botão (home|diag|settings|brightness|reconnect|page:<id>)
        "anim":{"src":"files","n":6,"hyst":100,"bounds":[1200,2200,3200,4200,5200]} }   // rpmanim: N quadros, N-1 fronteiras
    ]
  }]
}
```

Regras principais (mensagens em português no editor): 1–8 páginas com ids únicos e página inicial existente; ≤ 24 instrumentos por página e 64 no tema;
custo ≤ 60 por página; instrumento dentro de 320×240 e ≥ 16×8; `item` existente no catálogo; arquivos `file:` somente na raiz, nome `[a-z0-9_-]{1,20}.bin`
(sem `/`, `..`, extensões estranhas) e existentes; animação com fronteiras crescentes separadas por mais de 2×histerese; contraste ≥ 3:1; ≤ 16 kB.

Arquivo de imagem `.bin` (LVGL 9.2): cabeçalho de 12 bytes (`0x19`, formato `0x12`=RGB565 ou `0x14`=RGB565+A8, flags 0, largura, altura, stride=2×largura) + pixels (+ plano alfa). Gerado pelo editor.

Pacote (`*.revdash.json`): `{"format":"revdash-theme","version":1,"app":"RevDash","created":"…","layout":{…},"files":{"img_x.bin":"<base64>"}}`.
