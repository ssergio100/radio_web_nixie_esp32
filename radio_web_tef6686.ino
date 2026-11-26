/*
 * Arquivo principal e mapa de execução do firmware.
 *
 * O setup() inicializa, nesta ordem: interface física, relógio, receptor FM,
 * Wi-Fi, armazenamento/servidor, lista de estações e serviço de áudio web.
 *
 * O loop() apenas coordena os módulos. A reprodução de áudio acontece em
 * uma tarefa dedicada implementada em audio_radio.cpp.
 * As regras de estados, volume, estações e arquivos permanecem neste arquivo para
 * que o fluxo principal do produto possa ser lido em um só lugar.
 */

#include <Arduino.h>
#include <Wire.h>

#include "src/nucleo/configuracao.h"
#include "src/nucleo/alarmes.h"
#include "src/nucleo/radios.h"
#include "src/render/display_radio.h"
#include "src/audio/audio_radio.h"
#include "src/perifericos/controles.h"
#include "src/perifericos/indicador_led.h"
#include "src/nucleo/relogio.h"
#include "src/perifericos/nixie.h"
#include "src/perifericos/sensor_clima.h"
#include "src/rede/rede.h"
#include "src/rede/diagnostico.h"
#include "src/radio/radio_fm.h"
#include "src/audio/chaveamento_audio.h"
#include "src/audio/dfplayer.h"
#include "src/audio/chime.h"
#include "src/nucleo/configuracoes_usuario.h"

enum class EstadoEquipamento {
    RADIO_WEB,
    RADIO_FM,
    RELOGIO
};

enum class ModoInterface {
    PRINCIPAL,
    SELECAO_RADIO,
    SELECAO_FONTE,
    LISTA_ALARMES,
    EDITOR_ALARME,
    EDITOR_CAMPO_ALARME,
    DIAS_ALARME,
    DATA_ALARME,
    NOME_ALARME,
    CONFIRMAR_SAIDA_ALARME,
    AVISO_ALARME_SALVO,
    CONFIRMAR_EXCLUSAO_ALARME,
    LISTA_CHIME,
    CONFIGURAR_CHIME,
    LISTA_CONFIGURACOES,
    CONFIGURAR_REPOUSO_TFT,
    CONFIGURAR_BRILHO_TFT,
    CONFIGURAR_CORES_TFT,
    CONFIGURAR_INVERSAO_TFT,
    MENU_CONTEXTUAL_RELOGIO
};

enum class ItemMenuPrincipal : uint8_t {
    RELOGIO,
    RADIO_FM,
    RADIO_WEB,
    CONFIGURACOES
};

enum class CampoConfiguracaoChime : uint8_t {
    ATIVO,
    PERIODICIDADE,
    ARQUIVO_DFPLAYER,
    VOLUME,
    SILENCIO_NOTURNO,
    INICIO_SILENCIO,
    FIM_SILENCIO
};

enum class CampoEditorAlarme : uint8_t {
    HORA,
    REPETICAO,
    FONTE,
    ARQUIVO_DFPLAYER,
    VOLUME,
    DURACAO,
    ATIVO,
    NOME,
    EXCLUIR
};

enum class FaseAlarme {
    INATIVO,
    AGUARDANDO_PARADA_RADIO,
    AGUARDANDO_WIFI_RADIO,
    AGUARDANDO_POWER_DOWN_DAC_FM,
    AGUARDANDO_POWER_DOWN_DAC_DFPLAYER,
    TOCANDO
};

// Estado da navegação comandada pelo encoder de rádios.
ModoInterface modoInterface = ModoInterface::PRINCIPAL;
EstadoEquipamento estadoEquipamento =
    EstadoEquipamento::RELOGIO;
ItemMenuPrincipal itemMenuPrincipalEmSelecao =
    ItemMenuPrincipal::RELOGIO;
uint8_t indiceItemContextoRelogio = 0;

ConfiguracaoAlarme configuracoesAlarmes[QUANTIDADE_MAXIMA_ALARMES];
size_t quantidadeConfiguracoesAlarmes = 0;
size_t indiceAlarmeSelecionado = 0;
ConfiguracaoAlarme alarmeEmEdicao;
ConfiguracaoAlarme alarmeAntesEdicao;
ConfiguracaoAlarme alarmeCampoEmEdicao;
uint8_t indiceCampoAlarme = 0;
uint8_t diaAlarmeSelecionado = 1;
uint8_t subcampoAlarmeSelecionado = 0;
uint8_t opcaoRepeticaoAlarme = 0;
uint8_t opcaoSaidaAlarme = 2;
uint32_t momentoAvisoAlarmeSalvoMs = 0;
bool confirmarExclusaoAlarme = false;
bool erroPersistenciaAlarme = false;
bool alarmeNovoEmEdicao = false;
bool alarmeAlterado = false;
EditorNomeAlarme editorNomeAlarme;
uint32_t sequenciaEventoInterfaceAlarmes = 0;
uint32_t momentoEventoInterfaceAlarmesUs = 0;

ConfiguracoesUsuario configuracoesUsuario;
uint8_t indiceConfiguracaoSelecionada = 0;
uint16_t repousoTftEmAjuste = 0;
uint8_t brilhoTftEmAjuste = BRILHO_TFT_PADRAO_PERCENTUAL;
uint8_t corBaseVerde6EmAjuste = COR_TFT_BASE_VERDE_PADRAO;
uint8_t corDestaqueVerde6EmAjuste = COR_TFT_DESTAQUE_VERDE_PADRAO;
uint8_t corBaseVerde6AntesDaPrevia = COR_TFT_BASE_VERDE_PADRAO;
uint8_t corDestaqueVerde6AntesDaPrevia = COR_TFT_DESTAQUE_VERDE_PADRAO;
bool coresInvertidasTftEmAjuste = TFT_CORES_INVERTIDAS;
bool coresInvertidasTftAntesDaPrevia = TFT_CORES_INVERTIDAS;
unsigned long momentoUltimaAtividadeTftMs = 0;
bool tftEmRepouso = false;

int volumeAtual = VOLUME_PADRAO;

int indiceRadioAtual = 0;
int indiceRadioEmSelecao = 0;
uint32_t idRadioAtual = 0;

unsigned long momentoUltimaAlteracaoVolumeMs = 0;
unsigned long momentoUltimaAtividadeSelecaoMs = 0;

bool barraVolumeVisivel = false;
bool ativacaoRadioPendente = false;
bool ativacaoRadioFmPendente = false;
unsigned long inicioPowerDownDacMs = 0;
long navegacaoFmDurantePowerDown = 0;
uint32_t momentoNavegacaoFmDurantePowerDownUs = 0;
uint32_t sequenciaNavegacaoFmDurantePowerDown = 0;

bool alarmeEmExecucao = false;
bool alarmeObservouAudioAtivo = false;
FaseAlarme faseAlarme = FaseAlarme::INATIVO;
EstadoEquipamento estadoAntesDoAlarme =
    EstadoEquipamento::RADIO_WEB;
DisparoAlarme alarmeAtual;
unsigned long inicioAlarmeAtualMs = 0;
unsigned long inicioPreparacaoFonteAlarmeMs = 0;
unsigned long proximaTentativaAudioAlarmeMs = 0;
unsigned long inicioPowerDownAlarmeFmMs = 0;
bool sonecaAlarmeAgendada = false;
uint8_t minutosSonecaAlarme = 0;
unsigned long momentoDisparoSonecaMs = 0;
DisparoAlarme alarmeEmSoneca;

bool chimeEmExecucao = false;
ConfiguracaoChime configuracaoChimeEmEdicao;
ConfiguracaoChime configuracaoChimeAntesEdicao;
uint8_t indiceChimeSelecionado = 0;
CampoConfiguracaoChime campoChimeEmEdicao =
    CampoConfiguracaoChime::ATIVO;
bool erroPersistenciaChime = false;

// =====================================================
// Protótipos
// =====================================================

void mostrarRadioNoDisplay(int indiceRadio);
void solicitarReproducaoRadio(int indiceRadio);
bool sincronizarRadioAtualComCatalogo();

void entrarModoSelecaoRadio();
void confirmarSelecaoRadio();
void cancelarSelecaoRadio();
void entrarModoSelecaoFonte(long deslocamentoInicial = 0);
void processarNavegacaoFontes(long deslocamento);
void confirmarSelecaoFonte();
void cancelarSelecaoFonte();
void cancelarSelecaoFontePorInatividade();
void entrarMenuContextoRelogio(uint8_t indiceInicial = 0);
void apresentarMenuContextoRelogio();
void processarControlesMenuContextoRelogio(const LeituraControles& leitura);
void cancelarMenuContextoPorInatividade();
void entrarListaAlarmes();
void apresentarListaAlarmes();
void apresentarEditorAlarme();
void processarControlesAlarmes(const LeituraControles& leitura);
void encerrarInterfaceAlarmes();
void entrarConfiguracaoChime();
void apresentarConfiguracaoChime();
void processarControlesChime(const LeituraControles& leitura);
void entrarListaConfiguracoes();
void apresentarConfiguracoes();
void processarControlesConfiguracoes(const LeituraControles& leitura);
void processarRepousoTft();
void colocarFontesSistemaEmStandby();
void entrarEstadoRelogio();
void entrarEstadoRadioWeb();
void entrarEstadoRadioFm();
void processarAtivacaoRadioWeb();
void processarAtivacaoRadioFm();

void processarLeituraControles(
    const LeituraControles& leitura
);

void processarAjusteVolume(
    long deslocamentoVolume
);

void processarNavegacaoRadios(
    long deslocamentoEncoder
);

void restaurarBarraAposTempoVolume();
void cancelarSelecaoRadioPorInatividade();

void atualizarDisplayEstadoAudio(
    bool forcarAtualizacao = false
);
void atualizarApresentacaoRadioFm(
    bool forcarAtualizacao = false
);

void processarAgendamentoAlarmes();
void processarChimeHorario();
void finalizarChimeHorario();
void processarPreviaChime();
void finalizarPreviaChime();
void iniciarExecucaoAlarme(const DisparoAlarme& disparo);
void prepararFonteAlarme();
bool alarmeAtualUsaRadioWeb();
bool alarmeAtualUsaRadioFm();
bool alarmeAtualUsaDfPlayer();
void ativarFonteRadioFmAlarme();
void usarSomPadraoAposFalhaRadioFm();
void iniciarCicloAudioAlarme();
void processarExecucaoAlarme();
void processarControlesAlarmeAtivo(const LeituraControles& leitura);
void agendarSonecaAlarme();
void cancelarCadeiaSonecaAlarme();
void finalizarExecucaoAlarme(
    bool interrompidoPeloUsuario,
    bool voltarAoRelogio
);

// =====================================================
// Setup
// =====================================================

void setup() {
    Serial.begin(115200);

    // O TFT e a splash entram primeiro. A propria inicializacao dos demais
    // modulos mantem a imagem visivel, sem acrescentar espera artificial.
    iniciarDisplay();
    delay(1000);

    // Barramento dos periféricos I2C, independente do TFT (que usa SPI).
    Wire.begin(
        PIN_BARRAMENTO_I2C_SDA,
        PIN_BARRAMENTO_I2C_SCL,
        FREQUENCIA_BARRAMENTO_I2C_HZ
    );

    configuracoesUsuario = carregarConfiguracoesUsuario();
    configurarAtenuacaoRadioFm(0);
    configurarAjustesRadioFm(AjustesRecepcaoRadioFm{});
    configurarAtenuacaoRadioWeb(0);
    configurarAtenuacaoDfPlayer(0);
    configurarBrilhoTft(configuracoesUsuario.brilhoTftPercentual);
    configurarCoresInterfaceTft(
        configuracoesUsuario.corBaseVerde6,
        configuracoesUsuario.corDestaqueVerde6
    );
    configurarInversaoCoresTft(configuracoesUsuario.coresInvertidasTft);
    iniciarControles();
    momentoUltimaAtividadeTftMs = millis();

    // Antes de GPA7/GPA6/GPA5/GPA4 virarem saídas, o latch recebe o estado
    // seguro: GPA4=LOW desliga o TEF6686, GPA5 seleciona FM e GPA7/GPA6
    // ficam HIGH (mute dos NS8002).
    const bool chaveamentoAudioPronto = iniciarChaveamentoAudio();
    if (!chaveamentoAudioPronto) {
        mostrarMensagem("Falha no mute dos amplificadores");
        finalizarSplashDisplay();
        return;
    }

    // O DFPlayer prepara somente a UART e o catálogo numérico. Seu DAC e os
    // NS8002 permanecem em mute até um futuro alarme, chime ou prévia.
    const bool dfPlayerPronto = iniciarDfPlayer();
    if (!dfPlayerPronto) {
        Serial.println(
            "DFPlayer indisponivel; demais fontes continuam operacionais."
        );
    }

    // O RTC fornece hora imediatamente; o NTP o corrige quando a rede entrar.
    iniciarRelogio();
    iniciarSensorClima();
    configurarSincronizacaoAutomaticaRelogio(true);
    configurarProtecaoCatodosNixie(
        NIXIE_INTERVALO_PROTECAO_CATODOS_PADRAO_MIN,
        NIXIE_DURACAO_PROTECAO_CATODOS_PADRAO_MS
    );
    iniciarNixies();

    // O TEF6686 permanece sem alimentação no modo relógio. Ao selecionar FM,
    // GPA4 sobe antes de o driver ser inicializado; fora do FM volta a LOW.

    const bool wifiPossuiCredenciais = prepararWifiEmStandby();

    const bool armazenamentoPronto =
        iniciarArmazenamentoEServidorWeb(false);
    if (!armazenamentoPronto) {
        mostrarMensagem(
            "Erro no armazenamento"
        );
        finalizarSplashDisplay();
        return;
    }

    // Os alarmes e as estações são carregados antes do serviço de áudio.
    iniciarAlarmes();
    carregarConfiguracaoChime();

    carregarRadios();

    const bool servicoAudioPronto = iniciarAudio(volumeAtual, true);
    if (!servicoAudioPronto) {
        mostrarMensagem(
            "Erro no audio"
        );
        finalizarSplashDisplay();
        return;
    }

    indiceRadioAtual = 0;
    indiceRadioEmSelecao = indiceRadioAtual;

    if (!wifiPossuiCredenciais) {
        configurarSaidaAudioStandby();
    }
    finalizarSplashDisplay();
    entrarEstadoRelogio();
    if (!wifiPossuiCredenciais) {
        conectarWifi();
        configurarSaidaAudioStandby();
    }
}

// =====================================================
// Loop
// =====================================================

void loop() {
    LeituraControles leituraControles =
        lerControles();

    if (processarPortalConfiguracaoWifi() && !ativacaoRadioPendente) {
        entrarEstadoRelogio();
    }

    const bool houveAtividadeInterface =
        leituraControles.deslocamentoEncoderVolume != 0 ||
        leituraControles.deslocamentoEncoderNavegacao != 0 ||
        leituraControles.cliqueVolumeDetectado ||
        leituraControles.cliqueNavegacaoDetectado;
    if (houveAtividadeInterface) {
        momentoUltimaAtividadeTftMs = millis();
        if (tftEmRepouso) {
            tftEmRepouso = false;
            configurarTftLigado(true);
            // O primeiro evento apenas acorda a tela, sem alterar a opção
            // que permaneceu selecionada durante o repouso.
            leituraControles = LeituraControles{};
        }
    }

    // Precisa ocorrer antes de qualquer retorno antecipado do coordenador.
    processarDfPlayer();

    // A interface física tem precedência sobre todos os serviços
    // cooperativos. Áudio e display continuam em suas tarefas dedicadas.
    processarRelogio();
    processarSensorClima();
    processarNixies();
    processarAgendamentoAlarmes();
    processarChimeHorario();
    processarPreviaChime();

    // Contingência: retorna imediatamente quando DisplayService está ativo.
    processarDisplay();
    processarRepousoTft();

    if (alarmeEmExecucao) {
        processarControlesAlarmeAtivo(leituraControles);
        atualizarIndicadorEstadoAudio();
        registrarTelemetriaPeriodica();
        return;
    }

    if (chimeEmExecucao && houveAtividadeInterface) {
        // Durante o toque, qualquer ação física serve primeiro para
        // silenciar o chime. O mesmo evento não navega pela interface.
        finalizarChimeHorario();
        return;
    }

    processarLeituraControles(leituraControles);
    cancelarSelecaoFontePorInatividade();
    cancelarMenuContextoPorInatividade();

    processarAtivacaoRadioFm();
    processarRadioFm();

    restaurarBarraAposTempoVolume();

    if (ativacaoRadioPendente) {
        supervisionarWifi();
        processarAtivacaoRadioWeb();
        atualizarIndicadorEstadoAudio();
        registrarTelemetriaPeriodica();
        return;
    }

    if (estadoEquipamento == EstadoEquipamento::RELOGIO) {
        registrarTelemetriaPeriodica();
        return;
    }

    if (estadoEquipamento == EstadoEquipamento::RADIO_FM) {
        if (!ativacaoRadioFmPendente) {
            atualizarApresentacaoRadioFm();
        }
        registrarTelemetriaPeriodica();
        return;
    }

    if (estadoEquipamento == EstadoEquipamento::RADIO_WEB) {
        cancelarSelecaoRadioPorInatividade();
        supervisionarWifi();
        processarServidorWeb();
    }

    atualizarIndicadorEstadoAudio();
    atualizarDisplayEstadoAudio();

    registrarTelemetriaPeriodica();
}

// =====================================================
// Alarmes
// =====================================================

void processarAgendamentoAlarmes() {
    DisparoAlarme disparo;

    if (verificarDisparoAlarme(disparo)) {
        cancelarCadeiaSonecaAlarme();
        iniciarExecucaoAlarme(disparo);
        return;
    }

    if (
        !sonecaAlarmeAgendada ||
        static_cast<int32_t>(millis() - momentoDisparoSonecaMs) < 0
    ) {
        return;
    }

    sonecaAlarmeAgendada = false;
    disparo = alarmeEmSoneca;
    iniciarExecucaoAlarme(disparo);
    Serial.printf(
        "Soneca concluida: alarme %lu retomado apos %u minuto(s).\n",
        static_cast<unsigned long>(disparo.id),
        static_cast<unsigned>(minutosSonecaAlarme)
    );
}

void processarChimeHorario() {
    if (chimeEmExecucao) {
        EstadoDfPlayer estado = obterEstadoDfPlayer();

        if (
            estado.fase == FaseDfPlayer::CONCLUIDO ||
            estado.fase == FaseDfPlayer::ERRO
        ) {
            finalizarChimeHorario();
        }

        return;
    }

    ConfiguracaoChime configuracao;
    if (!verificarDisparoChime(configuracao)) {
        return;
    }

    if (DEBUG_CHIME) {
        EstadoDfPlayer estado = obterEstadoDfPlayer();
        Serial.printf(
            "CHIME DEBUG coordenador: janela recebida; equipamento=%u "
            "alarme=%u dfUso=%u dfFase=%u.\n",
            static_cast<unsigned>(estadoEquipamento),
            alarmeEmExecucao ? 1U : 0U,
            static_cast<unsigned>(estado.uso),
            static_cast<unsigned>(estado.fase)
        );
    }

    // O horário é consumido mesmo com um alarme em curso: alarmes têm
    // prioridade e o chime não deve começar atrasado no mesmo minuto.
    if (alarmeEmExecucao) {
        Serial.println(
            "CHIME DEBUG coordenador: disparo ignorado; alarme em execucao."
        );
        return;
    }

    finalizarPreviaChime();

    if (!reproduzirSomDfPlayer(
        configuracao.som,
        configuracao.volume,
        UsoDfPlayer::CHIME
    )) {
        EstadoDfPlayer estado = obterEstadoDfPlayer();
        Serial.printf(
            "CHIME DEBUG coordenador: falha ao iniciar DFPlayer; "
            "pronto=%u fase=%u erro=%u.\n",
            estado.pronto ? 1U : 0U,
            static_cast<unsigned>(estado.fase),
            static_cast<unsigned>(estado.erro)
        );
        return;
    }

    chimeEmExecucao = true;
    Serial.printf(
        "CHIME DEBUG coordenador: chime iniciado; som=%03u volume=%u/%u "
        "intervalo=%u min.\n",
        static_cast<unsigned>(configuracao.som),
        static_cast<unsigned>(configuracao.volume),
        static_cast<unsigned>(VOLUME_MAXIMO),
        static_cast<unsigned>(configuracao.intervaloMinutos)
    );
}

void finalizarChimeHorario() {
    if (!chimeEmExecucao) {
        return;
    }

    if (DEBUG_CHIME) {
        EstadoDfPlayer estado = obterEstadoDfPlayer();
        Serial.printf(
            "CHIME DEBUG coordenador: finalizando; fase=%u uso=%u "
            "reproduzindo=%u.\n",
            static_cast<unsigned>(estado.fase),
            static_cast<unsigned>(estado.uso),
            estado.reproduzindo ? 1U : 0U
        );
    }
    pararDfPlayer();
    if (estadoEquipamento == EstadoEquipamento::RELOGIO) {
        configurarSaidaAudioStandby();
    }
    chimeEmExecucao = false;
    Serial.println("CHIME DEBUG coordenador: chime finalizado.");
}

void processarPreviaChime() {
    EstadoDfPlayer estado = obterEstadoDfPlayer();
    if (
        estado.uso == UsoDfPlayer::PREVIA &&
        (
            estado.fase == FaseDfPlayer::CONCLUIDO ||
            estado.fase == FaseDfPlayer::ERRO
        )
    ) {
        finalizarPreviaChime();
    }
}

void finalizarPreviaChime() {
    EstadoDfPlayer estado = obterEstadoDfPlayer();
    if (estado.uso != UsoDfPlayer::PREVIA) {
        return;
    }

    pararDfPlayer();
    Serial.println("Previa do chime finalizada.");
}

void iniciarExecucaoAlarme(const DisparoAlarme& disparo) {
    if (chimeEmExecucao) {
        finalizarChimeHorario();
    }
    finalizarPreviaChime();
    if (obterEstadoDfPlayer().uso == UsoDfPlayer::PREVIA) {
        pararDfPlayer();
    }

    bool iniciandoCadeia = !alarmeEmExecucao;

    if (iniciandoCadeia) {
        estadoAntesDoAlarme = estadoEquipamento;

        if (estadoAntesDoAlarme == EstadoEquipamento::RADIO_WEB) {
            desativarServidorWeb();
        }
    } else {
        Serial.printf(
            "Alarme %lu substituiu o alarme %lu.\n",
            static_cast<unsigned long>(disparo.id),
            static_cast<unsigned long>(alarmeAtual.id)
        );
    }

    // Toda troca de fonte começa em mute. Rádio FM mantém internamente a
    // última frequência sintonizada mesmo quando o TEF6686 entra em repouso.
    definirAlarmeFmAtivo(false);
    configurarSaidaAudioStandby();

    if (!disparo.radioFm) {
        StatusRadioFm statusFm = obterStatusRadioFm();

        if (
            statusFm.estado == EstadoRadioFm::ATIVO ||
            statusFm.estado == EstadoRadioFm::BUSCANDO
        ) {
            desativarRadioFm();
        }

        if (
            disparo.somDfPlayer == 0 &&
            !decoderDacEstaAtivo()
        ) {
            bool usarSomPadrao =
                !disparo.radioWebUltimaEstacao &&
                (
                    disparo.radioId == 0 ||
                    obterRadioPorId(disparo.radioId) == nullptr
                );

            if (!retomarAudio(disparo.volume, usarSomPadrao)) {
                Serial.println(
                    "Alarme: falha ao retomar o servico de audio."
                );
            }
        }

        if (disparo.somDfPlayer == 0) {
            configurarSaidaAudioDac(
                disparo.volume <= VOLUME_MINIMO
            );
        }
    }

    alarmeAtual = disparo;
    if (alarmeAtual.radioWebUltimaEstacao) {
        alarmeAtual.radioId = idRadioAtual;
    }
    alarmeEmExecucao = true;
    alarmeObservouAudioAtivo = false;
    inicioAlarmeAtualMs = millis();
    inicioPreparacaoFonteAlarmeMs = 0;
    proximaTentativaAudioAlarmeMs = 0;
    inicioPowerDownAlarmeFmMs = 0;

    modoInterface = ModoInterface::PRINCIPAL;
    barraVolumeVisivel = false;
    // O alarme sempre assume o primeiro plano. Reinicia o temporizador para
    // que uma tela que estava em repouso nao seja apagada novamente no mesmo
    // ciclo do loop antes de apresentar o nome do alarme.
    tftEmRepouso = false;
    momentoUltimaAtividadeTftMs = millis();
    configurarTftLigado(true);

    prepararFonteAlarme();
    mostrarAlarme(
        alarmeAtual.nome,
        alarmeAtual.volume,
        minutosSonecaAlarme
    );

    Serial.printf(
        "Alarme iniciado: %s (ID %lu).\n",
        alarmeAtual.nome.c_str(),
        static_cast<unsigned long>(alarmeAtual.id)
    );
}

bool alarmeAtualUsaRadioWeb() {
    return
        !alarmeAtual.radioFm &&
        alarmeAtual.radioId != 0 &&
        obterRadioPorId(alarmeAtual.radioId) != nullptr;
}

bool alarmeAtualUsaRadioFm() {
    return alarmeAtual.radioFm;
}

bool alarmeAtualUsaDfPlayer() {
    return alarmeAtual.somDfPlayer != 0;
}

void usarSomPadraoAposFalhaRadioFm() {
    Serial.println(
        "Alarme: Radio FM indisponivel; usando som padrao."
    );

    definirAlarmeFmAtivo(false);
    alarmeAtual.radioFm = false;
    desativarRadioFm();

    if (
        !decoderDacEstaAtivo() &&
        !retomarAudio(alarmeAtual.volume, true)
    ) {
        Serial.println(
            "Alarme: falha ao preparar o DAC para o som padrao."
        );
    }

    configurarSaidaAudioDac(
        alarmeAtual.volume <= VOLUME_MINIMO
    );
    inicioPreparacaoFonteAlarmeMs = 0;
    inicioPowerDownAlarmeFmMs = 0;
    prepararFonteAlarme();
}

void ativarFonteRadioFmAlarme() {
    inicioPowerDownAlarmeFmMs = 0;

    if (!ativarRadioFm(alarmeAtual.volume)) {
        usarSomPadraoAposFalhaRadioFm();
        return;
    }

    if (!configurarSaidaAudioFm(
        alarmeAtual.volume <= VOLUME_MINIMO
    )) {
        Serial.println(
            "Alarme: falha ao habilitar os NS8002 para o Radio FM."
        );
        usarSomPadraoAposFalhaRadioFm();
        return;
    }
    definirAlarmeFmAtivo(true);
    faseAlarme = FaseAlarme::TOCANDO;

    StatusRadioFm statusFm = obterStatusRadioFm();
    Serial.printf(
        "Alarme: Radio FM ativado na ultima sintonia, %u.%02u MHz.\n",
        statusFm.frequencia10kHz / 100,
        statusFm.frequencia10kHz % 100
    );
}

void prepararFonteAlarme() {
    if (alarmeAtualUsaRadioFm()) {
        bool decoderEstavaAtivo = decoderDacEstaAtivo();
        StatusRadioFm statusFm = obterStatusRadioFm();

        if (
            statusFm.estado == EstadoRadioFm::ATIVO ||
            statusFm.estado == EstadoRadioFm::BUSCANDO
        ) {
            configurarSaidaAudioStandby();
            desativarRadioFm();
        }

        // A alimentação do TEF6686 vem antes de qualquer acesso I2C. Durante
        // a preparação, os NS8002 continuam em mute e só serão habilitados
        // depois que o receptor estiver inicializado.
        if (!configurarHabilitacaoRadioFm(true)) {
            Serial.println(
                "Alarme: falha ao colocar GPA4 em HIGH para o Radio FM."
            );
            usarSomPadraoAposFalhaRadioFm();
            return;
        }
        configurarSaidaAudioStandby();

        if (!suspenderAudio()) {
            Serial.println(
                "Alarme: falha ao desligar o DAC antes do Radio FM."
            );
            usarSomPadraoAposFalhaRadioFm();
            return;
        }

        if (wifiLigado()) {
            desligarWifi();
        }

        if (decoderEstavaAtivo) {
            faseAlarme = FaseAlarme::AGUARDANDO_POWER_DOWN_DAC_FM;
            inicioPowerDownAlarmeFmMs = millis();
            return;
        }

        ativarFonteRadioFmAlarme();
        return;
    }

    if (alarmeAtualUsaDfPlayer()) {
        bool decoderEstavaAtivo = decoderDacEstaAtivo();
        configurarSaidaAudioStandby();

        if (decoderEstavaAtivo) {
            if (!suspenderAudio()) {
                Serial.println(
                    "Alarme: falha ao desligar o DAC antes do DFPlayer."
                );
                alarmeAtual.somDfPlayer = 0;
                prepararFonteAlarme();
                return;
            }
            if (wifiLigado()) {
                desligarWifi();
            }
            faseAlarme =
                FaseAlarme::AGUARDANDO_POWER_DOWN_DAC_DFPLAYER;
            inicioPowerDownAlarmeFmMs = millis();
            return;
        }

        if (wifiLigado()) {
            desligarWifi();
        }
        if (!reproduzirSomDfPlayer(
            alarmeAtual.somDfPlayer,
            alarmeAtual.volume,
            UsoDfPlayer::ALARME
        )) {
            Serial.println(
                "Alarme: DFPlayer indisponivel; usando som padrao."
            );
            alarmeAtual.somDfPlayer = 0;
            if (
                !decoderDacEstaAtivo() &&
                !retomarAudio(alarmeAtual.volume, true)
            ) {
                Serial.println(
                    "Alarme: falha ao preparar DAC para fallback."
                );
            }
            configurarSaidaAudioDac(
                alarmeAtual.volume <= VOLUME_MINIMO
            );
            prepararFonteAlarme();
            return;
        }

        faseAlarme = FaseAlarme::TOCANDO;
        return;
    }

    if (alarmeAtualUsaRadioWeb()) {
        if (wifiConectado()) {
            faseAlarme = FaseAlarme::TOCANDO;
            iniciarCicloAudioAlarme();
            return;
        }

        if (!iniciarReconexaoWifiSalvo()) {
            Serial.println(
                "Alarme: rede salva indisponivel; usando som padrao."
            );
            alarmeAtual.radioId = 0;
            prepararFonteAlarme();
            return;
        }

        pararAudio();
        faseAlarme = FaseAlarme::AGUARDANDO_WIFI_RADIO;
        inicioPreparacaoFonteAlarmeMs = millis();
        return;
    }

    if (alarmeAtual.radioId != 0) {
        Serial.printf(
            "Alarme: radio ID %lu inexistente; usando som padrao.\n",
            static_cast<unsigned long>(alarmeAtual.radioId)
        );
    }

    // Arquivos locais só começam depois que qualquer stream de rede terminou
    // e a pilha Wi-Fi foi completamente desligada.
    if (wifiLigado()) {
        faseAlarme = FaseAlarme::AGUARDANDO_PARADA_RADIO;

        if (!pararAudio()) {
            proximaTentativaAudioAlarmeMs = millis() + 200;
            Serial.println(
                "Alarme: comando para parar a fonte de rede rejeitado."
            );
        }

        return;
    }

    faseAlarme = FaseAlarme::TOCANDO;
    iniciarCicloAudioAlarme();
}

void iniciarCicloAudioAlarme() {
    alarmeObservouAudioAtivo = false;

    const Radio* radio =
        obterRadioPorId(alarmeAtual.radioId);

    if (radio != nullptr) {
        if (inicioPreparacaoFonteAlarmeMs == 0) {
            inicioPreparacaoFonteAlarmeMs = millis();
        }

        if (!tocarRadioAlarme(
            radio->nome,
            radio->url,
            alarmeAtual.volume
        )) {
            proximaTentativaAudioAlarmeMs = millis() + 2000;
            Serial.println("Alarme: comando da radio rejeitado.");
        }

        return;
    }

    if (!tocarArquivoAlarme(
        "",
        alarmeAtual.volume
    )) {
        proximaTentativaAudioAlarmeMs = millis() + 2000;
        Serial.println("Alarme: comando de audio rejeitado.");
    }
}

void processarExecucaoAlarme() {
    unsigned long agoraMs = millis();
    constexpr uint32_t MILISSEGUNDOS_POR_MINUTO = 60000;
    uint32_t duracaoMaximaMs =
        (
            alarmeAtual.duracaoMinutos > 0
                ? alarmeAtual.duracaoMinutos
                : DURACAO_MAXIMA_ALARME_MINUTOS
        ) *
        MILISSEGUNDOS_POR_MINUTO;

    if (agoraMs - inicioAlarmeAtualMs >= duracaoMaximaMs) {
        cancelarCadeiaSonecaAlarme();
        finalizarExecucaoAlarme(false, false);
        return;
    }

    StatusAudio statusAudio = obterStatusAudio();

    if (faseAlarme == FaseAlarme::AGUARDANDO_POWER_DOWN_DAC_FM) {
        if (
            millis() - inicioPowerDownAlarmeFmMs >=
                TEMPO_POWER_DOWN_PCM5102A_MS
        ) {
            ativarFonteRadioFmAlarme();
        }

        return;
    }

    if (
        faseAlarme ==
        FaseAlarme::AGUARDANDO_POWER_DOWN_DAC_DFPLAYER
    ) {
        if (
            agoraMs - inicioPowerDownAlarmeFmMs >=
                TEMPO_POWER_DOWN_PCM5102A_MS
        ) {
            inicioPowerDownAlarmeFmMs = 0;
            prepararFonteAlarme();
        }
        return;
    }

    if (alarmeAtualUsaRadioFm()) {
        StatusRadioFm statusFm = obterStatusRadioFm();

        if (
            faseAlarme == FaseAlarme::TOCANDO &&
            (
                statusFm.estado == EstadoRadioFm::ERRO ||
                statusFm.estado == EstadoRadioFm::INDISPONIVEL
            )
        ) {
            usarSomPadraoAposFalhaRadioFm();
        }

        return;
    }

    if (alarmeAtualUsaDfPlayer()) {
        EstadoDfPlayer estadoDfPlayer = obterEstadoDfPlayer();
        if (estadoDfPlayer.fase == FaseDfPlayer::CONCLUIDO) {
            reproduzirSomDfPlayer(
                alarmeAtual.somDfPlayer,
                alarmeAtual.volume,
                UsoDfPlayer::ALARME
            );
        } else if (estadoDfPlayer.fase == FaseDfPlayer::ERRO) {
            pararDfPlayer();
            alarmeAtual.somDfPlayer = 0;
            if (
                !decoderDacEstaAtivo() &&
                !retomarAudio(alarmeAtual.volume, true)
            ) {
                Serial.println(
                    "Alarme: fallback do DFPlayer sem DAC."
                );
            }
            configurarSaidaAudioDac(
                alarmeAtual.volume <= VOLUME_MINIMO
            );
            prepararFonteAlarme();
        }
        return;
    }

    if (faseAlarme == FaseAlarme::AGUARDANDO_WIFI_RADIO) {
        if (wifiConectado()) {
            faseAlarme = FaseAlarme::TOCANDO;
            inicioPreparacaoFonteAlarmeMs = 0;
            iniciarCicloAudioAlarme();
            Serial.println(
                "Alarme: Wi-Fi conectado; iniciando radio web."
            );
        } else if (
            agoraMs - inicioPreparacaoFonteAlarmeMs >=
            TEMPO_LIMITE_CONEXAO_RADIO_ALARME_MS
        ) {
            Serial.println(
                "Alarme: limite da conexao atingido; usando som padrao."
            );
            alarmeAtual.radioId = 0;
            prepararFonteAlarme();
        }

        return;
    }

    if (faseAlarme == FaseAlarme::AGUARDANDO_PARADA_RADIO) {
        if (statusAudio.estado == EstadoAudio::PARADO) {
            if (wifiLigado()) {
                desligarWifi();
            }

            faseAlarme = FaseAlarme::TOCANDO;
            iniciarCicloAudioAlarme();
            Serial.println(
                "Alarme: radio parada e Wi-Fi desligado; iniciando audio."
            );
        } else if (
            proximaTentativaAudioAlarmeMs != 0 &&
            static_cast<int32_t>(
                agoraMs - proximaTentativaAudioAlarmeMs
            ) >= 0
        ) {
            if (pararAudio()) {
                proximaTentativaAudioAlarmeMs = 0;
            } else {
                proximaTentativaAudioAlarmeMs = agoraMs + 200;
            }
        }

        return;
    }

    if (alarmeAtualUsaRadioWeb()) {
        if (
            statusAudio.estado == EstadoAudio::TOCANDO ||
            statusAudio.estado == EstadoAudio::DEGRADADO
        ) {
            inicioPreparacaoFonteAlarmeMs = 0;
            return;
        }

        if (inicioPreparacaoFonteAlarmeMs == 0) {
            inicioPreparacaoFonteAlarmeMs = agoraMs;
        }

        if (
            proximaTentativaAudioAlarmeMs != 0 &&
            (
                statusAudio.estado == EstadoAudio::ERRO ||
                statusAudio.estado == EstadoAudio::PARADO
            ) &&
            static_cast<int32_t>(
                agoraMs - proximaTentativaAudioAlarmeMs
            ) >= 0
        ) {
            proximaTentativaAudioAlarmeMs = agoraMs + 2000;
            iniciarCicloAudioAlarme();
        }

        if (
            agoraMs - inicioPreparacaoFonteAlarmeMs >=
            TEMPO_LIMITE_CONEXAO_RADIO_ALARME_MS
        ) {
            Serial.println(
                "Alarme: radio web indisponivel; usando som padrao."
            );
            alarmeAtual.radioId = 0;
            prepararFonteAlarme();
        }

        return;
    }

    if (
        statusAudio.estado == EstadoAudio::BUFFERIZANDO ||
        statusAudio.estado == EstadoAudio::TOCANDO ||
        statusAudio.estado == EstadoAudio::DEGRADADO
    ) {
        alarmeObservouAudioAtivo = true;
        return;
    }

    if (
        statusAudio.estado == EstadoAudio::PARADO &&
        alarmeObservouAudioAtivo
    ) {
        iniciarCicloAudioAlarme();
        return;
    }

    if (
        statusAudio.estado == EstadoAudio::ERRO &&
        static_cast<int32_t>(
            agoraMs - proximaTentativaAudioAlarmeMs
        ) >= 0
    ) {
        proximaTentativaAudioAlarmeMs = agoraMs + 2000;
        iniciarCicloAudioAlarme();
    }
}

void cancelarCadeiaSonecaAlarme() {
    sonecaAlarmeAgendada = false;
    minutosSonecaAlarme = 0;
    momentoDisparoSonecaMs = 0;
    alarmeEmSoneca = DisparoAlarme{};
}

void processarControlesAlarmeAtivo(const LeituraControles& leitura) {
    if (leitura.cliqueNavegacaoDetectado) {
        cancelarCadeiaSonecaAlarme();
        finalizarExecucaoAlarme(true, true);
    } else if (leitura.cliqueVolumeDetectado) {
        agendarSonecaAlarme();
    } else {
        if (leitura.deslocamentoEncoderVolume != 0) {
            processarAjusteVolume(leitura.deslocamentoEncoderVolume);
        }
        processarExecucaoAlarme();
    }

    if (alarmeAtualUsaRadioWeb()) {
        supervisionarWifi();
    } else if (alarmeAtualUsaRadioFm()) {
        processarRadioFm();
    }
}

void agendarSonecaAlarme() {
    if (!alarmeEmExecucao) {
        return;
    }

    if (minutosSonecaAlarme >= LIMITE_SONECA_ALARME_MINUTOS) {
        Serial.println(
            "Soneca ignorada: limite acumulado de 30 minutos atingido."
        );
        return;
    }

    minutosSonecaAlarme = min(
        static_cast<uint8_t>(
            minutosSonecaAlarme + INCREMENTO_SONECA_ALARME_MINUTOS
        ),
        static_cast<uint8_t>(LIMITE_SONECA_ALARME_MINUTOS)
    );
    alarmeEmSoneca = alarmeAtual;
    momentoDisparoSonecaMs =
        millis() +
        static_cast<unsigned long>(INCREMENTO_SONECA_ALARME_MINUTOS) *
            60000UL;
    sonecaAlarmeAgendada = true;

    Serial.printf(
        "Soneca agendada: alarme %lu, total acumulado %u/%u minuto(s).\n",
        static_cast<unsigned long>(alarmeEmSoneca.id),
        static_cast<unsigned>(minutosSonecaAlarme),
        static_cast<unsigned>(LIMITE_SONECA_ALARME_MINUTOS)
    );
    finalizarExecucaoAlarme(true, true);
}

void finalizarExecucaoAlarme(
    bool interrompidoPeloUsuario,
    bool voltarAoRelogio
) {
    if (!alarmeEmExecucao) {
        return;
    }

    bool fonteAlarmeEraFm = alarmeAtualUsaRadioFm();
    bool fonteAlarmeEraDfPlayer = alarmeAtualUsaDfPlayer();
    definirAlarmeFmAtivo(false);

    Serial.printf(
        "Alarme finalizado: %s (%s).\n",
        alarmeAtual.nome.c_str(),
        interrompidoPeloUsuario
            ? (sonecaAlarmeAgendada ? "soneca" : "cancelado pelo usuario")
            : "limite de tempo"
    );

    alarmeEmExecucao = false;
    alarmeObservouAudioAtivo = false;
    faseAlarme = FaseAlarme::INATIVO;
    alarmeAtual = DisparoAlarme{};
    inicioPowerDownAlarmeFmMs = 0;

    if (fonteAlarmeEraFm) {
        configurarSaidaAudioStandby();
        desativarRadioFm();
    } else if (fonteAlarmeEraDfPlayer) {
        pararDfPlayer();
    } else {
        pararAudio();
        alterarVolumeAudio(volumeAtual);
    }

    modoInterface = ModoInterface::PRINCIPAL;
    barraVolumeVisivel = false;

    if (voltarAoRelogio) {
        estadoEquipamento = EstadoEquipamento::RELOGIO;
        tftEmRepouso = false;
        momentoUltimaAtividadeTftMs = millis();
        configurarTftLigado(true);
        entrarEstadoRelogio();
        return;
    }

    const EstadoEquipamento estadoParaRestaurar =
        estadoAntesDoAlarme;

    // A fonte anterior ainda nao esta ativa: o alarme deixou decoder, Wi-Fi,
    // TEF6686 e amplificadores em uma combinacao de standby propria. Partir
    // de RELOGIO obriga entrarEstadoRadioWeb/entrarEstadoRadioFm a executar a
    // transicao completa, em vez de a interface anunciar antecipadamente que
    // a fonte de destino ja foi restaurada.
    estadoEquipamento = EstadoEquipamento::RELOGIO;

    switch (estadoParaRestaurar) {
        case EstadoEquipamento::RADIO_WEB:
            // Reutiliza a mesma transição assíncrona da interface. Assim a
            // restauração depois de um alarme nunca prende os encoders em uma
            // reconexão Wi-Fi bloqueante.
            entrarEstadoRadioWeb();
            break;


        case EstadoEquipamento::RADIO_FM:
            entrarEstadoRadioFm();
            break;

        case EstadoEquipamento::RELOGIO:
            configurarSaidaAudioStandby();
            suspenderAudio();
            desligarWifi();
            apagarIndicadorLed();
            mostrarTelaRelogio();
            break;
    }
}

// =====================================================
// Eventos dos controles
// =====================================================

void processarLeituraControles(
    const LeituraControles& leitura
) {
    switch (modoInterface) {
        case ModoInterface::MENU_CONTEXTUAL_RELOGIO:
            processarControlesMenuContextoRelogio(leitura);
            return;
        case ModoInterface::LISTA_CHIME:
        case ModoInterface::CONFIGURAR_CHIME:
            processarControlesChime(leitura);
            return;
        case ModoInterface::LISTA_CONFIGURACOES:
        case ModoInterface::CONFIGURAR_REPOUSO_TFT:
        case ModoInterface::CONFIGURAR_BRILHO_TFT:
        case ModoInterface::CONFIGURAR_CORES_TFT:
        case ModoInterface::CONFIGURAR_INVERSAO_TFT:
            processarControlesConfiguracoes(leitura);
            return;
        case ModoInterface::LISTA_ALARMES:
        case ModoInterface::EDITOR_ALARME:
        case ModoInterface::EDITOR_CAMPO_ALARME:
        case ModoInterface::DIAS_ALARME:
        case ModoInterface::DATA_ALARME:
        case ModoInterface::NOME_ALARME:
        case ModoInterface::CONFIRMAR_SAIDA_ALARME:
        case ModoInterface::AVISO_ALARME_SALVO:
        case ModoInterface::CONFIRMAR_EXCLUSAO_ALARME:
            processarControlesAlarmes(leitura);
            return;
        default:
            break;
    }

    if (leitura.deslocamentoEncoderVolume != 0) {
        if (modoInterface == ModoInterface::SELECAO_FONTE) {
            processarNavegacaoFontes(
                leitura.deslocamentoEncoderVolume
            );
        } else if (
            estadoEquipamento == EstadoEquipamento::RELOGIO &&
            !ativacaoRadioPendente
        ) {
            ajustarBrilhoNixie(
                leitura.deslocamentoEncoderVolume
            );
        } else {
            processarAjusteVolume(
                leitura.deslocamentoEncoderVolume
            );
        }
    }

    if (leitura.cliqueVolumeDetectado) {
        if (modoInterface == ModoInterface::SELECAO_FONTE) {
            confirmarSelecaoFonte();
        } else if (modoInterface == ModoInterface::SELECAO_RADIO) {
            confirmarSelecaoRadio();
        } else {
            entrarModoSelecaoFonte();
        }

        return;
    }

    if (modoInterface == ModoInterface::SELECAO_FONTE) {
        if (leitura.cliqueNavegacaoDetectado) {
            cancelarSelecaoFonte();
        }
        return;
    }

    if (estadoEquipamento == EstadoEquipamento::RELOGIO) {
        if (leitura.cliqueNavegacaoDetectado) {
            entrarMenuContextoRelogio();
            return;
        }
        return;
    }

    if (estadoEquipamento == EstadoEquipamento::RADIO_FM) {
        if (leitura.deslocamentoEncoderNavegacao != 0) {
            if (ativacaoRadioFmPendente) {
                navegacaoFmDurantePowerDown +=
                    leitura.deslocamentoEncoderNavegacao;
                momentoNavegacaoFmDurantePowerDownUs =
                    leitura.momentoEncoderNavegacaoUs;
                sequenciaNavegacaoFmDurantePowerDown =
                    leitura.sequenciaEncoderNavegacao;
            } else {
                navegarRadioFm(
                    leitura.deslocamentoEncoderNavegacao,
                    leitura.momentoEncoderNavegacaoUs,
                    leitura.sequenciaEncoderNavegacao
                );
                atualizarApresentacaoRadioFm(true);
            }
        }

        return;
    }

    if (leitura.cliqueNavegacaoDetectado) {
        if (modoInterface == ModoInterface::SELECAO_RADIO) {
            cancelarSelecaoRadio();
        }
        return;
    }

    if (leitura.deslocamentoEncoderNavegacao == 0) {
        return;
    }

    if (modoInterface == ModoInterface::SELECAO_RADIO) {
        processarNavegacaoRadios(
            leitura.deslocamentoEncoderNavegacao
        );
    } else {
        entrarModoSelecaoRadio();
        if (modoInterface == ModoInterface::SELECAO_RADIO) {
            processarNavegacaoRadios(
                leitura.deslocamentoEncoderNavegacao
            );
        }
    }
}

// =====================================================
// Seleção da fonte pelo encoder de volume
// =====================================================

namespace {

long deslocarIndiceCircular(long atual, long deslocamento, long quantidade) {
    const long resultado = (atual + deslocamento) % quantidade;
    return resultado < 0 ? resultado + quantidade : resultado;
}

long deslocarIndiceLimitado(long atual, long deslocamento, long quantidade) {
    if (quantidade <= 0) {
        return 0;
    }
    return constrain(atual + deslocamento, 0L, quantidade - 1L);
}

void prepararPaginaLista(
    size_t selecionado,
    size_t total,
    size_t& primeiro,
    uint8_t& quantidade,
    uint8_t& selecionadoVisivel
) {
    constexpr size_t ITENS_POR_PAGINA_NV3007 = 2;
    if (total == 0) {
        primeiro = 0;
        quantidade = 0;
        selecionadoVisivel = 0;
        return;
    }

    primeiro =
        (selecionado / ITENS_POR_PAGINA_NV3007) *
        ITENS_POR_PAGINA_NV3007;
    quantidade = static_cast<uint8_t>(min(
        total - primeiro,
        ITENS_POR_PAGINA_NV3007
    ));
    selecionadoVisivel = static_cast<uint8_t>(selecionado - primeiro);
}

bool alternarBooleanoPorDetentes(bool valor, long detentes) {
    return detentes % 2 == 0 ? valor : !valor;
}

}

const char* obterNomeItemMenuPrincipal(ItemMenuPrincipal item) {
    switch (item) {
        case ItemMenuPrincipal::RELOGIO:
            return "Relógio";
        case ItemMenuPrincipal::RADIO_FM:
            return "Rádio FM";
        case ItemMenuPrincipal::RADIO_WEB:
            return "Rádio Web";
        case ItemMenuPrincipal::CONFIGURACOES:
            return "Configurações";
    }

    return "Funcao";
}

ItemMenuPrincipal obterItemMenuDoEstadoAtual() {
    switch (estadoEquipamento) {
        case EstadoEquipamento::RELOGIO:
            return ItemMenuPrincipal::RELOGIO;
        case EstadoEquipamento::RADIO_FM:
            return ItemMenuPrincipal::RADIO_FM;
        case EstadoEquipamento::RADIO_WEB:
            return ItemMenuPrincipal::RADIO_WEB;
    }
    return ItemMenuPrincipal::RELOGIO;
}

constexpr ItemMenuPrincipal ORDEM_MENU_PRINCIPAL[] = {
    ItemMenuPrincipal::RELOGIO,
    ItemMenuPrincipal::RADIO_FM,
    ItemMenuPrincipal::RADIO_WEB,
    ItemMenuPrincipal::CONFIGURACOES
};

constexpr uint8_t QUANTIDADE_MENU_PRINCIPAL =
    sizeof(ORDEM_MENU_PRINCIPAL) /
    sizeof(ORDEM_MENU_PRINCIPAL[0]);

uint8_t indiceItemMenuPrincipal(ItemMenuPrincipal item) {
    for (
        uint8_t indice = 0;
        indice < QUANTIDADE_MENU_PRINCIPAL;
        ++indice
    ) {
        if (ORDEM_MENU_PRINCIPAL[indice] == item) {
            return indice;
        }
    }
    return 0;
}

void apresentarMenuPrincipal() {
    const uint8_t selecionado =
        indiceItemMenuPrincipal(itemMenuPrincipalEmSelecao);

    DadosDisplayConfiguracoes dados;
    dados.vista = VistaConfiguracoes::LISTA;
    strlcpy(dados.titulo, "Menu principal", sizeof(dados.titulo));

    dados.quantidadeItens = QUANTIDADE_MENU_PRINCIPAL;
    dados.itemSelecionado = selecionado;

    const ItemMenuPrincipal itemAtual =
        obterItemMenuDoEstadoAtual();
    for (uint8_t linha = 0; linha < dados.quantidadeItens; ++linha) {
        const size_t indice = linha;
        const ItemMenuPrincipal item =
            ORDEM_MENU_PRINCIPAL[indice];
        strlcpy(
            dados.itens[linha].titulo,
            obterNomeItemMenuPrincipal(item),
            sizeof(dados.itens[linha].titulo)
        );
        if (item == itemAtual) {
            strlcpy(
                dados.itens[linha].subtitulo,
                "Fonte atual",
                sizeof(dados.itens[linha].subtitulo)
            );
        }
    }

    mostrarConfiguracoes(dados);
}

void apresentarFonteEmSelecao() {
    apresentarMenuPrincipal();
}

void entrarModoSelecaoFonte(long deslocamentoInicial) {
    modoInterface = ModoInterface::SELECAO_FONTE;
    itemMenuPrincipalEmSelecao = obterItemMenuDoEstadoAtual();
    barraVolumeVisivel = false;
    momentoUltimaAtividadeSelecaoMs = millis();

    if (deslocamentoInicial != 0) {
        processarNavegacaoFontes(deslocamentoInicial);
    } else {
        apresentarMenuPrincipal();
    }

    Serial.println("Modo: selecao de fonte.");
}

void processarNavegacaoFontes(long deslocamento) {
    if (deslocamento == 0) {
        return;
    }

    const long indiceAtual = static_cast<long>(
        indiceItemMenuPrincipal(itemMenuPrincipalEmSelecao)
    );
    const long novoIndice = deslocarIndiceLimitado(
        indiceAtual, deslocamento, QUANTIDADE_MENU_PRINCIPAL
    );

    itemMenuPrincipalEmSelecao =
        ORDEM_MENU_PRINCIPAL[novoIndice];
    momentoUltimaAtividadeSelecaoMs = millis();
    apresentarMenuPrincipal();

    Serial.print("Fonte selecionada: ");
    Serial.println(
        obterNomeItemMenuPrincipal(itemMenuPrincipalEmSelecao)
    );
}

void confirmarSelecaoFonte() {
    modoInterface = ModoInterface::PRINCIPAL;
    barraVolumeVisivel = false;
    if (
        itemMenuPrincipalEmSelecao ==
        ItemMenuPrincipal::CONFIGURACOES
    ) {
        entrarListaConfiguracoes();
        return;
    }

    ItemMenuPrincipal itemEstadoAtual = obterItemMenuDoEstadoAtual();
    if (
        itemMenuPrincipalEmSelecao == itemEstadoAtual &&
        !ativacaoRadioPendente &&
        !ativacaoRadioFmPendente
    ) {
        switch (estadoEquipamento) {
            case EstadoEquipamento::RELOGIO:
                mostrarTelaRelogio();
                break;
            case EstadoEquipamento::RADIO_FM:
                atualizarApresentacaoRadioFm(true);
                break;
            case EstadoEquipamento::RADIO_WEB:
                atualizarDisplayEstadoAudio(true);
                break;
        }
        return;
    }

    switch (itemMenuPrincipalEmSelecao) {
        case ItemMenuPrincipal::RELOGIO:
            entrarEstadoRelogio();
            break;
        case ItemMenuPrincipal::RADIO_FM:
            entrarEstadoRadioFm();
            break;
        case ItemMenuPrincipal::RADIO_WEB:
            entrarEstadoRadioWeb();
            break;
        case ItemMenuPrincipal::CONFIGURACOES:
            break;
    }
}

void mostrarTelaPrincipalEstadoAtual() {
    modoInterface = ModoInterface::PRINCIPAL;
    itemMenuPrincipalEmSelecao = obterItemMenuDoEstadoAtual();
    barraVolumeVisivel = false;

    switch (estadoEquipamento) {
        case EstadoEquipamento::RELOGIO:
            mostrarTelaRelogio();
            break;
        case EstadoEquipamento::RADIO_FM:
            atualizarApresentacaoRadioFm(true);
            break;
        case EstadoEquipamento::RADIO_WEB:
            atualizarDisplayEstadoAudio(true);
            break;
    }
}

void cancelarSelecaoFonte() {
    mostrarTelaPrincipalEstadoAtual();

    Serial.println("Selecao de fonte cancelada.");
}

void cancelarSelecaoFontePorInatividade() {
    if (
        modoInterface != ModoInterface::SELECAO_FONTE ||
        millis() - momentoUltimaAtividadeSelecaoMs <
            TEMPO_INATIVIDADE_MENU_PRINCIPAL_MS
    ) {
        return;
    }

    cancelarSelecaoFonte();
    Serial.println("Selecao de fonte cancelada por inatividade.");
}

// =====================================================
// Alarmes e chime acessíveis pelo encoder B no Relógio
// =====================================================

void apresentarMenuContextoRelogio() {
    DadosDisplayConfiguracoes dados;
    dados.vista = VistaConfiguracoes::LISTA;
    strlcpy(dados.titulo, "Relógio", sizeof(dados.titulo));
    strlcpy(
        dados.indicadorTopoDireito,
        "A: entra · B: volta",
        sizeof(dados.indicadorTopoDireito)
    );
    dados.quantidadeItens = 2;
    dados.itemSelecionado = indiceItemContextoRelogio;
    strlcpy(dados.itens[0].titulo, "Alarmes", sizeof(dados.itens[0].titulo));
    strlcpy(
        dados.itens[0].subtitulo,
        "Programar",
        sizeof(dados.itens[0].subtitulo)
    );
    strlcpy(dados.itens[1].titulo, "Chime", sizeof(dados.itens[1].titulo));
    strlcpy(
        dados.itens[1].subtitulo,
        "Aviso periódico",
        sizeof(dados.itens[1].subtitulo)
    );
    mostrarConfiguracoes(dados);
}

void entrarMenuContextoRelogio(uint8_t indiceInicial) {
    modoInterface = ModoInterface::MENU_CONTEXTUAL_RELOGIO;
    indiceItemContextoRelogio = min(indiceInicial, static_cast<uint8_t>(1));
    momentoUltimaAtividadeSelecaoMs = millis();
    apresentarMenuContextoRelogio();
}

void processarControlesMenuContextoRelogio(
    const LeituraControles& leitura
) {
    if (leitura.cliqueNavegacaoDetectado) {
        mostrarTelaPrincipalEstadoAtual();
        return;
    }
    if (leitura.deslocamentoEncoderNavegacao != 0) {
        indiceItemContextoRelogio = static_cast<uint8_t>(
            deslocarIndiceLimitado(
                indiceItemContextoRelogio,
                leitura.deslocamentoEncoderNavegacao,
                2
            )
        );
        momentoUltimaAtividadeSelecaoMs = millis();
        apresentarMenuContextoRelogio();
    }
    if (!leitura.cliqueVolumeDetectado) {
        return;
    }
    if (indiceItemContextoRelogio == 0) {
        entrarListaAlarmes();
    } else {
        entrarConfiguracaoChime();
    }
}

void cancelarMenuContextoPorInatividade() {
    if (
        modoInterface != ModoInterface::MENU_CONTEXTUAL_RELOGIO ||
        millis() - momentoUltimaAtividadeSelecaoMs <
            TEMPO_INATIVIDADE_MENU_PRINCIPAL_MS
    ) {
        return;
    }
    mostrarTelaPrincipalEstadoAtual();
}

// =====================================================
// Configurações locais — TFT
// =====================================================

namespace {

constexpr uint16_t OPCOES_REPOUSO_TFT[] = {
    1, 2, 5, 10, 15, 30, 0
};
void salvarPreferenciasInterface();
void preencherItemConfiguracao(
    ItemListaAlarmesDisplay& item,
    const char* titulo,
    const char* subtitulo,
    const char* valor
);

void formatarRepousoTft(
    uint16_t minutos,
    char* destino,
    size_t tamanho
) {
    if (minutos == 0) {
        strlcpy(destino, "Nunca", tamanho);
    } else {
        snprintf(destino, tamanho, "%u min", minutos);
    }
}

uint8_t indiceOpcaoRepouso(uint16_t minutos) {
    for (
        uint8_t indice = 0;
        indice < sizeof(OPCOES_REPOUSO_TFT) /
            sizeof(OPCOES_REPOUSO_TFT[0]);
        indice++
    ) {
        if (OPCOES_REPOUSO_TFT[indice] == minutos) {
            return indice;
        }
    }
    return 6;
}

void preencherItemConfiguracao(
    ItemListaAlarmesDisplay& item,
    const char* titulo,
    const char* subtitulo,
    const char* valor
) {
    strlcpy(item.titulo, titulo, sizeof(item.titulo));
    strlcpy(item.subtitulo, subtitulo, sizeof(item.subtitulo));
    strlcpy(item.valor, valor, sizeof(item.valor));
}

void salvarPreferenciasInterface() {
    if (!salvarConfiguracoesUsuario(configuracoesUsuario)) {
        Serial.println("Falha ao salvar as configurações da interface.");
    }
}

}

void entrarListaConfiguracoes() {
    modoInterface = ModoInterface::LISTA_CONFIGURACOES;
    indiceConfiguracaoSelecionada = 0;
    apresentarConfiguracoes();
}

void apresentarConfiguracoes() {
    DadosDisplayConfiguracoes dados;

    if (modoInterface == ModoInterface::LISTA_CONFIGURACOES) {
        dados.vista = VistaConfiguracoes::LISTA;
        strlcpy(dados.titulo, "Configurações", sizeof(dados.titulo));
        strlcpy(
            dados.indicadorTopoDireito,
            "A: entra · B: volta",
            sizeof(dados.indicadorTopoDireito)
        );
        dados.quantidadeItens = 4;
        dados.itemSelecionado = indiceConfiguracaoSelecionada;

        char repouso[12];
        formatarRepousoTft(
            configuracoesUsuario.repousoTftMinutos,
            repouso,
            sizeof(repouso)
        );
        preencherItemConfiguracao(
            dados.itens[0],
            "Repouso do TFT",
            "Tempo até apagar a tela",
            repouso
        );
        preencherItemConfiguracao(
            dados.itens[1],
            "Brilho do TFT",
            "PWM do backlight",
            ""
        );
        snprintf(
            dados.itens[1].valor,
            sizeof(dados.itens[1].valor),
            "%u%%",
            static_cast<unsigned>(configuracoesUsuario.brilhoTftPercentual)
        );
        preencherItemConfiguracao(
            dados.itens[2],
            "Cor da interface",
            "A base · B destaque",
            "Ajustar"
        );
        preencherItemConfiguracao(
            dados.itens[3],
            "Inversão de cores",
            "Ajuste do painel",
            configuracoesUsuario.coresInvertidasTft
                ? "Invertida"
                : "Normal"
        );
    } else {
        dados.vista = VistaConfiguracoes::VALOR;
        strlcpy(
            dados.indicadorTopoDireito,
            "A: salva · B: cancela",
            sizeof(dados.indicadorTopoDireito)
        );

        if (modoInterface == ModoInterface::CONFIGURAR_REPOUSO_TFT) {
            strlcpy(dados.titulo, "Repouso do TFT", sizeof(dados.titulo));
            strlcpy(dados.rotulo, "Tempo sem uso", sizeof(dados.rotulo));
            formatarRepousoTft(
                repousoTftEmAjuste,
                dados.valor,
                sizeof(dados.valor)
            );
        } else if (modoInterface == ModoInterface::CONFIGURAR_BRILHO_TFT) {
            strlcpy(dados.titulo, "Brilho do TFT", sizeof(dados.titulo));
            strlcpy(dados.rotulo, "Backlight", sizeof(dados.rotulo));
            snprintf(
                dados.valor,
                sizeof(dados.valor),
                "%u%%",
                static_cast<unsigned>(brilhoTftEmAjuste)
            );
        } else if (modoInterface == ModoInterface::CONFIGURAR_CORES_TFT) {
            strlcpy(
                dados.titulo,
                "Cor da interface",
                sizeof(dados.titulo)
            );
            strlcpy(
                dados.rotulo,
                "Base / destaque",
                sizeof(dados.rotulo)
            );
            snprintf(
                dados.valor,
                sizeof(dados.valor),
                "G6 %u / G6 %u",
                static_cast<unsigned>(corBaseVerde6EmAjuste),
                static_cast<unsigned>(corDestaqueVerde6EmAjuste)
            );
        } else {
            strlcpy(
                dados.titulo,
                "Inversão de cores",
                sizeof(dados.titulo)
            );
            strlcpy(dados.rotulo, "Painel", sizeof(dados.rotulo));
            strlcpy(
                dados.valor,
                coresInvertidasTftEmAjuste ? "Invertida" : "Normal",
                sizeof(dados.valor)
            );
        }
        strlcpy(
            dados.ajuda,
            modoInterface == ModoInterface::CONFIGURAR_CORES_TFT
                ? "A gira: base · B gira: destaque"
                : "B gira: altera · A confirma",
            sizeof(dados.ajuda)
        );
    }

    mostrarConfiguracoes(dados);
}

void processarControlesConfiguracoes(const LeituraControles& leitura) {
    if (leitura.cliqueNavegacaoDetectado) {
        if (modoInterface == ModoInterface::LISTA_CONFIGURACOES) {
            mostrarTelaPrincipalEstadoAtual();
        } else {
            if (modoInterface == ModoInterface::CONFIGURAR_CORES_TFT) {
                corBaseVerde6EmAjuste = corBaseVerde6AntesDaPrevia;
                corDestaqueVerde6EmAjuste =
                    corDestaqueVerde6AntesDaPrevia;
                configurarCoresInterfaceTft(
                    corBaseVerde6EmAjuste,
                    corDestaqueVerde6EmAjuste
                );
            } else if (modoInterface == ModoInterface::CONFIGURAR_BRILHO_TFT) {
                configurarBrilhoTft(configuracoesUsuario.brilhoTftPercentual);
            } else if (
                modoInterface == ModoInterface::CONFIGURAR_INVERSAO_TFT
            ) {
                configurarInversaoCoresTft(
                    coresInvertidasTftAntesDaPrevia
                );
            }
            modoInterface = ModoInterface::LISTA_CONFIGURACOES;
            apresentarConfiguracoes();
        }
        return;
    }

    if (
        modoInterface == ModoInterface::LISTA_CONFIGURACOES &&
        leitura.deslocamentoEncoderVolume != 0
    ) {
        indiceConfiguracaoSelecionada = static_cast<uint8_t>(
            deslocarIndiceLimitado(
                indiceConfiguracaoSelecionada,
                leitura.deslocamentoEncoderVolume,
                4
            )
        );
        apresentarConfiguracoes();
    } else if (
        modoInterface == ModoInterface::CONFIGURAR_CORES_TFT &&
        leitura.deslocamentoEncoderVolume != 0
    ) {
        const uint8_t anterior = corBaseVerde6EmAjuste;
        corBaseVerde6EmAjuste = static_cast<uint8_t>(constrain(
            static_cast<long>(corBaseVerde6EmAjuste) +
                leitura.deslocamentoEncoderVolume,
            static_cast<long>(COR_TFT_CANAL_VERDE_MINIMO),
            static_cast<long>(COR_TFT_CANAL_VERDE_MAXIMO)
        ));
        if (anterior != corBaseVerde6EmAjuste) {
            configurarCoresInterfaceTft(
                corBaseVerde6EmAjuste,
                corDestaqueVerde6EmAjuste
            );
            apresentarConfiguracoes();
        }
    }

    if (leitura.deslocamentoEncoderNavegacao != 0) {
        bool alterou = false;
        if (modoInterface == ModoInterface::CONFIGURAR_REPOUSO_TFT) {
            constexpr long quantidade =
                sizeof(OPCOES_REPOUSO_TFT) /
                sizeof(OPCOES_REPOUSO_TFT[0]);
            repousoTftEmAjuste = OPCOES_REPOUSO_TFT[
                deslocarIndiceCircular(
                    indiceOpcaoRepouso(repousoTftEmAjuste),
                    leitura.deslocamentoEncoderNavegacao,
                    quantidade
                )
            ];
            alterou = true;
        } else if (modoInterface == ModoInterface::CONFIGURAR_BRILHO_TFT) {
            const uint8_t anterior = brilhoTftEmAjuste;
            brilhoTftEmAjuste = static_cast<uint8_t>(constrain(
                static_cast<long>(brilhoTftEmAjuste) +
                    leitura.deslocamentoEncoderNavegacao,
                static_cast<long>(BRILHO_TFT_MINIMO_PERCENTUAL),
                static_cast<long>(BRILHO_TFT_MAXIMO_PERCENTUAL)
            ));
            alterou = anterior != brilhoTftEmAjuste;
            if (alterou) {
                configurarBrilhoTft(brilhoTftEmAjuste);
            }
        } else if (modoInterface == ModoInterface::CONFIGURAR_CORES_TFT) {
            const uint8_t anterior = corDestaqueVerde6EmAjuste;
            corDestaqueVerde6EmAjuste = static_cast<uint8_t>(constrain(
                static_cast<long>(corDestaqueVerde6EmAjuste) +
                    leitura.deslocamentoEncoderNavegacao,
                static_cast<long>(COR_TFT_CANAL_VERDE_MINIMO),
                static_cast<long>(COR_TFT_CANAL_VERDE_MAXIMO)
            ));
            alterou = anterior != corDestaqueVerde6EmAjuste;
            if (alterou) {
                configurarCoresInterfaceTft(
                    corBaseVerde6EmAjuste,
                    corDestaqueVerde6EmAjuste
                );
            }
        } else if (
            modoInterface == ModoInterface::CONFIGURAR_INVERSAO_TFT
        ) {
            const bool anterior = coresInvertidasTftEmAjuste;
            coresInvertidasTftEmAjuste = alternarBooleanoPorDetentes(
                coresInvertidasTftEmAjuste,
                leitura.deslocamentoEncoderNavegacao
            );
            alterou = anterior != coresInvertidasTftEmAjuste;
            if (alterou) {
                configurarInversaoCoresTft(coresInvertidasTftEmAjuste);
            }
        }
        if (alterou) {
            apresentarConfiguracoes();
        }
    }

    if (!leitura.cliqueVolumeDetectado) {
        return;
    }

    if (modoInterface == ModoInterface::LISTA_CONFIGURACOES) {
        if (indiceConfiguracaoSelecionada == 0) {
            repousoTftEmAjuste = configuracoesUsuario.repousoTftMinutos;
            modoInterface = ModoInterface::CONFIGURAR_REPOUSO_TFT;
        } else if (indiceConfiguracaoSelecionada == 1) {
            brilhoTftEmAjuste = configuracoesUsuario.brilhoTftPercentual;
            modoInterface = ModoInterface::CONFIGURAR_BRILHO_TFT;
        } else if (indiceConfiguracaoSelecionada == 2) {
            corBaseVerde6EmAjuste = configuracoesUsuario.corBaseVerde6;
            corDestaqueVerde6EmAjuste =
                configuracoesUsuario.corDestaqueVerde6;
            corBaseVerde6AntesDaPrevia = corBaseVerde6EmAjuste;
            corDestaqueVerde6AntesDaPrevia =
                corDestaqueVerde6EmAjuste;
            modoInterface = ModoInterface::CONFIGURAR_CORES_TFT;
        } else {
            coresInvertidasTftEmAjuste =
                configuracoesUsuario.coresInvertidasTft;
            coresInvertidasTftAntesDaPrevia =
                configuracoesUsuario.coresInvertidasTft;
            modoInterface = ModoInterface::CONFIGURAR_INVERSAO_TFT;
        }
    } else if (modoInterface == ModoInterface::CONFIGURAR_REPOUSO_TFT) {
        configuracoesUsuario.repousoTftMinutos = repousoTftEmAjuste;
        momentoUltimaAtividadeTftMs = millis();
        salvarPreferenciasInterface();
        modoInterface = ModoInterface::LISTA_CONFIGURACOES;
        indiceConfiguracaoSelecionada = 0;
    } else if (modoInterface == ModoInterface::CONFIGURAR_BRILHO_TFT) {
        configuracoesUsuario.brilhoTftPercentual = brilhoTftEmAjuste;
        salvarPreferenciasInterface();
        modoInterface = ModoInterface::LISTA_CONFIGURACOES;
        indiceConfiguracaoSelecionada = 1;
    } else if (modoInterface == ModoInterface::CONFIGURAR_CORES_TFT) {
        configuracoesUsuario.corBaseVerde6 = corBaseVerde6EmAjuste;
        configuracoesUsuario.corDestaqueVerde6 =
            corDestaqueVerde6EmAjuste;
        salvarPreferenciasInterface();
        modoInterface = ModoInterface::LISTA_CONFIGURACOES;
        indiceConfiguracaoSelecionada = 2;
    } else {
        configuracoesUsuario.coresInvertidasTft =
            coresInvertidasTftEmAjuste;
        salvarPreferenciasInterface();
        modoInterface = ModoInterface::LISTA_CONFIGURACOES;
        indiceConfiguracaoSelecionada = 3;
    }
    apresentarConfiguracoes();
}

// =====================================================
// Configuração local do chime
// =====================================================

namespace {

constexpr CampoConfiguracaoChime CAMPOS_CHIME[] = {
    CampoConfiguracaoChime::ATIVO,
    CampoConfiguracaoChime::PERIODICIDADE,
    CampoConfiguracaoChime::ARQUIVO_DFPLAYER,
    CampoConfiguracaoChime::VOLUME,
    CampoConfiguracaoChime::SILENCIO_NOTURNO,
    CampoConfiguracaoChime::INICIO_SILENCIO,
    CampoConfiguracaoChime::FIM_SILENCIO
};

constexpr uint8_t QUANTIDADE_CAMPOS_CHIME =
    sizeof(CAMPOS_CHIME) / sizeof(CAMPOS_CHIME[0]);

void encerrarPreviaConfiguracaoChime() {
    if (obterEstadoDfPlayer().uso == UsoDfPlayer::PREVIA) {
        pararDfPlayer();
    }
}

void iniciarPreviaConfiguracaoChime() {
    CatalogoSonsDfPlayer catalogo = obterCatalogoSonsDfPlayer();
    if (
        !catalogo.disponivel ||
        catalogo.quantidade == 0 ||
        configuracaoChimeEmEdicao.som == 0 ||
        configuracaoChimeEmEdicao.som > catalogo.quantidade
    ) {
        return;
    }

    EstadoDfPlayer estado = obterEstadoDfPlayer();
    if (
        estado.uso != UsoDfPlayer::NENHUM &&
        estado.uso != UsoDfPlayer::PREVIA
    ) {
        return;
    }
    if (
        estado.uso == UsoDfPlayer::PREVIA &&
        estado.somAtual == configuracaoChimeEmEdicao.som &&
        (
            estado.fase == FaseDfPlayer::INICIANDO ||
            estado.fase == FaseDfPlayer::TOCANDO
        )
    ) {
        definirVolumeDfPlayer(configuracaoChimeEmEdicao.volume);
        return;
    }
    if (estado.uso == UsoDfPlayer::PREVIA) {
        pararDfPlayer();
    }
    reproduzirSomDfPlayer(
        configuracaoChimeEmEdicao.som,
        configuracaoChimeEmEdicao.volume,
        UsoDfPlayer::PREVIA
    );
}

void encerrarInterfaceChime() {
    encerrarPreviaConfiguracaoChime();
    erroPersistenciaChime = false;
    mostrarTelaPrincipalEstadoAtual();
}

void preencherItemChime(
    ItemListaAlarmesDisplay& item,
    CampoConfiguracaoChime campo
) {
    char valor[24] = {};
    switch (campo) {
        case CampoConfiguracaoChime::ATIVO:
            preencherItemConfiguracao(
                item,
                "Chime ativo",
                "Toques automáticos",
                configuracaoChimeEmEdicao.ativo ? "Sim" : "Não"
            );
            return;
        case CampoConfiguracaoChime::PERIODICIDADE:
            snprintf(
                valor,
                sizeof(valor),
                "%u min",
                configuracaoChimeEmEdicao.intervaloMinutos
            );
            preencherItemConfiguracao(
                item,
                "Periodicidade",
                "Intervalo entre os toques",
                valor
            );
            return;
        case CampoConfiguracaoChime::ARQUIVO_DFPLAYER:
            formatarArquivoChime(
                configuracaoChimeEmEdicao.som,
                valor,
                sizeof(valor)
            );
            preencherItemConfiguracao(
                item,
                "Arquivo DFPlayer",
                "Som reproduzido pelo chime",
                valor
            );
            return;
        case CampoConfiguracaoChime::VOLUME:
            snprintf(
                valor,
                sizeof(valor),
                "%u / %u",
                static_cast<unsigned>(
                    configuracaoChimeEmEdicao.volume
                ),
                static_cast<unsigned>(VOLUME_MAXIMO)
            );
            preencherItemConfiguracao(
                item,
                "Volume do chime",
                "Escala direta de 1 a 21",
                valor
            );
            return;
        case CampoConfiguracaoChime::SILENCIO_NOTURNO:
            preencherItemConfiguracao(
                item,
                "Silêncio noturno",
                "Bloqueia toques no intervalo",
                configuracaoChimeEmEdicao.silencioNoturno
                    ? "Sim"
                    : "Não"
            );
            return;
        case CampoConfiguracaoChime::INICIO_SILENCIO:
            snprintf(
                valor,
                sizeof(valor),
                "%02u:00",
                configuracaoChimeEmEdicao.inicioSilencioHora
            );
            preencherItemConfiguracao(
                item,
                "Início do silêncio",
                "Hora local",
                valor
            );
            return;
        case CampoConfiguracaoChime::FIM_SILENCIO:
            snprintf(
                valor,
                sizeof(valor),
                "%02u:00",
                configuracaoChimeEmEdicao.fimSilencioHora
            );
            preencherItemConfiguracao(
                item,
                "Fim do silêncio",
                "Hora local",
                valor
            );
            return;
    }
}

}

void entrarConfiguracaoChime() {
    encerrarPreviaConfiguracaoChime();
    configuracaoChimeEmEdicao = obterConfiguracaoChime();
    indiceChimeSelecionado = 0;
    erroPersistenciaChime = false;
    modoInterface = ModoInterface::LISTA_CHIME;
    apresentarConfiguracaoChime();
}

void apresentarConfiguracaoChime() {
    DadosDisplayConfiguracoes dados;
    strlcpy(dados.titulo, "Chime", sizeof(dados.titulo));
    strlcpy(
        dados.indicadorTopoDireito,
        "A: entra · B: volta",
        sizeof(dados.indicadorTopoDireito)
    );

    if (modoInterface == ModoInterface::LISTA_CHIME) {
        dados.vista = VistaConfiguracoes::LISTA;
        size_t primeiro = 0;
        prepararPaginaLista(
            indiceChimeSelecionado,
            QUANTIDADE_CAMPOS_CHIME,
            primeiro,
            dados.quantidadeItens,
            dados.itemSelecionado
        );
        for (uint8_t linha = 0; linha < dados.quantidadeItens; linha++) {
            const size_t indice = primeiro + linha;
            preencherItemChime(
                dados.itens[linha],
                CAMPOS_CHIME[indice]
            );
        }
    } else {
        dados.vista = VistaConfiguracoes::VALOR;
        char arquivo[24];
        switch (campoChimeEmEdicao) {
            case CampoConfiguracaoChime::ATIVO:
                strlcpy(dados.rotulo, "Chime ativo", sizeof(dados.rotulo));
                strlcpy(
                    dados.valor,
                    configuracaoChimeEmEdicao.ativo ? "Sim" : "Não",
                    sizeof(dados.valor)
                );
                strlcpy(dados.ajuda, "B gira: altera", sizeof(dados.ajuda));
                break;
            case CampoConfiguracaoChime::PERIODICIDADE:
                strlcpy(dados.rotulo, "Periodicidade", sizeof(dados.rotulo));
                snprintf(
                    dados.valor,
                    sizeof(dados.valor),
                    "%u min",
                    configuracaoChimeEmEdicao.intervaloMinutos
                );
                strlcpy(
                    dados.ajuda,
                    "Opções: 1, 5, 15, 30 e 60 min",
                    sizeof(dados.ajuda)
                );
                break;
            case CampoConfiguracaoChime::ARQUIVO_DFPLAYER:
                strlcpy(dados.rotulo, "Arquivo DFPlayer", sizeof(dados.rotulo));
                formatarArquivoChime(
                    configuracaoChimeEmEdicao.som,
                    arquivo,
                    sizeof(arquivo)
                );
                strlcpy(dados.valor, arquivo, sizeof(dados.valor));
                strlcpy(
                    dados.ajuda,
                    "B gira: troca e reproduz prévia",
                    sizeof(dados.ajuda)
                );
                break;
            case CampoConfiguracaoChime::VOLUME:
                strlcpy(dados.rotulo, "Volume do chime", sizeof(dados.rotulo));
                snprintf(
                    dados.valor,
                    sizeof(dados.valor),
                    "%u / %u",
                    static_cast<unsigned>(
                        configuracaoChimeEmEdicao.volume
                    ),
                    static_cast<unsigned>(VOLUME_MAXIMO)
                );
                strlcpy(
                    dados.ajuda,
                    "B gira: nível 1 a 21 durante a prévia",
                    sizeof(dados.ajuda)
                );
                break;
            case CampoConfiguracaoChime::SILENCIO_NOTURNO:
                strlcpy(dados.rotulo, "Silêncio noturno", sizeof(dados.rotulo));
                strlcpy(
                    dados.valor,
                    configuracaoChimeEmEdicao.silencioNoturno
                        ? "Sim"
                        : "Não",
                    sizeof(dados.valor)
                );
                strlcpy(dados.ajuda, "B gira: altera", sizeof(dados.ajuda));
                break;
            case CampoConfiguracaoChime::INICIO_SILENCIO:
                strlcpy(dados.rotulo, "Início do silêncio", sizeof(dados.rotulo));
                snprintf(
                    dados.valor,
                    sizeof(dados.valor),
                    "%02u:00",
                    configuracaoChimeEmEdicao.inicioSilencioHora
                );
                strlcpy(dados.ajuda, "B gira: ajusta a hora", sizeof(dados.ajuda));
                break;
            case CampoConfiguracaoChime::FIM_SILENCIO:
                strlcpy(dados.rotulo, "Fim do silêncio", sizeof(dados.rotulo));
                snprintf(
                    dados.valor,
                    sizeof(dados.valor),
                    "%02u:00",
                    configuracaoChimeEmEdicao.fimSilencioHora
                );
                strlcpy(dados.ajuda, "B gira: ajusta a hora", sizeof(dados.ajuda));
                break;
        }
        if (erroPersistenciaChime) {
            strlcpy(
                dados.ajuda,
                "Falha ao salvar ou som indisponível",
                sizeof(dados.ajuda)
            );
        }
    }

    mostrarConfiguracoes(dados);
}

void processarControlesChime(const LeituraControles& leitura) {
    if (leitura.cliqueNavegacaoDetectado) {
        if (modoInterface == ModoInterface::LISTA_CHIME) {
            encerrarInterfaceChime();
        } else {
            configuracaoChimeEmEdicao = configuracaoChimeAntesEdicao;
            encerrarPreviaConfiguracaoChime();
            erroPersistenciaChime = false;
            modoInterface = ModoInterface::LISTA_CHIME;
            apresentarConfiguracaoChime();
        }
        return;
    }

    if (modoInterface == ModoInterface::LISTA_CHIME) {
        if (leitura.deslocamentoEncoderVolume != 0) {
            uint8_t indiceAnterior = indiceChimeSelecionado;
            const long novo = deslocarIndiceLimitado(
                indiceChimeSelecionado,
                leitura.deslocamentoEncoderVolume,
                QUANTIDADE_CAMPOS_CHIME
            );
            indiceChimeSelecionado = static_cast<uint8_t>(novo);

            const bool transicaoArquivoParaVolume =
                CAMPOS_CHIME[indiceAnterior] ==
                    CampoConfiguracaoChime::ARQUIVO_DFPLAYER &&
                CAMPOS_CHIME[indiceChimeSelecionado] ==
                    CampoConfiguracaoChime::VOLUME;
            if (!transicaoArquivoParaVolume) {
                encerrarPreviaConfiguracaoChime();
            }
            apresentarConfiguracaoChime();
        }

        if (leitura.cliqueVolumeDetectado) {
            campoChimeEmEdicao = CAMPOS_CHIME[indiceChimeSelecionado];
            configuracaoChimeAntesEdicao = configuracaoChimeEmEdicao;
            erroPersistenciaChime = false;
            modoInterface = ModoInterface::CONFIGURAR_CHIME;

            if (
                campoChimeEmEdicao ==
                    CampoConfiguracaoChime::ARQUIVO_DFPLAYER
            ) {
                CatalogoSonsDfPlayer catalogo =
                    obterCatalogoSonsDfPlayer();
                if (
                    catalogo.disponivel &&
                    catalogo.quantidade > 0 &&
                    (
                        configuracaoChimeEmEdicao.som == 0 ||
                        configuracaoChimeEmEdicao.som >
                            catalogo.quantidade
                    )
                ) {
                    configuracaoChimeEmEdicao.som = 1;
                }
                iniciarPreviaConfiguracaoChime();
            } else if (
                campoChimeEmEdicao ==
                    CampoConfiguracaoChime::VOLUME
            ) {
                iniciarPreviaConfiguracaoChime();
            } else {
                encerrarPreviaConfiguracaoChime();
            }
            apresentarConfiguracaoChime();
        }
        return;
    }

    if (leitura.deslocamentoEncoderNavegacao != 0) {
        const long passo = leitura.deslocamentoEncoderNavegacao;
        switch (campoChimeEmEdicao) {
            case CampoConfiguracaoChime::ATIVO:
                configuracaoChimeEmEdicao.ativo =
                    alternarBooleanoPorDetentes(
                        configuracaoChimeEmEdicao.ativo,
                        passo
                    );
                break;
            case CampoConfiguracaoChime::PERIODICIDADE:
            {
                constexpr long quantidade =
                    static_cast<long>(QUANTIDADE_INTERVALOS_CHIME);
                long indice =
                    (indiceIntervaloChime(
                        configuracaoChimeEmEdicao.intervaloMinutos
                    ) + passo) % quantidade;
                if (indice < 0) {
                    indice += quantidade;
                }
                configuracaoChimeEmEdicao.intervaloMinutos =
                    INTERVALOS_CHIME[indice];
                break;
            }
            case CampoConfiguracaoChime::ARQUIVO_DFPLAYER:
            {
                CatalogoSonsDfPlayer catalogo =
                    obterCatalogoSonsDfPlayer();
                if (!catalogo.disponivel || catalogo.quantidade == 0) {
                    break;
                }
                long indice =
                    (static_cast<long>(
                        configuracaoChimeEmEdicao.som
                    ) - 1 + passo) % catalogo.quantidade;
                if (indice < 0) {
                    indice += catalogo.quantidade;
                }
                configuracaoChimeEmEdicao.som =
                    static_cast<uint8_t>(indice + 1);
                iniciarPreviaConfiguracaoChime();
                break;
            }
            case CampoConfiguracaoChime::VOLUME:
                configuracaoChimeEmEdicao.volume =
                    static_cast<uint8_t>(constrain(
                        static_cast<long>(
                            configuracaoChimeEmEdicao.volume
                        ) + passo,
                        1L,
                        static_cast<long>(VOLUME_MAXIMO)
                    ));
                if (obterEstadoDfPlayer().uso == UsoDfPlayer::PREVIA) {
                    definirVolumeDfPlayer(
                        configuracaoChimeEmEdicao.volume
                    );
                }
                break;
            case CampoConfiguracaoChime::SILENCIO_NOTURNO:
                configuracaoChimeEmEdicao.silencioNoturno =
                    alternarBooleanoPorDetentes(
                        configuracaoChimeEmEdicao.silencioNoturno,
                        passo
                    );
                break;
            case CampoConfiguracaoChime::INICIO_SILENCIO:
            {
                long hora =
                    (configuracaoChimeEmEdicao.inicioSilencioHora +
                        passo) % 24;
                if (hora < 0) {
                    hora += 24;
                }
                configuracaoChimeEmEdicao.inicioSilencioHora =
                    static_cast<uint8_t>(hora);
                break;
            }
            case CampoConfiguracaoChime::FIM_SILENCIO:
            {
                long hora =
                    (configuracaoChimeEmEdicao.fimSilencioHora +
                        passo) % 24;
                if (hora < 0) {
                    hora += 24;
                }
                configuracaoChimeEmEdicao.fimSilencioHora =
                    static_cast<uint8_t>(hora);
                break;
            }
        }
        erroPersistenciaChime = false;
        apresentarConfiguracaoChime();
    }

    if (!leitura.cliqueVolumeDetectado) {
        return;
    }

    if (!chimePodeSerAtivado(configuracaoChimeEmEdicao)) {
        erroPersistenciaChime = true;
        apresentarConfiguracaoChime();
        return;
    }

    if (!salvarConfiguracaoChime(configuracaoChimeEmEdicao)) {
        erroPersistenciaChime = true;
        apresentarConfiguracaoChime();
        return;
    }

    if (
        campoChimeEmEdicao !=
            CampoConfiguracaoChime::ARQUIVO_DFPLAYER
    ) {
        encerrarPreviaConfiguracaoChime();
    }
    erroPersistenciaChime = false;
    modoInterface = ModoInterface::LISTA_CHIME;
    apresentarConfiguracaoChime();
}

void processarRepousoTft() {
    if (
        tftEmRepouso ||
        alarmeEmExecucao ||
        configuracoesUsuario.repousoTftMinutos == 0
    ) {
        return;
    }

    uint32_t limiteMs =
        static_cast<uint32_t>(
            configuracoesUsuario.repousoTftMinutos
        ) * 60UL * 1000UL;
    if (millis() - momentoUltimaAtividadeTftMs < limiteMs) {
        return;
    }

    tftEmRepouso = true;
    configurarTftLigado(false);
}

// =====================================================
// Interface local de alarmes — editor por foco
// =====================================================

namespace {

void encerrarPreviaAlarme();

const char* nomeFonteAlarme(FonteAlarmeConfiguravel fonte) {
    switch (fonte) {
        case FonteAlarmeConfiguravel::RADIO_FM:
            return "Rádio FM";
        case FonteAlarmeConfiguravel::RADIO_WEB:
            return "Rádio Web";
        case FonteAlarmeConfiguravel::DFPLAYER:
            return "DFPlayer";
        case FonteAlarmeConfiguravel::SOM_PADRAO:
            return "Som padrão";
    }
    return "-";
}

void resumirDiasAlarme(
    const ConfiguracaoAlarme& alarme,
    char* destino,
    size_t tamanho
) {
    if (alarme.execucaoUnica) {
        snprintf(
            destino,
            tamanho,
            "%02u/%02u/%04u",
            alarme.dia,
            alarme.mes,
            alarme.ano
        );
        return;
    }

    const uint8_t mascara = alarme.diasSemana;
    if (mascara == 0b00111110) {
        strlcpy(destino, "Seg-sex", tamanho);
        return;
    }
    if (mascara == 0b01000001) {
        strlcpy(destino, "Fim de semana", tamanho);
        return;
    }
    if (mascara == 0b01111111) {
        strlcpy(destino, "Todos os dias", tamanho);
        return;
    }

    destino[0] = '\0';
    for (uint8_t indice = 0; indice < 7; indice++) {
        if ((mascara & (1U << indice)) == 0) {
            continue;
        }
        if (destino[0] != '\0') {
            // Formato compacto para que todos os dias selecionados caibam
            // no cartão do editor ao voltar da seleção personalizada.
            strlcat(destino, " ", tamanho);
        }
        strlcat(destino, DIAS_SEMANA_ABREVIADOS[indice], tamanho);
    }
    if (destino[0] == '\0') {
        strlcpy(destino, "Nenhum dia", tamanho);
    }
}

uint8_t montarCamposEditorAlarme(
    CampoEditorAlarme* campos,
    size_t capacidade
) {
    uint8_t quantidade = 0;
    auto adicionar = [&](CampoEditorAlarme campo) {
        if (quantidade < capacidade) {
            campos[quantidade++] = campo;
        }
    };

    adicionar(CampoEditorAlarme::HORA);
    adicionar(CampoEditorAlarme::REPETICAO);
    adicionar(CampoEditorAlarme::FONTE);
    if (
        alarmeEmEdicao.fonte ==
        FonteAlarmeConfiguravel::DFPLAYER
    ) {
        adicionar(CampoEditorAlarme::ARQUIVO_DFPLAYER);
    }
    adicionar(CampoEditorAlarme::VOLUME);
    adicionar(CampoEditorAlarme::DURACAO);
    adicionar(CampoEditorAlarme::NOME);
    adicionar(CampoEditorAlarme::ATIVO);
    if (!alarmeNovoEmEdicao) {
        adicionar(CampoEditorAlarme::EXCLUIR);
    }
    return quantidade;
}

CampoEditorAlarme campoEditorAlarmeAtual() {
    CampoEditorAlarme campos[10];
    uint8_t quantidade = montarCamposEditorAlarme(
        campos,
        sizeof(campos) / sizeof(campos[0])
    );
    if (quantidade == 0) {
        return CampoEditorAlarme::HORA;
    }
    indiceCampoAlarme = min(
        indiceCampoAlarme,
        static_cast<uint8_t>(quantidade - 1)
    );
    return campos[indiceCampoAlarme];
}

bool configuracoesAlarmeIguais(
    const ConfiguracaoAlarme& esquerda,
    const ConfiguracaoAlarme& direita
) {
    return
        esquerda.id == direita.id &&
        strcmp(esquerda.nome, direita.nome) == 0 &&
        esquerda.ativo == direita.ativo &&
        esquerda.execucaoUnica == direita.execucaoUnica &&
        esquerda.hora == direita.hora &&
        esquerda.minuto == direita.minuto &&
        esquerda.diasSemana == direita.diasSemana &&
        esquerda.ano == direita.ano &&
        esquerda.mes == direita.mes &&
        esquerda.dia == direita.dia &&
        esquerda.fonte == direita.fonte &&
        esquerda.radioId == direita.radioId &&
        esquerda.usarUltimaEstacaoWeb ==
            direita.usarUltimaEstacaoWeb &&
        esquerda.somDfPlayer == direita.somDfPlayer &&
        esquerda.volume == direita.volume &&
        esquerda.duracaoMinutos == direita.duracaoMinutos;
}

uint8_t opcaoRepeticaoAtual(const ConfiguracaoAlarme& alarme) {
    if (alarme.execucaoUnica) {
        return 4;
    }
    if (alarme.diasSemana == 0b00111110) {
        return 0;
    }
    if (alarme.diasSemana == 0b01000001) {
        return 1;
    }
    if (alarme.diasSemana == 0b01111111) {
        return 2;
    }
    return 3;
}

uint8_t diasNoMesAlarme(uint16_t ano, uint8_t mes) {
    static constexpr uint8_t DIAS_POR_MES[] = {
        31, 28, 31, 30, 31, 30,
        31, 31, 30, 31, 30, 31
    };
    uint8_t dias = DIAS_POR_MES[constrain(mes, 1, 12) - 1];
    const bool bissexto =
        ano % 400 == 0 ||
        (ano % 4 == 0 && ano % 100 != 0);
    if (mes == 2 && bissexto) {
        dias = 29;
    }
    return dias;
}

bool prepararDataUnicaAlarme() {
    if (
        alarmeCampoEmEdicao.execucaoUnica &&
        alarmeCampoEmEdicao.ano >= 2024 &&
        alarmeCampoEmEdicao.mes >= 1 &&
        alarmeCampoEmEdicao.mes <= 12 &&
        alarmeCampoEmEdicao.dia >= 1 &&
        alarmeCampoEmEdicao.dia <= diasNoMesAlarme(
            alarmeCampoEmEdicao.ano,
            alarmeCampoEmEdicao.mes
        )
    ) {
        return true;
    }

    struct tm agora = {};
    if (!obterDataHoraLocal(agora)) {
        return false;
    }
    struct tm candidata = agora;
    candidata.tm_sec = 0;
    candidata.tm_hour = alarmeCampoEmEdicao.hora;
    candidata.tm_min = alarmeCampoEmEdicao.minuto;
    candidata.tm_isdst = -1;
    time_t instanteAgora = mktime(&agora);
    time_t instanteCandidato = mktime(&candidata);
    if (instanteCandidato <= instanteAgora) {
        candidata.tm_mday++;
        mktime(&candidata);
    }
    alarmeCampoEmEdicao.ano = candidata.tm_year + 1900;
    alarmeCampoEmEdicao.mes = candidata.tm_mon + 1;
    alarmeCampoEmEdicao.dia = candidata.tm_mday;
    return true;
}

bool dataUnicaAlarmeFutura(const ConfiguracaoAlarme& alarme) {
    struct tm agora = {};
    if (!obterDataHoraLocal(agora)) {
        return false;
    }
    struct tm candidata = {};
    candidata.tm_year = alarme.ano - 1900;
    candidata.tm_mon = alarme.mes - 1;
    candidata.tm_mday = alarme.dia;
    candidata.tm_hour = alarme.hora;
    candidata.tm_min = alarme.minuto;
    candidata.tm_sec = 0;
    candidata.tm_isdst = -1;
    time_t instanteCandidato = mktime(&candidata);
    time_t instanteAgora = mktime(&agora);
    return
        instanteCandidato > instanteAgora &&
        candidata.tm_year == alarme.ano - 1900 &&
        candidata.tm_mon == alarme.mes - 1 &&
        candidata.tm_mday == alarme.dia;
}

bool campoMantemPreviaDfPlayerAlarme(CampoEditorAlarme campo) {
    return
        campo == CampoEditorAlarme::ARQUIVO_DFPLAYER ||
        campo == CampoEditorAlarme::VOLUME;
}

void confirmarRascunhoCampoAlarme() {
    const CampoEditorAlarme campoConfirmado = campoEditorAlarmeAtual();
    if (!configuracoesAlarmeIguais(
            alarmeEmEdicao,
            alarmeCampoEmEdicao
        )) {
        alarmeEmEdicao = alarmeCampoEmEdicao;
    }
    alarmeAlterado = !configuracoesAlarmeIguais(
        alarmeEmEdicao,
        alarmeAntesEdicao
    );
    erroPersistenciaAlarme = false;
    if (
        alarmeEmEdicao.fonte != FonteAlarmeConfiguravel::DFPLAYER ||
        !campoMantemPreviaDfPlayerAlarme(campoConfirmado)
    ) {
        encerrarPreviaAlarme();
    }
    modoInterface = ModoInterface::EDITOR_ALARME;
    apresentarEditorAlarme();
}

void registrarEventoInterfaceAlarmes(uint32_t momentoUs) {
    sequenciaEventoInterfaceAlarmes++;
    momentoEventoInterfaceAlarmesUs =
        momentoUs != 0 ? momentoUs : micros();
}

void preencherIndicadorTopoAlarmes(
    DadosDisplayConfiguracaoAlarmes& dados
) {
    const char* fonte = "Sem áudio";
    if (estadoEquipamento == EstadoEquipamento::RADIO_FM) {
        fonte = "FM";
    } else if (estadoEquipamento == EstadoEquipamento::RADIO_WEB) {
        fonte = "WEB";
    }

    struct tm dataHora = {};
    if (obterDataHoraLocal(dataHora)) {
        snprintf(
            dados.indicadorTopoDireito,
            sizeof(dados.indicadorTopoDireito),
            "%s · %02d:%02d",
            fonte,
            dataHora.tm_hour,
            dataHora.tm_min
        );
    } else {
        snprintf(
            dados.indicadorTopoDireito,
            sizeof(dados.indicadorTopoDireito),
            "%s · --:--",
            fonte
        );
    }
}

void preencherResumoEditor(
    DadosDisplayConfiguracaoAlarmes& dados
) {
    snprintf(
        dados.horarioResumo,
        sizeof(dados.horarioResumo),
        "%02u:%02u",
        alarmeEmEdicao.hora,
        alarmeEmEdicao.minuto
    );
    char dias[40];
    resumirDiasAlarme(alarmeEmEdicao, dias, sizeof(dias));
    snprintf(
        dados.resumo,
        sizeof(dados.resumo),
        "%s · %s",
        dias,
        nomeFonteAlarme(alarmeEmEdicao.fonte)
    );
    strlcpy(
        dados.estadoResumo,
        alarmeEmEdicao.ativo ? "ON" : "OFF",
        sizeof(dados.estadoResumo)
    );
}

void encerrarPreviaAlarme() {
    EstadoDfPlayer estado = obterEstadoDfPlayer();
    if (estado.uso == UsoDfPlayer::PREVIA) {
        pararDfPlayer();
    }
}

void reproduzirPreviaArquivoAlarme() {
    const bool usandoRascunhoCampo =
        modoInterface == ModoInterface::EDITOR_CAMPO_ALARME ||
        modoInterface == ModoInterface::DIAS_ALARME ||
        modoInterface == ModoInterface::DATA_ALARME ||
        modoInterface == ModoInterface::NOME_ALARME;
    const ConfiguracaoAlarme& configuracao = usandoRascunhoCampo
        ? alarmeCampoEmEdicao
        : alarmeEmEdicao;
    CatalogoSonsDfPlayer catalogo = obterCatalogoSonsDfPlayer();
    if (
        !catalogo.disponivel ||
        catalogo.quantidade == 0 ||
        configuracao.somDfPlayer == 0 ||
        configuracao.somDfPlayer > catalogo.quantidade
    ) {
        return;
    }

    EstadoDfPlayer estado = obterEstadoDfPlayer();
    if (
        estado.uso != UsoDfPlayer::NENHUM &&
        estado.uso != UsoDfPlayer::PREVIA
    ) {
        return;
    }
    if (estado.uso == UsoDfPlayer::PREVIA) {
        pararDfPlayer();
    }
    reproduzirSomDfPlayer(
        configuracao.somDfPlayer,
        configuracao.volume,
        UsoDfPlayer::PREVIA
    );
}

bool salvarEdicaoAlarme() {
    if (!alarmeAlterado && !alarmeNovoEmEdicao) {
        return true;
    }
    erroPersistenciaAlarme =
        !salvarConfiguracaoAlarme(alarmeEmEdicao);
    if (!erroPersistenciaAlarme) {
        alarmeAlterado = false;
        alarmeNovoEmEdicao = false;
    }
    return !erroPersistenciaAlarme;
}

void abrirAlarmeSelecionado() {
    erroPersistenciaAlarme = false;
    alarmeAlterado = false;
    alarmeNovoEmEdicao =
        indiceAlarmeSelecionado == quantidadeConfiguracoesAlarmes;

    if (alarmeNovoEmEdicao) {
        if (!criarConfiguracaoAlarme(alarmeEmEdicao)) {
            erroPersistenciaAlarme = true;
            apresentarListaAlarmes();
            return;
        }
    } else {
        alarmeEmEdicao =
            configuracoesAlarmes[indiceAlarmeSelecionado];
    }
    alarmeAntesEdicao = alarmeEmEdicao;

    indiceCampoAlarme = 0;
    diaAlarmeSelecionado = 1;
    modoInterface = ModoInterface::EDITOR_ALARME;
    apresentarEditorAlarme();
}

void iniciarEditorCampoAlarme(CampoEditorAlarme campo) {
    alarmeCampoEmEdicao = alarmeEmEdicao;
    subcampoAlarmeSelecionado = 0;
    erroPersistenciaAlarme = false;

    if (campo == CampoEditorAlarme::NOME) {
        prepararEdicaoNomeAlarme(
            editorNomeAlarme,
            alarmeCampoEmEdicao.nome
        );
        modoInterface = ModoInterface::NOME_ALARME;
    } else {
        if (campo == CampoEditorAlarme::REPETICAO) {
            opcaoRepeticaoAlarme = opcaoRepeticaoAtual(
                alarmeCampoEmEdicao
            );
        }
        modoInterface = ModoInterface::EDITOR_CAMPO_ALARME;
    }
    if (
        alarmeCampoEmEdicao.fonte ==
            FonteAlarmeConfiguravel::DFPLAYER &&
        campoMantemPreviaDfPlayerAlarme(campo)
    ) {
        EstadoDfPlayer estado = obterEstadoDfPlayer();
        if (estado.uso == UsoDfPlayer::PREVIA) {
            definirVolumeDfPlayer(alarmeCampoEmEdicao.volume);
        } else {
            reproduzirPreviaArquivoAlarme();
        }
    }
    apresentarEditorAlarme();
}

void voltarListaAposEdicaoAlarme() {
    quantidadeConfiguracoesAlarmes = listarConfiguracoesAlarmes(
        configuracoesAlarmes,
        QUANTIDADE_MAXIMA_ALARMES
    );
    if (quantidadeConfiguracoesAlarmes > 0) {
        size_t indiceEncontrado = 0;
        for (
            size_t indice = 0;
            indice < quantidadeConfiguracoesAlarmes;
            indice++
        ) {
            if (
                configuracoesAlarmes[indice].id ==
                alarmeEmEdicao.id
            ) {
                indiceEncontrado = indice;
                break;
            }
        }
        indiceAlarmeSelecionado = indiceEncontrado;
    } else {
        indiceAlarmeSelecionado = 0;
    }
    modoInterface = ModoInterface::LISTA_ALARMES;
    apresentarListaAlarmes();
}

}

void entrarListaAlarmes() {
    encerrarPreviaAlarme();
    quantidadeConfiguracoesAlarmes = listarConfiguracoesAlarmes(
        configuracoesAlarmes,
        QUANTIDADE_MAXIMA_ALARMES
    );
    size_t quantidadeItens = quantidadeConfiguracoesAlarmes +
        (quantidadeConfiguracoesAlarmes < QUANTIDADE_MAXIMA_ALARMES ? 1 : 0);
    if (indiceAlarmeSelecionado >= quantidadeItens) {
        indiceAlarmeSelecionado = quantidadeItens - 1;
    }
    modoInterface = ModoInterface::LISTA_ALARMES;
    erroPersistenciaAlarme = false;
    momentoUltimaAtividadeSelecaoMs = millis();
    apresentarListaAlarmes();
}

void apresentarListaAlarmes() {
    DadosDisplayConfiguracaoAlarmes dados;
    dados.vista = VistaConfiguracaoAlarmes::LISTA;
    preencherIndicadorTopoAlarmes(dados);
    dados.erroPersistencia = erroPersistenciaAlarme;
    dados.sequenciaEventoEncoder = sequenciaEventoInterfaceAlarmes;
    dados.momentoEventoEncoderUs = momentoEventoInterfaceAlarmesUs;

    const bool podeCriar =
        quantidadeConfiguracoesAlarmes < QUANTIDADE_MAXIMA_ALARMES;
    const size_t total = quantidadeConfiguracoesAlarmes +
        (podeCriar ? 1 : 0);
    size_t primeiro = 0;
    prepararPaginaLista(
        indiceAlarmeSelecionado,
        total,
        primeiro,
        dados.quantidadeItens,
        dados.itemSelecionado
    );
    for (uint8_t linha = 0; linha < dados.quantidadeItens; linha++) {
        const size_t indice = primeiro + linha;
        ItemListaAlarmesDisplay& item = dados.itens[linha];
        if (indice == quantidadeConfiguracoesAlarmes) {
            strlcpy(
                item.titulo,
                "+ CRIAR NOVO ALARME",
                sizeof(item.titulo)
            );
            strlcpy(
                item.subtitulo,
                "Adicionar horário independente",
                sizeof(item.subtitulo)
            );
            strlcpy(item.valor, "Criar", sizeof(item.valor));
            continue;
        }

        const ConfiguracaoAlarme& alarme =
            configuracoesAlarmes[indice];
        char dias[40];
        resumirDiasAlarme(alarme, dias, sizeof(dias));
        snprintf(
            item.titulo,
            sizeof(item.titulo),
            "%02u:%02u  %s",
            alarme.hora,
            alarme.minuto,
            alarme.nome
        );
        snprintf(
            item.subtitulo,
            sizeof(item.subtitulo),
            "%s · %s",
            dias,
            nomeFonteAlarme(alarme.fonte)
        );
        strlcpy(
            item.valor,
            alarme.ativo ? "Ativo" : "OFF",
            sizeof(item.valor)
        );
    }
    mostrarConfiguracaoAlarmes(dados);
}

void apresentarEditorAlarme() {
    CampoEditorAlarme campos[10];
    uint8_t quantidadeCampos = montarCamposEditorAlarme(
        campos,
        sizeof(campos) / sizeof(campos[0])
    );
    indiceCampoAlarme = min(
        indiceCampoAlarme,
        static_cast<uint8_t>(quantidadeCampos - 1)
    );
    CampoEditorAlarme campo = campos[indiceCampoAlarme];

    const bool editandoCampo =
        modoInterface == ModoInterface::EDITOR_CAMPO_ALARME ||
        modoInterface == ModoInterface::DIAS_ALARME ||
        modoInterface == ModoInterface::DATA_ALARME;
    const ConfiguracaoAlarme& alarmeExibido = editandoCampo
        ? alarmeCampoEmEdicao
        : alarmeEmEdicao;

    DadosDisplayConfiguracaoAlarmes dados;
    dados.vista =
        modoInterface == ModoInterface::DIAS_ALARME
            ? VistaConfiguracaoAlarmes::DIAS_PERSONALIZADOS
            : modoInterface == ModoInterface::DATA_ALARME
                ? VistaConfiguracaoAlarmes::DATA_UNICA
            : modoInterface == ModoInterface::NOME_ALARME
                ? VistaConfiguracaoAlarmes::EDITAR_NOME
            : modoInterface == ModoInterface::EDITOR_CAMPO_ALARME
                ? VistaConfiguracaoAlarmes::EDITOR_CAMPO
            : modoInterface == ModoInterface::CONFIRMAR_SAIDA_ALARME
                ? VistaConfiguracaoAlarmes::CONFIRMAR_SAIDA
            : modoInterface == ModoInterface::AVISO_ALARME_SALVO
                ? VistaConfiguracaoAlarmes::AVISO_SALVO
            : modoInterface ==
                    ModoInterface::CONFIRMAR_EXCLUSAO_ALARME
                ? VistaConfiguracaoAlarmes::CONFIRMAR_EXCLUSAO
                : VistaConfiguracaoAlarmes::EDITOR;
    preencherIndicadorTopoAlarmes(dados);
    preencherResumoEditor(dados);
    dados.campoAtual = indiceCampoAlarme;
    dados.quantidadeCampos = quantidadeCampos;
    dados.mascaraDias = alarmeExibido.diasSemana;
    dados.diaSelecionado = diaAlarmeSelecionado;
    dados.confirmarExclusao = confirmarExclusaoAlarme;
    dados.erroPersistencia = erroPersistenciaAlarme;
    dados.sequenciaEventoEncoder = sequenciaEventoInterfaceAlarmes;
    dados.momentoEventoEncoderUs = momentoEventoInterfaceAlarmesUs;

    if (modoInterface == ModoInterface::CONFIRMAR_SAIDA_ALARME) {
        static constexpr const char* OPCOES[] = {
            "Salvar",
            "Descartar",
            "Continuar editando"
        };
        strlcpy(
            dados.rotuloCampo,
            "Alterações pendentes",
            sizeof(dados.rotuloCampo)
        );
        strlcpy(
            dados.valorCampo,
            OPCOES[opcaoSaidaAlarme],
            sizeof(dados.valorCampo)
        );
        strlcpy(
            dados.ajudaCampo,
            erroPersistenciaAlarme
                ? "Não foi possível salvar · rascunho mantido"
                : "A gira: opção · A confirma · B descarta",
            sizeof(dados.ajudaCampo)
        );
        mostrarConfiguracaoAlarmes(dados);
        return;
    }

    if (modoInterface == ModoInterface::AVISO_ALARME_SALVO) {
        strlcpy(
            dados.rotuloCampo,
            "Alarme",
            sizeof(dados.rotuloCampo)
        );
        strlcpy(
            dados.valorCampo,
            "Salvo",
            sizeof(dados.valorCampo)
        );
        strlcpy(
            dados.ajudaCampo,
            "Alterações gravadas",
            sizeof(dados.ajudaCampo)
        );
        mostrarConfiguracaoAlarmes(dados);
        return;
    }

    if (modoInterface == ModoInterface::DATA_ALARME) {
        strlcpy(
            dados.rotuloCampo,
            "Data única",
            sizeof(dados.rotuloCampo)
        );
        if (subcampoAlarmeSelecionado == 0) {
            snprintf(
                dados.valorCampo,
                sizeof(dados.valorCampo),
                "[%02u]/%02u/%04u",
                alarmeCampoEmEdicao.dia,
                alarmeCampoEmEdicao.mes,
                alarmeCampoEmEdicao.ano
            );
        } else if (subcampoAlarmeSelecionado == 1) {
            snprintf(
                dados.valorCampo,
                sizeof(dados.valorCampo),
                "%02u/[%02u]/%04u",
                alarmeCampoEmEdicao.dia,
                alarmeCampoEmEdicao.mes,
                alarmeCampoEmEdicao.ano
            );
        } else {
            snprintf(
                dados.valorCampo,
                sizeof(dados.valorCampo),
                "%02u/%02u/[%04u]",
                alarmeCampoEmEdicao.dia,
                alarmeCampoEmEdicao.mes,
                alarmeCampoEmEdicao.ano
            );
        }
        strlcpy(
            dados.ajudaCampo,
            erroPersistenciaAlarme
                ? "Data/hora deve estar no futuro"
                : "A gira: campo · B altera · A confirma",
            sizeof(dados.ajudaCampo)
        );
        mostrarConfiguracaoAlarmes(dados);
        return;
    }

    switch (campo) {
        case CampoEditorAlarme::HORA:
            strlcpy(dados.rotuloCampo, "Horário", sizeof(dados.rotuloCampo));
            if (modoInterface == ModoInterface::EDITOR_CAMPO_ALARME) {
                snprintf(
                    dados.valorCampo,
                    sizeof(dados.valorCampo),
                    subcampoAlarmeSelecionado == 0
                        ? "[%02u]:%02u"
                        : "%02u:[%02u]",
                    alarmeExibido.hora,
                    alarmeExibido.minuto
                );
                strlcpy(
                    dados.ajudaCampo,
                    "A gira: campo · B altera · A confirma",
                    sizeof(dados.ajudaCampo)
                );
            } else {
                snprintf(
                    dados.valorCampo,
                    sizeof(dados.valorCampo),
                    "%02u:%02u",
                    alarmeExibido.hora,
                    alarmeExibido.minuto
                );
                strlcpy(
                    dados.ajudaCampo,
                    "A pressiona para editar",
                    sizeof(dados.ajudaCampo)
                );
            }
            break;
        case CampoEditorAlarme::REPETICAO:
            strlcpy(dados.rotuloCampo, "Repetição", sizeof(dados.rotuloCampo));
            if (modoInterface == ModoInterface::EDITOR_CAMPO_ALARME) {
                static constexpr const char* OPCOES[] = {
                    "Seg-sex",
                    "Sáb-dom",
                    "Todos",
                    "Personalizado",
                    "Data única"
                };
                strlcpy(
                    dados.valorCampo,
                    OPCOES[opcaoRepeticaoAlarme],
                    sizeof(dados.valorCampo)
                );
                strlcpy(
                    dados.ajudaCampo,
                    "B gira: opção · A confirma · B clique cancela",
                    sizeof(dados.ajudaCampo)
                );
            } else {
                resumirDiasAlarme(
                    alarmeExibido,
                    dados.valorCampo,
                    sizeof(dados.valorCampo)
                );
                strlcpy(
                    dados.ajudaCampo,
                    "A pressiona para editar",
                    sizeof(dados.ajudaCampo)
                );
            }
            break;
        case CampoEditorAlarme::FONTE:
            strlcpy(dados.rotuloCampo, "Fonte", sizeof(dados.rotuloCampo));
            strlcpy(dados.valorCampo, nomeFonteAlarme(alarmeExibido.fonte), sizeof(dados.valorCampo));
            strlcpy(
                dados.ajudaCampo,
                modoInterface == ModoInterface::EDITOR_CAMPO_ALARME
                    ? "B gira: fonte · A confirma · B clique cancela"
                    : alarmeExibido.fonte == FonteAlarmeConfiguravel::RADIO_FM
                    ? "Usará a última frequência FM"
                    : alarmeExibido.fonte == FonteAlarmeConfiguravel::RADIO_WEB
                        ? "Usará a última estação Web"
                        : "A pressiona para editar",
                sizeof(dados.ajudaCampo)
            );
            break;
        case CampoEditorAlarme::ARQUIVO_DFPLAYER:
        {
            strlcpy(dados.rotuloCampo, "Arquivo DFPlayer", sizeof(dados.rotuloCampo));
            SomDfPlayer som;
            if (obterSomDfPlayer(alarmeExibido.somDfPlayer, som)) {
                snprintf(
                    dados.valorCampo,
                    sizeof(dados.valorCampo),
                    "%03u.MP3",
                    som.numero
                );
            } else {
                strlcpy(dados.valorCampo, "Indisponível", sizeof(dados.valorCampo));
            }
            strlcpy(
                dados.ajudaCampo,
                modoInterface == ModoInterface::EDITOR_CAMPO_ALARME
                    ? "B gira: prévia · A confirma · B clique cancela"
                    : "A pressiona para editar",
                sizeof(dados.ajudaCampo)
            );
            break;
        }
        case CampoEditorAlarme::VOLUME:
            strlcpy(dados.rotuloCampo, "Volume do alarme", sizeof(dados.rotuloCampo));
            snprintf(
                dados.valorCampo,
                sizeof(dados.valorCampo),
                "%u / %u",
                alarmeExibido.volume,
                VOLUME_MAXIMO
            );
            strlcpy(
                dados.ajudaCampo,
                modoInterface == ModoInterface::EDITOR_CAMPO_ALARME
                    ? "B gira: volume · A confirma · B clique cancela"
                    : "A pressiona para editar",
                sizeof(dados.ajudaCampo)
            );
            break;
        case CampoEditorAlarme::DURACAO:
            strlcpy(dados.rotuloCampo, "Tempo máximo", sizeof(dados.rotuloCampo));
            snprintf(dados.valorCampo, sizeof(dados.valorCampo), "%u min", alarmeExibido.duracaoMinutos);
            strlcpy(
                dados.ajudaCampo,
                modoInterface == ModoInterface::EDITOR_CAMPO_ALARME
                    ? "B gira: duração · A confirma · B clique cancela"
                    : "A pressiona para editar",
                sizeof(dados.ajudaCampo)
            );
            break;
        case CampoEditorAlarme::ATIVO:
            strlcpy(dados.rotuloCampo, "Ativo", sizeof(dados.rotuloCampo));
            strlcpy(dados.valorCampo, alarmeExibido.ativo ? "Sim" : "Não", sizeof(dados.valorCampo));
            strlcpy(
                dados.ajudaCampo,
                modoInterface == ModoInterface::EDITOR_CAMPO_ALARME
                    ? "B gira: SIM/NÃO · A confirma · B clique cancela"
                    : "A pressiona para editar",
                sizeof(dados.ajudaCampo)
            );
            break;
        case CampoEditorAlarme::NOME:
            strlcpy(dados.rotuloCampo, "Nome", sizeof(dados.rotuloCampo));
            if (modoInterface == ModoInterface::NOME_ALARME) {
                montarNomeAlarmeComCursor(
                    editorNomeAlarme,
                    dados.valorCampo,
                    sizeof(dados.valorCampo)
                );
                strlcpy(
                    dados.ajudaCampo,
                    "A gira: posição · B gira: letra · A confirma",
                    sizeof(dados.ajudaCampo)
                );
            } else {
                strlcpy(
                    dados.valorCampo,
                    alarmeExibido.nome,
                    sizeof(dados.valorCampo)
                );
                strlcpy(
                    dados.ajudaCampo,
                    "A pressiona para editar",
                    sizeof(dados.ajudaCampo)
                );
            }
            break;
        case CampoEditorAlarme::EXCLUIR:
            strlcpy(dados.rotuloCampo, "Ação", sizeof(dados.rotuloCampo));
            strlcpy(dados.valorCampo, "Excluir alarme", sizeof(dados.valorCampo));
            strlcpy(dados.ajudaCampo, "A pressiona · exige confirmação", sizeof(dados.ajudaCampo));
            break;
    }

    mostrarConfiguracaoAlarmes(dados);
}

void encerrarInterfaceAlarmes() {
    encerrarPreviaAlarme();
    erroPersistenciaAlarme = false;
    mostrarTelaPrincipalEstadoAtual();
}

void processarControlesAlarmes(const LeituraControles& leitura) {
    bool evento =
        leitura.deslocamentoEncoderNavegacao != 0 ||
        leitura.deslocamentoEncoderVolume != 0 ||
        leitura.cliqueNavegacaoDetectado ||
        leitura.cliqueVolumeDetectado;
    if (evento) {
        registrarEventoInterfaceAlarmes(
            leitura.momentoEncoderNavegacaoUs
        );
        momentoUltimaAtividadeSelecaoMs = millis();
    }

    if (modoInterface == ModoInterface::AVISO_ALARME_SALVO) {
        if (millis() - momentoAvisoAlarmeSalvoMs >= 1200) {
            voltarListaAposEdicaoAlarme();
        }
        return;
    }

    if (modoInterface == ModoInterface::LISTA_ALARMES) {
        if (leitura.cliqueNavegacaoDetectado) {
            encerrarInterfaceAlarmes();
            return;
        }
        if (leitura.deslocamentoEncoderVolume != 0) {
            const long total = static_cast<long>(
                quantidadeConfiguracoesAlarmes +
                (quantidadeConfiguracoesAlarmes <
                        QUANTIDADE_MAXIMA_ALARMES
                    ? 1
                    : 0)
            );
            if (total > 0) {
                const long novo = deslocarIndiceLimitado(
                    indiceAlarmeSelecionado,
                    leitura.deslocamentoEncoderVolume,
                    total
                );
                indiceAlarmeSelecionado = static_cast<size_t>(novo);
                apresentarListaAlarmes();
            }
        }
        if (leitura.cliqueVolumeDetectado) {
            abrirAlarmeSelecionado();
        }
        return;
    }

    if (modoInterface == ModoInterface::DIAS_ALARME) {
        if (leitura.cliqueNavegacaoDetectado) {
            erroPersistenciaAlarme = false;
            modoInterface = ModoInterface::EDITOR_ALARME;
            apresentarEditorAlarme();
            return;
        }
        if (leitura.deslocamentoEncoderVolume != 0) {
            long novo =
                (static_cast<long>(diaAlarmeSelecionado) +
                    leitura.deslocamentoEncoderVolume) % 8;
            if (novo < 0) {
                novo += 8;
            }
            diaAlarmeSelecionado = static_cast<uint8_t>(novo);
            erroPersistenciaAlarme = false;
            apresentarEditorAlarme();
        }
        if (leitura.cliqueVolumeDetectado) {
            if (diaAlarmeSelecionado == 7) {
                alarmeCampoEmEdicao.execucaoUnica = false;
                confirmarRascunhoCampoAlarme();
                return;
            }
            const uint8_t bit = 1U << diaAlarmeSelecionado;
            const uint8_t novaMascara =
                alarmeCampoEmEdicao.diasSemana ^ bit;
            if (novaMascara == 0) {
                erroPersistenciaAlarme = true;
            } else {
                alarmeCampoEmEdicao.diasSemana = novaMascara;
                erroPersistenciaAlarme = false;
            }
            apresentarEditorAlarme();
        }
        return;
    }

    if (modoInterface == ModoInterface::DATA_ALARME) {
        if (leitura.cliqueNavegacaoDetectado) {
            erroPersistenciaAlarme = false;
            modoInterface = ModoInterface::EDITOR_ALARME;
            apresentarEditorAlarme();
            return;
        }
        if (leitura.deslocamentoEncoderVolume != 0) {
            long novo =
                (static_cast<long>(subcampoAlarmeSelecionado) +
                    leitura.deslocamentoEncoderVolume) % 3;
            if (novo < 0) {
                novo += 3;
            }
            subcampoAlarmeSelecionado = static_cast<uint8_t>(novo);
            erroPersistenciaAlarme = false;
            apresentarEditorAlarme();
        }
        if (leitura.deslocamentoEncoderNavegacao != 0) {
            const long passo = leitura.deslocamentoEncoderNavegacao;
            if (subcampoAlarmeSelecionado == 0) {
                const long limite = diasNoMesAlarme(
                    alarmeCampoEmEdicao.ano,
                    alarmeCampoEmEdicao.mes
                );
                long dia =
                    (static_cast<long>(alarmeCampoEmEdicao.dia) - 1 +
                        passo) % limite;
                if (dia < 0) {
                    dia += limite;
                }
                alarmeCampoEmEdicao.dia = static_cast<uint8_t>(dia + 1);
            } else if (subcampoAlarmeSelecionado == 1) {
                long mes =
                    (static_cast<long>(alarmeCampoEmEdicao.mes) - 1 +
                        passo) % 12;
                if (mes < 0) {
                    mes += 12;
                }
                alarmeCampoEmEdicao.mes = static_cast<uint8_t>(mes + 1);
                alarmeCampoEmEdicao.dia = min(
                    alarmeCampoEmEdicao.dia,
                    diasNoMesAlarme(
                        alarmeCampoEmEdicao.ano,
                        alarmeCampoEmEdicao.mes
                    )
                );
            } else {
                alarmeCampoEmEdicao.ano = static_cast<uint16_t>(constrain(
                    static_cast<long>(alarmeCampoEmEdicao.ano) + passo,
                    2024L,
                    9999L
                ));
                alarmeCampoEmEdicao.dia = min(
                    alarmeCampoEmEdicao.dia,
                    diasNoMesAlarme(
                        alarmeCampoEmEdicao.ano,
                        alarmeCampoEmEdicao.mes
                    )
                );
            }
            erroPersistenciaAlarme = false;
            apresentarEditorAlarme();
        }
        if (leitura.cliqueVolumeDetectado) {
            alarmeCampoEmEdicao.execucaoUnica = true;
            alarmeCampoEmEdicao.diasSemana = 0;
            if (!dataUnicaAlarmeFutura(alarmeCampoEmEdicao)) {
                erroPersistenciaAlarme = true;
                apresentarEditorAlarme();
                return;
            }
            confirmarRascunhoCampoAlarme();
        }
        return;
    }

    if (modoInterface == ModoInterface::NOME_ALARME) {
        if (leitura.cliqueNavegacaoDetectado) {
            modoInterface = ModoInterface::EDITOR_ALARME;
            apresentarEditorAlarme();
            return;
        }
        if (leitura.deslocamentoEncoderVolume != 0) {
            long novo =
                (static_cast<long>(editorNomeAlarme.cursor) +
                    leitura.deslocamentoEncoderVolume) %
                TAMANHO_NOME_ALARME_UI;
            if (novo < 0) {
                novo += TAMANHO_NOME_ALARME_UI;
            }
            editorNomeAlarme.cursor = static_cast<uint8_t>(novo);
            apresentarEditorAlarme();
        }
        if (leitura.deslocamentoEncoderNavegacao != 0) {
            alterarCaractereNomeAlarme(
                editorNomeAlarme,
                leitura.deslocamentoEncoderNavegacao
            );
            apresentarEditorAlarme();
        }
        if (leitura.cliqueVolumeDetectado) {
            finalizarEdicaoNomeAlarme(
                editorNomeAlarme,
                alarmeCampoEmEdicao.nome,
                sizeof(alarmeCampoEmEdicao.nome)
            );
            confirmarRascunhoCampoAlarme();
        }
        return;
    }

    if (modoInterface == ModoInterface::CONFIRMAR_SAIDA_ALARME) {
        if (leitura.cliqueNavegacaoDetectado) {
            encerrarPreviaAlarme();
            erroPersistenciaAlarme = false;
            alarmeNovoEmEdicao = false;
            alarmeAlterado = false;
            entrarListaAlarmes();
            return;
        }
        if (leitura.deslocamentoEncoderVolume != 0) {
            long novo =
                (static_cast<long>(opcaoSaidaAlarme) +
                    leitura.deslocamentoEncoderVolume) % 3;
            if (novo < 0) {
                novo += 3;
            }
            opcaoSaidaAlarme = static_cast<uint8_t>(novo);
            apresentarEditorAlarme();
        }
        if (!leitura.cliqueVolumeDetectado) {
            return;
        }
        if (opcaoSaidaAlarme == 2) {
            erroPersistenciaAlarme = false;
            modoInterface = ModoInterface::EDITOR_ALARME;
            apresentarEditorAlarme();
            return;
        }
        encerrarPreviaAlarme();
        if (opcaoSaidaAlarme == 0) {
            if (!salvarEdicaoAlarme()) {
                apresentarEditorAlarme();
                return;
            }
            momentoAvisoAlarmeSalvoMs = millis();
            modoInterface = ModoInterface::AVISO_ALARME_SALVO;
            apresentarEditorAlarme();
            return;
        }
        alarmeNovoEmEdicao = false;
        alarmeAlterado = false;
        entrarListaAlarmes();
        return;
    }

    if (
        modoInterface ==
        ModoInterface::CONFIRMAR_EXCLUSAO_ALARME
    ) {
        if (leitura.cliqueNavegacaoDetectado) {
            modoInterface = ModoInterface::EDITOR_ALARME;
            apresentarEditorAlarme();
            return;
        }
        if (leitura.deslocamentoEncoderVolume != 0) {
            confirmarExclusaoAlarme = alternarBooleanoPorDetentes(
                confirmarExclusaoAlarme,
                leitura.deslocamentoEncoderVolume
            );
            apresentarEditorAlarme();
        }
        if (leitura.cliqueVolumeDetectado) {
            if (!confirmarExclusaoAlarme) {
                modoInterface = ModoInterface::EDITOR_ALARME;
                apresentarEditorAlarme();
                return;
            }
            encerrarPreviaAlarme();
            if (
                !alarmeNovoEmEdicao &&
                !excluirConfiguracaoAlarme(alarmeEmEdicao.id)
            ) {
                erroPersistenciaAlarme = true;
                apresentarEditorAlarme();
                return;
            }
            alarmeNovoEmEdicao = false;
            alarmeAlterado = false;
            indiceAlarmeSelecionado = 0;
            entrarListaAlarmes();
        }
        return;
    }

    if (modoInterface == ModoInterface::EDITOR_CAMPO_ALARME) {
        const CampoEditorAlarme campo = campoEditorAlarmeAtual();
        if (leitura.cliqueNavegacaoDetectado) {
            encerrarPreviaAlarme();
            erroPersistenciaAlarme = false;
            modoInterface = ModoInterface::EDITOR_ALARME;
            apresentarEditorAlarme();
            return;
        }
        if (
            campo == CampoEditorAlarme::HORA &&
            leitura.deslocamentoEncoderVolume != 0
        ) {
            long novoSubcampo = (
                static_cast<long>(subcampoAlarmeSelecionado) +
                leitura.deslocamentoEncoderVolume
            ) % 2L;
            if (novoSubcampo < 0) {
                novoSubcampo += 2L;
            }
            subcampoAlarmeSelecionado =
                static_cast<uint8_t>(novoSubcampo);
            apresentarEditorAlarme();
        }
        if (leitura.cliqueVolumeDetectado) {
            if (campo == CampoEditorAlarme::REPETICAO) {
                static constexpr uint8_t PREDEFINICOES[] = {
                    0b00111110,
                    0b01000001,
                    0b01111111
                };
                if (opcaoRepeticaoAlarme < 3) {
                    alarmeCampoEmEdicao.execucaoUnica = false;
                    alarmeCampoEmEdicao.diasSemana =
                        PREDEFINICOES[opcaoRepeticaoAlarme];
                    confirmarRascunhoCampoAlarme();
                    return;
                }
                if (opcaoRepeticaoAlarme == 3) {
                    if (
                        alarmeCampoEmEdicao.execucaoUnica ||
                        alarmeCampoEmEdicao.diasSemana == 0
                    ) {
                        alarmeCampoEmEdicao.diasSemana = 0b00111110;
                    }
                    alarmeCampoEmEdicao.execucaoUnica = false;
                    diaAlarmeSelecionado = 0;
                    modoInterface = ModoInterface::DIAS_ALARME;
                    apresentarEditorAlarme();
                    return;
                }
                if (!prepararDataUnicaAlarme()) {
                    erroPersistenciaAlarme = true;
                    apresentarEditorAlarme();
                    return;
                }
                subcampoAlarmeSelecionado = 0;
                modoInterface = ModoInterface::DATA_ALARME;
                apresentarEditorAlarme();
                return;
            }
            confirmarRascunhoCampoAlarme();
            return;
        }

        const long passo = leitura.deslocamentoEncoderNavegacao;
        if (passo == 0) {
            return;
        }
        switch (campo) {
            case CampoEditorAlarme::HORA:
                if (subcampoAlarmeSelecionado == 0) {
                    alarmeCampoEmEdicao.hora = static_cast<uint8_t>(
                        (alarmeCampoEmEdicao.hora + passo % 24 + 24) % 24
                    );
                } else {
                    alarmeCampoEmEdicao.minuto = static_cast<uint8_t>(
                        (alarmeCampoEmEdicao.minuto + passo % 60 + 60) % 60
                    );
                }
                break;
            case CampoEditorAlarme::REPETICAO:
            {
                long nova =
                    (static_cast<long>(opcaoRepeticaoAlarme) + passo) % 5;
                if (nova < 0) {
                    nova += 5;
                }
                opcaoRepeticaoAlarme = static_cast<uint8_t>(nova);
                break;
            }
            case CampoEditorAlarme::FONTE:
            {
                int atual = alarmeCampoEmEdicao.fonte ==
                        FonteAlarmeConfiguravel::RADIO_WEB
                    ? 1
                    : alarmeCampoEmEdicao.fonte ==
                            FonteAlarmeConfiguravel::DFPLAYER
                        ? 2
                        : 0;
                int nova = (atual + passo) % 3;
                if (nova < 0) {
                    nova += 3;
                }
                if (nova != 2) {
                    encerrarPreviaAlarme();
                }
                alarmeCampoEmEdicao.fonte = nova == 0
                    ? FonteAlarmeConfiguravel::RADIO_FM
                    : nova == 1
                        ? FonteAlarmeConfiguravel::RADIO_WEB
                        : FonteAlarmeConfiguravel::DFPLAYER;
                alarmeCampoEmEdicao.radioId = 0;
                alarmeCampoEmEdicao.usarUltimaEstacaoWeb = nova == 1;
                if (nova == 2) {
                    CatalogoSonsDfPlayer catalogo =
                        obterCatalogoSonsDfPlayer();
                    if (
                        catalogo.disponivel &&
                        catalogo.quantidade > 0 &&
                        (
                            alarmeCampoEmEdicao.somDfPlayer == 0 ||
                            alarmeCampoEmEdicao.somDfPlayer >
                                catalogo.quantidade
                        )
                    ) {
                        alarmeCampoEmEdicao.somDfPlayer = 1;
                    }
                    reproduzirPreviaArquivoAlarme();
                }
                break;
            }
            case CampoEditorAlarme::ARQUIVO_DFPLAYER:
            {
                CatalogoSonsDfPlayer catalogo = obterCatalogoSonsDfPlayer();
                if (!catalogo.disponivel || catalogo.quantidade == 0) {
                    return;
                }
                long novo =
                    (static_cast<long>(alarmeCampoEmEdicao.somDfPlayer) -
                        1 + passo) % catalogo.quantidade;
                if (novo < 0) {
                    novo += catalogo.quantidade;
                }
                alarmeCampoEmEdicao.somDfPlayer =
                    static_cast<uint8_t>(novo + 1);
                reproduzirPreviaArquivoAlarme();
                break;
            }
            case CampoEditorAlarme::VOLUME:
                alarmeCampoEmEdicao.volume = static_cast<uint8_t>(constrain(
                    static_cast<long>(alarmeCampoEmEdicao.volume) + passo,
                    1L,
                    static_cast<long>(VOLUME_MAXIMO)
                ));
                if (obterEstadoDfPlayer().uso == UsoDfPlayer::PREVIA) {
                    definirVolumeDfPlayer(alarmeCampoEmEdicao.volume);
                }
                break;
            case CampoEditorAlarme::DURACAO:
                alarmeCampoEmEdicao.duracaoMinutos =
                    static_cast<uint8_t>(constrain(
                        static_cast<long>(
                            alarmeCampoEmEdicao.duracaoMinutos
                        ) + passo,
                        1L,
                        static_cast<long>(
                            DURACAO_MAXIMA_CONFIGURAVEL_ALARME_MINUTOS
                        )
                    ));
                break;
            case CampoEditorAlarme::ATIVO:
                alarmeCampoEmEdicao.ativo =
                    alternarBooleanoPorDetentes(
                        alarmeCampoEmEdicao.ativo,
                        passo
                    );
                break;
            case CampoEditorAlarme::NOME:
            case CampoEditorAlarme::EXCLUIR:
                return;
        }
        apresentarEditorAlarme();
        return;
    }

    if (modoInterface != ModoInterface::EDITOR_ALARME) {
        return;
    }

    if (leitura.cliqueNavegacaoDetectado) {
        encerrarPreviaAlarme();
        if (!alarmeAlterado) {
            if (alarmeNovoEmEdicao) {
                alarmeNovoEmEdicao = false;
                entrarListaAlarmes();
            } else {
                voltarListaAposEdicaoAlarme();
            }
            return;
        }
        opcaoSaidaAlarme = 1;
        modoInterface = ModoInterface::CONFIRMAR_SAIDA_ALARME;
        apresentarEditorAlarme();
        return;
    }

    CampoEditorAlarme campos[10];
    uint8_t quantidadeCampos = montarCamposEditorAlarme(
        campos,
        sizeof(campos) / sizeof(campos[0])
    );

    if (leitura.deslocamentoEncoderVolume != 0) {
        CampoEditorAlarme campoAnterior = campoEditorAlarmeAtual();
        const long novo = deslocarIndiceLimitado(
            indiceCampoAlarme,
            leitura.deslocamentoEncoderVolume,
            quantidadeCampos
        );
        indiceCampoAlarme = static_cast<uint8_t>(novo);
        CampoEditorAlarme campoNovo = campoEditorAlarmeAtual();
        if (
            campoMantemPreviaDfPlayerAlarme(campoAnterior) &&
            !campoMantemPreviaDfPlayerAlarme(campoNovo)
        ) {
            encerrarPreviaAlarme();
        }
        apresentarEditorAlarme();
        return;
    }

    CampoEditorAlarme campo = campoEditorAlarmeAtual();
    if (leitura.cliqueVolumeDetectado) {
        if (campo == CampoEditorAlarme::EXCLUIR) {
            confirmarExclusaoAlarme = false;
            modoInterface =
                ModoInterface::CONFIRMAR_EXCLUSAO_ALARME;
            apresentarEditorAlarme();
        } else {
            iniciarEditorCampoAlarme(campo);
        }
        return;
    }
}

// =====================================================
// Estados do equipamento
// =====================================================

void colocarFontesSistemaEmStandby() {
    ativacaoRadioPendente = false;
    ativacaoRadioFmPendente = false;
    navegacaoFmDurantePowerDown = 0;
    momentoNavegacaoFmDurantePowerDownUs = 0;
    sequenciaNavegacaoFmDurantePowerDown = 0;

    configurarSaidaAudioStandby();

    const StatusRadioFm statusFm = obterStatusRadioFm();
    if (
        estadoEquipamento == EstadoEquipamento::RADIO_FM ||
        statusFm.estado == EstadoRadioFm::ATIVO ||
        statusFm.estado == EstadoRadioFm::BUSCANDO
    ) {
        desativarRadioFm();
    }

    if (!suspenderAudio()) {
        Serial.println(
            "Comando para suspender o audio nao foi aceito."
        );
    }

    desativarServidorWeb();
    desligarWifi();
    apagarIndicadorLed();
}

void entrarEstadoRelogio() {
    if (chimeEmExecucao) {
        finalizarChimeHorario();
    }
    finalizarPreviaChime();

    modoInterface = ModoInterface::PRINCIPAL;
    barraVolumeVisivel = false;

    // A troca visual acontece antes do desligamento dos serviços para que o
    // clique tenha resposta imediata no TFT.
    mostrarTelaRelogio();
    colocarFontesSistemaEmStandby();
    estadoEquipamento = EstadoEquipamento::RELOGIO;

    Serial.println("Estado do equipamento: Relogio.");
}

void entrarEstadoRadioWeb() {
    if (chimeEmExecucao) {
        finalizarChimeHorario();
    }
    finalizarPreviaChime();

    if (!sincronizarRadioAtualComCatalogo()) {
        mostrarMensagem(
            "Nenhuma rádio cadastrada · use a interface Web"
        );
        return;
    }

    bool saindoDoRadioFm =
        estadoEquipamento == EstadoEquipamento::RADIO_FM;

    mostrarMensagem("Iniciando Rádio Web...");
    ativacaoRadioPendente = true;
    ativacaoRadioFmPendente = false;
    navegacaoFmDurantePowerDown = 0;
    momentoNavegacaoFmDurantePowerDownUs = 0;
    sequenciaNavegacaoFmDurantePowerDown = 0;
    estadoEquipamento = EstadoEquipamento::RELOGIO;
    modoInterface = ModoInterface::PRINCIPAL;
    barraVolumeVisivel = false;

    if (saindoDoRadioFm) {
        desativarRadioFm();
    }

    // Enquanto Wi-Fi e decoder são preparados, não deixa nenhuma fonte
    // conectada aos amplificadores.
    configurarSaidaAudioStandby();

    if (!wifiConectado()) {
        if (!iniciarReconexaoWifiSalvo()) {
            // Primeiro uso: o portal continua sendo o caminho de provisão. Em
            // boots seguintes as credenciais são carregadas em standby e a
            // conexão direta assíncrona evita a varredura inicial.
            conectarWifi();
        }
    }

    mostrarMensagem(
        "Preparando áudio e conectando Wi-Fi..."
    );

    // A associação Wi-Fi continua em segundo plano enquanto decoder e I2S são
    // recriados. O tempo percebido passa a ser o maior dos dois, não a soma.
    if (!retomarAudio(volumeAtual)) {
        Serial.println("Falha ao preparar decoder para Radio Web.");
        ativacaoRadioPendente = false;
        estadoEquipamento = EstadoEquipamento::RELOGIO;
        configurarSaidaAudioStandby();
        desligarWifi();
        mostrarMensagem("Falha no audio");
        return;
    }

    if (!wifiConectado()) {
        mostrarMensagem(
            "Conectando ao Wi-Fi..."
        );
    }

    processarAtivacaoRadioWeb();
}

void entrarEstadoRadioFm() {
    if (chimeEmExecucao) {
        finalizarChimeHorario();
    }
    finalizarPreviaChime();

    // Primeira ação da transição: alimenta o TEF6686 por GPA4, antes de
    // qualquer acesso I2C. Em seguida, mantém os NS8002 em mute enquanto o
    // DAC é desligado e o receptor é inicializado.
    if (!configurarHabilitacaoRadioFm(true)) {
        Serial.println(
            "Radio FM bloqueado: GPA4=HIGH nao foi confirmado."
        );
        mostrarMensagem("Falha ao alimentar Radio FM");
        return;
    }
    configurarSaidaAudioStandby();

    ativacaoRadioPendente = false;
    ativacaoRadioFmPendente = false;
    navegacaoFmDurantePowerDown = 0;
    momentoNavegacaoFmDurantePowerDownUs = 0;
    sequenciaNavegacaoFmDurantePowerDown = 0;
    estadoEquipamento = EstadoEquipamento::RADIO_FM;
    modoInterface = ModoInterface::PRINCIPAL;
    barraVolumeVisivel = false;

    // Primeiro responde ao clique no TFT; em seguida encerra os recursos da
    // fonte web e acorda o receptor dedicado.
    StatusRadioFm statusAtual = obterStatusRadioFm();
    DadosDisplayRadioFm dadosAtivacao;
    dadosAtivacao.frequencia10kHz = statusAtual.frequencia10kHz;
    dadosAtivacao.estado = "Ativando...";
    mostrarRadioFm(dadosAtivacao);

    desativarServidorWeb();

    const bool audioDesligado =
        suspenderAudio() && !decoderDacEstaAtivo();

    if (!audioDesligado) {
        Serial.println(
            "Radio FM bloqueado: decoder/DAC nao confirmou desligamento."
        );
        estadoEquipamento = EstadoEquipamento::RELOGIO;
        desativarRadioFm();
        desligarWifi();
        mostrarIndicadorRadioFmErro();
        mostrarMensagem("Falha ao desligar DAC");
        return;
    }

    // O módulo já está alimentado. Os comandos I2C de inicialização só serão
    // enviados depois que Audio/I2S forem destruídos e BCK/LRCK/DIN estiverem
    // em LOW.
    desligarWifi();
    inicioPowerDownDacMs = millis();
    ativacaoRadioFmPendente = true;
}

void processarAtivacaoRadioFm() {
    if (
        !ativacaoRadioFmPendente ||
        estadoEquipamento != EstadoEquipamento::RADIO_FM ||
        millis() - inicioPowerDownDacMs <
            TEMPO_POWER_DOWN_PCM5102A_MS
    ) {
        return;
    }

    ativacaoRadioFmPendente = false;
    const bool radioAtivado = ativarRadioFm(volumeAtual);
    bool saidaFmConfirmada = false;

    if (radioAtivado) {
        saidaFmConfirmada = configurarSaidaAudioFm(
            volumeAtual <= VOLUME_MINIMO
        );
        if (!saidaFmConfirmada) {
            Serial.println(
                "Radio FM bloqueado: NS8002 nao foram habilitados."
            );
            desativarRadioFm();
            configurarSaidaAudioStandby();
        }
    } else {
        configurarSaidaAudioStandby();
    }

    if (
        radioAtivado &&
        saidaFmConfirmada &&
        navegacaoFmDurantePowerDown != 0
    ) {
        navegarRadioFm(
            navegacaoFmDurantePowerDown,
            momentoNavegacaoFmDurantePowerDownUs,
            sequenciaNavegacaoFmDurantePowerDown
        );
    }

    navegacaoFmDurantePowerDown = 0;
    momentoNavegacaoFmDurantePowerDownUs = 0;
    sequenciaNavegacaoFmDurantePowerDown = 0;
    atualizarApresentacaoRadioFm(true);

    Serial.println(
        radioAtivado && saidaFmConfirmada
            ? "Estado do equipamento: Radio FM."
            : "Falha ao ativar Radio FM."
    );
}

void processarAtivacaoRadioWeb() {
    if (!ativacaoRadioPendente || !wifiConectado()) {
        return;
    }

    // O DAC já foi preparado pelo AudioService. Agora GPA5 troca as entradas
    // dos NS8002 de FM para DAC e GPA7/GPA6 habilitam os dois canais.
    const bool mutar = volumeAtual <= VOLUME_MINIMO;
    bool chaveamentoConfirmado = configurarSaidaAudioDac(mutar);

    if (!chaveamentoConfirmado) {
        Serial.println(
            "Radio Web: recuperando MCP23017 antes de selecionar o DAC."
        );
        chaveamentoConfirmado =
            iniciarChaveamentoAudio() &&
            configurarSaidaAudioDac(mutar);
    }

    if (!chaveamentoConfirmado) {
        Serial.println(
            "Radio Web bloqueado: GPA5=HIGH nao foi confirmado."
        );
        ativacaoRadioPendente = false;
        estadoEquipamento = EstadoEquipamento::RELOGIO;
        suspenderAudio();
        desligarWifi();
        mostrarMensagem("Falha no chaveamento de áudio");
        return;
    }

    reativarServidorWeb();

    estadoEquipamento = EstadoEquipamento::RADIO_WEB;
    ativacaoRadioPendente = false;
    modoInterface = ModoInterface::PRINCIPAL;
    barraVolumeVisivel = false;
    solicitarReproducaoRadio(indiceRadioAtual);

    Serial.println("Estado do equipamento: Radio Web.");
}

void entrarModoSelecaoRadio() {
    if (!sincronizarRadioAtualComCatalogo()) {
        mostrarMensagem(
            "Nenhuma rádio cadastrada · use a interface Web"
        );
        return;
    }

    modoInterface = ModoInterface::SELECAO_RADIO;
    barraVolumeVisivel = false;
    momentoUltimaAtividadeSelecaoMs = millis();

    const Radio* radio = obterRadio(indiceRadioEmSelecao);

    if (radio != nullptr) {
        mostrarSelecaoRadio(
            radio->nome,
            indiceRadioEmSelecao,
            obterQuantidadeRadios(),
            radio->estrelas
        );
    }

    Serial.println("Modo: selecao de radio.");
}

void confirmarSelecaoRadio() {
    modoInterface = ModoInterface::PRINCIPAL;
    barraVolumeVisivel = false;

    if (indiceRadioEmSelecao == indiceRadioAtual) {
        atualizarDisplayEstadoAudio(true);
    } else {
        solicitarReproducaoRadio(indiceRadioEmSelecao);
    }

    Serial.println("Radio confirmada; modo: principal.");
}


// =====================================================
// Volume dedicado
// =====================================================

void processarAjusteVolume(
    long deslocamentoVolume
) {
    int volumeAnterior = alarmeEmExecucao
        ? static_cast<int>(alarmeAtual.volume)
        : volumeAtual;

    long novoVolume =
        volumeAnterior + deslocamentoVolume;

    novoVolume = constrain(
        novoVolume,
        static_cast<long>(VOLUME_MINIMO),
        static_cast<long>(VOLUME_MAXIMO)
    );

    if (novoVolume == volumeAnterior) {
        const bool manterJanelaVolume =
            !alarmeEmExecucao &&
            (
                estadoEquipamento == EstadoEquipamento::RADIO_WEB ||
                estadoEquipamento == EstadoEquipamento::RADIO_FM
            );
        if (manterJanelaVolume) {
            mostrarVolume(volumeAnterior);
            barraVolumeVisivel = true;
            momentoUltimaAlteracaoVolumeMs = millis();
        }
        return;
    }

    int volumeAjustado = static_cast<int>(novoVolume);

    if (alarmeEmExecucao) {
        // O ajuste vale somente para esta execução. O volume geral e o
        // cadastro persistido permanecem intactos para a restauração.
        alarmeAtual.volume = static_cast<uint8_t>(volumeAjustado);
        if (alarmeAtualUsaRadioFm()) {
            ajustarVolumeRadioFm(volumeAjustado);
        } else if (alarmeAtualUsaDfPlayer()) {
            definirVolumeDfPlayer(volumeAjustado);
        } else {
            alterarVolumeAudio(volumeAjustado);
        }

        const bool muteMudou =
            (volumeAnterior <= VOLUME_MINIMO) !=
            (volumeAjustado <= VOLUME_MINIMO);
        if (muteMudou) {
            const bool mutar = volumeAjustado <= VOLUME_MINIMO;
            if (alarmeAtualUsaRadioFm()) {
                if (faseAlarme == FaseAlarme::TOCANDO) {
                    configurarSaidaAudioFm(mutar);
                } else {
                    configurarSaidaAudioStandby();
                }
            } else if (alarmeAtualUsaDfPlayer()) {
                definirVolumeDfPlayer(volumeAjustado);
            } else {
                configurarSaidaAudioDac(mutar);
            }
        }

        mostrarAlarme(
            alarmeAtual.nome,
            volumeAjustado,
            minutosSonecaAlarme
        );
        Serial.printf(
            "Volume desta execução do alarme: %d\n",
            volumeAjustado
        );
        return;
    }

    volumeAtual = volumeAjustado;

    if (estadoEquipamento == EstadoEquipamento::RADIO_WEB) {
        alterarVolumeAudio(volumeAjustado);
    } else if (
        estadoEquipamento == EstadoEquipamento::RADIO_FM
    ) {
        ajustarVolumeRadioFm(volumeAjustado);
    }

    const bool muteMudou =
        (volumeAnterior <= VOLUME_MINIMO) !=
        (volumeAjustado <= VOLUME_MINIMO);
    if (muteMudou) {
        const bool mutar = volumeAjustado <= VOLUME_MINIMO;

        if (estadoEquipamento == EstadoEquipamento::RADIO_WEB) {
            configurarSaidaAudioDac(mutar);
        } else if (estadoEquipamento == EstadoEquipamento::RADIO_FM) {
            configurarSaidaAudioFm(mutar);
        }
    }

    const bool exibirJanelaVolume =
        estadoEquipamento == EstadoEquipamento::RADIO_WEB ||
        estadoEquipamento == EstadoEquipamento::RADIO_FM;

    // Mantém o modelo do display sincronizado mesmo no relógio, mas a janela
    // em primeiro plano existe somente nas duas telas de rádio.
    mostrarVolume(volumeAjustado);

    if (exibirJanelaVolume) {
        barraVolumeVisivel = true;
        momentoUltimaAlteracaoVolumeMs = millis();
    }

    if (estadoEquipamento == EstadoEquipamento::RELOGIO) {
        Serial.printf(
            "Volume para a proxima fonte: %d\n",
            volumeAjustado
        );
    } else {
        Serial.printf("Volume: %d\n", volumeAjustado);
    }
}

// =====================================================
// Modo seleção de rádio
// =====================================================

void processarNavegacaoRadios(
    long deslocamentoEncoder
) {
    int quantidadeRadios =
        obterQuantidadeRadios();

    if (quantidadeRadios <= 0) {
        return;
    }

    const long novoIndice = deslocarIndiceLimitado(
        indiceRadioEmSelecao,
        deslocamentoEncoder,
        quantidadeRadios
    );

    indiceRadioEmSelecao =
        static_cast<int>(novoIndice);

    momentoUltimaAtividadeSelecaoMs = millis();
    barraVolumeVisivel = false;

    Serial.print(
        "Selecionada: "
    );

    const Radio* radio =
        obterRadio(
            indiceRadioEmSelecao
        );

    if (radio != nullptr) {
        mostrarSelecaoRadio(
            radio->nome,
            indiceRadioEmSelecao,
            quantidadeRadios,
            radio->estrelas
        );

        Serial.println(
            radio->nome
        );
    }
}

// =====================================================
// Retorno automático da navegação para a tela principal
// =====================================================

void cancelarSelecaoRadio() {
    modoInterface = ModoInterface::PRINCIPAL;
    indiceRadioEmSelecao = indiceRadioAtual;
    barraVolumeVisivel = false;
    atualizarDisplayEstadoAudio(true);
}

void cancelarSelecaoRadioPorInatividade() {
    if (
        modoInterface !=
            ModoInterface::SELECAO_RADIO
    ) {
        return;
    }

    if (
        millis() - momentoUltimaAtividadeSelecaoMs <
            TEMPO_INATIVIDADE_SELECAO_RADIO_MS
    ) {
        return;
    }

    cancelarSelecaoRadio();

    Serial.println(
        "Seleção cancelada por inatividade; modo: principal"
    );
}


void restaurarBarraAposTempoVolume() {
    if (!barraVolumeVisivel) {
        return;
    }

    if (
        millis() - momentoUltimaAlteracaoVolumeMs <
        TEMPO_BARRA_VOLUME_MS
    ) {
        return;
    }

    barraVolumeVisivel = false;

    if (estadoEquipamento == EstadoEquipamento::RADIO_WEB) {
        if (modoInterface == ModoInterface::SELECAO_RADIO) {
            const Radio* radio =
                obterRadio(indiceRadioEmSelecao);

            if (radio != nullptr) {
                mostrarSelecaoRadio(
                    radio->nome,
                    indiceRadioEmSelecao,
                    obterQuantidadeRadios(),
                    radio->estrelas
                );
            }
        } else {
            atualizarDisplayEstadoAudio(true);
        }
    } else if (estadoEquipamento == EstadoEquipamento::RADIO_FM) {
        atualizarApresentacaoRadioFm(true);
    }
}

// =====================================================
// Rádio
// =====================================================

bool sincronizarRadioAtualComCatalogo() {
    int quantidadeRadios = obterQuantidadeRadios();

    if (quantidadeRadios <= 0) {
        indiceRadioAtual = 0;
        indiceRadioEmSelecao = 0;
        idRadioAtual = 0;
        return false;
    }

    int indicePeloId = obterIndiceRadioPorId(idRadioAtual);

    if (indicePeloId >= 0) {
        indiceRadioAtual = indicePeloId;
    } else {
        indiceRadioAtual = 0;
        idRadioAtual = obterRadio(0)->id;

        Serial.println(
            "Radio atual removida; selecionando a primeira do catalogo."
        );
    }

    indiceRadioEmSelecao = indiceRadioAtual;
    return true;
}

void solicitarReproducaoRadio(int indiceRadio) {
    const Radio* radio =
        obterRadio(indiceRadio);

    if (radio == nullptr) {
        mostrarMensagem(
            "Radio invalida"
        );

        return;
    }

    bool comandoAceito =
        tocarRadio(
            radio->nome,
            radio->url
        );

    if (!comandoAceito) {
        mostrarMensagem(
            "Comando rejeitado"
        );

        mostrarRadioNoDisplay(
            indiceRadioAtual
        );

        return;
    }

    indiceRadioAtual = indiceRadio;
    indiceRadioEmSelecao = indiceRadio;
    idRadioAtual = radio->id;

    mostrarMensagem("Wi-Fi pronto · abrindo estação...");
}

void mostrarRadioNoDisplay(int indiceRadio) {
    const Radio* radio =
        obterRadio(indiceRadio);

    if (radio == nullptr) {
        return;
    }

    mostrarNomeRadio(
        radio->nome,
        indiceRadio,
        obterQuantidadeRadios(),
        radio->estrelas
    );
}

// =====================================================
// Apresentação do estado do áudio no display
// =====================================================

void atualizarDisplayEstadoAudio(
    bool forcarAtualizacao
) {
    static EstadoAudio ultimoEstadoApresentado =
        EstadoAudio::DESLIGADO;

    if (estadoEquipamento != EstadoEquipamento::RADIO_WEB) {
        return;
    }

    StatusAudio statusAudio =
        obterStatusAudio();

    if (
        !forcarAtualizacao &&
        statusAudio.estado == ultimoEstadoApresentado
    ) {
        return;
    }

    ultimoEstadoApresentado = statusAudio.estado;

    Serial.print("Estado do audio: ");
    Serial.println(
        obterTextoEstadoAudio(
            statusAudio.estado
        )
    );

    if (
        modoInterface != ModoInterface::PRINCIPAL ||
        barraVolumeVisivel
    ) {
        return;
    }

    switch (statusAudio.estado) {
        case EstadoAudio::CONECTANDO:
            mostrarMensagem("CONECTANDO À ESTAÇÃO...");
            break;

        case EstadoAudio::BUFFERIZANDO:
            mostrarMensagem("Bufferizando áudio...");
            break;

        case EstadoAudio::TOCANDO:
        case EstadoAudio::DEGRADADO:
            mostrarRadioNoDisplay(indiceRadioAtual);
            break;

        case EstadoAudio::RECONECTANDO:
            mostrarMensagem("RECONECTANDO À ESTAÇÃO...");
            break;

        case EstadoAudio::ERRO:
            mostrarMensagem("Falha ao abrir a estação");
            break;

        default:
            break;
    }
}

void atualizarApresentacaoRadioFm(
    bool forcarAtualizacao
) {
    static uint32_t ultimaRevisaoApresentada = 0;
    static EstadoRadioFm ultimoEstadoIndicador =
        EstadoRadioFm::INDISPONIVEL;

    if (
        estadoEquipamento != EstadoEquipamento::RADIO_FM ||
        modoInterface != ModoInterface::PRINCIPAL
    ) {
        return;
    }

    StatusRadioFm status = obterStatusRadioFm();
    bool estadoIndicadorMudou =
        status.estado != ultimoEstadoIndicador;

    if (forcarAtualizacao || estadoIndicadorMudou) {
        ultimoEstadoIndicador = status.estado;

        switch (status.estado) {
            case EstadoRadioFm::ATIVO:
                configurarSaidaAudioFm(
                    volumeAtual <= VOLUME_MINIMO
                );
                mostrarIndicadorRadioFmAtivo();
                break;

            case EstadoRadioFm::BUSCANDO:
                configurarSaidaAudioFm(true);
                mostrarIndicadorRadioFmBuscando();
                break;

            case EstadoRadioFm::INDISPONIVEL:
            case EstadoRadioFm::ERRO:
                configurarSaidaAudioFm(true);
                mostrarIndicadorRadioFmErro();
                break;

            case EstadoRadioFm::REPOUSO:
                configurarSaidaAudioStandby();
                apagarIndicadorLed();
                break;
        }
    }

    if (
        !forcarAtualizacao &&
        status.revisao == ultimaRevisaoApresentada
    ) {
        return;
    }

    ultimaRevisaoApresentada = status.revisao;

    if (barraVolumeVisivel && !forcarAtualizacao) {
        return;
    }

    String textoEstado;

    switch (status.estado) {
        case EstadoRadioFm::ATIVO:
            break;

        case EstadoRadioFm::BUSCANDO:
            textoEstado = "Buscando...";
            break;

        case EstadoRadioFm::INDISPONIVEL:
            textoEstado = "TEF indisponivel";
            break;

        case EstadoRadioFm::ERRO:
            textoEstado = status.ultimoErro[0] != '\0'
                ? status.ultimoErro
                : "Erro no radio";
            break;

        case EstadoRadioFm::REPOUSO:
            textoEstado = "Repouso";
            break;
    }

    DadosDisplayRadioFm dados;
    dados.frequencia10kHz = status.frequencia10kHz;
    dados.nomeEstacao = status.nomeEstacao;
    dados.radioTexto = status.radioTexto;
    dados.estado = textoEstado.c_str();
    dados.nomeEstacaoValido = status.nomeEstacaoValido;
    dados.radioTextoValido = status.radioTextoValido;
    dados.buscando = status.estado == EstadoRadioFm::BUSCANDO;
    dados.buscaConcluida =
        status.estado == EstadoRadioFm::ATIVO &&
        status.sequenciaEventoEncoder != 0;
    dados.qualidadeValida = status.qualidadeValida;
    dados.nivelDecimosDbuv = status.nivelDecimosDbuv;
    dados.larguraBandaValida = status.larguraBandaValida;
    dados.larguraBandaDecimosKHz = status.larguraBandaDecimosKHz;
    dados.pilotoEstereo = status.pilotoEstereo;
    dados.pilotoEstereoValido = status.pilotoEstereoValido;
    dados.detalhesTecnicos = false;
    dados.sequenciaEventoEncoder = status.sequenciaEventoEncoder;
    dados.momentoEventoEncoderUs = status.momentoEventoEncoderUs;
    mostrarRadioFm(dados);
}
