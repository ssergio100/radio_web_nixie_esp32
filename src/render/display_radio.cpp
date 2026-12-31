#include "src/rede/diagnostico.h"
#include <MedidorPcm.h>
#include "src/render/estudio.h"
#include "src/render/display_radio.h"
#include "src/audio/audio_radio.h"
#include "src/nucleo/alarmes.h"
#include "src/audio/chime.h"
#include "src/nucleo/configuracao.h"
#include "src/nucleo/relogio.h"
#include "src/perifericos/sensor_clima.h"
#include "src/rede/rede.h"

#include <WiFi.h>
#include <cstring>
#include <cmath>

namespace {

    bool disponivel = false;
    SemaphoreHandle_t mutexDisplay = nullptr;
    TaskHandle_t tarefaDisplayHandle = nullptr;
    volatile bool splashAtiva = false;

#if RADIO_UI_TFT_POC
    bool tftPocDisponivel = false;
    uint32_t revisaoModeloTft = 1;
    uint32_t revisaoTftProcessada = 0;
    uint32_t momentoAlteracaoModeloTftMs = 0;
    MedicaoAudio medicao{};
    bool medidorSolicitado = false;
    constexpr uint32_t INTERVALO_VU_MS = 25;
    uint32_t ultimaMedicaoMs = 0;
    uint32_t ultimoPassoVuMs = 0;
    bool vuEmMovimento = false;
    float posicaoVu = 0;
    float velocidadeVu = 0;

    uint16_t leituraPonteiroVu() {
        return static_cast<uint16_t>(lroundf(constrain(posicaoVu, 0.f, 1000.f)));
    }

    bool atualizarPonteiroVu(uint8_t nivel, uint32_t intervaloMs) {
        const float alvo = nivel * 10.f;
        if (posicaoVu == alvo && velocidadeVu == 0) return false;
        const auto anterior = leituraPonteiroVu();
        // Solução exata do oscilador amortecido para cada janela RMS.
        // 99% em 300 ms e ultrapassagem de 1,25% antes do limite da escala.
        constexpr float amortecimento = 10.981361f;
        constexpr float frequencia = 7.872833f;
        const float tempo = intervaloMs * 0.001f;
        const float queda = expf(-amortecimento * tempo);
        const float cosseno = queda * cosf(frequencia * tempo);
        const float seno = queda * sinf(frequencia * tempo) / frequencia;
        const float erro = posicaoVu - alvo;
        const float rigidez = amortecimento * amortecimento + frequencia * frequencia;
        posicaoVu = alvo + erro * cosseno + (velocidadeVu + amortecimento * erro) * seno;
        velocidadeVu = velocidadeVu * cosseno - (rigidez * erro + amortecimento * velocidadeVu) * seno;
        if (fabsf(posicaoVu - alvo) < 0.5f && fabsf(velocidadeVu) < 1.f) {
            posicaoVu = alvo;
            velocidadeVu = 0;
        }
        return anterior != leituraPonteiroVu();
    }

    StatusAudio ultimoStatusAudioTft = {};
    bool statusAudioTftDisponivel = false;
    char ipEstudio[16] = {};
    bool wifiTftLigado = false;
    bool wifiTftConectado = false;
    int16_t wifiTftRssi = 0;
    AparenciaRelogio aparenciaRelogioAtual = {};
    LayoutRelogio layoutRelogioAtual = {};
    LayoutRelogio layoutRadioAtual = {};
    bool radioUsaPrevisao = false;
    uint8_t brilhoTftPercentualAtual = BRILHO_TFT_PADRAO_PERCENTUAL;
    bool tftLigadoAtual = true;
    bool coresInvertidasAtual = TFT_CORES_INVERTIDAS;
    constexpr uint32_t DURACAO_PULSO_CORACAO_MS = 240;
    int segundoAnteriorCoracao = -1;
    uint32_t inicioPulsoCoracaoMs = 0;
    bool pulsoCoracaoAtivo = false;

    bool somenteMedidor = false;
    void marcarModeloTftAlterado(bool medidor = false) {
        somenteMedidor = medidor && (revisaoModeloTft == revisaoTftProcessada || somenteMedidor);
        revisaoModeloTft++;
        momentoAlteracaoModeloTftMs = millis();
    }

    bool statusAudioTftMudou(const StatusAudio& atual) {
        return
            !statusAudioTftDisponivel ||
            atual.estado != ultimoStatusAudioTft.estado ||
            atual.bitrate != ultimoStatusAudioTft.bitrate ||
            atual.bufferTotalBytes != ultimoStatusAudioTft.bufferTotalBytes ||
            (!atual.bitrate && atual.bufferBytes != ultimoStatusAudioTft.bufferBytes) ||
            atual.bufferMilissegundos != ultimoStatusAudioTft.bufferMilissegundos ||
            strcmp(atual.codec, ultimoStatusAudioTft.codec) != 0;
    }
#endif

    class BloqueioDisplay {
    public:
        BloqueioDisplay() {
            if (mutexDisplay == nullptr) {
                adquirido = true;
                return;
            }

            adquirido =
                xSemaphoreTake(
                    mutexDisplay,
                    portMAX_DELAY
                ) == pdTRUE;
        }

        ~BloqueioDisplay() {
            if (
                adquirido &&
                mutexDisplay != nullptr
            ) {
                xSemaphoreGive(mutexDisplay);
            }
        }

        bool foiAdquirido() const {
            return adquirido;
        }

        BloqueioDisplay(const BloqueioDisplay&) = delete;
        BloqueioDisplay& operator=(const BloqueioDisplay&) = delete;

    private:
        bool adquirido = false;
    };

    enum class TelaDisplay {
        MENSAGEM,
        CONFIGURACAO_WIFI,
        RADIO,
        RELOGIO,
        ALARME,
        CONFIGURACAO_ALARMES,
        CONFIGURACOES
    };

    TelaDisplay telaAtual = TelaDisplay::MENSAGEM;
    bool atualizacaoPendente = false;
    String mensagemAtual = "Inicializando";
    String nomeRedeConfiguracaoWifi = "RADIO-WEB";
    String enderecoConfiguracaoWifi = "192.168.4.1";
    String nomeAlarmeAtual;
    int volumeAlarmeAtual = VOLUME_PADRAO;
    uint8_t minutosSonecaAlarmeAtual = 0;
    DadosDisplayConfiguracaoAlarmes dadosConfiguracaoAlarmesAtual;
    DadosDisplayConfiguracoes dadosConfiguracoesAtual;

    String nomeRadioWebTftAtual;
    String estadoRadioWebTftAtual;
    uint8_t estrelasRadioWebTftAtual = 0;
    bool radioWebMutadaAtual = false;
    uint8_t posicaoRadioWebTftAtual = 0;
    uint8_t quantidadeRadiosWebTftAtual = 0;

    int volumeBarraInferior = VOLUME_PADRAO;
    unsigned long momentoUltimaAtualizacaoDadosWebMs = 0;

    int minutoRelogioExibido = -1;
    int segundoRelogioExibido = -1;
    int diaRelogioExibido = -1;
    unsigned long momentoUltimaConsultaRelogioMs = 0;
    struct tm ultimaDataHoraRelogio = {};
    bool horarioRelogioDisponivel = false;
    ProximoAlarme proximoAlarmeRelogio;
    bool climaAgoraRelogio = false;
    FontePrevisaoClima fontePrevisaoRelogio = FontePrevisaoClima::NENHUMA;
    ColunaPrevisaoClima colunasClimaRelogio[
        QUANTIDADE_COLUNAS_PREVISAO_CLIMA
    ];
    bool chimeAtivoRelogio = false;
    bool climaRelogioValido = false;
    int16_t temperaturaRelogioDecimosC = 0;
    uint8_t umidadeRelogioPercentual = 0;

    uint8_t arredondarUmidadePercentual(uint16_t umidadeDecimosRh) {
        const uint16_t percentual =
            static_cast<uint16_t>((umidadeDecimosRh + 5U) / 10U);
        return static_cast<uint8_t>(min(percentual, uint16_t{100}));
    }

#if RADIO_UI_TFT_POC
    void copiarTextoTft(char* destino, size_t tamanho, const String& origem) {
        strlcpy(destino, origem.c_str(), tamanho);
    }

    void copiarTextoTft(char* destino, size_t tamanho, const char* origem) {
        strlcpy(destino, origem != nullptr ? origem : "", tamanho);
    }

    const char* nomeDiaSemanaRelogioTft(int diaSemana, bool abreviado = false) {
        static constexpr const char* DIAS[] = {
            "Domingo", "Segunda", "Terça", "Quarta",
            "Quinta", "Sexta", "Sábado"
        };
        static constexpr const char* DIAS_ABREVIADOS[] = {
            "dom.", "seg.", "ter.", "qua.", "qui.", "sex.", "sáb."
        };
        return abreviado ? DIAS_ABREVIADOS[diaSemana] : DIAS[diaSemana];
    }

    void formatarDataRelogioTft(
        const struct tm& dataHora,
        char* destino,
        size_t tamanho
    ) {
        snprintf(
            destino,
            tamanho,
            "%02d/%02d",
            dataHora.tm_mday,
            dataHora.tm_mon + 1
        );
    }

    void formatarDataCabecalhoRelogioTft(
        const struct tm& dataHora,
        char* destino,
        size_t tamanho
    ) {
        static constexpr const char* DIAS[] = {
            "domingo", "segunda-feira", "terça-feira", "quarta-feira",
            "quinta-feira", "sexta-feira", "sábado"
        };
        static constexpr const char* MESES[] = {
            "jan.", "fev.", "mar.", "abr.", "mai.", "jun.",
            "jul.", "ago.", "set.", "out.", "nov.", "dez."
        };
        snprintf(
            destino, tamanho, "%s, %d de %s",
            DIAS[dataHora.tm_wday], dataHora.tm_mday, MESES[dataHora.tm_mon]
        );
    }

    void preencherCabecalhoPrincipal(EstadoUiTftPoc& estado) {
        estado.horarioDisponivel = horarioRelogioDisponivel;
        if (horarioRelogioDisponivel) {
            estado.hora = ultimaDataHoraRelogio.tm_hour;
            estado.minuto = ultimaDataHoraRelogio.tm_min;
            estado.segundo = ultimaDataHoraRelogio.tm_sec;
            copiarTextoTft(
                estado.titulo,
                sizeof(estado.titulo),
                nomeDiaSemanaRelogioTft(ultimaDataHoraRelogio.tm_wday)
            );
            formatarDataRelogioTft(
                ultimaDataHoraRelogio,
                estado.data,
                sizeof(estado.data)
            );
            formatarDataCabecalhoRelogioTft(
                ultimaDataHoraRelogio, estado.dataRelogio, sizeof(estado.dataRelogio)
            );
        } else {
            copiarTextoTft(
                estado.titulo,
                sizeof(estado.titulo),
                "Horário indisponível"
            );
            copiarTextoTft(estado.dataRelogio, sizeof(estado.dataRelogio), estado.titulo);
        }
        estado.chimeAtivo = chimeAtivoRelogio;
        estado.alarmeHabilitado = proximoAlarmeRelogio.disponivel || obterStatusAlarmes().quantidadeAtivos > 0;
        estado.climaValido = climaRelogioValido;
        estado.temperaturaDecimosC = temperaturaRelogioDecimosC;
        estado.umidadePercentual = umidadeRelogioPercentual;
    }

    void atualizarPulsoCoracao() {
        const bool radio = telaAtual == TelaDisplay::RADIO;
        const auto& layout = radio ? layoutRadioAtual : layoutRelogioAtual;
        const bool estudio = estudioAtivo();
        const bool visivel = tftLigadoAtual && horarioRelogioDisponivel &&
            (radio || telaAtual == TelaDisplay::RELOGIO) &&
            (estudio ? estudioUsaPulso(radio) : !layout.elementos[LAYOUT_CORACAO].oculto);
        const int segundo = visivel ? segundoRelogioExibido : -1;
        const uint32_t agoraMs = millis();
        bool aceso = visivel && pulsoCoracaoAtivo &&
            agoraMs - inicioPulsoCoracaoMs < (estudio ? 500U : DURACAO_PULSO_CORACAO_MS);
        if (segundo >= 0 && (estudio || segundoAnteriorCoracao >= 0) && segundo != segundoAnteriorCoracao) {
            inicioPulsoCoracaoMs = agoraMs;
            aceso = true;
        }
        segundoAnteriorCoracao = segundo;
        if (aceso != pulsoCoracaoAtivo) {
            pulsoCoracaoAtivo = aceso;
            marcarModeloTftAlterado();
        }
    }

    void preencherEstadoRelogio(EstadoUiTftPoc& estado, bool radio = false,
        const LayoutRelogio* layoutPrevia = nullptr) {
        const auto& layout = layoutPrevia != nullptr ? *layoutPrevia :
            (radio ? layoutRadioAtual : layoutRelogioAtual);
        preencherCabecalhoPrincipal(estado);
        estado.coracaoAceso = pulsoCoracaoAtivo;
        estado.climaAgora = climaAgoraRelogio;
        estado.fontePrevisao = fontePrevisaoRelogio;
        if (!radio || radioUsaPrevisao || estudioAtivo()) {
            memcpy(estado.colunasClima, colunasClimaRelogio, sizeof(estado.colunasClima));
        }
        estado.wifiLigado = wifiTftLigado;
        estado.proximoAlarmeDisponivel =
            proximoAlarmeRelogio.disponivel;
        if (proximoAlarmeRelogio.disponivel &&
            (!radio || estudioAtivo() || !layout.elementos[LAYOUT_PROXIMO_ALARME].oculto)) {
            snprintf(
                estado.proximoAlarmeHorario,
                sizeof(estado.proximoAlarmeHorario),
                "%02u:%02u",
                proximoAlarmeRelogio.hora,
                proximoAlarmeRelogio.minuto
            );
            copiarTextoTft(
                estado.proximoAlarmeDia,
                sizeof(estado.proximoAlarmeDia),
                proximoAlarmeRelogio.hoje ? "Hoje" :
                    nomeDiaSemanaRelogioTft(proximoAlarmeRelogio.diaSemana, true)
            );
        }
        estado.layoutRelogio = layout;
    }

    void preencherDadosRadio(EstadoUiTftPoc& estado) {
        copiarTextoTft(
            estado.estacao,
            sizeof(estado.estacao),
            nomeRadioWebTftAtual
        );
        copiarTextoTft(
            estado.estadoWeb,
            sizeof(estado.estadoWeb),
            estadoRadioWebTftAtual
        );
        estado.radioWebMutada = radioWebMutadaAtual;
        estado.estrelasWeb = estrelasRadioWebTftAtual;
        estado.posicaoRadioWeb = posicaoRadioWebTftAtual;
        estado.quantidadeRadiosWeb = quantidadeRadiosWebTftAtual;
        estado.dadosWebValidos =
            statusAudioTftDisponivel &&
            ultimoStatusAudioTft.estado == EstadoAudio::TOCANDO;
        if (estado.dadosWebValidos) {
            copiarTextoTft(estado.codec, sizeof(estado.codec), ultimoStatusAudioTft.codec);
            estado.bitrate = ultimoStatusAudioTft.bitrate;
            estado.bufferMs = ultimoStatusAudioTft.bufferMilissegundos;
            estado.bufferBytes = ultimoStatusAudioTft.bufferBytes;
            estado.bufferTotalBytes = ultimoStatusAudioTft.bufferTotalBytes;
        }
        estado.wifiConectado = wifiTftConectado;
        estado.wifiRssi = wifiTftRssi;
        if (estudioAtivo()) copiarTextoTft(estado.wifiIp, sizeof(estado.wifiIp), ipEstudio);
    }

    void preencherEstadoRadio(EstadoUiTftPoc& estado, const LayoutRelogio* layoutPrevia = nullptr) {
        preencherEstadoRelogio(estado, true, layoutPrevia);
        preencherDadosRadio(estado);
    }

    void preencherEstadoUiTftPoc(EstadoUiTftPoc& estado) {
        // Esta estrutura concentra todos os textos e dados das telas. Limpa-la
        // no armazenamento estatico evita colocar outra copia grande na pilha
        // da DisplayService.
        if (!somenteMedidor) memset(&estado, 0, sizeof(estado));
        estado.somenteMedidor = somenteMedidor;
        estado.revisao = revisaoModeloTft;
        estado.audioNivel = medicao.nivel;
        estado.posicaoVu = leituraPonteiroVu();
        estado.audioSaturado = medicao.saturado;
        estado.audioPicoDecimosDb = medicao.picoDecimosDb;
        estado.momentoAlteracaoMs = momentoAlteracaoModeloTftMs;
        if (somenteMedidor) return;
        estado.volume = volumeBarraInferior;
        estado.aparenciaRelogio = aparenciaRelogioAtual;
        if (telaAtual != TelaDisplay::RELOGIO && telaAtual != TelaDisplay::RADIO && estudioAtivo()) {
            aplicarCoresAuxiliaresEstudio(estado.aparenciaRelogio);
        }
        estado.brilhoTftPercentual = brilhoTftPercentualAtual;
        estado.tftLigado = tftLigadoAtual;
        estado.coresInvertidas = coresInvertidasAtual;

        switch (telaAtual) {
            case TelaDisplay::MENSAGEM:
                estado.tela = TelaUiTftPoc::MENSAGEM;
                copiarTextoTft(estado.titulo, sizeof(estado.titulo), "Sistema");
                copiarTextoTft(estado.mensagem, sizeof(estado.mensagem), mensagemAtual);
                break;

            case TelaDisplay::CONFIGURACAO_WIFI:
                estado.tela = TelaUiTftPoc::CONFIGURACAO_WIFI;
                copiarTextoTft(estado.titulo, sizeof(estado.titulo), "Configuração Wi-Fi");
                copiarTextoTft(
                    estado.wifiSsid,
                    sizeof(estado.wifiSsid),
                    nomeRedeConfiguracaoWifi
                );
                copiarTextoTft(
                    estado.wifiIp,
                    sizeof(estado.wifiIp),
                    enderecoConfiguracaoWifi
                );
                break;

            case TelaDisplay::RADIO:
                estado.tela = TelaUiTftPoc::RADIO_WEB;
                preencherEstadoRadio(estado);
                break;

            case TelaDisplay::RELOGIO:
                estado.tela = TelaUiTftPoc::RELOGIO;
                preencherEstadoRelogio(estado);
                if (estudioAtivo()) preencherDadosRadio(estado);
                break;

            case TelaDisplay::ALARME:
                estado.tela = TelaUiTftPoc::ALARME;
                copiarTextoTft(estado.titulo, sizeof(estado.titulo), "Alarme");
                copiarTextoTft(
                    estado.mensagem,
                    sizeof(estado.mensagem),
                    nomeAlarmeAtual
                );
                estado.volume = volumeAlarmeAtual;
                estado.minutosSonecaAlarme = minutosSonecaAlarmeAtual;
                break;

            case TelaDisplay::CONFIGURACAO_ALARMES:
                estado.tela = TelaUiTftPoc::CONFIGURACAO_ALARMES;
                copiarTextoTft(
                    estado.titulo,
                    sizeof(estado.titulo),
                    dadosConfiguracaoAlarmesAtual.vista ==
                            VistaConfiguracaoAlarmes::LISTA
                        ? "Alarmes"
                        : "Alarme"
                );
                copiarTextoTft(
                    estado.indicadorTopoDireito,
                    sizeof(estado.indicadorTopoDireito),
                    dadosConfiguracaoAlarmesAtual.indicadorTopoDireito
                );
                estado.vistaAlarmes = static_cast<VistaAlarmesUiTft>(
                    dadosConfiguracaoAlarmesAtual.vista
                );
                estado.quantidadeItensAlarmes = min(
                    dadosConfiguracaoAlarmesAtual.quantidadeItens,
                    static_cast<uint8_t>(MAXIMO_ITENS_ALARMES_UI_TFT)
                );
                estado.itemAlarmeSelecionado = min(
                    dadosConfiguracaoAlarmesAtual.itemSelecionado,
                    estado.quantidadeItensAlarmes > 0
                        ? static_cast<uint8_t>(
                            estado.quantidadeItensAlarmes - 1
                        )
                        : static_cast<uint8_t>(0)
                );
                for (
                    uint8_t indice = 0;
                    indice < estado.quantidadeItensAlarmes;
                    indice++
                ) {
                    copiarTextoTft(
                        estado.itensAlarmes[indice].titulo,
                        sizeof(estado.itensAlarmes[indice].titulo),
                        dadosConfiguracaoAlarmesAtual.itens[indice].titulo
                    );
                    copiarTextoTft(
                        estado.itensAlarmes[indice].subtitulo,
                        sizeof(estado.itensAlarmes[indice].subtitulo),
                        dadosConfiguracaoAlarmesAtual.itens[indice].subtitulo
                    );
                    copiarTextoTft(
                        estado.itensAlarmes[indice].valor,
                        sizeof(estado.itensAlarmes[indice].valor),
                        dadosConfiguracaoAlarmesAtual.itens[indice].valor
                    );
                }
                copiarTextoTft(
                    estado.horarioResumoAlarme,
                    sizeof(estado.horarioResumoAlarme),
                    dadosConfiguracaoAlarmesAtual.horarioResumo
                );
                copiarTextoTft(
                    estado.resumoAlarme,
                    sizeof(estado.resumoAlarme),
                    dadosConfiguracaoAlarmesAtual.resumo
                );
                copiarTextoTft(
                    estado.estadoResumoAlarme,
                    sizeof(estado.estadoResumoAlarme),
                    dadosConfiguracaoAlarmesAtual.estadoResumo
                );
                copiarTextoTft(
                    estado.rotuloCampoAlarme,
                    sizeof(estado.rotuloCampoAlarme),
                    dadosConfiguracaoAlarmesAtual.rotuloCampo
                );
                copiarTextoTft(
                    estado.valorCampoAlarme,
                    sizeof(estado.valorCampoAlarme),
                    dadosConfiguracaoAlarmesAtual.valorCampo
                );
                copiarTextoTft(
                    estado.ajudaCampoAlarme,
                    sizeof(estado.ajudaCampoAlarme),
                    dadosConfiguracaoAlarmesAtual.ajudaCampo
                );
                estado.campoAtualAlarme =
                    dadosConfiguracaoAlarmesAtual.campoAtual;
                estado.quantidadeCamposAlarme =
                    dadosConfiguracaoAlarmesAtual.quantidadeCampos;
                estado.mascaraDiasAlarme =
                    dadosConfiguracaoAlarmesAtual.mascaraDias;
                estado.diaSelecionadoAlarme =
                    dadosConfiguracaoAlarmesAtual.diaSelecionado;
                estado.confirmarExclusaoAlarme =
                    dadosConfiguracaoAlarmesAtual.confirmarExclusao;
                estado.erroPersistenciaAlarme =
                    dadosConfiguracaoAlarmesAtual.erroPersistencia;
                estado.sequenciaEventoEncoderAlarme =
                    dadosConfiguracaoAlarmesAtual.sequenciaEventoEncoder;
                estado.momentoEventoEncoderAlarmeUs =
                    dadosConfiguracaoAlarmesAtual.momentoEventoEncoderUs;
                break;

            case TelaDisplay::CONFIGURACOES:
                estado.tela = TelaUiTftPoc::CONFIGURACOES;
                copiarTextoTft(
                    estado.titulo,
                    sizeof(estado.titulo),
                    dadosConfiguracoesAtual.titulo
                );
                copiarTextoTft(
                    estado.indicadorTopoDireito,
                    sizeof(estado.indicadorTopoDireito),
                    dadosConfiguracoesAtual.indicadorTopoDireito
                );
                estado.configuracoesEmLista =
                    dadosConfiguracoesAtual.vista ==
                    VistaConfiguracoes::LISTA;
                estado.quantidadeItensConfiguracoes = min(
                    dadosConfiguracoesAtual.quantidadeItens,
                    static_cast<uint8_t>(MAXIMO_ITENS_CONFIGURACOES)
                );
                estado.itemConfiguracaoSelecionado = min(
                    dadosConfiguracoesAtual.itemSelecionado,
                    estado.quantidadeItensConfiguracoes > 0
                        ? static_cast<uint8_t>(
                            estado.quantidadeItensConfiguracoes - 1
                        )
                        : static_cast<uint8_t>(0)
                );
                for (
                    uint8_t indice = 0;
                    indice < estado.quantidadeItensConfiguracoes;
                    indice++
                ) {
                    copiarTextoTft(
                        estado.itensConfiguracoes[indice].titulo,
                        sizeof(estado.itensConfiguracoes[indice].titulo),
                        dadosConfiguracoesAtual.itens[indice].titulo
                    );
                    copiarTextoTft(
                        estado.itensConfiguracoes[indice].subtitulo,
                        sizeof(estado.itensConfiguracoes[indice].subtitulo),
                        dadosConfiguracoesAtual.itens[indice].subtitulo
                    );
                    copiarTextoTft(
                        estado.itensConfiguracoes[indice].valor,
                        sizeof(estado.itensConfiguracoes[indice].valor),
                        dadosConfiguracoesAtual.itens[indice].valor
                    );
                }
                copiarTextoTft(
                    estado.rotuloConfiguracao,
                    sizeof(estado.rotuloConfiguracao),
                    dadosConfiguracoesAtual.rotulo
                );
                copiarTextoTft(
                    estado.valorConfiguracao,
                    sizeof(estado.valorConfiguracao),
                    dadosConfiguracoesAtual.valor
                );
                copiarTextoTft(
                    estado.ajudaConfiguracao,
                    sizeof(estado.ajudaConfiguracao),
                    dadosConfiguracoesAtual.ajuda
                );
                break;
        }

    }
#endif

    bool colunasClimaIguais(
        const ColunaPrevisaoClima* atuais,
        const ColunaPrevisaoClima* anteriores
    ) {
        for (
            size_t indice = 0;
            indice < QUANTIDADE_COLUNAS_PREVISAO_CLIMA;
            ++indice
        ) {
            if (
                strcmp(atuais[indice].rotulo, anteriores[indice].rotulo) != 0 ||
                atuais[indice].rotuloDisponivel !=
                    anteriores[indice].rotuloDisponivel ||
                atuais[indice].temperaturaMinimaDisponivel !=
                    anteriores[indice].temperaturaMinimaDisponivel ||
                atuais[indice].temperaturaMaximaDisponivel !=
                    anteriores[indice].temperaturaMaximaDisponivel ||
                atuais[indice].condicaoDisponivel !=
                    anteriores[indice].condicaoDisponivel ||
                atuais[indice].umidadePercentual != anteriores[indice].umidadePercentual ||
                atuais[indice].precipitacaoPercentual != anteriores[indice].precipitacaoPercentual ||
                atuais[indice].ventoKmh != anteriores[indice].ventoKmh ||
                atuais[indice].fonte != anteriores[indice].fonte ||
                atuais[indice].obsoleta != anteriores[indice].obsoleta ||
                atuais[indice].temperaturaMinimaC !=
                    anteriores[indice].temperaturaMinimaC ||
                atuais[indice].temperaturaMaximaC !=
                    anteriores[indice].temperaturaMaximaC ||
                atuais[indice].iconeV4 != anteriores[indice].iconeV4 ||
                atuais[indice].descricao != anteriores[indice].descricao
            ) {
                return false;
            }
        }
        return true;
    }



    bool atualizarTelaRelogio(bool forcarAtualizacao) {
        const unsigned long agoraMs = millis();
        if (
            !forcarAtualizacao &&
            agoraMs - momentoUltimaConsultaRelogioMs < 500
        ) {
            return false;
        }

        struct tm dataHora = {};
        const bool disponivelAgora = obterDataHoraLocal(dataHora);
        momentoUltimaConsultaRelogioMs = agoraMs;

        bool horarioMudou =
            disponivelAgora != horarioRelogioDisponivel;
        if (disponivelAgora) {
            const bool segundosVisiveis = estudioAtivo() || telaAtual != TelaDisplay::RADIO ||
                !layoutRadioAtual.elementos[LAYOUT_SEGUNDOS].oculto;
            const bool minutosVisiveis = telaAtual != TelaDisplay::RADIO ||
                !layoutRadioAtual.elementos[LAYOUT_MINUTOS].oculto;
            const bool horasVisiveis = telaAtual != TelaDisplay::RADIO ||
                !layoutRadioAtual.elementos[LAYOUT_HORAS].oculto;
            horarioMudou = horarioMudou ||
                (horasVisiveis && dataHora.tm_hour != ultimaDataHoraRelogio.tm_hour) ||
                (minutosVisiveis && dataHora.tm_min != minutoRelogioExibido) ||
                (segundosVisiveis && dataHora.tm_sec != segundoRelogioExibido) ||
                dataHora.tm_yday != diaRelogioExibido;
            ultimaDataHoraRelogio = dataHora;
            minutoRelogioExibido = dataHora.tm_min;
            segundoRelogioExibido = dataHora.tm_sec;
            diaRelogioExibido = dataHora.tm_yday;
        }
        horarioRelogioDisponivel = disponivelAgora;

        // O agendador continua independente. Só a indicação no TFT usa esta cópia.
        static uint32_t revisaoAnterior = 0;
        static time_t minutoAnterior = -1;
        const auto revisao = revisaoAlarmes();
        const time_t minuto = disponivelAgora ? time(nullptr) / 60 : -1;
        ProximoAlarme proximoAgora = proximoAlarmeRelogio;
        if (forcarAtualizacao || revisao != revisaoAnterior || minuto != minutoAnterior) {
            obterProximoAlarme(proximoAgora);
            minutoAnterior = minuto;
            revisaoAnterior = revisao;
        }
        const bool proximoMudou =
            proximoAgora.disponivel != proximoAlarmeRelogio.disponivel ||
            proximoAgora.hora != proximoAlarmeRelogio.hora ||
            proximoAgora.minuto != proximoAlarmeRelogio.minuto ||
            proximoAgora.hoje != proximoAlarmeRelogio.hoje ||
            proximoAgora.diaSemana != proximoAlarmeRelogio.diaSemana;
        if (proximoMudou) {
            proximoAlarmeRelogio = proximoAgora;
        }

        const bool wifiLigadoAgora = wifiLigado();
        const bool wifiLigadoMudou = wifiLigadoAgora != wifiTftLigado;
        wifiTftLigado = wifiLigadoAgora;

        const ConfiguracaoChime chimeAgora = obterConfiguracaoChime();
        const bool chimeMudou = chimeAgora.ativo != chimeAtivoRelogio;
        chimeAtivoRelogio = chimeAgora.ativo;

        bool climaMudou = false;
        if (telaAtual == TelaDisplay::RADIO || telaAtual == TelaDisplay::RELOGIO) {
            const LeituraSensorClima leituraClima = obterLeituraSensorClima();
            const bool climaValidoAgora =
                leituraClima.disponivel && leituraClima.valida;
            const int16_t temperaturaAgora = climaValidoAgora
                ? leituraClima.temperaturaDecimosC
                : 0;
            const uint8_t umidadeAgora = climaValidoAgora
                ? arredondarUmidadePercentual(leituraClima.umidadeDecimosRh)
                : 0;
            climaMudou =
                climaValidoAgora != climaRelogioValido ||
                (climaValidoAgora && (
                    temperaturaAgora != temperaturaRelogioDecimosC ||
                    umidadeAgora != umidadeRelogioPercentual
                ));
            climaRelogioValido = climaValidoAgora;
            temperaturaRelogioDecimosC = temperaturaAgora;
            umidadeRelogioPercentual = umidadeAgora;
        }

        bool previsaoMudou = false;
        if (telaAtual == TelaDisplay::RELOGIO ||
            (telaAtual == TelaDisplay::RADIO && (radioUsaPrevisao || estudioAtivo()))) {
            ColunaPrevisaoClima colunasAgora[
                QUANTIDADE_COLUNAS_PREVISAO_CLIMA
            ] = {};
            OrigemPrevisaoClima origem;
            obterPrevisaoClimaRelogio(disponivelAgora ? &dataHora : nullptr, colunasAgora, &origem);
            previsaoMudou = climaAgoraRelogio != origem.climaAgora ||
                fontePrevisaoRelogio != origem.fonte;
            fontePrevisaoRelogio = origem.fonte;
            climaAgoraRelogio = origem.climaAgora;
            if (!colunasClimaIguais(colunasAgora, colunasClimaRelogio)) {
                memcpy(
                    colunasClimaRelogio,
                    colunasAgora,
                    sizeof(colunasClimaRelogio)
                );
                previsaoMudou = true;
            }
        }

        if (
            forcarAtualizacao || horarioMudou || proximoMudou ||
            chimeMudou || climaMudou || previsaoMudou ||
            wifiLigadoMudou
        ) {
            marcarModeloTftAlterado();
            return true;
        }
        return false;
    }

    bool atualizarDadosRadioWeb(bool forcarAtualizacao = false) {
        constexpr unsigned long INTERVALO_ATUALIZACAO_MS = 1000;
        const unsigned long agoraMs = millis();
        if (
            !forcarAtualizacao &&
            agoraMs - momentoUltimaAtualizacaoDadosWebMs <
                INTERVALO_ATUALIZACAO_MS
        ) {
            return false;
        }
        momentoUltimaAtualizacaoDadosWebMs = agoraMs;

        const StatusAudio status = obterStatusAudio();
        const bool conectado = WiFi.status() == WL_CONNECTED;
        const int16_t rssi = conectado ? WiFi.RSSI() : 0;
        if (estudioAtivo() && conectado) {
            const IPAddress ip = WiFi.localIP();
            snprintf(ipEstudio, sizeof(ipEstudio), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
        }
        const bool mudou =
            statusAudioTftMudou(status) ||
            conectado != wifiTftConectado ||
            rssi != wifiTftRssi ||
            // Sem hora sincronizada, não há virada de segundo para atualizar a CPU.
            (!horarioRelogioDisponivel && estudioUsaCpu(telaAtual == TelaDisplay::RADIO));

        ultimoStatusAudioTft = status;
        statusAudioTftDisponivel = true;
        wifiTftConectado = conectado;
        wifiTftRssi = rssi;

        if (mudou) {
            marcarModeloTftAlterado();
        }
        return mudou;
    }

    void solicitarApresentacao() {
        atualizacaoPendente = true;
        marcarModeloTftAlterado();
        if (tarefaDisplayHandle != nullptr) {
            xTaskNotifyGive(tarefaDisplayHandle);
        }
    }

    void tarefaDisplay(void* parametro) {
        (void)parametro;

        while (true) {
            if (testeSemTft()) {
                vTaskDelay(pdMS_TO_TICKS(100));
                continue;
            }
            processarDisplay();

            uint32_t esperaMs = INTERVALO_SERVICO_DISPLAY_MS;
#if RADIO_UI_TFT_POC
            // Evita arredondar os 25 ms para três esperas de 10 ms.
            if (vuEmMovimento) {
                const uint32_t decorrido = millis() - ultimoPassoVuMs;
                if (decorrido < INTERVALO_VU_MS)
                    esperaMs = min(esperaMs, INTERVALO_VU_MS - decorrido);
            }
#endif
            ulTaskNotifyTake(pdTRUE, max(TickType_t(1), pdMS_TO_TICKS(esperaMs)));
        }
    }

}

void iniciarDisplay() {
    mutexDisplay = xSemaphoreCreateMutex();
    if (mutexDisplay == nullptr) {
        Serial.println(
            "Falha ao criar a protecao do TFT; usando o loop principal."
        );
    }

#if RADIO_UI_TFT_POC
    aparenciaRelogioAtual = carregarAparenciaRelogio();
    layoutRelogioAtual = carregarLayoutRelogio();
    layoutRadioAtual = carregarLayoutRelogio(true);
    radioUsaPrevisao = layoutUsaPrevisao(layoutRadioAtual);
    tftPocDisponivel = iniciarUiTftPoc();
    disponivel = tftPocDisponivel;
    splashAtiva = tftPocDisponivel;
    momentoAlteracaoModeloTftMs = millis();
#else
    disponivel = false;
#endif

    if (!disponivel) {
        Serial.println("Falha ao inicializar o display TFT.");
        return;
    }

    if (mutexDisplay == nullptr) {
        return;
    }

    BaseType_t criada =
        xTaskCreatePinnedToCore(
            tarefaDisplay,
            "DisplayService",
            getArduinoLoopTaskStackSize(),
            nullptr,
            tskIDLE_PRIORITY + 1,
            &tarefaDisplayHandle,
            ARDUINO_RUNNING_CORE
        );

    if (criada != pdPASS) {
        tarefaDisplayHandle = nullptr;
        Serial.println(
            "Falha ao criar o servico do TFT; usando o loop principal."
        );
    } else {
        Serial.printf(
            "Servico do TFT iniciado no nucleo %d, intervalo %lu ms.\n",
            ARDUINO_RUNNING_CORE,
            static_cast<unsigned long>(
                INTERVALO_SERVICO_DISPLAY_MS
            )
        );
    }
}

void finalizarSplashDisplay() {
    splashAtiva = false;
    if (tarefaDisplayHandle != nullptr) {
        xTaskNotifyGive(tarefaDisplayHandle);
    }
}

void mostrarMensagem(
    const String& mensagem
) {
    BloqueioDisplay bloqueio;

    if (!bloqueio.foiAdquirido()) {
        return;
    }

    if (!disponivel) {
        return;
    }

    mensagemAtual = mensagem;
    telaAtual = TelaDisplay::MENSAGEM;
    solicitarApresentacao();
}

void mostrarNomeRadio(
    const String& nome,
    uint8_t estrelas,
    const char* estado,
    bool mutada,
    uint8_t posicao,
    uint8_t quantidade
) {
    BloqueioDisplay bloqueio;
    if (!bloqueio.foiAdquirido() || !disponivel) {
        return;
    }

    nomeRadioWebTftAtual = nome;
    estadoRadioWebTftAtual = estado;
    estrelasRadioWebTftAtual = estrelas > 5 ? 5 : estrelas;
    radioWebMutadaAtual = mutada;
    posicaoRadioWebTftAtual = posicao;
    quantidadeRadiosWebTftAtual = quantidade;
    telaAtual = TelaDisplay::RADIO;
    solicitarApresentacao();
}

void mostrarVolume(
    int volume
) {
    BloqueioDisplay bloqueio;

    if (!bloqueio.foiAdquirido()) {
        return;
    }

    if (!disponivel) {
        return;
    }

    volumeBarraInferior = volume;

    if (telaAtual == TelaDisplay::RADIO) {
        solicitarApresentacao();
    }
}

void mostrarConfiguracaoAlarmes(
    const DadosDisplayConfiguracaoAlarmes& dados
) {
    BloqueioDisplay bloqueio;

    if (!bloqueio.foiAdquirido() || !disponivel) {
        return;
    }

    dadosConfiguracaoAlarmesAtual = dados;
    telaAtual = TelaDisplay::CONFIGURACAO_ALARMES;
    solicitarApresentacao();
}

void mostrarConfiguracoes(const DadosDisplayConfiguracoes& dados) {
    BloqueioDisplay bloqueio;

    if (!bloqueio.foiAdquirido() || !disponivel) {
        return;
    }

    dadosConfiguracoesAtual = dados;
    telaAtual = TelaDisplay::CONFIGURACOES;
    solicitarApresentacao();
}

void configurarAparenciaRelogioTft(const AparenciaRelogio& aparencia) {
#if RADIO_UI_TFT_POC
    BloqueioDisplay bloqueio;
    if (!bloqueio.foiAdquirido()) {
        return;
    }

    aparenciaRelogioAtual = aparencia;
    marcarModeloTftAlterado();
    if (tarefaDisplayHandle != nullptr) {
        xTaskNotifyGive(tarefaDisplayHandle);
    }
#else
    (void)aparencia;
#endif
}

#if RADIO_UI_TFT_POC
void atualizarDisplayEstudio() {
    BloqueioDisplay bloqueio;
    if (bloqueio.foiAdquirido()) solicitarApresentacao();
}

bool capturarEstadoEstudio(EstadoUiTftPoc& estado) {
    {
        BloqueioDisplay bloqueio;
        if (!bloqueio.foiAdquirido() || !disponivel) return false;
        memset(&estado, 0, sizeof(estado));
        estado.volume = volumeBarraInferior;
        estado.audioNivel = medicao.nivel;
        estado.posicaoVu = leituraPonteiroVu();
        estado.audioSaturado = medicao.saturado;
        estado.audioPicoDecimosDb = medicao.picoDecimosDb;
        preencherDadosRadio(estado);
    }
    struct tm agora = {};
    estado.horarioDisponivel = obterDataHoraLocal(agora);
    if (estado.horarioDisponivel) {
        estado.hora = agora.tm_hour;
        estado.minuto = agora.tm_min;
        estado.segundo = agora.tm_sec;
        formatarDataCabecalhoRelogioTft(agora, estado.dataRelogio, sizeof(estado.dataRelogio));
    }
    ProximoAlarme alarme{};
    estado.chimeAtivo = obterConfiguracaoChime().ativo;
    estado.proximoAlarmeDisponivel = obterProximoAlarme(alarme);
    estado.alarmeHabilitado = estado.proximoAlarmeDisponivel || obterStatusAlarmes().quantidadeAtivos > 0;
    if (estado.proximoAlarmeDisponivel) {
        snprintf(estado.proximoAlarmeHorario, sizeof(estado.proximoAlarmeHorario), "%02u:%02u", alarme.hora, alarme.minuto);
        copiarTextoTft(estado.proximoAlarmeDia, sizeof(estado.proximoAlarmeDia),
            alarme.hoje ? "Hoje" : nomeDiaSemanaRelogioTft(alarme.diaSemana, true));
    }
    const auto sensor = obterLeituraSensorClima();
    estado.climaValido = sensor.disponivel && sensor.valida;
    estado.temperaturaDecimosC = sensor.temperaturaDecimosC;
    estado.umidadePercentual = arredondarUmidadePercentual(sensor.umidadeDecimosRh);
    OrigemPrevisaoClima origem;
    obterPrevisaoClimaRelogio(estado.horarioDisponivel ? &agora : nullptr, estado.colunasClima, &origem);
    estado.fontePrevisao = origem.fonte;
    estado.wifiLigado = wifiLigado();
    estado.wifiConectado = WiFi.status() == WL_CONNECTED;
    if (estado.wifiConectado) {
        estado.wifiRssi = WiFi.RSSI();
        WiFi.localIP().toString().toCharArray(estado.wifiIp, sizeof(estado.wifiIp));
    }
    const auto audio = obterStatusAudio();
    estado.dadosWebValidos = audio.estado == EstadoAudio::TOCANDO;
    estado.bitrate = audio.bitrate;
    estado.bufferMs = audio.bufferMilissegundos;
    estado.bufferBytes = audio.bufferBytes;
    estado.bufferTotalBytes = audio.bufferTotalBytes;
    copiarTextoTft(estado.codec, sizeof(estado.codec), audio.codec);
    return true;
}

bool publicarLayoutRelogio(const LayoutRelogio& layout, bool radio) {
    {
        BloqueioDisplay bloqueio;
        if (!bloqueio.foiAdquirido()) {
            return false;
        }
        if (layoutsRelogioIguais(layout, radio ? layoutRadioAtual : layoutRelogioAtual)) {
            return true;
        }
    }
    // O servidor serializa as gravações. A flash não precisa do mutex do modelo.
    if (!salvarLayoutRelogio(layout, radio)) {
        return false;
    }
    BloqueioDisplay bloqueio;
    if (!bloqueio.foiAdquirido()) {
        return false;
    }
    (radio ? layoutRadioAtual : layoutRelogioAtual) = layout;
    if (radio) radioUsaPrevisao = layoutUsaPrevisao(layout);
    marcarModeloTftAlterado();
    if (tarefaDisplayHandle != nullptr) {
        xTaskNotifyGive(tarefaDisplayHandle);
    }
    return true;
}

bool obterPreviaLayoutRelogio(const LayoutRelogio& layout, bool climaAgora,
    CaixaLayoutRelogio* caixas, CaixaLayoutRelogio* contornos, uint16_t* pixels, const AparenciaRelogio* tema, const bool* mostrarProvedor, bool radio
) {
    // O servidor Web processa uma requisição por vez. O estado grande fica fora da pilha.
    static EstadoUiTftPoc estado;
    {
        BloqueioDisplay bloqueio;
        if (!bloqueio.foiAdquirido() || !disponivel) {
            return false;
        }
        memset(&estado, 0, sizeof(estado));
        estado.volume = volumeBarraInferior;
        estado.tela = radio ? TelaUiTftPoc::RADIO_WEB : TelaUiTftPoc::RELOGIO;
        if (radio) preencherEstadoRadio(estado, &layout);
        else preencherEstadoRelogio(estado, false, &layout);
        estado.aparenciaRelogio = tema != nullptr ? *tema : aparenciaRelogioAtual;
    }

    struct tm agora = {};
    estado.horarioDisponivel = obterDataHoraLocal(agora);
    if (estado.horarioDisponivel) {
        estado.hora = agora.tm_hour;
        estado.minuto = agora.tm_min;
        estado.segundo = agora.tm_sec;
        formatarDataCabecalhoRelogioTft(agora, estado.dataRelogio, sizeof(estado.dataRelogio));
    } else {
        estado.dataRelogio[0] = '\0';
    }
    OrigemPrevisaoClima origem;
    obterPrevisaoClimaRelogio(estado.horarioDisponivel ? &agora : nullptr, estado.colunasClima, &origem);
    if (mostrarProvedor != nullptr) {
        estado.colunasClima[0].fonte = *mostrarProvedor ? origem.fonte : FontePrevisaoClima::NENHUMA;
    }
    estado.climaAgora = climaAgora;
    estado.layoutRelogio = layout;
    estado.coracaoAceso = true;  // A prévia estática mostra o ícone para facilitar o arraste.
    return renderizarPreviaLayoutRelogio(estado, caixas, contornos, pixels);
}
#endif

void configurarBrilhoTft(uint8_t percentual) {
#if RADIO_UI_TFT_POC
    percentual = constrain(
        percentual,
        BRILHO_TFT_MINIMO_PERCENTUAL,
        BRILHO_TFT_MAXIMO_PERCENTUAL
    );
    BloqueioDisplay bloqueio;
    if (
        !bloqueio.foiAdquirido() ||
        brilhoTftPercentualAtual == percentual
    ) {
        return;
    }
    brilhoTftPercentualAtual = percentual;
    marcarModeloTftAlterado();
    if (tarefaDisplayHandle != nullptr) {
        xTaskNotifyGive(tarefaDisplayHandle);
    }
#else
    (void)percentual;
#endif
}

void configurarTftLigado(bool ligado) {
#if RADIO_UI_TFT_POC
    BloqueioDisplay bloqueio;
    if (!bloqueio.foiAdquirido() || tftLigadoAtual == ligado) {
        return;
    }
    tftLigadoAtual = ligado;
    marcarModeloTftAlterado();
    if (tarefaDisplayHandle != nullptr) {
        xTaskNotifyGive(tarefaDisplayHandle);
    }
#else
    (void)ligado;
#endif
}

void configurarInversaoCoresTft(bool invertidas) {
#if RADIO_UI_TFT_POC
    BloqueioDisplay bloqueio;
    if (
        !bloqueio.foiAdquirido() ||
        coresInvertidasAtual == invertidas
    ) {
        return;
    }
    coresInvertidasAtual = invertidas;
    marcarModeloTftAlterado();
    if (tarefaDisplayHandle != nullptr) {
        xTaskNotifyGive(tarefaDisplayHandle);
    }
#else
    (void)invertidas;
#endif
}

void mostrarTelaRelogio() {
    ProximoAlarme proximo;
    obterProximoAlarme(proximo);
    const bool chimeAtivo = obterConfiguracaoChime().ativo;
    const bool wifiLigadoAgora = wifiLigado();

    BloqueioDisplay bloqueio;

    if (!bloqueio.foiAdquirido()) {
        return;
    }

    if (!disponivel) {
        return;
    }

    telaAtual = TelaDisplay::RELOGIO;
    minutoRelogioExibido = -1;
    segundoRelogioExibido = -1;
    diaRelogioExibido = -1;
    momentoUltimaConsultaRelogioMs = 0;
    horarioRelogioDisponivel = false;
    proximoAlarmeRelogio = proximo;
    fontePrevisaoRelogio = FontePrevisaoClima::NENHUMA;
    for (auto& coluna : colunasClimaRelogio) {
        coluna = {};
    }
    chimeAtivoRelogio = chimeAtivo;
    wifiTftLigado = wifiLigadoAgora;
    solicitarApresentacao();
}

void sincronizarRelogioTftComAlarmes() {
    ProximoAlarme proximo;
    obterProximoAlarme(proximo);

    BloqueioDisplay bloqueio;
    if (!bloqueio.foiAdquirido() || !disponivel) {
        return;
    }

    proximoAlarmeRelogio = proximo;
    momentoUltimaConsultaRelogioMs = 0;
    solicitarApresentacao();
}

void mostrarAlarme(
    const String& nome,
    int volume,
    uint8_t minutosSoneca
) {
    BloqueioDisplay bloqueio;

    if (!bloqueio.foiAdquirido()) {
        return;
    }

    if (!disponivel) {
        return;
    }

    nomeAlarmeAtual = nome;
    volumeAlarmeAtual = volume;
    minutosSonecaAlarmeAtual = minutosSoneca;
    telaAtual = TelaDisplay::ALARME;
    solicitarApresentacao();
}

void mostrarConfiguracaoWifi(
    const String& nomeRede,
    const String& endereco
) {
    BloqueioDisplay bloqueio;

    if (!bloqueio.foiAdquirido()) {
        return;
    }

    if (!disponivel) {
        return;
    }

    nomeRedeConfiguracaoWifi = nomeRede;
    enderecoConfiguracaoWifi = endereco;
    telaAtual = TelaDisplay::CONFIGURACAO_WIFI;
    solicitarApresentacao();
}

void processarDisplay() {
    if (testeSemTft()) return;
    if (
        tarefaDisplayHandle != nullptr &&
        xTaskGetCurrentTaskHandle() != tarefaDisplayHandle
    ) {
        return;
    }

    if (splashAtiva) {
        return;
    }

#if RADIO_UI_TFT_POC
    bool processarTft = false;
    static EstadoUiTftPoc estadoTft;
#endif

    {
        BloqueioDisplay bloqueio;
        if (!bloqueio.foiAdquirido() || !disponivel) {
            return;
        }

        const bool forcarAtualizacao = atualizacaoPendente;
        atualizacaoPendente = false;

        const bool radio = telaAtual == TelaDisplay::RADIO;
        const bool usaMedidor = tftLigadoAtual && (radio || telaAtual == TelaDisplay::RELOGIO) &&
                                estudioAtivo() && estudioUsaMedidor(radio);
        if (usaMedidor != medidorSolicitado) {
            medidorSolicitado = usaMedidor;
            solicitarMedidorNaTela(usaMedidor);
            medicao = {};
            posicaoVu = velocidadeVu = 0;
            vuEmMovimento = false;
            ultimoPassoVuMs = millis();
            ultimaMedicaoMs = ultimoPassoVuMs;
            marcarModeloTftAlterado();
        }

        if (telaAtual == TelaDisplay::RELOGIO || telaAtual == TelaDisplay::RADIO) {
            atualizarTelaRelogio(forcarAtualizacao);
            if (telaAtual == TelaDisplay::RADIO || estudioAtivo()) {
                atualizarDadosRadioWeb(forcarAtualizacao);
            }
            if (usaMedidor) {
                const uint32_t agora = millis();
                bool mudou = false;
                if (agora - ultimaMedicaoMs >= 50) {
                    ultimaMedicaoMs = agora;
                    const auto atual = lerMedidor();
                    mudou = atual.nivel != medicao.nivel || atual.saturado != medicao.saturado ||
                            atual.picoDecimosDb != medicao.picoDecimosDb;
                    medicao = atual;
                }

                // Entre leituras RMS, a agulha continua em direção ao último nível.
                if (estudioUsaPonteiroVu(radio)) {
                    const uint32_t intervalo = agora - ultimoPassoVuMs;
                    if (intervalo >= INTERVALO_VU_MS) {
                        ultimoPassoVuMs = agora;
                        if (atualizarPonteiroVu(medicao.nivel, intervalo)) mudou = true;
                        vuEmMovimento = velocidadeVu != 0 || posicaoVu != medicao.nivel * 10.f;
                    }
                } else {
                    ultimoPassoVuMs = agora;
                    posicaoVu = velocidadeVu = 0;
                    vuEmMovimento = false;
                }
                if (mudou)
                    marcarModeloTftAlterado(true);
            }
        }

#if RADIO_UI_TFT_POC
        atualizarPulsoCoracao();
        if (
            tftPocDisponivel &&
            revisaoTftProcessada != revisaoModeloTft
        ) {
            preencherEstadoUiTftPoc(estadoTft);
            revisaoTftProcessada = revisaoModeloTft;
            processarTft = true;
        }
#endif
    }

#if RADIO_UI_TFT_POC
    if (processarTft) {
        // SPI e renderizacao permanecem fora do mutex do modelo.
        processarUiTftPoc(estadoTft);
    } else if (tftPocDisponivel) {
        animarUiTftPoc();
    }
#endif
}
