# Diagnóstico de cores e antialiasing — NV3007

Exemplo independente para comparar, no display físico, preenchimento sólido,
texto sem antialiasing, texto com o antialiasing atual do firmware, texto com
composição em espaço linear sRGB e um bitmap RGB565 pré-rasterizado.

O exemplo não altera o firmware principal, as bibliotecas, a calibração do
controlador, a tabela gamma do NV3007 nem a ordem dos canais.

A referência visual da primeira tela é `docs/referencia.svg`.

## Compilação e execução

Na pasta deste exemplo:

```sh
pio run
pio run --target upload
pio device monitor
```

O monitor serial usa 115200 baud. O exemplo não foi compilado nem gravado
durante a criação; a validação depende da observação no display físico.

## Controles

- **Girar o encoder de navegação** (`ENCODER_NAVEGACAO`: DT GPIO41, CLK GPIO40,
  SW GPIO39): percorre circularmente as nove cores.
- **Pressionar o botão do encoder**: alterna entre a tela de técnicas de
  antialiasing e a tela de comparação com bitmap.
- A cor selecionada é aplicada imediatamente a todas as amostras da tela atual.
- O código hexadecimal da cor aparece no rodapé de cada coluna.

Ordem das cores:

```text
#F37736 laranja
#D9CFB7 bege
#A9A18E bege atenuado
#605C51 marrom acinzentado
#E8B104 amarelo
#FF0000 vermelho
#00FF00 verde
#0000FF azul
#FFFFFF branco
```

## Tela 1 — técnicas de composição

Quatro colunas de 107 px, fundo preto:

1. **Preenchimento**: retângulo sólido com a cor convertida para RGB565.
2. **Sem AA**: cobertura convertida em máscara binária com limiar 128
   (nibble de cobertura `>= 8`).
3. **AA atual**: mesma composição de `misturarCor()` usada pelo firmware
   principal, com alfa de 4 bits e mistura diretamente em RGB565.
4. **AA + gamma**: canais da cor e do fundo convertidos de sRGB para linear,
   mistura feita nesse espaço, retorno para sRGB e conversão para RGB565 apenas
   no final.

As colunas 2 a 4 usam a mesma família, o mesmo peso, os mesmos tamanhos e as
mesmas máscaras de cobertura:

- `Aa` com `FONTE_AA_VALOR` (fonte de 40 px, ascendente 43 px, mesma família
  Noto Sans Regular usada pelo firmware);
- `Texto fino` com `FONTE_AA_RELOGIO_13` (13 px).

Os rótulos e divisores usam as cores fixas da referência:
`#D9CFB7`, `#A9A18E` e `#605C51`.

## Tela 2 — bitmap RGB565 × texto dinâmico

Três colunas:

1. **Bitmap**: bloco RGB565 de 120 × 86 px lido de `PROGMEM` e enviado linha a
   linha ao display.
2. **Dinâmico**: o mesmo texto, no mesmo tamanho e posição, desenhado pelo
   caminho dinâmico copiado do firmware.
3. **Sólido**: preenchimento de 120 × 86 px com a mesma cor.

O bitmap contém `Aa` grande e `Texto fino`, com fundo preto. Ele é gerado
offline a partir das mesmas máscaras 4-bpp e da mesma composição RGB565 atual do
firmware. O objetivo é isolar o caminho de envio ao display: se o bitmap e o
texto dinâmico forem iguais, a diferença percebida não está no envio em bloco;
se forem diferentes, o caminho de escrita/ordem de pixels passa a ser suspeito.

### Geração do bitmap

Na raiz do repositório:

```sh
python3 examples/nv3007_color_diagnostic/tools/gerar_bitmap.py
```

O script:

1. lê `src/render/ui_tft_fontes_aa.cpp`;
2. extrai os glifos de `FONTE_AA_VALOR` e `FONTE_AA_RELOGIO_13`;
3. calcula a caixa visível como `medirTextoVisivel()`;
4. posiciona os glifos pela baseline como
   `desenharTextoVisivelNaBaseline()`;
5. compõe cada pixel com a fórmula exata de `misturarCor()`;
6. grava `src/bitmap_texto_rgb565.h` e `src/bitmap_texto_rgb565.cpp`.

São gerados nove bitmaps, um por cor, em `PROGMEM` (aproximadamente 182 KiB no
total). O arquivo TTF não é necessário: as máscaras já estão embutidas no
firmware.

## Diagnóstico serial

Ao iniciar e a cada mudança de cor, o exemplo imprime, uma única vez:

- RGB888 original;
- valor RGB565;
- RGB888 reconstruído a partir do RGB565;
- resultados da composição atual para 25%, 50%, 75% e 100%;
- resultados da composição linear sRGB para as mesmas coberturas;
- as 16 entradas RGB565 efetivamente usadas como paleta de cobertura pelo AA
  atual e pelo AA linear;
- rotação, MADCTL, inversão, frequência SPI e ordem dos bytes.

Como as máscaras do firmware usam 4 bits, as coberturas nominais são
arredondadas para o nibble mais próximo. O log mostra o valor `alfa4` e a
porcentagem real correspondente.

Não há log contínuo no `loop()`.

## Configuração reutilizada

- Pinagem, dimensões, frequência SPI e pinos do encoder:
  `src/nucleo/configuracao.h`.
- Driver: `Arduino_ESP32SPI` + `Arduino_NV3007`, rotação 1, offsets
  `12, 0, 14, 0`, 20 MHz, tabela `nv3007_279_init_operations`.
- Inversão inicial: `TFT_CORES_INVERTIDAS` (`false`).
- Fontes: `src/render/ui_tft_fontes_aa.h` e
  `src/render/ui_tft_fontes_aa.cpp`, compiladas por
  `src/fontes_aa_embutidas.cpp` sem alterar os arquivos compartilhados.
- Layout de texto, busca de glifos, UTF-8 e composição: copiados de
  `src/render/ui_tft.cpp` para manter o comportamento atual.

O driver usa MADCTL com `MX | MV | RGB` na rotação 1, portanto RGB (BGR
desligado), sem inversão, SPI MSB-first e bytes MSB/LSB (big-endian).

## Interpretação possível

Não há diagnóstico antecipado. Depois de observar o display físico, comparar:

- **Sólido próximo do esperado**: a conversão RGB565, a ordem RGB/BGR e a
  inversão estão coerentes.
- **AA atual mais escuro que AA + gamma**: a mistura em RGB565 e o truncamento
  estão reduzindo o brilho das bordas.
- **Bitmap diferente do dinâmico**: o caminho de escrita em bloco, a leitura de
  `PROGMEM` ou a ordem dos bytes pode influenciar a cor final.
- **Bitmap e dinâmico iguais, mas ambos diferentes do sólido**: a diferença
  está na composição/cobertura das bordas, não no envio em bloco.
- **Texto fino muito apagado**: cobertura, limiar binário, espessura do traço
  ou gamma do painel podem estar atuando.
- **Canais trocados ou imagem invertida**: confirmar RGB/BGR, inversão e ordem
  dos bytes no driver e no painel.

## Limitações

- O teste não altera registradores de gamma, calibração do controlador ou
  ordem dos canais; ele apenas compara pipelines de composição.
- O bitmap usa as mesmas máscaras 4-bpp do firmware, não um rasterizador
  externo independente.
- O bitmap da tela 2 usa a composição atual; ele isola o caminho de envio, não
  substitui a comparação de técnicas da tela 1.
- Os rótulos e o código hexadecimal usam a fonte pequena do firmware (Noto Sans
  12 px), e não a Arial de 11 px da referência SVG. As amostras `Aa` e
  `Texto fino` usam as fontes do firmware.
- A percepção de cor depende de backlight, ângulo de visão, câmera e adaptação
  visual; a conclusão deve ser feita no display físico.
- A gravação e a compilação não foram executadas automaticamente.
