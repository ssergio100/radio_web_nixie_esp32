# Dependências

As versões reproduzíveis ficam em `sketch.yaml`.

| Dependência | Uso |
| --- | --- |
| Arduino-ESP32 3.3.10 | Plataforma ESP32-S3 |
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
