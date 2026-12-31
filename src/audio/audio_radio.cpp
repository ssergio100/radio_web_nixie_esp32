#include <MedidorPcm.h>
#include <AudioDiagnostics.h>

#include "src/audio/audio_radio.h"
#include "src/audio/amplificador_tpa2016d2.h"
#include "src/nucleo/alarmes.h"
#include "src/nucleo/configuracao.h"
#include "src/nucleo/radios.h"

#include <Arduino.h>
#include <FFat.h>
#include <WiFi.h>
#include <atomic>
#include <cmath>
#include <cstring>
#include <new>
#include "Audio.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

namespace {

constexpr size_t TAMANHO_NOME_RADIO =
    TAMANHO_MAXIMO_NOME_RADIO + 1;

constexpr size_t TAMANHO_URL_RADIO =
    TAMANHO_MAXIMO_URL_RADIO + 1;

constexpr uint32_t TEMPO_LIMITE_BUFFERIZACAO_MS =
    15000;

constexpr uint32_t INTERVALO_AMOSTRA_STATUS_MS =
    250;

enum class FonteAudioAtiva : uint8_t {
    NENHUMA,
    RADIO,
    ALARME_RADIO,
    ALARME
};

Audio* audio = nullptr;

SemaphoreHandle_t mutexStatus = nullptr;
std::atomic<bool> pcm5102aAtivo{false};
std::atomic<uint8_t> eventosAudioPendentes{0};
uint8_t volumeDesejado = VOLUME_PADRAO;
std::atomic<uint8_t> atenuacaoRadioWebDb{0};
std::atomic<int8_t> atenuacaoPcm5102aDb{
    ATENUACAO_DIGITAL_PCM5102A_DB
};

float curvaVolumeRadioWeb(float proporcao) {
    if (proporcao < 0.0f) proporcao = 0.0f;
    if (proporcao > 1.0f) proporcao = 1.0f;

    // Mesma curva padrão da versão instalada da ESP32-audioI2S, apenas com
    // o deslocamento adicional escolhido para a fonte Rádio Web e a atenuação
    // digital configurável do PCM5102A.
    float volumeDb =
        -112.0f * proporcao * proporcao * proporcao +
        172.0f * proporcao * proporcao -
        60.0f +
        static_cast<float>(atenuacaoPcm5102aDb.load(
            std::memory_order_acquire
        )) -
        static_cast<float>(atenuacaoRadioWebDb.load(
            std::memory_order_acquire
        ));
    if (volumeDb < -60.0f) volumeDb = -60.0f;
    if (volumeDb > 0.0f) volumeDb = 0.0f;
    return volumeDb;
}

StatusAudio statusAudio;

char nomeDesejado[TAMANHO_NOME_RADIO] = "";
char urlDesejada[TAMANHO_URL_RADIO] = "";

uint32_t inicioBufferizacao = 0;
uint32_t proximaTentativa = 0;
uint32_t ultimaAmostraStatus = 0;
uint8_t falhasConsecutivas = 0;
FonteAudioAtiva fonteAudioAtiva =
    FonteAudioAtiva::NENHUMA;

enum EventoAudioPendente : uint8_t {
    EVENTO_STREAM_PRONTO = 1U << 0,
    EVENTO_STREAM_LENTO = 1U << 1,
    EVENTO_STREAM_PERDIDO = 1U << 2,
    EVENTO_FIM = 1U << 3
};

void definirUsoPcm5102a(bool ativo) {
    definirFonteAmplificadorTpa2016d2(
        FonteAmplificadorTpa2016d2::PCM5102A,
        ativo
    );
}
FonteAudioAtiva fonteRadioDesejada =
    FonteAudioAtiva::RADIO;

bool bloquearStatus(
    TickType_t espera = pdMS_TO_TICKS(20)
) {
    return
        mutexStatus != nullptr &&
        xSemaphoreTake(
            mutexStatus,
            espera
        ) == pdTRUE;
}

void liberarStatus() {
    xSemaphoreGive(mutexStatus);
}

void copiarTexto(
    char* destino,
    size_t tamanho,
    const char* origem
) {
    if (
        destino == nullptr ||
        tamanho == 0
    ) {
        return;
    }

    strlcpy(
        destino,
        origem != nullptr ? origem : "",
        tamanho
    );
}

void definirEstado(
    EstadoAudio estado
) {
    if (!bloquearStatus()) {
        return;
    }

    statusAudio.estado = estado;
    ativarMedidor(estado == EstadoAudio::TOCANDO && fonteAudioAtiva != FonteAudioAtiva::ALARME);

    liberarStatus();
}

void definirErro(
    const char* erro
) {
    if (!bloquearStatus()) {
        return;
    }

    copiarTexto(
        statusAudio.ultimoErro,
        sizeof(statusAudio.ultimoErro),
        erro
    );

    liberarStatus();
}

void limparErro() {
    definirErro("");
}

void atualizarStatusAlarme(
    bool ativo,
    bool arquivoSolicitado,
    bool arquivoDisponivel,
    bool somPadrao,
    bool radio = false
) {
    if (!bloquearStatus()) {
        return;
    }

    statusAudio.alarmeAtivo = ativo;
    statusAudio.arquivoAlarmeSolicitado = arquivoSolicitado;
    statusAudio.arquivoAlarmeDisponivel = arquivoDisponivel;
    statusAudio.somPadraoAlarme = somPadrao;
    statusAudio.radioAlarme = radio;

    liberarStatus();
}

void limparStatusAlarme() {
    atualizarStatusAlarme(false, false, false, false);
}

void marcarAlarmeInativo() {
    if (!bloquearStatus()) {
        return;
    }

    statusAudio.alarmeAtivo = false;

    liberarStatus();
}

void atualizarRadioStatus(
    const char* nome
) {
    if (!bloquearStatus()) {
        return;
    }

    copiarTexto(
        statusAudio.radio,
        sizeof(statusAudio.radio),
        nome
    );

    statusAudio.titulo[0] = '\0';
    statusAudio.bitrate = 0;
    statusAudio.bufferBytes = 0;
    statusAudio.bufferTotalBytes = 0;
    statusAudio.bufferMilissegundos = 0;
    statusAudio.codec[0] = '\0';

    liberarStatus();
}

uint32_t calcularEsperaReconexao() {
    static constexpr uint32_t ESPERAS_MS[] = {
        1000,
        2000,
        5000,
        10000,
        30000
    };

    size_t indice =
        falhasConsecutivas == 0
            ? 0
            : falhasConsecutivas - 1;

    if (
        indice >=
        sizeof(ESPERAS_MS) /
            sizeof(ESPERAS_MS[0])
    ) {
        indice =
            sizeof(ESPERAS_MS) /
                sizeof(ESPERAS_MS[0]) -
            1;
    }

    return ESPERAS_MS[indice];
}

void agendarReconexao(
    const char* motivo
) {
    if (urlDesejada[0] == '\0') {
        if (fonteAudioAtiva == FonteAudioAtiva::ALARME) {
            marcarAlarmeInativo();
        }

        fonteAudioAtiva = FonteAudioAtiva::NENHUMA;
        definirEstado(
            EstadoAudio::PARADO
        );

        return;
    }

    if (falhasConsecutivas < UINT8_MAX) {
        falhasConsecutivas++;
    }

    proximaTentativa =
        millis() +
        calcularEsperaReconexao();

    definirErro(motivo);
    definirEstado(
        EstadoAudio::RECONECTANDO
    );
}

void registrarTentativaReconexao() {
    if (!bloquearStatus()) {
        return;
    }

    statusAudio.tentativasReconexao++;

    liberarStatus();
}

void conectarAgora(
    bool reconexao
) {
    if (urlDesejada[0] == '\0') {
        return;
    }

    if (reconexao) {
        registrarTentativaReconexao();
    }

    proximaTentativa = 0;
    definirEstado(
        reconexao
            ? EstadoAudio::RECONECTANDO
            : EstadoAudio::CONECTANDO
    );

    fonteAudioAtiva = fonteRadioDesejada;

    bool conectado =
        audio->connecttohost(
            urlDesejada
        );

    if (!conectado) {
        agendarReconexao(
            "Falha ao abrir a conexao da radio"
        );

        return;
    }

    inicioBufferizacao = millis();

    definirEstado(
        EstadoAudio::BUFFERIZANDO
    );
}

void abrirArquivoAlarmeAgora(
    const char* caminho,
    uint8_t volume
) {
    bool arquivoSolicitado =
        caminho != nullptr && caminho[0] != '\0';
    bool arquivoDisponivel = false;

    nomeDesejado[0] = '\0';
    urlDesejada[0] = '\0';
    proximaTentativa = 0;
    fonteAudioAtiva = FonteAudioAtiva::NENHUMA;

    atualizarRadioStatus(
        arquivoSolicitado
            ? caminho
            : CAMINHO_SOM_PADRAO_ALARME
    );
    atualizarStatusAlarme(
        true,
        arquivoSolicitado,
        false,
        !arquivoSolicitado
    );
    limparErro();
    definirEstado(EstadoAudio::BUFFERIZANDO);

    audio->stopSong();
    eventosAudioPendentes.store(0, std::memory_order_release);
    audio->setVolume(volume);
    vTaskDelay(pdMS_TO_TICKS(20));

    if (arquivoSolicitado) {
        Serial.print("Alarme: arquivo indisponivel; usando padrao: ");
        Serial.println(caminho);
        audio->stopSong();
        vTaskDelay(pdMS_TO_TICKS(20));
    }

    bool somPadraoAberto =
        FFat.exists(CAMINHO_SOM_PADRAO_ALARME) &&
        audio->connecttoFS(
            FFat,
            CAMINHO_SOM_PADRAO_ALARME
        );

    if (!somPadraoAberto) {
        fonteAudioAtiva = FonteAudioAtiva::NENHUMA;
        atualizarStatusAlarme(
            false,
            arquivoSolicitado,
            arquivoDisponivel,
            false
        );
        definirErro("Som padrao do alarme indisponivel");
        definirEstado(EstadoAudio::ERRO);
        return;
    }

    fonteAudioAtiva = FonteAudioAtiva::ALARME;
    inicioBufferizacao = 0;
    atualizarRadioStatus(CAMINHO_SOM_PADRAO_ALARME);
    atualizarStatusAlarme(
        true,
        arquivoSolicitado,
        arquivoDisponivel,
        true
    );
    definirEstado(EstadoAudio::TOCANDO);
}

void marcarStreamPronto() {
    falhasConsecutivas = 0;
    proximaTentativa = 0;
    inicioBufferizacao = 0;
    limparErro();
    definirEstado(
        EstadoAudio::TOCANDO
    );
}

void registrarFluxoLento() {
    if (!bloquearStatus()) {
        return;
    }

    statusAudio.eventosFluxoLento++;

    liberarStatus();
}

uint32_t calcularDuracaoBufferMs(
    uint32_t preenchido,
    uint32_t bitrate
) {
    if (bitrate == 0) {
        return 0;
    }

    return static_cast<uint32_t>(
        static_cast<uint64_t>(preenchido) *
        8000ULL /
        bitrate
    );
}

void registrarBitrate(
    const char* texto
) {
    uint32_t bitrate =
        texto != nullptr
            ? strtoul(
                texto,
                nullptr,
                10
            )
            : 0;

    if (!bloquearStatus()) {
        return;
    }

    statusAudio.bitrate = bitrate;

    liberarStatus();
}

void registrarTitulo(
    const char* titulo
) {
    if (!bloquearStatus()) {
        return;
    }

    copiarTexto(
        statusAudio.titulo,
        sizeof(statusAudio.titulo),
        titulo
    );

    liberarStatus();
}

void registrarNomeEstacao(
    const char* nome
) {
    if (!bloquearStatus()) {
        return;
    }

    if (
        nome != nullptr &&
        nome[0] != '\0'
    ) {
        copiarTexto(
            statusAudio.radio,
            sizeof(statusAudio.radio),
            nome
        );
    }

    liberarStatus();
}

void sinalizarEventoAudio(uint8_t evento) {
    eventosAudioPendentes.fetch_or(
        evento,
        std::memory_order_release
    );
}

void tratarEventoAudio(
    Audio::msg_t evento
) {
    const char* mensagem =
        evento.msg != nullptr
            ? evento.msg
            : "";

    switch (evento.e) {
        case Audio::evt_info:
            if (
                strncmp(
                    mensagem,
                    "next URL:",
                    9
                ) != 0
            ) {
                Serial.print("Audio: ");
                Serial.println(mensagem);
            }

            if (
                strstr(
                    mensagem,
                    "stream ready"
                ) != nullptr
            ) {
                sinalizarEventoAudio(EVENTO_STREAM_PRONTO);
            } else if (
                strstr(
                    mensagem,
                    "slow stream"
                ) != nullptr
            ) {
                sinalizarEventoAudio(EVENTO_STREAM_LENTO);
            } else if (
                strstr(
                    mensagem,
                    "Stream lost"
                ) != nullptr
            ) {
                sinalizarEventoAudio(EVENTO_STREAM_PERDIDO);
            }

            break;

        case Audio::evt_log:
            Serial.print("Audio log: ");
            Serial.println(mensagem);
            definirErro(mensagem);
            break;

        case Audio::evt_bitrate:
            registrarBitrate(mensagem);
            break;

        case Audio::evt_name:
            registrarNomeEstacao(mensagem);
            break;

        case Audio::evt_streamtitle:
            registrarTitulo(mensagem);
            break;

        case Audio::evt_eof:
            sinalizarEventoAudio(EVENTO_FIM);
            break;

        default:
            break;
    }
}

void manterLinhasI2sEmNivelBaixo() {
    // Sem BCK e LRCK o PCM5102A entra no power-down automático. Fixar também
    // DIN em zero evita que as linhas deixadas pelo periférico flutuem.
    digitalWrite(PCM5102A.pinoBclk, LOW);
    digitalWrite(PCM5102A.pinoLrclk, LOW);
    digitalWrite(PCM5102A.pinoDados, LOW);
    pinMode(PCM5102A.pinoBclk, OUTPUT);
    pinMode(PCM5102A.pinoLrclk, OUTPUT);
    pinMode(PCM5102A.pinoDados, OUTPUT);
}

bool iniciarPcm5102aAgora(int volume) {
    if (audio != nullptr) {
        audio->setMute(false);
        audio->setVolume(volume);
        pcm5102aAtivo.store(true, std::memory_order_release);
        return true;
    }

    manterLinhasI2sEmNivelBaixo();

    audio = new (std::nothrow) Audio();
    if (audio == nullptr) {
        definirErro("Sem memoria para iniciar decoder de audio");
        return false;
    }

    Audio::audio_info_callback = tratarEventoAudio;
    // O Estúdio usa a medição integrada ao laço de filtros e ganho.
    audio->settings.VU_LEVEL = false;
    audio->settings.IIR_FILTER = false;
    audio->setAudioTaskCore(NUCLEO_DECODIFICADOR_AUDIO);

    if (!audio->setPinout(
        PCM5102A.pinoBclk,
        PCM5102A.pinoLrclk,
        PCM5102A.pinoDados
    )) {
        delete audio;
        audio = nullptr;
        manterLinhasI2sEmNivelBaixo();
        definirErro("Falha ao inicializar I2S ou PSRAM");
        return false;
    }

    audio->setVolumeCurve(curvaVolumeRadioWeb);
    audio->setMute(false);
    audio->setVolume(volume);
    pcm5102aAtivo.store(true, std::memory_order_release);

    return true;
}

void desligarPcm5102aAgora() {
    pcm5102aAtivo.store(false, std::memory_order_release);

    if (audio != nullptr) {
        audio->setMute(true);
        delete audio;
        audio = nullptr;
    }

    eventosAudioPendentes.store(0, std::memory_order_release);

    manterLinhasI2sEmNivelBaixo();

    Serial.println(
        "Audio web desligado: decoder destruido, I2S removido e pinos em LOW."
    );
}

void atualizarAmostraStatus() {
    uint32_t agora = millis();

    if (
        agora - ultimaAmostraStatus <
        INTERVALO_AMOSTRA_STATUS_MS
    ) {
        return;
    }

    ultimaAmostraStatus = agora;

    uint32_t preenchido =
        audio->inBufferFilled();

    uint32_t total =
        audio->getInBufferSize();

    uint32_t bitrate =
        audio->getBitRate();

    uint32_t bufferMs =
        calcularDuracaoBufferMs(
            preenchido,
            bitrate
        );

    const char* codec =
        audio->getCodecname();

    if (!bloquearStatus()) {
        return;
    }

    statusAudio.bufferBytes =
        preenchido;

    statusAudio.bufferTotalBytes =
        total;

    statusAudio.bufferMilissegundos =
        bufferMs;

    if (bitrate > 0) {
        statusAudio.bitrate = bitrate;
    }

    copiarTexto(
        statusAudio.codec,
        sizeof(statusAudio.codec),
        codec
    );

    statusAudio.stackMinimoBytes =
        audio->getHighWatermark();

    liberarStatus();
}

void processarEventosAudioPendentes() {
    const uint8_t eventos = eventosAudioPendentes.exchange(
        0,
        std::memory_order_acq_rel
    );

    if ((eventos & EVENTO_STREAM_PRONTO) != 0) {
        marcarStreamPronto();
    }
    if (
        (eventos & EVENTO_STREAM_LENTO) != 0 &&
        (
            fonteAudioAtiva == FonteAudioAtiva::RADIO ||
            fonteAudioAtiva == FonteAudioAtiva::ALARME_RADIO
        )
    ) {
        registrarFluxoLento();
    }
    if ((eventos & EVENTO_STREAM_PERDIDO) != 0) {
        if (audio != nullptr && audio->isRunning()) {
            inicioBufferizacao = millis();
            definirEstado(EstadoAudio::BUFFERIZANDO);
        } else {
            agendarReconexao("Fluxo da radio perdido");
        }
    }
    if ((eventos & EVENTO_FIM) == 0) {
        return;
    }

    if (
        fonteAudioAtiva == FonteAudioAtiva::RADIO ||
        fonteAudioAtiva == FonteAudioAtiva::ALARME_RADIO
    ) {
        agendarReconexao("Fim inesperado do fluxo");
    } else if (fonteAudioAtiva == FonteAudioAtiva::ALARME) {
        fonteAudioAtiva = FonteAudioAtiva::NENHUMA;
        marcarAlarmeInativo();
        definirEstado(EstadoAudio::PARADO);
        Serial.println("Alarme: ciclo de audio finalizado.");
    }
}

void supervisionarAudio() {
    uint32_t agora = millis();
    EstadoAudio estado = obterEstadoAudio();

    if (
        estado ==
            EstadoAudio::RECONECTANDO &&
        proximaTentativa != 0 &&
        static_cast<int32_t>(
            agora - proximaTentativa
        ) >= 0
    ) {
        if (WiFi.status() != WL_CONNECTED) {
            proximaTentativa =
                agora + 1000;

            definirErro(
                "Aguardando o Wi-Fi reconectar"
            );

            return;
        }

        conectarAgora(true);

        return;
    }

    if (
        (
            estado ==
                EstadoAudio::CONECTANDO ||
            estado ==
                EstadoAudio::BUFFERIZANDO
        ) &&
        inicioBufferizacao != 0 &&
        agora - inicioBufferizacao >=
            TEMPO_LIMITE_BUFFERIZACAO_MS
    ) {
        audio->stopSong();

        agendarReconexao(
            "Tempo limite ao preparar a radio"
        );

        return;
    }

    if (
        (
            estado ==
                EstadoAudio::TOCANDO ||
            estado ==
                EstadoAudio::BUFFERIZANDO
        ) &&
        !audio->isRunning()
    ) {
        agendarReconexao(
            "Conexao de audio encerrada"
        );

        return;
    }

}

void prepararRadioAgora(
    const char* nome,
    const char* url,
    FonteAudioAtiva fonte,
    uint8_t volume
) {
    fonteRadioDesejada = fonte;
    copiarTexto(nomeDesejado, sizeof(nomeDesejado), nome);
    copiarTexto(urlDesejada, sizeof(urlDesejada), url);
    falhasConsecutivas = 0;
    proximaTentativa = 0;
    eventosAudioPendentes.store(0, std::memory_order_release);

    const bool radioDeAlarme = fonte == FonteAudioAtiva::ALARME_RADIO;
    if (radioDeAlarme) {
        audio->setVolume(volume);
        atualizarStatusAlarme(true, false, false, false, true);
    } else {
        limparStatusAlarme();
    }

    atualizarRadioStatus(nomeDesejado);
    limparErro();
    conectarAgora(false);
}

void pararAudioAgora() {
    limparStatusAlarme();
    nomeDesejado[0] = '\0';
    urlDesejada[0] = '\0';
    proximaTentativa = 0;
    falhasConsecutivas = 0;
    fonteAudioAtiva = FonteAudioAtiva::NENHUMA;
    eventosAudioPendentes.store(0, std::memory_order_release);

    if (audio != nullptr) {
        audio->stopSong();
    }
    eventosAudioPendentes.store(0, std::memory_order_release);
    definirEstado(EstadoAudio::PARADO);
}

}

bool iniciarAudio(int volume, bool iniciarDesligado) {
    if (mutexStatus != nullptr) {
        return true;
    }

    audio_diag::setDetailed(DIAGNOSTICO_DETALHADO);
    mutexStatus = xSemaphoreCreateMutex();
    if (mutexStatus == nullptr) {
        Serial.println("Falha ao criar a protecao do estado de audio.");
        return false;
    }

    const int volumeLimitado = constrain(
        volume,
        VOLUME_MINIMO,
        VOLUME_MAXIMO
    );
    volumeDesejado = static_cast<uint8_t>(volumeLimitado);

    if (!iniciarDesligado) {
        definirUsoPcm5102a(true);
    }

    if (!iniciarDesligado && !iniciarPcm5102aAgora(volumeLimitado)) {
        definirUsoPcm5102a(false);
        definirEstado(
            EstadoAudio::ERRO
        );

        Serial.println(
            "Falha ao inicializar I2S ou PSRAM."
        );

        vSemaphoreDelete(mutexStatus);
        mutexStatus = nullptr;

        return false;
    }

    if (iniciarDesligado) {
        manterLinhasI2sEmNivelBaixo();
    }

    definirEstado(
        iniciarDesligado
            ? EstadoAudio::DESLIGADO
            : EstadoAudio::PARADO
    );

    if (audio != nullptr) {
        Serial.printf(
            "Audio cooperativo iniciado. Biblioteca %s, volume %d.\n",
            audio->getVersion(),
            volumeLimitado
        );
    } else {
        Serial.println(
            "Audio cooperativo pronto em standby; decoder e I2S desligados."
        );
    }

    return true;
}

void processarAudio() {
    if (audio == nullptr) {
        return;
    }

    audio->loop();
    processarEventosAudioPendentes();
    supervisionarAudio();
    atualizarAmostraStatus();
    delay(1);
}

bool tocarRadio(
    const String& nome,
    const String& url
) {
    if (
        !dadosRadioValidos(
            nome.c_str(),
            url.c_str()
        )
    ) {
        definirErro(
            "Nome ou URL da radio invalido"
        );

        return false;
    }

    if (audio == nullptr) {
        definirErro("Decoder de audio desligado");
        return false;
    }

    prepararRadioAgora(
        nome.c_str(),
        url.c_str(),
        FonteAudioAtiva::RADIO,
        volumeDesejado
    );
    return true;
}

bool tocarRadioAlarme(
    const String& nome,
    const String& url,
    int volume
) {
    if (!dadosRadioValidos(nome.c_str(), url.c_str())) {
        definirErro("Nome ou URL da radio do alarme invalido");
        return false;
    }

    if (audio == nullptr) {
        definirErro("Decoder de audio desligado");
        return false;
    }

    prepararRadioAgora(
        nome.c_str(),
        url.c_str(),
        FonteAudioAtiva::ALARME_RADIO,
        static_cast<uint8_t>(
            constrain(volume, VOLUME_MINIMO, VOLUME_MAXIMO)
        )
    );
    return true;
}

bool tocarArquivoAlarme(
    const String& caminho,
    int volume
) {
    if (caminho.length() > 0) {
        definirErro("Caminho do alarme invalido");
        return false;
    }

    if (audio == nullptr) {
        definirErro("Decoder de audio desligado");
        return false;
    }

    falhasConsecutivas = 0;
    proximaTentativa = 0;
    eventosAudioPendentes.store(0, std::memory_order_release);
    abrirArquivoAlarmeAgora(
        caminho.c_str(),
        static_cast<uint8_t>(
            constrain(volume, VOLUME_MINIMO, VOLUME_MAXIMO)
        )
    );
    return true;
}

bool pararAudio() {
    if (audio == nullptr) {
        return true;
    }
    pararAudioAgora();
    return true;
}

bool suspenderAudio() {
    if (!pcm5102aAtivo.load(std::memory_order_acquire)) {
        manterLinhasI2sEmNivelBaixo();
        definirUsoPcm5102a(false);
        return true;
    }

    pararAudioAgora();
    desligarPcm5102aAgora();
    atualizarRadioStatus("");
    definirEstado(EstadoAudio::DESLIGADO);
    definirUsoPcm5102a(false);
    return true;
}

bool retomarAudio(int volume) {
    if (mutexStatus == nullptr) {
        return false;
    }

    volumeDesejado = static_cast<uint8_t>(
        constrain(volume, VOLUME_MINIMO, VOLUME_MAXIMO)
    );
    definirUsoPcm5102a(true);
    const bool inicializado = iniciarPcm5102aAgora(volumeDesejado);
    if (!inicializado) {
        definirUsoPcm5102a(false);
        definirEstado(EstadoAudio::ERRO);
        Serial.println("Falha ao recriar decoder e I2S.");
        return false;
    }

    eventosAudioPendentes.store(0, std::memory_order_release);
    definirEstado(EstadoAudio::PARADO);
    return true;
}

void alterarVolumeAudio(int volume) {
    volumeDesejado = static_cast<uint8_t>(
        constrain(volume, VOLUME_MINIMO, VOLUME_MAXIMO)
    );
    if (audio != nullptr) {
        audio->setVolume(volumeDesejado);
    }
}

bool definirMuteAudio(bool mutado) {
    if (!pcm5102aAtivo.load(std::memory_order_acquire)) {
        return false;
    }

    audio->setMute(mutado);
    return true;
}

void configurarAtenuacaoRadioWeb(uint8_t atenuacaoDb) {
    atenuacaoRadioWebDb.store(
        min(atenuacaoDb, ATENUACAO_MAXIMA_DB),
        std::memory_order_release
    );

    if (audio != nullptr) {
        audio->setVolume(volumeDesejado);
    }
}

void configurarAtenuacaoPcm5102a(int8_t atenuacaoDb) {
    atenuacaoPcm5102aDb.store(
        static_cast<int8_t>(constrain(
            static_cast<int>(atenuacaoDb),
            static_cast<int>(ATENUACAO_DIGITAL_PCM5102A_MINIMA_DB),
            0
        )),
        std::memory_order_release
    );

    if (audio != nullptr) {
        audio->setVolume(volumeDesejado);
    }
}

bool pcm5102aEstaAtivo() {
    return pcm5102aAtivo.load(
        std::memory_order_acquire
    );
}

EstadoAudio obterEstadoAudio() {
    EstadoAudio estado =
        EstadoAudio::DESLIGADO;

    if (!bloquearStatus()) {
        return estado;
    }

    estado = statusAudio.estado;

    liberarStatus();

    return estado;
}

StatusAudio obterStatusAudio() {
    StatusAudio copia;

    if (!bloquearStatus()) {
        return copia;
    }

    copia = statusAudio;

    liberarStatus();

    return copia;
}

const char* obterTextoEstadoAudio(
    EstadoAudio estado
) {
    switch (estado) {
        case EstadoAudio::DESLIGADO:
            return "desligado";

        case EstadoAudio::PARADO:
            return "parado";

        case EstadoAudio::CONECTANDO:
            return "conectando";

        case EstadoAudio::BUFFERIZANDO:
            return "bufferizando";

        case EstadoAudio::TOCANDO:
            return "tocando";

        case EstadoAudio::RECONECTANDO:
            return "reconectando";

        case EstadoAudio::ERRO:
            return "erro";
    }

    return "desconhecido";
}

namespace {

constexpr uint32_t TAXA_SOM_PADRAO_HZ = 16000;
constexpr uint32_t DURACAO_SOM_PADRAO_MS = 1000;
constexpr uint32_t AMOSTRAS_SOM_PADRAO =
    TAXA_SOM_PADRAO_HZ * DURACAO_SOM_PADRAO_MS / 1000;
constexpr uint32_t TAMANHO_SOM_PADRAO =
    44 + AMOSTRAS_SOM_PADRAO * 2;

void escreverUint16(File& arquivo, uint16_t valor) {
    uint8_t bytes[] = {
        static_cast<uint8_t>(valor & 0xFF),
        static_cast<uint8_t>((valor >> 8) & 0xFF)
    };

    arquivo.write(bytes, sizeof(bytes));
}

void escreverUint32(File& arquivo, uint32_t valor) {
    uint8_t bytes[] = {
        static_cast<uint8_t>(valor & 0xFF),
        static_cast<uint8_t>((valor >> 8) & 0xFF),
        static_cast<uint8_t>((valor >> 16) & 0xFF),
        static_cast<uint8_t>((valor >> 24) & 0xFF)
    };

    arquivo.write(bytes, sizeof(bytes));
}

bool somPadraoValido() {
    File arquivo = FFat.open(CAMINHO_SOM_PADRAO_ALARME, FILE_READ);

    if (!arquivo || arquivo.size() != TAMANHO_SOM_PADRAO) {
        arquivo.close();
        return false;
    }

    char assinatura[12] = {};
    bool leuAssinatura = arquivo.readBytes(
        assinatura,
        sizeof(assinatura)
    ) == sizeof(assinatura);

    arquivo.close();

    return
        leuAssinatura &&
        memcmp(assinatura, "RIFF", 4) == 0 &&
        memcmp(assinatura + 8, "WAVE", 4) == 0;
}

bool gerarSomPadrao() {
    FFat.remove(CAMINHO_SOM_PADRAO_ALARME);

    File arquivo = FFat.open(
        CAMINHO_SOM_PADRAO_ALARME,
        FILE_WRITE
    );

    if (!arquivo) {
        return false;
    }

    arquivo.write(reinterpret_cast<const uint8_t*>("RIFF"), 4);
    escreverUint32(arquivo, TAMANHO_SOM_PADRAO - 8);
    arquivo.write(reinterpret_cast<const uint8_t*>("WAVEfmt "), 8);
    escreverUint32(arquivo, 16);
    escreverUint16(arquivo, 1);
    escreverUint16(arquivo, 1);
    escreverUint32(arquivo, TAXA_SOM_PADRAO_HZ);
    escreverUint32(arquivo, TAXA_SOM_PADRAO_HZ * 2);
    escreverUint16(arquivo, 2);
    escreverUint16(arquivo, 16);
    arquivo.write(reinterpret_cast<const uint8_t*>("data"), 4);
    escreverUint32(arquivo, AMOSTRAS_SOM_PADRAO * 2);

    constexpr size_t AMOSTRAS_POR_BLOCO = 256;
    uint8_t bloco[AMOSTRAS_POR_BLOCO * 2];
    uint32_t amostraAtual = 0;

    while (amostraAtual < AMOSTRAS_SOM_PADRAO) {
        size_t quantidade = min(
            static_cast<uint32_t>(AMOSTRAS_POR_BLOCO),
            AMOSTRAS_SOM_PADRAO - amostraAtual
        );

        for (size_t indice = 0; indice < quantidade; indice++) {
            uint32_t instante = amostraAtual + indice;
            uint32_t milissegundos =
                instante * 1000 / TAXA_SOM_PADRAO_HZ;
            float frequencia = 0.0F;

            if (milissegundos < 180) {
                frequencia = 880.0F;
            } else if (
                milissegundos >= 300 &&
                milissegundos < 480
            ) {
                frequencia = 1046.5F;
            }

            int16_t valor = 0;

            if (frequencia > 0.0F) {
                constexpr float DOIS_PI = 6.28318530718F;
                float fase =
                    DOIS_PI * frequencia * instante /
                    TAXA_SOM_PADRAO_HZ;
                valor = static_cast<int16_t>(sinf(fase) * 9000.0F);
            }

            bloco[indice * 2] =
                static_cast<uint8_t>(valor & 0xFF);
            bloco[indice * 2 + 1] =
                static_cast<uint8_t>((valor >> 8) & 0xFF);
        }

        if (
            arquivo.write(bloco, quantidade * 2) !=
            quantidade * 2
        ) {
            arquivo.close();
            FFat.remove(CAMINHO_SOM_PADRAO_ALARME);
            return false;
        }

        amostraAtual += quantidade;
    }

    arquivo.flush();
    arquivo.close();
    return somPadraoValido();
}

}

bool garantirSomPadraoAlarme() {
    return somPadraoValido() || gerarSomPadrao();
}
