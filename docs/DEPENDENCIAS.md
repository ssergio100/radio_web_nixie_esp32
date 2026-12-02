# Dependências

As versões reproduzíveis ficam em `platformio.ini`. O PlatformIO baixa todas
as dependências; nenhuma biblioteca instalada globalmente é usada pelo build.

| Dependência | Uso |
| --- | --- |
| pioarduino 55.03.313 | PlatformIO para Arduino 3.x e ESP-IDF 5.5.6 |
| Arduino-ESP32 3.3.13 | Framework Arduino sobre ESP-IDF 5.5.6 |
| ESP32-audioI2S 3.4.7 | Streaming, decoder e saída I2S para o PCM5102A |
| ArduinoJson 7.4.3 | Documentos de alarmes, estações e API |
| WiFiManager 2.0.17 | Provisionamento de rede |
| GFX Library for Arduino 1.6.9 | TFT NV3007 |
| RTClib 2.1.4 | RTC DS3231 |
| Ai Esp32 Rotary Encoder 1.7 | Encoders |
| DFRobotDFPlayerMini 1.0.6 | Alarmes e chime |
| Adafruit BusIO 1.17.4 | Dependência da RTClib |

O acesso ao TPA2016D2 usa driver local e `Wire`, sem biblioteca externa
adicional.

Para compilar:

```sh
./scripts/compilar.sh
```

Para gravar pela porta detectada pelo PlatformIO:

```sh
pio run --target upload
```

O alvo `esp32-s3-devkitc1-n16r8`, a PSRAM octal, a flash de 16 MB, as
partições e os parâmetros TCP ficam no próprio repositório. Para reconstruir
em outro computador, basta instalar o PlatformIO, clonar o projeto e executar
os comandos acima.
