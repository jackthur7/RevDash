# Antes × depois da reformulação (capturas do simulador, 320×240 ampliadas 2×)

![antes e depois](screens/antes_depois.png)

Esquerda: v0.1 (`screens/antes/`). Direita: tema padrão da v0.2, já dentro do sistema configurável.

**Preservado:** estrutura e funções (RPM em destaque, água, tensão com origem, estado da conexão, navegação, brilho, barra com marca do shift light, animação por RPM com histerese e estado neutro, diagnóstico, ajustes).

**Melhorado no acabamento:** o marcador do limite de troca não encosta mais nos dígitos; o número de RPM é centralizado com a unidade colada a ele; unidades menores e em tom secundário nos cartões; espaçamento regular entre barra, número, cartões e botões; na animação, o rótulo "rotação" deixou de colidir com o valor; o indicador "quadro i/n" saiu de cima da arte; texto "sem dados" sob o valor só quando necessário.

**Novo:** páginas e instrumentos vêm de um tema editável pelo navegador (ver [PERSONALIZAR.md](PERSONALIZAR.md)). Exemplo de tema montado no editor:

![tema esportivo](screens/15_personalizado_esportivo.png)

Prévia web × renderização LVGL (esquerda LVGL, direita prévia do navegador) — diferenças reais de fonte/espaçamento e a arte da animação (a prévia usa uma figura genérica):

![prévia x lvgl](screens/comparacao_previa_lvgl.png)
