#include "src/rede/diagnostico.h"

#include <ArduinoJson.h>
#include <AudioDiagnostics.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <WiFi.h>

#include "src/nucleo/alarmes.h"
#include "src/audio/audio_radio.h"
#include "src/audio/chime.h"
#include "src/nucleo/configuracao.h"
#include "src/audio/dfplayer.h"
#include "src/nucleo/relogio.h"
#include "src/perifericos/sensor_clima.h"
#include "src/render/display_radio.h"

namespace {

    // O loop principal também atende a API. Não é necessária outra tarefa.
    uint32_t janelaCpuUs = 0;
    float ociosidade[2]{};

    void atualizarOciosidade(uint32_t agoraMs) {
#if CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS && CONFIG_FREERTOS_RUN_TIME_STATS_USING_ESP_TIMER && !CONFIG_FREERTOS_SMP
        static uint32_t anteriorMs = 0;
        static uint32_t anteriorUs = 0;
        static uint32_t ociosoAnterior[2]{};
        static bool iniciou = false;
        if (iniciou && agoraMs - anteriorMs < 1000) return;

        // Diferenças sem sinal preservam o intervalo na virada dos contadores.
        const uint32_t agoraUs = micros();
        const uint32_t intervaloUs = agoraUs - anteriorUs;
        for (int nucleo = 0; nucleo < 2; ++nucleo) {
            const uint32_t ocioso = ulTaskGetIdleRunTimeCounterForCore(nucleo);
            const uint32_t delta = ocioso - ociosoAnterior[nucleo];
            if (iniciou && intervaloUs)
                ociosidade[nucleo] = delta >= intervaloUs ? 100.f : 100.f * delta / intervaloUs;
            ociosoAnterior[nucleo] = ocioso;
        }
        janelaCpuUs = iniciou ? intervaloUs : 0;
        anteriorUs = agoraUs;
        anteriorMs = agoraMs;
        iniciou = true;
#else
        (void)agoraMs;
#endif
    }

    void registrarTemperaturaEMemoria() {
        Serial.printf(
            "Temperatura: %.1f °C\n",
            temperatureRead()
        );
        Serial.printf(
            "RAM livre: %u KB\n",
            ESP.getFreeHeap() / 1024
        );
        Serial.printf(
            "Menor RAM livre: %u KB\n",
            ESP.getMinFreeHeap() / 1024
        );
        Serial.printf(
            "Maior bloco RAM: %u KB\n",
            ESP.getMaxAllocHeap() / 1024
        );
        Serial.printf(
            "PSRAM livre: %u KB\n",
            ESP.getFreePsram() / 1024
        );
        Serial.printf(
            "Maior bloco PSRAM: %u KB\n",
            ESP.getMaxAllocPsram() / 1024
        );
    }

    void registrarConexaoWifi() {
        if (WiFi.status() != WL_CONNECTED) {
            Serial.println("Wi-Fi: desconectado");
            return;
        }

        Serial.printf(
            "Wi-Fi: %d dBm | BSSID: %s | Canal: %d\n",
            WiFi.RSSI(),
            WiFi.BSSIDstr().c_str(),
            WiFi.channel()
        );
    }

    void registrarAudio() {
        StatusAudio statusAudio = obterStatusAudio();

        const uint32_t total =
            statusAudio.bufferTotalBytes;

        const uint32_t ocupado =
            statusAudio.bufferBytes;

        const uint32_t livre =
            total >= ocupado ? total - ocupado : 0;

        const float percentual =
            total > 0
                ? ocupado * 100.0f / total
                : 0.0f;

        Serial.printf(
            "Audio: %s | Buffer: %lu ms | Bitrate: %lu | "
            "Fluxo lento: %lu | Reconexoes: %lu | "
            "Pilha livre min.: %lu bytes\n",
            obterTextoEstadoAudio(statusAudio.estado),
            (unsigned long)statusAudio.bufferMilissegundos,
            (unsigned long)statusAudio.bitrate,
            (unsigned long)statusAudio.eventosFluxoLento,
            (unsigned long)statusAudio.tentativasReconexao,
            (unsigned long)statusAudio.stackMinimoBytes
        );

        Serial.printf(
            "Buffer fisico: %lu / %lu bytes (%.1f%%) | "
            "Livre: %lu bytes\n",
            (unsigned long)ocupado,
            (unsigned long)total,
            percentual,
            (unsigned long)livre
        );
    }

    void registrarPresencaRtc() {
        Serial.printf(
            "RTC: %s\n",
            relogioRtcRespondendo()
                ? "presente e respondendo"
                : "ausente ou sem resposta"
        );
    }

    void registrarAlarmes() {
        StatusAlarmes alarmes = obterStatusAlarmes();
        StatusAudio audio = obterStatusAudio();

        const char* origemSom = "inativo";

        if (audio.alarmeAtivo) {
            if (audio.radioAlarme) {
                origemSom = "radio web";
            } else {
                origemSom = "padrao";
            }
        }

        Serial.printf(
            "Alarmes: %u/%u ativos | Som padrao: %s | Audio: %s\n",
            static_cast<unsigned int>(alarmes.quantidadeAtivos),
            static_cast<unsigned int>(alarmes.quantidade),
            alarmes.somPadraoDisponivel
                ? "disponivel"
                : "indisponivel",
            origemSom
        );
    }

    void registrarChime() {
        ConfiguracaoChime chime = obterConfiguracaoChime();
        EstadoDfPlayer dfPlayer = obterEstadoDfPlayer();

        Serial.printf(
            "CHIME DEBUG telemetria: %s | Intervalo: %u min | Som: %03u | Volume: %u/%u | "
            "DFPlayer: %s | Uso: %u | Erro: %u\n",
            chime.ativo ? "ativo" : "inativo",
            static_cast<unsigned>(chime.intervaloMinutos),
            static_cast<unsigned>(chime.som),
            static_cast<unsigned>(chime.volume),
            static_cast<unsigned>(VOLUME_MAXIMO),
            obterTextoFaseDfPlayer(dfPlayer.fase),
            static_cast<unsigned>(dfPlayer.uso),
            static_cast<unsigned>(dfPlayer.erro)
        );
    }

#if RADIO_UI_TFT_POC
    void registrarTftPoc() {
        MetricasUiTftPoc tft = obterMetricasUiTftPoc();

        Serial.printf(
            "TFT PoC: %s | Atualizacoes: %lu | Campos: %lu | "
            "Desenho ultimo/medio/max: %lu/%lu/%lu us | "
            "Latencia modelo: %lu ms | Heap: %+ld | PSRAM: %+ld bytes\n",
            tft.disponivel ? "driver inicializado" : "inativo",
            static_cast<unsigned long>(tft.atualizacoes),
            static_cast<unsigned long>(tft.camposRedesenhados),
            static_cast<unsigned long>(tft.duracaoUltimaUs),
            static_cast<unsigned long>(tft.duracaoMediaUs),
            static_cast<unsigned long>(tft.duracaoMaximaUs),
            static_cast<unsigned long>(tft.latenciaUltimaMs),
            static_cast<long>(tft.variacaoHeapBytes),
            static_cast<long>(tft.variacaoPsramBytes)
        );

        Serial.printf(
            "TFT Alarmes encoder->display ultimo/max/p95: %lu/%lu/%lu us (%lu amostras)\n",
            static_cast<unsigned long>(tft.latenciaAlarmesUltimaUs),
            static_cast<unsigned long>(tft.latenciaAlarmesMaximaUs),
            static_cast<unsigned long>(tft.latenciaAlarmesP95Us),
            static_cast<unsigned long>(tft.amostrasLatenciaAlarmes)
        );
    }
#endif

}

void registrarTelemetriaPeriodica() {
    static unsigned long momentoUltimoRegistroMs = 0;

    unsigned long agoraMs = millis();
    atualizarOciosidade(agoraMs);

    if (
        agoraMs - momentoUltimoRegistroMs <
        INTERVALO_TELEMETRIA_SERIAL_MS
    ) {
        return;
    }

    momentoUltimoRegistroMs = agoraMs;

    registrarTemperaturaEMemoria();
    registrarConexaoWifi();
    registrarAudio();
    registrarPresencaRtc();
    registrarAlarmes();
    registrarChime();
#if RADIO_UI_TFT_POC
    registrarTftPoc();
#endif
}

namespace {

    void adicionarDiagnosticoAac(JsonDocument& documento) {
        const auto dados = audio_diag::snapshot();
        JsonObject diag = documento["diagnosticoAac"].to<JsonObject>();
        diag["sessao"] = dados.session;
        JsonObject tempos = diag["tempos"].to<JsonObject>();
        if (dados.frames)
            tempos["decodificacaoMediaUs"] = double(dados.decodeUs) / dados.frames;
        if (dados.processedBlocks) {
            tempos["posDecodificacaoMediaUs"] = double(dados.processingUs) / dados.processedBlocks;
            tempos["i2sMedioPorBlocoUs"] = double(dados.writeUs) / dados.processedBlocks;
        }
        if (dados.writes)
            tempos["i2sMedioPorEscritaUs"] = double(dados.writeUs) / dados.writes;
        tempos["blocosProcessados"] = dados.processedBlocks;
        tempos["decodificacaoTotalUs"] = dados.decodeUs;
        tempos["posDecodificacaoTotalUs"] = dados.processingUs;
        tempos["i2sTotalUs"] = dados.writeUs;
        JsonObject entrada = diag["entrada"].to<JsonObject>();
        entrada["blocos"] = dados.frames;
        entrada["bytesDescartadosSincronizacao"] = dados.skippedBytes;
        entrada["adtsValidos"] = dados.adts;
        entrada["cabecalhosInvalidos"] = dados.invalidHeaders;
        entrada["tamanhosDivergentes"] = dados.lengthMismatch;
        entrada["errosFaad"] = dados.decodeErrors;
        entrada["ultimoErroFaad"] = dados.lastError;
        entrada["maiorTempoDecodificacaoUs"] = dados.decodeMaxUs;

        JsonObject pcm = diag["pcm"].to<JsonObject>();
        pcm["frequenciaHz"] = dados.sampleRate;
        pcm["canais"] = dados.channels;
        pcm["sbr"] = dados.sbr;
        pcm["estereoParametrico"] = bool(dados.ps);
        pcm["formatoDivergente"] = dados.formatMismatch;
        pcm["blocos"] = dados.pcmBlocks;
        pcm["transicoes"] = dados.boundaries;
        pcm["saltosSuspeitos"] = dados.jumps;
        pcm["maiorSalto"] = dados.maxDelta;
        pcm["ultimoSaltoMs"] = dados.lastJumpMs;

        JsonObject saida = diag["i2s"].to<JsonObject>();
        saida["frequenciaHz"] = dados.outputRate;
        saida["quadrosDma"] = dados.dmaFrames;
        saida["escritas"] = dados.writes;
        saida["parciais"] = dados.partial;
        saida["zeroBytes"] = dados.zero;
        saida["timeouts"] = dados.timeouts;
        saida["erros"] = dados.errors;
        saida["desalinhadas"] = dados.unaligned;
        saida["maiorIntervaloUs"] = dados.maxGapUs;
        saida["intervalosLongos"] = dados.longGaps;
        saida["ultimoIntervaloLongoMs"] = dados.lastGapMs;
    }

    void adicionarStatusAudio(
        JsonDocument& documento
    ) {
        StatusAudio statusAudio = obterStatusAudio();

        documento["estado"] =
            obterTextoEstadoAudio(statusAudio.estado);
        documento["radio"] = statusAudio.radio;
        documento["titulo"] = statusAudio.titulo;
        documento["codec"] = statusAudio.codec;
        documento["bitrate"] = statusAudio.bitrate;
        documento["bufferBytes"] =
            statusAudio.bufferBytes;
        documento["bufferTotalBytes"] =
            statusAudio.bufferTotalBytes;
        documento["bufferMilissegundos"] =
            statusAudio.bufferMilissegundos;
        documento["eventosFluxoLento"] =
            statusAudio.eventosFluxoLento;
        documento["tentativasReconexao"] =
            statusAudio.tentativasReconexao;
        documento["stackMinimoBytes"] =
            statusAudio.stackMinimoBytes;
        documento["ultimoErro"] =
            statusAudio.ultimoErro;
        documento["alarmeAtivo"] =
            statusAudio.alarmeAtivo;
        documento["arquivoAlarmeSolicitado"] =
            statusAudio.arquivoAlarmeSolicitado;
        documento["arquivoAlarmeDisponivel"] =
            statusAudio.arquivoAlarmeDisponivel;
        documento["somPadraoAlarme"] =
            statusAudio.somPadraoAlarme;
        documento["radioAlarme"] =
            statusAudio.radioAlarme;
    }

    void adicionarStatusAlarmes(JsonDocument& documento) {
        StatusAlarmes status = obterStatusAlarmes();
        documento["quantidadeAlarmes"] = status.quantidade;
        documento["quantidadeAlarmesAtivos"] =
            status.quantidadeAtivos;
        documento["somPadraoAlarmeDisponivel"] =
            status.somPadraoDisponivel;
    }

    void adicionarStatusDfPlayer(JsonDocument& documento) {
        EstadoDfPlayer estado = obterEstadoDfPlayer();
        CatalogoSonsDfPlayer catalogo = obterCatalogoSonsDfPlayer();

        documento["dfPlayerDisponivel"] = catalogo.disponivel;
        documento["dfPlayerQuantidadeSons"] = catalogo.quantidade;
        documento["dfPlayerFase"] = obterTextoFaseDfPlayer(estado.fase);
        documento["dfPlayerSomAtual"] = estado.somAtual;
        documento["dfPlayerVolumeEquipamento"] =
            estado.volumeEquipamento;
        documento["dfPlayerVolumeModulo"] = estado.volumeModulo;
        documento["dfPlayerAvisosComunicacao"] =
            estado.avisosComunicacao;
        documento["dfPlayerUso"] =
            static_cast<uint8_t>(estado.uso);
    }

    void adicionarStatusChime(JsonDocument& documento) {
        ConfiguracaoChime configuracao = obterConfiguracaoChime();
        EstadoDfPlayer estado = obterEstadoDfPlayer();

        documento["chimeAtivo"] = configuracao.ativo;
        documento["chimeSom"] = configuracao.som;
        documento["chimeVolume"] = configuracao.volume;
        documento["chimeIntervaloMinutos"] =
            configuracao.intervaloMinutos;
        documento["chimeSilencioNoturno"] =
            configuracao.silencioNoturno;
        documento["chimeInicioSilencioHora"] =
            configuracao.inicioSilencioHora;
        documento["chimeFimSilencioHora"] =
            configuracao.fimSilencioHora;
        documento["chimeExecutando"] =
            estado.uso == UsoDfPlayer::CHIME &&
            (
                estado.fase == FaseDfPlayer::INICIANDO ||
                estado.fase == FaseDfPlayer::TOCANDO
            );
    }

    void adicionarStatusWifi(
        JsonDocument& documento
    ) {
        documento["wifiConectado"] =
            WiFi.status() == WL_CONNECTED;
        documento["rssi"] = WiFi.RSSI();
        documento["bssid"] = WiFi.BSSIDstr();
        documento["canalWifi"] = WiFi.channel();
    }

    void adicionarStatusMemoriaEUptime(
        JsonDocument& documento
    ) {
        documento["ramLivre"] = ESP.getFreeHeap();
        documento["maiorBlocoRam"] =
            ESP.getMaxAllocHeap();
        documento["psramLivre"] = ESP.getFreePsram();
        documento["maiorBlocoPsram"] =
            ESP.getMaxAllocPsram();
        documento["uptimeMs"] = millis();
    }

}

String criarStatusSistemaJson() {
    JsonDocument documento;

    adicionarStatusAudio(documento);
    adicionarDiagnosticoAac(documento);
    JsonObject cpu = documento["cpu"].to<JsonObject>();
    cpu["janelaUs"] = janelaCpuUs;
    if (janelaCpuUs) {
        cpu["ociosoCore0Pct"] = ociosidade[0];
        cpu["ociosoCore1Pct"] = ociosidade[1];
    }
    adicionarStatusAlarmes(documento);
    adicionarStatusDfPlayer(documento);
    adicionarStatusChime(documento);
    adicionarStatusWifi(documento);
    adicionarStatusMemoriaEUptime(documento);

    const LeituraSensorClima leitura = obterLeituraSensorClima();
    JsonObject sensor = documento["sensorClima"].to<JsonObject>();
    sensor["valido"] = leitura.disponivel && leitura.valida;
    if (leitura.disponivel && leitura.valida) {
        sensor["temperaturaDecimosC"] = leitura.temperaturaDecimosC;
        sensor["umidadeDecimosRh"] = leitura.umidadeDecimosRh;
    }

    String respostaJson;
    serializeJson(documento, respostaJson);

    return respostaJson;
}
