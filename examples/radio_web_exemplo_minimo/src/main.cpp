#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include "Audio.h"

#include "src/audio/amplificador_tpa2016d2.h"
#include "src/nucleo/configuracao.h"

#if __has_include("credenciais_wifi.h")
#include "credenciais_wifi.h"
#endif

namespace {

struct Estacao {
    const char* nome;
    const char* url;
};

constexpr Estacao ESTACOES[] = {
    {
        "Antena 1",
        "https://antenaone.crossradio.com.br/stream/1"
    },
    {
        "BBC Radio 6 Music",
        "http://as-hls-ww-live.akamaized.net/pool_81827798/live/ww/"
        "bbc_6music/bbc_6music.isml/"
        "bbc_6music-audio%3d320000.norewind.m3u8"
    },
    {
        "Nova Brasil",
        "https://playerservices.streamtheworld.com/api/livestream-redirect/"
        "NOVABRASIL_SpAAC.aac?dist=cadena-app"
    },
    {
        "Antena 1 Newradio",
        "http://antena1.newradio.it/stream"
    },
    {
        "Clube FM 99.1",
        "https://radio.saopaulo01.com.br:10913/stream"
    },
    {
        "Kiss FM Sao Paulo",
        "https://playerservices.streamtheworld.com/api/livestream-redirect/"
        "RADIO_KISSFMAAC.aac?1655609055880"
    }
};

constexpr size_t QUANTIDADE_ESTACOES =
    sizeof(ESTACOES) / sizeof(ESTACOES[0]);
constexpr uint32_t DEBOUNCE_BOTAO_MS = 30;
constexpr uint32_t INTERVALO_DIAGNOSTICO_MS = 5000;

Audio audio;
size_t indiceEstacao = 0;
bool leituraAnteriorBotao = HIGH;
bool estadoBotao = HIGH;
uint32_t instanteMudancaBotao = 0;
uint32_t instanteDiagnostico = 0;

void eventoAudio(Audio::msg_t evento) {
    if (evento.msg != nullptr && evento.msg[0] != '\0') {
        Serial.printf("[audio] %s\n", evento.msg);
    }
}

void conectarEstacaoAtual() {
    const Estacao& estacao = ESTACOES[indiceEstacao];
    Serial.printf(
        "\n[estacao] %u/%u - %s\n[url] %s\n",
        static_cast<unsigned>(indiceEstacao + 1),
        static_cast<unsigned>(QUANTIDADE_ESTACOES),
        estacao.nome,
        estacao.url
    );
    if (!audio.connecttohost(estacao.url)) {
        Serial.println("[erro] connecttohost recusou a estacao.");
    }
}

void processarBotaoEncoderA() {
    const bool leitura = digitalRead(ENCODER_VOLUME.pinoBotao);
    const uint32_t agora = millis();

    if (leitura != leituraAnteriorBotao) {
        leituraAnteriorBotao = leitura;
        instanteMudancaBotao = agora;
    }
    if (
        agora - instanteMudancaBotao >= DEBOUNCE_BOTAO_MS &&
        leitura != estadoBotao
    ) {
        estadoBotao = leitura;
        if (estadoBotao == LOW) {
            indiceEstacao = (indiceEstacao + 1) % QUANTIDADE_ESTACOES;
            conectarEstacaoAtual();
        }
    }
}

void imprimirDiagnostico() {
    const uint32_t agora = millis();
    if (agora - instanteDiagnostico < INTERVALO_DIAGNOSTICO_MS) {
        return;
    }
    instanteDiagnostico = agora;

    Serial.printf(
        "[diag] estacao=%u/%u tocando=%u codec=%s bitrate=%u "
        "amostra=%u buffer=%u/%u heap=%u psram=%u wifi=%d dBm "
        "cpu=%u MHz pilha_audio=%u\n",
        static_cast<unsigned>(indiceEstacao + 1),
        static_cast<unsigned>(QUANTIDADE_ESTACOES),
        audio.isRunning(),
        audio.getCodecname(),
        static_cast<unsigned>(audio.getBitRate()),
        static_cast<unsigned>(audio.getSampleRate()),
        static_cast<unsigned>(audio.inBufferFilled()),
        static_cast<unsigned>(audio.getInBufferSize()),
        static_cast<unsigned>(ESP.getFreeHeap()),
        static_cast<unsigned>(ESP.getFreePsram()),
        WiFi.RSSI(),
        ESP.getCpuFreqMHz(),
        static_cast<unsigned>(audio.getHighWatermark())
    );
}

void conectarWifi() {
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
#if defined(WIFI_SSID) && defined(WIFI_SENHA)
    WiFi.begin(WIFI_SSID, WIFI_SENHA);
#else
    Serial.println("[wifi] usando as credenciais ja salvas na placa.");
    WiFi.begin();
#endif

    while (WiFi.status() != WL_CONNECTED) {
        delay(250);
        Serial.print('.');
    }
    Serial.printf("\n[wifi] conectado: %s, %s, %d dBm\n",
                  WiFi.SSID().c_str(),
                  WiFi.localIP().toString().c_str(),
                  WiFi.RSSI());
}

}  // namespace

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\nTeste minimo de streams AAC");
    Serial.printf("[cpu] frequencia efetiva: %u MHz\n", ESP.getCpuFreqMHz());
    Serial.println("Clique no encoder A para avancar uma estacao.");

    pinMode(ENCODER_VOLUME.pinoBotao, INPUT_PULLUP);
    Wire.begin(
        PIN_BARRAMENTO_I2C_SDA,
        PIN_BARRAMENTO_I2C_SCL,
        FREQUENCIA_BARRAMENTO_I2C_HZ
    );
    if (
        !iniciarAmplificadorTpa2016d2(
            configuracaoPadraoAmplificadorTpa2016d2()
        ) ||
        !definirFonteAmplificadorTpa2016d2(
            FonteAmplificadorTpa2016d2::PCM5102A,
            true
        )
    ) {
        Serial.println("[erro] TPA2016D2 nao foi ativado.");
    }

    conectarWifi();
    Audio::audio_info_callback = eventoAudio;
    audio.setAudioTaskCore(0);
    audio.setPinout(
        PCM5102A.pinoBclk,
        PCM5102A.pinoLrclk,
        PCM5102A.pinoDados
    );
    audio.setVolume(VOLUME_PADRAO);
    conectarEstacaoAtual();
}

void loop() {
    audio.loop();
    processarBotaoEncoderA();
    imprimirDiagnostico();
    delay(1);
}
