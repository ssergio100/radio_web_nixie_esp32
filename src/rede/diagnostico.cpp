#include "src/rede/diagnostico.h"

#include <ArduinoJson.h>
#include <AudioDiagnostics.h>
#include <MedidorPcm.h>
#include <atomic>
#include <cmath>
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
    // O DisplayService lê os dois núcleos juntos, sem acessar os contadores do FreeRTOS.
    std::atomic<UsoCpu> usoCpu{UsoCpu{-1, -1}};

    std::atomic<uint16_t> tarefasSolicitadas{0};
    std::atomic<int> cpuTarefas[QUANTIDADE_CAMPOS_CPU]{};
    static_assert(QUANTIDADE_ETAPAS_CPU == audio_diag::TotalEtapas);
    hw_timer_t* timerPerfil = nullptr;
    TaskHandle_t tarefaPerfil = nullptr;
    volatile uint32_t amostras[QUANTIDADE_ETAPAS_CPU]{};

    // A interrupção e a coleta rodam no núcleo do loop. Uma espera por DMA
    // não entra na distribuição quando outra tarefa ocupa o núcleo do áudio.
    void IRAM_ATTR amostrarAudio() {
        if (xTaskGetCurrentTaskHandleForCore(NUCLEO_DECODIFICADOR_AUDIO) != tarefaPerfil) return;
        const unsigned etapa = audio_diag::etapaCpu.load(std::memory_order_relaxed);
        amostras[etapa] = amostras[etapa] + 1;
    }

    void atualizarPerfil(TaskHandle_t tarefa, int decimos) {
        static uint32_t anteriores[QUANTIDADE_ETAPAS_CPU]{};
        const bool mudou = tarefa != tarefaPerfil;
        if (mudou && timerPerfil) {
            timerEnd(timerPerfil);
            timerPerfil = nullptr;
            audio_diag::detalharCpu.store(false);
            tarefaPerfil = nullptr;
        }
        if (tarefa && !timerPerfil) {
            timerPerfil = timerBegin(1000000);
            if (timerPerfil) {
                tarefaPerfil = tarefa;
                audio_diag::detalharCpu.store(true);
                timerAttachInterrupt(timerPerfil, &amostrarAudio);
                timerWrite(timerPerfil, 0);
                // Período diferente do tick e da duração dos blocos de áudio.
                timerAlarm(timerPerfil, 2333, true, 0);
            } else {
                Serial.println("CPU de áudio indisponível: sem temporizador.");
            }
        }
        uint32_t delta[QUANTIDADE_ETAPAS_CPU], total = 0;
        for (unsigned i = 0; i < QUANTIDADE_ETAPAS_CPU; ++i) {
            const uint32_t atual = amostras[i];
            delta[i] = atual - anteriores[i];
            anteriores[i] = atual;
            total += delta[i];
        }
        // Arredondar o acumulado mantém a soma igual à CPU real da tarefa.
        uint32_t acumulado = 0;
        int publicado = 0;
        for (unsigned i = 0; i < QUANTIDADE_ETAPAS_CPU; ++i) {
            int valor = -1;
            if (timerPerfil && !mudou && decimos >= 0 && (total || !decimos)) {
                acumulado += delta[i];
                const int parcial = total ? int((uint64_t(acumulado) * decimos + total / 2) / total) : 0;
                valor = parcial - publicado;
                publicado = parcial;
            }
            cpuTarefas[QUANTIDADE_TAREFAS_CPU + i].store(valor + 1);
        }
    }

    void atualizarCpuTarefas(uint32_t agoraUs) {
#if configUSE_TRACE_FACILITY && INCLUDE_xTaskGetHandle
        // A ordem acompanha os campos CPU_AUDIO a CPU_CLIMA do Estúdio.
        static constexpr const char* nomes[] = {
            "PeriodicTask", "wifi", "tiT", "DisplayService", "loopTask", "PrevisaoClima"
        };
        static_assert(sizeof(nomes) / sizeof(*nomes) == QUANTIDADE_TAREFAS_CPU);
        struct Leitura {
            UBaseType_t numero;
            uint32_t tempo;
        };
        static Leitura anteriores[QUANTIDADE_TAREFAS_CPU]{};
        static uint16_t emMedicao = 0;
        static uint32_t inicioUs = 0;
        uint16_t mascara = testeSemTft() ? 0 : tarefasSolicitadas.load();
        const bool detalhar = (mascara >> QUANTIDADE_TAREFAS_CPU) != 0;
        if (detalhar) mascara |= 1U; // A fração de cada etapa depende do total da PeriodicTask.
        const uint32_t intervalo = agoraUs - inicioUs;
        if (mascara == emMedicao && (!mascara || intervalo < 10000000U)) return;

        for (unsigned i = 0; i < QUANTIDADE_TAREFAS_CPU; ++i) {
            const unsigned bit = 1U << i;
            auto& anterior = anteriores[i];
            int decimos = -1;
            TaskHandle_t tarefa = (mascara & bit) ? xTaskGetHandle(nomes[i]) : nullptr;
            if (tarefa) {
                // Sem varredura da pilha e sem guardar handles entre amostras.
                TaskStatus_t estado{};
                vTaskGetInfo(tarefa, &estado, pdFALSE, eInvalid);
                if (mascara == emMedicao && anterior.numero == estado.xTaskNumber) {
                    const uint32_t ocupado = estado.ulRunTimeCounter - anterior.tempo;
                    decimos = ocupado >= intervalo ? 1000 :
                        int((uint64_t(ocupado) * 1000 + intervalo / 2) / intervalo);
                }
                anterior = {estado.xTaskNumber, estado.ulRunTimeCounter};
            } else {
                anterior = {};
            }
            // Zero inicial significa indisponível. Uma medição de 0% é válida.
            cpuTarefas[i].store(decimos + 1);
            if (i == 0) atualizarPerfil(detalhar ? tarefa : nullptr, decimos);
        }
        inicioUs = agoraUs;
        emMedicao = mascara;
#else
        (void)agoraUs;
#endif
    }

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
        if (janelaCpuUs) {
            usoCpu.store({static_cast<int16_t>(lroundf(100.f - ociosidade[0])),
                          static_cast<int16_t>(lroundf(100.f - ociosidade[1]))},
                         std::memory_order_relaxed);
        }
        atualizarCpuTarefas(agoraUs);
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

void solicitarCpuTarefas(uint16_t mascara) {
    tarefasSolicitadas.store(mascara);
}

int obterCpuTarefaDecimos(unsigned indice) {
    return indice < QUANTIDADE_CAMPOS_CPU ? cpuTarefas[indice].load() - 1 : -1;
}

UsoCpu obterUsoCpu() {
    return usoCpu.load(std::memory_order_relaxed);
}

void registrarTelemetriaPeriodica() {
    static unsigned long momentoUltimoRegistroMs = 0;

    unsigned long agoraMs = millis();
    atualizarOciosidade(agoraMs);
    if (!DIAGNOSTICO_DETALHADO) return;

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
        documento["medidorPcmAtivo"] = medidorPcmAtivo();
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

namespace {
    constexpr uint32_t estabilizacaoMs = 2000;
    constexpr uint32_t duracaoMedicaoMs = 20000;
    // Só o loop coordena o ensaio. Display e previsão apenas consultam a etapa.
    std::atomic<unsigned> etapa{0};
    const char* nomesEtapas[] = {"inativo", "A_normal", "B_semTft", "C_minimo"};
    uint32_t inicioEtapa, sessaoTeste, ultimaVerificacao;
    bool medindo, interrompido;
    struct AmostraTeste {
        audio_diag::Snapshot aac;
        uint32_t instanteUs, ociosoUs[2];
    };
    AmostraTeste inicial;
    struct ResultadoTeste {
        uint32_t duracaoUs, blocos, erros, timeouts, atrasos;
        float cpu[2], decodeUs, processamentoUs, escritaUs;
    };
    ResultadoTeste resultados[3]{};

    AmostraTeste amostrarTeste() {
        AmostraTeste amostra{audio_diag::snapshot(), micros(), {}};
#if CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS && CONFIG_FREERTOS_RUN_TIME_STATS_USING_ESP_TIMER && !CONFIG_FREERTOS_SMP
        for (int i = 0; i < 2; ++i)
            amostra.ociosoUs[i] = ulTaskGetIdleRunTimeCounterForCore(i);
#endif
        return amostra;
    }

    void mudarEtapa(unsigned proxima) {
        const unsigned anterior = etapa.exchange(proxima);
        audio_diag::setDetailed(DIAGNOSTICO_DETALHADO || proxima != 0);
        if (proxima == 3) ativarMedidor(false);
        if (anterior == 3) {
            const auto status = obterStatusAudio();
            ativarMedidor(status.estado == EstadoAudio::TOCANDO && !status.alarmeAtivo);
        }
        medindo = false;
        inicioEtapa = millis();
        ultimaVerificacao = inicioEtapa;
        Serial.printf("Teste AAC: %s\n", nomesEtapas[proxima]);
    }

    void adicionarTeste(JsonDocument& documento) {
        if (!etapa && !interrompido && !resultados[0].duracaoUs) return;
        auto teste = documento["testeAac"].to<JsonObject>();
        teste["etapa"] = nomesEtapas[etapa.load()];
        teste["interrompido"] = interrompido;
        teste["sessao"] = sessaoTeste;
        for (unsigned i = 0; i < 3; ++i) {
            const auto& r = resultados[i];
            if (!r.duracaoUs) break;
            auto item = teste[nomesEtapas[i+1]].to<JsonObject>();
            item["duracaoUs"] = r.duracaoUs;
            item["blocos"] = r.blocos;
            if (janelaCpuUs) {
                item["cpu0Pct"] = r.cpu[0];
                item["cpu1Pct"] = r.cpu[1];
            }
            item["decodeUs"] = r.decodeUs;
            item["posDecodeUs"] = r.processamentoUs;
            item["i2sUs"] = r.escritaUs;
            item["errosFaad"] = r.erros;
            item["timeoutsI2s"] = r.timeouts;
            item["intervalosLongos"] = r.atrasos;
        }
    }
}

bool testeSemTft() { return etapa.load() >= 2; }
bool testeRadioMinimo() { return etapa.load() == 3; }

bool iniciarTesteAac() {
    const auto status = obterStatusAudio();
    if (etapa || status.estado != EstadoAudio::TOCANDO || status.alarmeAtivo ||
        strcmp(status.codec, "AAC") != 0) return false;
    sessaoTeste = audio_diag::snapshot().session;
    for (auto& r : resultados) r = {};
    interrompido = false;
    mudarEtapa(1);
    return true;
}

void acompanharTesteAac(bool cancelar) {
    const unsigned atual = etapa.load();
    if (!atual) return;
    const uint32_t agora = millis();
    if (!cancelar && agora - ultimaVerificacao < 100) return;
    ultimaVerificacao = agora;
    const auto status = obterStatusAudio();
    if (cancelar || status.estado != EstadoAudio::TOCANDO || status.alarmeAtivo ||
        audio_diag::snapshot().session != sessaoTeste) {
        interrompido = true;
        mudarEtapa(0);
        return;
    }
    if (!medindo) {
        if (agora - inicioEtapa >= estabilizacaoMs) {
            inicial = amostrarTeste();
            medindo = true;
        }
        return;
    }
    if (micros() - inicial.instanteUs < duracaoMedicaoMs * 1000U) return;
    const auto fim = amostrarTeste();
    const auto& a = inicial.aac;
    const auto& b = fim.aac;
    if (b.session != sessaoTeste || b.frames == a.frames || b.processedBlocks == a.processedBlocks) {
        interrompido = true;
        mudarEtapa(0);
        return;
    }
    auto& r = resultados[atual - 1];
    r.duracaoUs = fim.instanteUs - inicial.instanteUs;
    for (int i = 0; i < 2; ++i) {
        const uint32_t livre = fim.ociosoUs[i] - inicial.ociosoUs[i];
        r.cpu[i] = livre >= r.duracaoUs ? 0.f : 100.f * (r.duracaoUs - livre) / r.duracaoUs;
    }
    r.blocos = b.processedBlocks - a.processedBlocks;
    r.decodeUs = float(b.decodeUs - a.decodeUs) / (b.frames - a.frames);
    r.processamentoUs = float(b.processingUs - a.processingUs) / r.blocos;
    r.escritaUs = float(b.writeUs - a.writeUs) / r.blocos;
    r.erros = b.decodeErrors - a.decodeErrors;
    r.timeouts = b.timeouts - a.timeouts;
    r.atrasos = b.longGaps - a.longGaps;
    mudarEtapa(atual == 3 ? 0 : atual + 1);
}

String criarStatusSistemaJson() {
    JsonDocument documento;

    adicionarStatusAudio(documento);
    adicionarDiagnosticoAac(documento);
    documento["diagnosticoAac"]["analisePcmAtiva"] = DIAGNOSTICO_DETALHADO || etapa.load() != 0;
    adicionarTeste(documento);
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
