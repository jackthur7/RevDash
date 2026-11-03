# Estado do RevDash antes da reformulação configurável (v0.1)

Registro do ponto de partida (commit `0639abc`), com capturas do simulador em [`screens/antes/`](screens/antes/).

## Inventário
| Parte | Onde | Observação |
|---|---|---|
| Lógica sem hardware | `lib/civic_core` | codec ELM327, 13 parâmetros fixos (`enum Param`), escalonador, `ObdSession`, `SimAdapter`, shift light, seletor de quadros, apresentação, configurações |
| Interface | `lib/civic_ui` | `App` com 5 telas **fixas em C++** (apresentação, painel, diagnóstico, animação, ajustes) + aviso de troca na camada superior |
| Artes/fontes | `lib/civic_assets` | imagens compiladas na flash; fontes Montserrat com acentos |
| Hardware | `src/` | ELMduino + BluetoothSerial, NVS, HWTEST |
| Simulador | `sim/` | SDL + plataforma headless com tempo virtual |
| Testes | `test/` (45 casos), `sim/ui_tests/` (25 casos) | todos passando |

## Pontos fortes preservados
Aquisição independente da tela, qualidade de leitura (zero válido × sem dado × não suportado × antigo), uma consulta pendente por vez, RPM prioritário, apresentação consumindo o toque, shift light com histerese, estado neutro da animação, imagens na flash, configurações gravadas só quando mudam, tudo testado no simulador.

## Limitações que motivaram a reformulação
- Qualquer mudança de layout/cores/arte exige editar C++ e recompilar.
- Só 13 informações possíveis; o painel mostra 3 e as demais só no diagnóstico.
- Todos os parâmetros são consultados o tempo todo, mesmo os que nenhuma tela usa.
- Páginas e posições fixas em código (`page_*.cpp`).
- Pequenos defeitos de acabamento no painel: marcador do limite de troca encostado no dígito, unidade "rpm" distante do número, espaçamento irregular entre barra, número e cartões.
