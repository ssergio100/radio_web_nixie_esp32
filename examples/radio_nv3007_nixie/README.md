# Rádio Nixie no Estardyn NV3007 de 2,79 polegadas

Exemplo independente para o ESP32-S3 e o módulo mostrado na foto: placa
`2.79 TFT-SPI`, controlador **NV3007**, painel nativo **142×428 px** e uso
horizontal em **428×142 px**.

## Ligações mantidas do projeto original

| Terminal | ESP32-S3 | Função |
|---|---:|---|
| BL | GPIO46 | Backlight LEDC/PWM, ativo em HIGH |
| CS | GPIO8 | Seleção SPI |
| DC | GPIO18 | Dados/comando |
| RES | GPIO15 | Reset |
| SDA | GPIO9 | Dados SPI (MOSI), não I²C |
| SCL | GPIO10 | Clock SPI (SCK), não I²C |
| VDD | 5 V | Alimentação aceita pelo módulo |
| GND | GND | Terra comum com o ESP32-S3 |

`VDD` pode receber 5 V porque esta placa possui circuito de alimentação. Os
sinais `BL`, `CS`, `DC`, `RES`, `SDA` e `SCL` continuam sendo comandados pelos
GPIOs de **3,3 V** do ESP32-S3; não aplique 5 V diretamente nesses GPIOs.

O sketch agora reproduz o caminho completo do firmware principal: coloca
GPIO46 inicialmente em LOW, conecta o pino ao periférico LEDC em **5 kHz / 12
bits** e aplica duty **4095/4095 (100%)**, tudo antes de iniciar o display. Isso
é importante porque o teste cruzado mostrou que o NV3007 acende com o firmware
principal, mas não com o acionamento digital simples do primeiro sketch.

## Compilação

Na Arduino IDE, instale pelo Gerenciador de Bibliotecas:

```text
GFX Library for Arduino 1.6.9
```

Neste computador ela está instalada globalmente em
`/home/sergio/Arduino/libraries/GFX_Library_for_Arduino`.

Dentro desta pasta:

```sh
arduino-cli compile --profile esp32s3 --clean .
```

## Diagnóstico pelo monitor serial

Abra em 115200 baud. Na partida devem aparecer:

```text
NV3007: BL=GPIO46 ligado, PWM LEDC.
NV3007: backlight GPIO46, 5000 Hz/12 bits, duty=4095/4095.
NV3007: iniciando painel 142x428 a 20000000 Hz.
Interface Radio Nixie pronta no NV3007.
```

Também é possível testar somente a entrada do backlight:

```text
BL OFF
BL ON
```

Se `BL ON` for registrado e a luz continuar apagada, meça em relação ao GND:

- `VDD`: deve estar alimentado pelos 5 V usados no projeto original;
- `BL`: deve apresentar PWM em nível lógico de 3,3 V; em 100% a leitura média
  deve ficar próxima de 3,3 V.

Isso separa uma falha de firmware de fio, conector ou alimentação.

## Biblioteca

O exemplo usa `GFX Library for Arduino` 1.6.9. A inicialização específica do
modelo de 2,79" usa `nv3007_279_init_operations`, 142×428 e os offsets
12/0/14/0 publicados pela própria biblioteca.

## Comandos

```text
FM 104.7
NOME RADIO NIXIE
TEXTO CLASSICOS E TECNOLOGIA
VOL 14
SINAL 78
STEREO 1
BL ON
BL OFF
STATUS
HELP
```

## Referências

- [Manual Estardyn ER-TFT2.79-1](https://www.buydisplay.com/download/manual/ER-TFT2.79-1_Datasheet.pdf)
- [Driver NV3007 na Arduino_GFX](https://github.com/moononournation/Arduino_GFX/blob/master/src/display/Arduino_NV3007.h)
