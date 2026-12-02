# Rádio Web e relógio para ESP32-S3

Firmware de Rádio Web e relógio com alarmes, chime, DAC I2S PCM5102A,
amplificador TPA2016D2, DFPlayer Mini, display TFT NV3007, dois encoders, LED
RGB, persistência em FFat e interface HTTP de administração.

## Arquitetura

O sketch principal coordena módulos separados por responsabilidade:

| Módulo | Responsabilidade |
| --- | --- |
| `src/nucleo/` | Configuração, alarmes, estações, relógio e persistência |
| `src/audio/audio_radio.*` | Streaming, decoder e PCM5102A por I2S |
| `src/audio/amplificador_tpa2016d2.*` | Configuração e validação do amplificador |
| `src/audio/dfplayer.*` | Alarmes e chime reproduzidos pelo DFPlayer |
| `src/render/` | Modelo e renderização do TFT |
| `src/perifericos/` | Encoders, Nixies, LED e sensor climático |
| `src/rede/` | Wi-Fi, API HTTP e diagnóstico |
| `web/` | Interface de administração embarcada |

O equipamento possui dois estados operacionais: `Relógio` e `Rádio Web`.
No Relógio, decoder, I2S e rede ficam suspensos. Ao entrar no Rádio Web, o
firmware prepara o decoder e a rede em paralelo e abre a estação selecionada
pelo PCM5102A.

## Hardware configurado

As ligações ficam centralizadas em `src/nucleo/configuracao.h`:

| Recurso | Configuração atual |
| --- | --- |
| PCM5102A | I2S: BCLK=21, LRCLK=45, DIN=47 |
| I2C | SDA=16, SCL=17, 100 kHz |
| TPA2016D2 | `0x58`; ganho, limitador e compressão definidos na configuração |
| TFT NV3007 | SCK=10, MOSI=9, CS=8, DC=18, RST=15, BL=46 |
| Encoder A | DT=2, CLK=1, SW=42 |
| Encoder B | DT=41, CLK=40, SW=39 |
| DFPlayer | UART2; RX=20, TX=19, BUSY=38 |

O TPA2016D2 é configurado na RAM durante o boot e relido para validar os
registradores. Sem áudio, seus dois canais ficam desabilitados e o shutdown por
software permanece ativo; Rádio Web, alarmes, chime e prévias o acordam sob
demanda. O EEPROM do dispositivo não é alterado. A ausência do amplificador é
registrada na serial e não bloqueia o restante do firmware.

## Interface local

- Encoder A gira para ajustar volume no Rádio Web ou brilho das Nixies no
  Relógio; o clique abre o menu principal.
- Encoder B seleciona estações no Rádio Web ou abre Alarmes/Chime no Relógio.
- O menu principal contém Relógio, Rádio Web e Configurações.
- O primeiro clique com o TFT em repouso apenas acorda a tela.

Alarmes podem usar uma estação Web, um arquivo do DFPlayer ou o som padrão.
O chime usa exclusivamente o DFPlayer. Consulte
[`docs/funcionalidades.md`](docs/funcionalidades.md) para o fluxo completo.

## Compilação e gravação

O ambiente reproduzível está em `platformio.ini`; o alvo é a
ESP32-S3-DevKitC-1 N16R8, com flash de 16 MB e PSRAM octal de 8 MB. A
configuração de rede do ESP-IDF fica versionada em `sdkconfig.defaults` e a
tabela de partições em `partitions.csv`.

Depois de instalar o PlatformIO, um clone limpo não requer bibliotecas
instaladas manualmente:

```sh
pio run
pio run --target upload
```

O primeiro comando também está disponível como `./scripts/compilar.sh`. Todas
as versões da plataforma, do Arduino-ESP32 e das bibliotecas são fixadas em
`platformio.ini` e baixadas automaticamente pelo PlatformIO.

Documentação complementar:

- [`docs/ARQUITETURA.md`](docs/ARQUITETURA.md)
- [`docs/DEPENDENCIAS.md`](docs/DEPENDENCIAS.md)
- [`docs/UI_TFT.md`](docs/UI_TFT.md)
