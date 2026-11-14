# Relógio Minecraft ST7789

Protótipo independente para o ESP32-S3 e o ST7789 320×240 usados pelo rádio.
Ele não depende do firmware principal e não altera o RTC.

## Interface

- canvas lógico quadrado de 16×16, ampliado exatamente 15 vezes para ocupar
  240×240 px no ST7789 horizontal de 320×240;
- arte original de 14×16 centralizada no canvas, ocupando 210×240 px e
  deixando faixas laterais de 40 px no display;
- geometria e paleta extraídas dos projetos Pixelorama `sem fundo.pxo`,
  `meia dia.pxo` e `meia noite.pxo`;
- moldura e ponteiro fixos, com o disco de céu, sol e lua girando atrás da
  janela;
- céu azul-claro com sol amarelo durante o dia e céu preto azulado com lua
  branca durante a noite;
- transição escalonada entre noite, azul profundo, azul intermediário e céu;
- sol em forma de `+` de 4×4 blocos, com braços de dois blocos de espessura;
- nenhuma hora numérica, painel lateral ou texto sobre o mostrador;
- ampliação inteira sem antialiasing para preservar o pixel art;
- DS3231 e SHT41 no barramento I²C real;
- paleta RGB565 isolada no renderizador para calibração posterior no TFT.

O vídeo anexado ao pedido e os três arquivos `.pxo` são as referências da
caixa física, das proporções, da paleta e dos astros. Os estados de meio-dia e
meia-noite reproduzem os pixels fornecidos; somente as posições intermediárias
são calculadas. O comportamento dia/noite segue a descrição oficial do
Minecraft: durante o dia o indicador mostra azul-claro e um sol amarelo em
movimento; durante a noite mostra preto e uma lua em movimento. O ciclo do
exemplo usa as 24 horas do DS3231: sol à esquerda às 06h, no topo às 12h e à
direita às 18h; a lua ocupa o topo à meia-noite.

O SHT41 continua sendo consultado somente para diagnóstico pelo comando
`STATUS`; clima e data não são desenhados, para que a tela permaneça fiel ao
objeto do vídeo.

## Referências oficiais

- [Minecraft Education — indicador de horário](https://edusupportppe.minecraft.net/hc/en-us/articles/4418632856852-Get-Started-with-Classroom-Mode): confirma céu preto com lua à noite e azul-claro com sol durante o dia.
- [Adafruit — ST7789 IPS 320×240](https://learn.adafruit.com/2-0-inch-320-x-240-color-ips-tft-display?view=all): confirma a inicialização 240×320 e o uso horizontal em 320×240.
- [Mojang — Bedrock Samples](https://github.com/Mojang/bedrock-samples/releases): fonte oficial de referência para recursos e texturas do Minecraft Bedrock.

## Ligações

| Dispositivo | Sinal | GPIO |
|---|---|---:|
| ST7789 | SCK | 10 |
| ST7789 | MOSI | 9 |
| ST7789 | CS | 8 |
| ST7789 | DC | 18 |
| ST7789 | RST | 15 |
| DS3231/SHT41 | SDA | 16 |
| DS3231/SHT41 | SCL | 17 |

Esses valores reproduzem `src/nucleo/configuracao.h`. A alimentação e os
níveis elétricos devem seguir os módulos efetivamente instalados.

## Compilação

Na raiz deste exemplo:

```sh
arduino-cli compile --profile esp32s3 --clean .
```

O `sketch.yaml` fixa o perfil ESP32-S3 e as mesmas versões das bibliotecas do
projeto principal.

## Comandos seriais

Monitor serial em 115200 baud:

```text
REAL
SET 18:00
SPEED 60
SWEEP
STATUS
HELP
```

- `REAL` lê o DS3231 e redesenha quando o minuto muda.
- `SET hh:mm` fixa uma visualização simulada sem escrever no RTC.
- `SPEED n` avança `n` segundos simulados por segundo real.
- `SWEEP` percorre aproximadamente 24 horas em 120 segundos.
- `STATUS` informa modo, RTC, clima, ângulo e quantidade de retângulos.

Se o RTC estiver ausente, o modo `REAL` mantém a posição visual das 18h. Se o
SHT41 estiver ausente, `STATUS` informa que o clima está indisponível.

## Previews usando o renderizador do TFT

```sh
./tools/gerar_previews.sh
```

A ferramenta compila `minecraft_clock_renderer.cpp`, o mesmo arquivo usado
pelo sketch, e gera quadros de 00h, 06h, 12h e 18h em `previews/`. Com
ImageMagick disponível, somente os PNGs finais são mantidos; sem ele, os
quadros ficam em PPM.

## Validação física pendente

- conferir ordem RGB/BGR, gamma e brilho no módulo ST7789 instalado;
- confirmar a orientação horizontal e eventuais offsets do painel;
- comparar a posição de 18h com a referência;
- validar DS3231 e SHT41 no barramento compartilhado;
- observar cintilação em `SWEEP` e, se necessário, reduzir a taxa de quadros.
