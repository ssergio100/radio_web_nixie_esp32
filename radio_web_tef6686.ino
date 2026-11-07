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
    DESLIGADO,
    RADIO_WEB,
    RADIO_FM,
    RELOGIO
};

enum class ModoInterface {
    REPOUSO,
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
    CONFIGURACOES_RELOGIO,
    AJUSTE_HORA,
    CONFIGURACOES_TELA,
    CONFIGURAR_REPOUSO_TFT,
    CONFIGURAR_TEMA_TFT,
    CONFIGURACOES_SOM,
    CONFIGURAR_ATENUACAO_SOM,
    AJUSTES_RADIO_FM,
    LARGURA_RADIO_FM,
    AVANCADO_RADIO_FM,
    MENU_CONTEXTUAL_RELOGIO,
    AJUSTE_BRILHO_NIXIE,
    STATUS_SISTEMA,
    MENU_CONTEXTUAL_FM,
    FM_LISTA_GRUPO,
    FM_EDITOR_AJUSTE,
    FM_SELECAO_LARGURA,
    MENU_CONTEXTUAL_WEB,
    INFORMACOES_REDE_WEB
};

// Origem para onde os utilitários abertos a partir do menu contextual
// retornam. O padrão continua sendo o menu principal.
enum class RetornoUtilitario : uint8_t {
    MENU_PRINCIPAL,
    CONTEXTO_RELOGIO,
    CONFIGURACOES
};

enum class GrupoAjustesFm : uint8_t {
    SINTONIA,
    AUDIO_RECEPCAO,
    RDS_DADOS,
    AVANCADO
};

enum class ItemAjusteFm : uint8_t {
    MODO_SINTONIA,
    PASSO_SINTONIA,
    ESTEREO,
    SOFTMUTE,
    HIGHCUT,
    DEENFASE,
    NOISE_BLANKER,
    RDS,
    RF_AGC,
    MULTIPATH,
    CHANNEL_EQUALIZER,
    STEREO_BLEND,
    STEREO_HIGH_BLEND,
    LEVEL_OFFSET,
    BANDWIDTH_OPTIONS
};

enum class ItemMenuPrincipal : uint8_t {
    RELOGIO,
    RADIO_FM,
    RADIO_WEB,
    ALARMES,
    CHIMES,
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
ModoInterface modoInterface = ModoInterface::REPOUSO;
EstadoEquipamento estadoEquipamento =
    EstadoEquipamento::RELOGIO;
ItemMenuPrincipal itemMenuPrincipalEmSelecao =
    ItemMenuPrincipal::RELOGIO;
RetornoUtilitario retornoUtilitario =
    RetornoUtilitario::MENU_PRINCIPAL;
uint8_t indiceItemContextoRelogio = 0;
uint8_t brilhoNixieEmAjuste = 0;
uint8_t brilhoNixieAntesDoAjuste = 0;
uint8_t indiceItemContextoFm = 0;
GrupoAjustesFm grupoAjustesFmAtual = GrupoAjustesFm::SINTONIA;
uint8_t indiceItemGrupoFm = 0;
ItemAjusteFm itemAjusteFmEmEdicao = ItemAjusteFm::MODO_SINTONIA;
AjustesRecepcaoRadioFm ajustesFmEmEdicao;
int32_t valorAjusteFmAnterior = 0;
bool erroPersistenciaFm = false;
uint8_t indiceItemContextoWeb = 0;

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
uint8_t horaEmAjuste = 0;
uint8_t minutoEmAjuste = 0;
uint8_t campoHoraEmAjuste = 0;
uint16_t repousoTftEmAjuste = 0;
TemaUiTft temaTftEmAjuste = TemaUiTft::LARANJA;
TemaUiTft temaTftAntesDaPrevia = TemaUiTft::LARANJA;
uint8_t atenuacaoSomEmAjusteDb = 0;
uint8_t indiceAjusteRadioFm = 0;
uint8_t indiceLarguraRadioFm = 0;
uint8_t indiceAvancadoRadioFm = 0;
unsigned long momentoUltimaAtividadeTftMs = 0;
bool tftEmRepouso = false;
bool sistemaDesligado = false;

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
void apresentarStatusSistema();
void processarControlesStatusSistema(const LeituraControles& leitura);
void apresentarAjusteBrilhoNixie();
void processarControlesAjusteBrilhoNixie(const LeituraControles& leitura);
void retornarDoAjusteHora();
void entrarMenuContextoFm(uint8_t indiceInicial = 0);
void apresentarMenuContextoFm();
void processarControlesMenuContextoFm(const LeituraControles& leitura);
void entrarGrupoAjustesFm(GrupoAjustesFm grupo);
void apresentarListaGrupoFm();
void processarControlesListaGrupoFm(const LeituraControles& leitura);
void iniciarEditorAjusteFm(ItemAjusteFm item);
void apresentarEditorAjusteFm();
void processarControlesEditorAjusteFm(const LeituraControles& leitura);
void entrarSelecaoLarguraFm();
void apresentarSelecaoLarguraFm();
void processarControlesSelecaoLarguraFm(const LeituraControles& leitura);
void entrarMenuContextoWeb(uint8_t indiceInicial = 0);
void apresentarMenuContextoWeb();
void processarControlesMenuContextoWeb(const LeituraControles& leitura);
void apresentarInformacoesRedeWeb();
void processarControlesInformacoesRedeWeb(const LeituraControles& leitura);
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
void processarControlesAjustesRadioFm(const LeituraControles& leitura);
void apresentarAjustesRadioFm();
void processarRepousoTft();
void acordarTftDoRepouso();
void processarSistemaDesligado(const LeituraControles& leitura);
void colocarFontesSistemaEmStandby();
void alternarDesligamentoSistema();
void desligarSistemaMantendoRelogioNixie();
void religarSistemaNoRelogio();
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
    configurarAtenuacaoRadioFm(configuracoesUsuario.atenuacaoFmDb);
    configurarAjustesRadioFm(configuracoesUsuario.radioFm);
    configurarAtenuacaoRadioWeb(
        configuracoesUsuario.atenuacaoRadioWebDb
    );
    configurarAtenuacaoDfPlayer(
        configuracoesUsuario.atenuacaoDfPlayerDb
    );
    configurarTemaInterfaceTft(configuracoesUsuario.temaTft);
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
    configurarSincronizacaoAutomaticaRelogio(
        configuracoesUsuario.sincronizacaoAutomatica
    );
    configurarProtecaoCatodosNixie(
        configuracoesUsuario.intervaloProtecaoNixieMin,
        configuracoesUsuario.duracaoProtecaoNixieMs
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
        // Primeiro uso: a splash dá lugar às instruções do portal. Antes de
        // ligar o Wi-Fi, GPA7/GPA6 são novamente confirmados em HIGH para que
        // os dois NS8002 permaneçam em repouso durante toda a configuração.
        configurarSaidaAudioStandby();
        finalizarSplashDisplay();
        conectarWifi();
        configurarSaidaAudioStandby();
    }

    entrarEstadoRelogio();
    if (wifiPossuiCredenciais) {
        finalizarSplashDisplay();
    }
}

// =====================================================
// Loop
// =====================================================

void loop() {
    LeituraControles leituraControles =
        lerControles();

    if (
        leituraControles.pressaoLongaVolumeDetectada &&
        tftEmRepouso &&
        !sistemaDesligado
    ) {
        // O repouso automático apaga somente o TFT. Nesse estado, a pressão
        // longa deve acordar a interface, não transformar o repouso em
        // desligamento lógico e obrigar o usuário a pressionar novamente.
        acordarTftDoRepouso();
        return;
    }

    if (leituraControles.pressaoLongaVolumeDetectada) {
        alternarDesligamentoSistema();
        return;
    }

    if (sistemaDesligado) {
        processarSistemaDesligado(leituraControles);
        return;
    }

    const bool houveAtividadeInterface =
        leituraControles.deslocamentoEncoderVolume != 0 ||
        leituraControles.deslocamentoEncoderNavegacao != 0 ||
        leituraControles.cliqueVolumeDetectado ||
        leituraControles.cliqueNavegacaoDetectado;
    const bool somenteGiroEncoderANoRepouso =
        tftEmRepouso &&
        leituraControles.deslocamentoEncoderVolume != 0 &&
        leituraControles.deslocamentoEncoderNavegacao == 0 &&
        !leituraControles.cliqueVolumeDetectado &&
        !leituraControles.cliqueNavegacaoDetectado;
    if (houveAtividadeInterface) {
        momentoUltimaAtividadeTftMs = millis();
        if (tftEmRepouso && !somenteGiroEncoderANoRepouso) {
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
        if (leituraControles.cliqueNavegacaoDetectado) {
            cancelarCadeiaSonecaAlarme();
            finalizarExecucaoAlarme(true, true);
        } else if (leituraControles.cliqueVolumeDetectado) {
            agendarSonecaAlarme();
        } else {
            if (leituraControles.deslocamentoEncoderVolume != 0) {
                processarAjusteVolume(
                    leituraControles.deslocamentoEncoderVolume
                );
            }
            // O giro do encoder B é deliberadamente ignorado enquanto o
            // alarme toca. Apenas o giro de A regula o volume.
            processarExecucaoAlarme();
        }

        if (alarmeAtualUsaRadioWeb()) {
            supervisionarWifi();
        } else if (alarmeAtualUsaRadioFm()) {
            processarRadioFm();
        }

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
    if (
        estadoEquipamento == EstadoEquipamento::DESLIGADO ||
        estadoEquipamento == EstadoEquipamento::RELOGIO
    ) {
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

    modoInterface = ModoInterface::REPOUSO;
    barraVolumeVisivel = false;
    if (tftEmRepouso) {
        tftEmRepouso = false;
        configurarTftLigado(true);
    }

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

    modoInterface = ModoInterface::REPOUSO;
    barraVolumeVisivel = false;

    if (voltarAoRelogio) {
        sistemaDesligado = false;
        estadoEquipamento = EstadoEquipamento::RELOGIO;
        tftEmRepouso = false;
        momentoUltimaAtividadeTftMs = millis();
        configurarTftLigado(true);
        entrarEstadoRelogio();
        return;
    }

    estadoEquipamento = estadoAntesDoAlarme;

    switch (estadoAntesDoAlarme) {
        case EstadoEquipamento::DESLIGADO:
            colocarFontesSistemaEmStandby();
            estadoEquipamento = EstadoEquipamento::DESLIGADO;
            apagarIndicadorLed();
            break;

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
    if (
        tftEmRepouso &&
        leitura.deslocamentoEncoderVolume != 0
    ) {
        ajustarBrilhoNixie(
            leitura.deslocamentoEncoderVolume
        );
        return;
    }

    if (modoInterface == ModoInterface::MENU_CONTEXTUAL_RELOGIO) {
        processarControlesMenuContextoRelogio(leitura);
        return;
    }

    if (modoInterface == ModoInterface::MENU_CONTEXTUAL_FM) {
        processarControlesMenuContextoFm(leitura);
        return;
    }

    if (modoInterface == ModoInterface::FM_LISTA_GRUPO) {
        processarControlesListaGrupoFm(leitura);
        return;
    }

    if (modoInterface == ModoInterface::FM_EDITOR_AJUSTE) {
        processarControlesEditorAjusteFm(leitura);
        return;
    }

    if (modoInterface == ModoInterface::FM_SELECAO_LARGURA) {
        processarControlesSelecaoLarguraFm(leitura);
        return;
    }

    if (modoInterface == ModoInterface::MENU_CONTEXTUAL_WEB) {
        processarControlesMenuContextoWeb(leitura);
        return;
    }

    if (modoInterface == ModoInterface::INFORMACOES_REDE_WEB) {
        processarControlesInformacoesRedeWeb(leitura);
        return;
    }

    if (modoInterface == ModoInterface::STATUS_SISTEMA) {
        processarControlesStatusSistema(leitura);
        return;
    }

    if (modoInterface == ModoInterface::AJUSTE_BRILHO_NIXIE) {
        processarControlesAjusteBrilhoNixie(leitura);
        return;
    }

    if (
        modoInterface == ModoInterface::AJUSTES_RADIO_FM ||
        modoInterface == ModoInterface::LARGURA_RADIO_FM ||
        modoInterface == ModoInterface::AVANCADO_RADIO_FM
    ) {
        processarControlesAjustesRadioFm(leitura);
        return;
    }

    if (
        modoInterface == ModoInterface::LISTA_CHIME ||
        modoInterface == ModoInterface::CONFIGURAR_CHIME
    ) {
        processarControlesChime(leitura);
        return;
    }

    if (
        modoInterface == ModoInterface::LISTA_CONFIGURACOES ||
        modoInterface == ModoInterface::CONFIGURACOES_RELOGIO ||
        modoInterface == ModoInterface::AJUSTE_HORA ||
        modoInterface == ModoInterface::CONFIGURACOES_TELA ||
        modoInterface == ModoInterface::CONFIGURAR_REPOUSO_TFT ||
        modoInterface == ModoInterface::CONFIGURAR_TEMA_TFT ||
        modoInterface == ModoInterface::CONFIGURACOES_SOM ||
        modoInterface == ModoInterface::CONFIGURAR_ATENUACAO_SOM
    ) {
        processarControlesConfiguracoes(leitura);
        return;
    }

    if (
        modoInterface == ModoInterface::LISTA_ALARMES ||
        modoInterface == ModoInterface::EDITOR_ALARME ||
        modoInterface == ModoInterface::EDITOR_CAMPO_ALARME ||
        modoInterface == ModoInterface::DIAS_ALARME ||
        modoInterface == ModoInterface::DATA_ALARME ||
        modoInterface == ModoInterface::NOME_ALARME ||
        modoInterface == ModoInterface::CONFIRMAR_SAIDA_ALARME ||
        modoInterface == ModoInterface::AVISO_ALARME_SALVO ||
        modoInterface == ModoInterface::CONFIRMAR_EXCLUSAO_ALARME
    ) {
        processarControlesAlarmes(leitura);
        return;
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
            cancelarSelecaoRadio();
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
        }
        return;
    }

    if (estadoEquipamento == EstadoEquipamento::RADIO_FM) {
        if (leitura.cliqueNavegacaoDetectado) {
            retornoUtilitario = RetornoUtilitario::MENU_PRINCIPAL;
            entrarMenuContextoFm();
            return;
        }

        if (leitura.deslocamentoEncoderNavegacao != 0) {
            if (ativacaoRadioFmPendente) {
                navegacaoFmDurantePowerDown +=
                    leitura.deslocamentoEncoderNavegacao;
                momentoNavegacaoFmDurantePowerDownUs =
                    leitura.momentoEncoderNavegacaoUs;
                sequenciaNavegacaoFmDurantePowerDown =
                    leitura.sequenciaEncoderNavegacao;
            } else {
                if (configuracoesUsuario.radioFm.sintoniaPorScanner) {
                    navegarRadioFm(
                        leitura.deslocamentoEncoderNavegacao,
                        leitura.momentoEncoderNavegacaoUs,
                        leitura.sequenciaEncoderNavegacao
                    );
                } else {
                    sintonizarPassosRadioFm(
                        leitura.deslocamentoEncoderNavegacao,
                        configuracoesUsuario.radioFm.passoSintonia10kHz,
                        leitura.momentoEncoderNavegacaoUs,
                        leitura.sequenciaEncoderNavegacao
                    );
                }
                atualizarApresentacaoRadioFm(true);
            }
        }

        return;
    }

    if (leitura.cliqueNavegacaoDetectado) {
        if (modoInterface == ModoInterface::REPOUSO) {
            entrarModoSelecaoRadio();
        } else {
            confirmarSelecaoRadio();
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

constexpr uint8_t LINHA_FIXA_SELECAO_LISTA = 1;

uint8_t quantidadeLinhasListaFixa(size_t total) {
    if (total == 0) {
        return 0;
    }
    if (total == 1) {
        // A primeira linha permanece vazia para conservar o foco visual na
        // segunda linha mesmo em listas com um único item.
        return 2;
    }
    return static_cast<uint8_t>(
        total < MAXIMO_ITENS_ALARMES_VISIVEIS
            ? total
            : MAXIMO_ITENS_ALARMES_VISIVEIS
    );
}

bool obterIndiceLinhaListaFixa(
    size_t selecionado,
    size_t total,
    uint8_t linha,
    size_t& indice
) {
    if (total == 0) {
        return false;
    }
    if (total == 1) {
        if (linha != LINHA_FIXA_SELECAO_LISTA) {
            return false;
        }
        indice = 0;
        return true;
    }

    long calculado = (
        static_cast<long>(selecionado) +
        static_cast<long>(linha) -
        static_cast<long>(LINHA_FIXA_SELECAO_LISTA)
    ) % static_cast<long>(total);
    if (calculado < 0) {
        calculado += static_cast<long>(total);
    }
    indice = static_cast<size_t>(calculado);
    return true;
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
            return "Radio FM";
        case ItemMenuPrincipal::RADIO_WEB:
            return "Radio Web";
        case ItemMenuPrincipal::ALARMES:
            return "Alarmes";
        case ItemMenuPrincipal::CHIMES:
            return "Chime";
        case ItemMenuPrincipal::CONFIGURACOES:
            return "Configurações";
    }

    return "Funcao";
}

ItemMenuPrincipal obterItemMenuDoEstadoAtual() {
    switch (estadoEquipamento) {
        case EstadoEquipamento::DESLIGADO:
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
    ItemMenuPrincipal::ALARMES,
    ItemMenuPrincipal::CHIMES,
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
    snprintf(
        dados.titulo,
        sizeof(dados.titulo),
        "MENU %u/%u",
        static_cast<unsigned>(selecionado + 1),
        static_cast<unsigned>(QUANTIDADE_MENU_PRINCIPAL)
    );

    dados.quantidadeItens = quantidadeLinhasListaFixa(
        QUANTIDADE_MENU_PRINCIPAL
    );
    dados.itemSelecionado = LINHA_FIXA_SELECAO_LISTA;

    const ItemMenuPrincipal itemAtual =
        obterItemMenuDoEstadoAtual();
    for (uint8_t linha = 0; linha < dados.quantidadeItens; ++linha) {
        size_t indice = 0;
        if (!obterIndiceLinhaListaFixa(
                selecionado,
                QUANTIDADE_MENU_PRINCIPAL,
                linha,
                indice
            )) {
            continue;
        }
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
                "FONTE ATUAL",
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
    long novoIndice =
        (indiceAtual + deslocamento) % QUANTIDADE_MENU_PRINCIPAL;
    if (novoIndice < 0) {
        novoIndice += QUANTIDADE_MENU_PRINCIPAL;
    }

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
    modoInterface = ModoInterface::REPOUSO;
    retornoUtilitario = RetornoUtilitario::MENU_PRINCIPAL;
    barraVolumeVisivel = false;

    if (itemMenuPrincipalEmSelecao == ItemMenuPrincipal::ALARMES) {
        entrarListaAlarmes();
        return;
    }
    if (itemMenuPrincipalEmSelecao == ItemMenuPrincipal::CHIMES) {
        entrarConfiguracaoChime();
        return;
    }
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
            case EstadoEquipamento::DESLIGADO:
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
        case ItemMenuPrincipal::ALARMES:
        case ItemMenuPrincipal::CHIMES:
        case ItemMenuPrincipal::CONFIGURACOES:
            break;
    }
}

void cancelarSelecaoFonte() {
    modoInterface = ModoInterface::REPOUSO;
    itemMenuPrincipalEmSelecao = obterItemMenuDoEstadoAtual();
    barraVolumeVisivel = false;

    switch (estadoEquipamento) {
        case EstadoEquipamento::DESLIGADO:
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
// Menu contextual do relógio
// =====================================================

namespace {

constexpr uint8_t QUANTIDADE_CONTEXTO_RELOGIO = 5;

enum class ItemContextoRelogio : uint8_t {
    AJUSTAR_HORA,
    ALARMES,
    CHIME,
    BRILHO_NIXIE,
    STATUS_SISTEMA
};

constexpr ItemContextoRelogio ORDEM_CONTEXTO_RELOGIO[] = {
    ItemContextoRelogio::AJUSTAR_HORA,
    ItemContextoRelogio::ALARMES,
    ItemContextoRelogio::CHIME,
    ItemContextoRelogio::BRILHO_NIXIE,
    ItemContextoRelogio::STATUS_SISTEMA
};

void preencherItemContextoRelogio(
    ItemListaAlarmesDisplay& item,
    const char* titulo,
    const char* subtitulo,
    const char* valor
) {
    strlcpy(item.titulo, titulo, sizeof(item.titulo));
    strlcpy(item.subtitulo, subtitulo, sizeof(item.subtitulo));
    strlcpy(item.valor, valor, sizeof(item.valor));
}

}

void apresentarMenuContextoRelogio() {
    DadosDisplayConfiguracoes dados;
    dados.vista = VistaConfiguracoes::LISTA;
    snprintf(
        dados.titulo,
        sizeof(dados.titulo),
        "RELÓGIO %u/%u",
        static_cast<unsigned>(indiceItemContextoRelogio + 1),
        static_cast<unsigned>(QUANTIDADE_CONTEXTO_RELOGIO)
    );
    strlcpy(
        dados.indicadorTopoDireito,
        "A: ENTRA · B: VOLTA",
        sizeof(dados.indicadorTopoDireito)
    );

    dados.quantidadeItens = quantidadeLinhasListaFixa(
        QUANTIDADE_CONTEXTO_RELOGIO
    );
    dados.itemSelecionado = LINHA_FIXA_SELECAO_LISTA;

    for (uint8_t linha = 0; linha < dados.quantidadeItens; ++linha) {
        size_t indice = 0;
        if (!obterIndiceLinhaListaFixa(
                indiceItemContextoRelogio,
                QUANTIDADE_CONTEXTO_RELOGIO,
                linha,
                indice
            )) {
            continue;
        }
        const ItemContextoRelogio item =
            ORDEM_CONTEXTO_RELOGIO[indice];
        switch (item) {
            case ItemContextoRelogio::AJUSTAR_HORA:
                preencherItemContextoRelogio(
                    dados.itens[linha],
                    "AJUSTAR HORA",
                    "Hora manual sem alterar a data",
                    "ENTRAR"
                );
                break;
            case ItemContextoRelogio::ALARMES:
                preencherItemContextoRelogio(
                    dados.itens[linha],
                    "ALARMES",
                    "Lista, criação e edição",
                    "ENTRAR"
                );
                break;
            case ItemContextoRelogio::CHIME:
                preencherItemContextoRelogio(
                    dados.itens[linha],
                    "CHIME",
                    "Toques automáticos",
                    "ENTRAR"
                );
                break;
            case ItemContextoRelogio::BRILHO_NIXIE: {
                char valor[8];
                snprintf(
                    valor,
                    sizeof(valor),
                    "%u/15",
                    static_cast<unsigned>(obterBrilhoNixie())
                );
                preencherItemContextoRelogio(
                    dados.itens[linha],
                    "BRILHO NIXIES",
                    "Nível volátil; 0 apaga as válvulas",
                    valor
                );
                break;
            }
            case ItemContextoRelogio::STATUS_SISTEMA:
                preencherItemContextoRelogio(
                    dados.itens[linha],
                    "STATUS DO SISTEMA",
                    "RTC, NTP, Wi-Fi e memória",
                    "ENTRAR"
                );
                break;
        }
    }

    mostrarConfiguracoes(dados);
}

void entrarMenuContextoRelogio(uint8_t indiceInicial) {
    retornoUtilitario = RetornoUtilitario::MENU_PRINCIPAL;
    modoInterface = ModoInterface::MENU_CONTEXTUAL_RELOGIO;
    indiceItemContextoRelogio = min(
        indiceInicial,
        static_cast<uint8_t>(QUANTIDADE_CONTEXTO_RELOGIO - 1)
    );
    momentoUltimaAtividadeSelecaoMs = millis();
    barraVolumeVisivel = false;
    apresentarMenuContextoRelogio();
}

void processarControlesMenuContextoRelogio(
    const LeituraControles& leitura
) {
    const bool evento =
        leitura.deslocamentoEncoderNavegacao != 0 ||
        leitura.deslocamentoEncoderVolume != 0 ||
        leitura.cliqueNavegacaoDetectado ||
        leitura.cliqueVolumeDetectado;
    if (evento) {
        momentoUltimaAtividadeSelecaoMs = millis();
    }

    if (leitura.cliqueNavegacaoDetectado) {
        modoInterface = ModoInterface::REPOUSO;
        mostrarTelaRelogio();
        Serial.println("Menu contextual do relogio fechado.");
        return;
    }

    if (leitura.deslocamentoEncoderNavegacao != 0) {
        return;
    }

    if (leitura.deslocamentoEncoderVolume != 0) {
        long novo =
            (static_cast<long>(indiceItemContextoRelogio) +
                leitura.deslocamentoEncoderVolume) %
            static_cast<long>(QUANTIDADE_CONTEXTO_RELOGIO);
        if (novo < 0) {
            novo += QUANTIDADE_CONTEXTO_RELOGIO;
        }
        indiceItemContextoRelogio = static_cast<uint8_t>(novo);
        apresentarMenuContextoRelogio();
    }

    if (!leitura.cliqueVolumeDetectado) {
        return;
    }

    switch (ORDEM_CONTEXTO_RELOGIO[indiceItemContextoRelogio]) {
        case ItemContextoRelogio::AJUSTAR_HORA: {
            struct tm dataHora = {};
            if (obterDataHoraLocal(dataHora)) {
                horaEmAjuste = dataHora.tm_hour;
                minutoEmAjuste = dataHora.tm_min;
            }
            campoHoraEmAjuste = 0;
            retornoUtilitario = RetornoUtilitario::CONTEXTO_RELOGIO;
            modoInterface = ModoInterface::AJUSTE_HORA;
            apresentarConfiguracoes();
            break;
        }
        case ItemContextoRelogio::ALARMES:
            retornoUtilitario = RetornoUtilitario::CONTEXTO_RELOGIO;
            entrarListaAlarmes();
            break;
        case ItemContextoRelogio::CHIME:
            retornoUtilitario = RetornoUtilitario::CONTEXTO_RELOGIO;
            entrarConfiguracaoChime();
            break;
        case ItemContextoRelogio::BRILHO_NIXIE:
            brilhoNixieEmAjuste = obterBrilhoNixie();
            brilhoNixieAntesDoAjuste = brilhoNixieEmAjuste;
            modoInterface = ModoInterface::AJUSTE_BRILHO_NIXIE;
            apresentarAjusteBrilhoNixie();
            break;
        case ItemContextoRelogio::STATUS_SISTEMA:
            modoInterface = ModoInterface::STATUS_SISTEMA;
            apresentarStatusSistema();
            break;
    }
}

void cancelarMenuContextoPorInatividade() {
    if (
        modoInterface != ModoInterface::MENU_CONTEXTUAL_RELOGIO &&
        modoInterface != ModoInterface::MENU_CONTEXTUAL_FM &&
        modoInterface != ModoInterface::MENU_CONTEXTUAL_WEB
    ) {
        return;
    }
    if (
        millis() - momentoUltimaAtividadeSelecaoMs <
            TEMPO_INATIVIDADE_MENU_CONTEXTUAL_MS
    ) {
        return;
    }

    if (modoInterface == ModoInterface::MENU_CONTEXTUAL_WEB) {
        modoInterface = ModoInterface::LISTA_CONFIGURACOES;
        indiceConfiguracaoSelecionada = 4;
        apresentarConfiguracoes();
        Serial.println("Contexto Web fechado por inatividade.");
        return;
    }

    if (
        modoInterface == ModoInterface::MENU_CONTEXTUAL_FM &&
        retornoUtilitario == RetornoUtilitario::CONFIGURACOES
    ) {
        retornoUtilitario = RetornoUtilitario::MENU_PRINCIPAL;
        modoInterface = ModoInterface::LISTA_CONFIGURACOES;
        indiceConfiguracaoSelecionada = 3;
        apresentarConfiguracoes();
        Serial.println("Contexto FM fechado por inatividade.");
        return;
    }

    const bool eraRelogio =
        modoInterface == ModoInterface::MENU_CONTEXTUAL_RELOGIO;
    modoInterface = ModoInterface::REPOUSO;
    if (eraRelogio) {
        mostrarTelaRelogio();
    } else {
        atualizarApresentacaoRadioFm(true);
    }
    Serial.println("Menu contextual fechado por inatividade.");
}

void apresentarAjusteBrilhoNixie() {
    DadosDisplayConfiguracoes dados;
    dados.vista = VistaConfiguracoes::VALOR;
    strlcpy(dados.titulo, "BRILHO NIXIES", sizeof(dados.titulo));
    strlcpy(dados.rotulo, "NÍVEL", sizeof(dados.rotulo));
    snprintf(
        dados.valor,
        sizeof(dados.valor),
        "%u / %u",
        static_cast<unsigned>(brilhoNixieEmAjuste),
        static_cast<unsigned>(15)
    );
    strlcpy(
        dados.ajuda,
        "B gira: prévia · A confirma · B clique: cancela",
        sizeof(dados.ajuda)
    );
    mostrarConfiguracoes(dados);
}

void processarControlesAjusteBrilhoNixie(
    const LeituraControles& leitura
) {
    if (leitura.cliqueNavegacaoDetectado) {
        definirBrilhoNixie(brilhoNixieAntesDoAjuste);
        entrarMenuContextoRelogio(3);
        return;
    }

    if (leitura.cliqueVolumeDetectado) {
        definirBrilhoNixie(brilhoNixieEmAjuste);
        entrarMenuContextoRelogio(3);
        return;
    }

    if (leitura.deslocamentoEncoderNavegacao == 0) {
        return;
    }

    long novo =
        (static_cast<long>(brilhoNixieEmAjuste) +
            leitura.deslocamentoEncoderNavegacao) %
        16L;
    if (novo < 0) {
        novo += 16L;
    }
    brilhoNixieEmAjuste = static_cast<uint8_t>(novo);
    definirBrilhoNixie(brilhoNixieEmAjuste);
    apresentarAjusteBrilhoNixie();
}

void apresentarStatusSistema() {
    DadosDisplayConfiguracoes dados;
    dados.vista = VistaConfiguracoes::LISTA;
    strlcpy(dados.titulo, "STATUS", sizeof(dados.titulo));
    strlcpy(
        dados.indicadorTopoDireito,
        "B: VOLTA",
        sizeof(dados.indicadorTopoDireito)
    );
    dados.quantidadeItens = 4;

    preencherItemContextoRelogio(
        dados.itens[0],
        "RTC DS3231",
        "Relógio de tempo real",
        relogioRtcDisponivel()
            ? (relogioRtcRespondendo() ? "OK" : "SEM RESPOSTA")
            : "AUSENTE"
    );
    preencherItemContextoRelogio(
        dados.itens[1],
        "NTP",
        "Wi-Fi pode estar desligado agora",
        ultimaSincronizacaoNtpValida()
            ? "SINCRONIZADO"
            : "NÃO SINCRONIZADO"
    );
    preencherItemContextoRelogio(
        dados.itens[2],
        "WI-FI",
        "Estado atual do rádio",
        wifiConectado()
            ? "CONECTADO"
            : (wifiLigado() ? "SEM CONEXÃO" : "DESLIGADO")
    );

    char memoria[20];
    snprintf(
        memoria,
        sizeof(memoria),
        "%u KB LIVRES",
        static_cast<unsigned>(ESP.getFreeHeap() / 1024U)
    );
    preencherItemContextoRelogio(
        dados.itens[3],
        "MEMÓRIA",
        "Heap livre neste momento",
        memoria
    );

    mostrarConfiguracoes(dados);
}

void processarControlesStatusSistema(
    const LeituraControles& leitura
) {
    if (!leitura.cliqueNavegacaoDetectado) {
        return;
    }

    if (retornoUtilitario == RetornoUtilitario::CONFIGURACOES) {
        retornoUtilitario = RetornoUtilitario::MENU_PRINCIPAL;
        modoInterface = ModoInterface::LISTA_CONFIGURACOES;
        indiceConfiguracaoSelecionada = 5;
        apresentarConfiguracoes();
        return;
    }

    entrarMenuContextoRelogio(4);
}

void retornarDoAjusteHora() {
    if (retornoUtilitario == RetornoUtilitario::CONTEXTO_RELOGIO) {
        retornoUtilitario = RetornoUtilitario::MENU_PRINCIPAL;
        entrarMenuContextoRelogio(0);
        return;
    }

    modoInterface = ModoInterface::CONFIGURACOES_RELOGIO;
    indiceConfiguracaoSelecionada = 0;
    apresentarConfiguracoes();
}

// =====================================================
// Configurações locais — relógio e TFT
// =====================================================

namespace {

constexpr uint16_t OPCOES_REPOUSO_TFT[] = {
    1, 2, 5, 10, 15, 30, 0
};
constexpr long QUANTIDADE_TEMAS_TFT =
    static_cast<long>(TemaUiTft::APENAS_LARANJA) + 1;
void salvarPreferenciasInterface();
void preencherItemConfiguracao(
    ItemListaAlarmesDisplay& item,
    const char* titulo,
    const char* subtitulo,
    const char* valor
);

void formatarTempoNixie(
    uint32_t microssegundos,
    char* destino,
    size_t tamanho
) {
    if (microssegundos == 1000000) {
        strlcpy(destino, "1 s", tamanho);
    } else if (
        microssegundos >= 1000 &&
        microssegundos % 1000 == 0
    ) {
        snprintf(
            destino,
            tamanho,
            "%lu ms",
            static_cast<unsigned long>(microssegundos / 1000)
        );
    } else {
        snprintf(
            destino,
            tamanho,
            "%lu µs",
            static_cast<unsigned long>(microssegundos)
        );
    }
}

bool aplicarAjusteRadioFmEPersistir(
    AjusteRadioFm ajuste,
    int32_t valor
) {
    if (!aplicarAjusteRadioFm(ajuste, valor)) {
        Serial.println("Ajuste FM não aplicado; preferência preservada.");
        return false;
    }
    salvarPreferenciasInterface();
    return true;
}

void formatarRepousoTft(
    uint16_t minutos,
    char* destino,
    size_t tamanho
) {
    if (minutos == 0) {
        strlcpy(destino, "DESLIGADO", tamanho);
    } else {
        snprintf(destino, tamanho, "%u MIN", minutos);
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

uint16_t deslocarOpcaoCircular(
    uint16_t valorAtual,
    long deslocamento,
    const uint16_t* opcoes,
    size_t quantidade,
    size_t indicePadrao
) {
    size_t indiceAtual = indicePadrao;
    for (size_t indice = 0; indice < quantidade; ++indice) {
        if (opcoes[indice] == valorAtual) {
            indiceAtual = indice;
            break;
        }
    }
    long novoIndice =
        (static_cast<long>(indiceAtual) + deslocamento) %
        static_cast<long>(quantidade);
    if (novoIndice < 0) {
        novoIndice += static_cast<long>(quantidade);
    }
    return opcoes[novoIndice];
}

void formatarIntervaloProtecaoNixie(
    uint16_t minutos,
    char* destino,
    size_t tamanho
) {
    if (minutos == 0) {
        strlcpy(destino, "DESLIGADA", tamanho);
    } else {
        snprintf(destino, tamanho, "%u MIN", minutos);
    }
}

void formatarDuracaoProtecaoNixie(
    uint16_t milissegundos,
    char* destino,
    size_t tamanho
) {
    snprintf(
        destino,
        tamanho,
        "%u s",
        static_cast<unsigned>(milissegundos / 1000U)
    );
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

void voltarAoMenuPrincipalPelasConfiguracoes() {
    modoInterface = ModoInterface::SELECAO_FONTE;
    itemMenuPrincipalEmSelecao = ItemMenuPrincipal::CONFIGURACOES;
    apresentarFonteEmSelecao();
}

void salvarPreferenciasInterface() {
    if (!salvarConfiguracoesUsuario(configuracoesUsuario)) {
        Serial.println("Falha ao salvar as configurações da interface.");
    }
}

}

void apresentarAjustesRadioFm() {
    DadosDisplayConfiguracoes dados;
    dados.vista = VistaConfiguracoes::LISTA;

    if (modoInterface == ModoInterface::LARGURA_RADIO_FM) {
        strlcpy(dados.titulo, "LARGURA FM", sizeof(dados.titulo));
        strlcpy(
            dados.indicadorTopoDireito,
            "A: ESCOLHE · B: VOLTA",
            sizeof(dados.indicadorTopoDireito)
        );
        size_t quantidadeLarguras = 0;
        const uint16_t* larguras = largurasBandaFm(quantidadeLarguras);
        const uint8_t total =
            static_cast<uint8_t>(quantidadeLarguras);
        dados.quantidadeItens = quantidadeLinhasListaFixa(total);
        dados.itemSelecionado = LINHA_FIXA_SELECAO_LISTA;
        for (uint8_t linha = 0; linha < dados.quantidadeItens; ++linha) {
            size_t indice = 0;
            if (!obterIndiceLinhaListaFixa(
                    indiceLarguraRadioFm,
                    total,
                    linha,
                    indice
                )) {
                continue;
            }
            char titulo[24];
            if (larguras[indice] == 0) {
                strlcpy(titulo, "AUTOMÁTICA", sizeof(titulo));
            } else {
                snprintf(
                    titulo,
                    sizeof(titulo),
                    "%u kHz",
                    larguras[indice]
                );
            }
            preencherItemConfiguracao(
                dados.itens[linha],
                titulo,
                "Filtro de canal do TEF6686",
                indice == indiceLarguraRadioFm ? "ATIVA" : ""
            );
        }
        mostrarConfiguracoes(dados);
        return;
    }

    if (modoInterface == ModoInterface::AVANCADO_RADIO_FM) {
        strlcpy(dados.titulo, "FM AVANÇADO", sizeof(dados.titulo));
        strlcpy(
            dados.indicadorTopoDireito,
            "A: ITEM · B: AJUSTA/VOLTA",
            sizeof(dados.indicadorTopoDireito)
        );
        dados.quantidadeItens = quantidadeLinhasListaFixa(
            QUANTIDADE_AJUSTES_AVANCADOS_RADIO_FM
        );
        dados.itemSelecionado = LINHA_FIXA_SELECAO_LISTA;
        for (uint8_t linha = 0; linha < dados.quantidadeItens; ++linha) {
            size_t indice = 0;
            if (!obterIndiceLinhaListaFixa(
                    indiceAvancadoRadioFm,
                    QUANTIDADE_AJUSTES_AVANCADOS_RADIO_FM,
                    linha,
                    indice
                )) {
                continue;
            }
            preencherAjusteAvancadoRadioFm(
                indice,
                configuracoesUsuario.radioFm,
                dados.itens[linha]
            );
        }
        mostrarConfiguracoes(dados);
        return;
    }

    strlcpy(dados.titulo, "AJUSTES FM", sizeof(dados.titulo));
    strlcpy(
        dados.indicadorTopoDireito,
        "A: ITEM · B: AJUSTA/VOLTA",
        sizeof(dados.indicadorTopoDireito)
    );
    dados.quantidadeItens = quantidadeLinhasListaFixa(
        QUANTIDADE_AJUSTES_RADIO_FM
    );
    dados.itemSelecionado = LINHA_FIXA_SELECAO_LISTA;
    for (uint8_t linha = 0; linha < dados.quantidadeItens; ++linha) {
        size_t indice = 0;
        if (!obterIndiceLinhaListaFixa(
                indiceAjusteRadioFm,
                QUANTIDADE_AJUSTES_RADIO_FM,
                linha,
                indice
            )) {
            continue;
        }
        preencherAjustePrincipalRadioFm(
            indice,
            configuracoesUsuario.radioFm,
            dados.itens[linha]
        );
    }
    mostrarConfiguracoes(dados);
}

void processarControlesAjustesRadioFm(
    const LeituraControles& leitura
) {
    if (leitura.cliqueNavegacaoDetectado) {
        if (modoInterface == ModoInterface::AJUSTES_RADIO_FM) {
            modoInterface = ModoInterface::REPOUSO;
            atualizarApresentacaoRadioFm(true);
        } else {
            modoInterface = ModoInterface::AJUSTES_RADIO_FM;
            apresentarAjustesRadioFm();
        }
        return;
    }

    if (leitura.deslocamentoEncoderVolume != 0) {
        uint8_t* selecionado = &indiceAjusteRadioFm;
        long quantidade = QUANTIDADE_AJUSTES_RADIO_FM;
        if (modoInterface == ModoInterface::LARGURA_RADIO_FM) {
            selecionado = &indiceLarguraRadioFm;
            size_t quantidadeLarguras = 0;
            largurasBandaFm(quantidadeLarguras);
            quantidade = static_cast<long>(quantidadeLarguras);
        } else if (modoInterface == ModoInterface::AVANCADO_RADIO_FM) {
            selecionado = &indiceAvancadoRadioFm;
            quantidade = QUANTIDADE_AJUSTES_AVANCADOS_RADIO_FM;
        }

        long novo = (
            static_cast<long>(*selecionado) +
            leitura.deslocamentoEncoderVolume
        ) % quantidade;
        if (novo < 0) {
            novo += quantidade;
        }

        if (modoInterface == ModoInterface::LARGURA_RADIO_FM) {
            const uint8_t anterior = *selecionado;
            const uint16_t larguraAnterior =
                configuracoesUsuario.radioFm.larguraBandaKHz;
            *selecionado = static_cast<uint8_t>(novo);
            configuracoesUsuario.radioFm.larguraBandaKHz =
                larguraFmPorIndice(*selecionado);
            if (!aplicarAjusteRadioFmEPersistir(
                    AjusteRadioFm::LARGURA_BANDA,
                    configuracoesUsuario.radioFm.larguraBandaKHz
                )) {
                *selecionado = anterior;
                configuracoesUsuario.radioFm.larguraBandaKHz =
                    larguraAnterior;
            }
        } else {
            *selecionado = static_cast<uint8_t>(novo);
        }
        apresentarAjustesRadioFm();
    }

    if (leitura.deslocamentoEncoderNavegacao != 0) {
        const long deslocamento = leitura.deslocamentoEncoderNavegacao;
        AjustesRecepcaoRadioFm anterior = configuracoesUsuario.radioFm;
        AjusteRadioFm ajuste = AjusteRadioFm::LARGURA_BANDA;
        int32_t valor = 0;
        bool aplicarDriver = true;

        if (modoInterface == ModoInterface::AJUSTES_RADIO_FM) {
            switch (indiceAjusteRadioFm) {
                case 0:
                    configuracoesUsuario.radioFm.sintoniaPorScanner =
                        alternarBooleanoPorDetentes(
                            configuracoesUsuario.radioFm
                                .sintoniaPorScanner,
                            deslocamento
                        );
                    aplicarDriver = false;
                    break;
                case 2:
                    ajuste = AjusteRadioFm::STEREO_AUTOMATICO;
                    configuracoesUsuario.radioFm.stereoAutomatico =
                        alternarBooleanoPorDetentes(
                            configuracoesUsuario.radioFm
                                .stereoAutomatico,
                            deslocamento
                        );
                    valor = configuracoesUsuario.radioFm.stereoAutomatico;
                    break;
                case 3:
                    ajuste = AjusteRadioFm::MULTIPATH;
                    configuracoesUsuario.radioFm.multipath =
                        alternarBooleanoPorDetentes(
                            configuracoesUsuario.radioFm.multipath,
                            deslocamento
                        );
                    valor = configuracoesUsuario.radioFm.multipath;
                    break;
                case 4:
                    ajuste = AjusteRadioFm::NOISE_BLANKER;
                    configuracoesUsuario.radioFm.noiseBlanker =
                        alternarBooleanoPorDetentes(
                            configuracoesUsuario.radioFm.noiseBlanker,
                            deslocamento
                        );
                    valor = configuracoesUsuario.radioFm.noiseBlanker;
                    break;
                case 5:
                    ajuste = AjusteRadioFm::SOFTMUTE;
                    configuracoesUsuario.radioFm.softmute =
                        alternarBooleanoPorDetentes(
                            configuracoesUsuario.radioFm.softmute,
                            deslocamento
                        );
                    valor = configuracoesUsuario.radioFm.softmute;
                    break;
                case 6:
                    ajuste = AjusteRadioFm::HIGHCUT;
                    configuracoesUsuario.radioFm.highcut =
                        alternarBooleanoPorDetentes(
                            configuracoesUsuario.radioFm.highcut,
                            deslocamento
                        );
                    valor = configuracoesUsuario.radioFm.highcut;
                    break;
                case 7:
                    {
                        const uint8_t passos[] = {5, 10, 20};
                        uint8_t indicePasso =
                            configuracoesUsuario.radioFm
                                    .passoSintonia10kHz == 5
                                ? 0
                                : configuracoesUsuario.radioFm
                                          .passoSintonia10kHz == 20
                                    ? 2
                                    : 1;
                        long novoPasso = (
                            static_cast<long>(indicePasso) +
                            deslocamento
                        ) % 3L;
                        if (novoPasso < 0) novoPasso += 3L;
                        configuracoesUsuario.radioFm.passoSintonia10kHz =
                            passos[novoPasso];
                    }
                    aplicarDriver = false;
                    break;
                case 8:
                    ajuste = AjusteRadioFm::RDS;
                    configuracoesUsuario.radioFm.rds =
                        alternarBooleanoPorDetentes(
                            configuracoesUsuario.radioFm.rds,
                            deslocamento
                        );
                    valor = configuracoesUsuario.radioFm.rds;
                    break;
                case 9:
                    ajuste = AjusteRadioFm::CHANNEL_EQUALIZER;
                    configuracoesUsuario.radioFm.channelEqualizer =
                        alternarBooleanoPorDetentes(
                            configuracoesUsuario.radioFm
                                .channelEqualizer,
                            deslocamento
                        );
                    valor = configuracoesUsuario.radioFm.channelEqualizer;
                    break;
                case 10:
                    ajuste = AjusteRadioFm::DEEMPHASIS;
                    configuracoesUsuario.radioFm.deemphasisUs =
                        deslocamento % 2 == 0
                            ? configuracoesUsuario.radioFm.deemphasisUs
                            : configuracoesUsuario.radioFm.deemphasisUs == 50
                                ? 75
                                : 50;
                    valor = configuracoesUsuario.radioFm.deemphasisUs;
                    break;
                default:
                    aplicarDriver = false;
                    break;
            }
        } else if (modoInterface == ModoInterface::AVANCADO_RADIO_FM) {
            switch (indiceAvancadoRadioFm) {
                case 0:
                    ajuste = AjusteRadioFm::RF_AGC;
                    configuracoesUsuario.radioFm.rfAgcDecimosDbuv =
                        static_cast<uint16_t>(constrain(
                            static_cast<long>(
                                configuracoesUsuario.radioFm
                                    .rfAgcDecimosDbuv
                            ) + deslocamento * 10L,
                            840L,
                            920L
                        ));
                    valor = configuracoesUsuario.radioFm.rfAgcDecimosDbuv;
                    break;
                case 1:
                    ajuste = AjusteRadioFm::STEREO_BLEND;
                    configuracoesUsuario.radioFm.stereoBlend =
                        alternarBooleanoPorDetentes(
                            configuracoesUsuario.radioFm.stereoBlend,
                            deslocamento
                        );
                    valor = configuracoesUsuario.radioFm.stereoBlend;
                    break;
                case 2:
                    ajuste = AjusteRadioFm::STEREO_HIGH_BLEND;
                    configuracoesUsuario.radioFm.stereoHighBlend =
                        alternarBooleanoPorDetentes(
                            configuracoesUsuario.radioFm
                                .stereoHighBlend,
                            deslocamento
                        );
                    valor = configuracoesUsuario.radioFm.stereoHighBlend;
                    break;
                case 3:
                    ajuste = AjusteRadioFm::LEVEL_OFFSET;
                    configuracoesUsuario.radioFm.levelOffsetDecimosDb =
                        static_cast<int16_t>(constrain(
                            static_cast<long>(
                                configuracoesUsuario.radioFm
                                    .levelOffsetDecimosDb
                            ) + deslocamento * 10L,
                            -480L,
                            150L
                        ));
                    valor = configuracoesUsuario.radioFm
                        .levelOffsetDecimosDb;
                    break;
                default: {
                    ajuste = AjusteRadioFm::BANDWIDTH_OPTIONS;
                    long modo = (
                        static_cast<long>(
                            configuracoesUsuario.radioFm.bandwidthOptions
                        ) - 1L + deslocamento
                    ) % 3L;
                    if (modo < 0) modo += 3L;
                    configuracoesUsuario.radioFm.bandwidthOptions =
                        static_cast<uint8_t>(modo + 1L);
                    valor = configuracoesUsuario.radioFm.bandwidthOptions;
                    break;
                }
            }
        } else {
            aplicarDriver = false;
        }

        if (aplicarDriver) {
            if (!aplicarAjusteRadioFmEPersistir(ajuste, valor)) {
                configuracoesUsuario.radioFm = anterior;
            }
        } else if (
            modoInterface == ModoInterface::AJUSTES_RADIO_FM &&
            (
                indiceAjusteRadioFm == 0 ||
                indiceAjusteRadioFm == 7
            )
        ) {
            salvarPreferenciasInterface();
        }
        apresentarAjustesRadioFm();
    }

    if (!leitura.cliqueVolumeDetectado) {
        return;
    }

    if (
        modoInterface == ModoInterface::AJUSTES_RADIO_FM &&
        indiceAjusteRadioFm == 1
    ) {
        indiceLarguraRadioFm = indiceLarguraFm(
            configuracoesUsuario.radioFm.larguraBandaKHz
        );
        modoInterface = ModoInterface::LARGURA_RADIO_FM;
    } else if (
        modoInterface == ModoInterface::AJUSTES_RADIO_FM &&
        indiceAjusteRadioFm == QUANTIDADE_AJUSTES_RADIO_FM - 1
    ) {
        indiceAvancadoRadioFm = 0;
        modoInterface = ModoInterface::AVANCADO_RADIO_FM;
    }
    apresentarAjustesRadioFm();
}

// =====================================================
// Navegação FM — contexto, grupos e editores
// =====================================================

namespace {

constexpr uint8_t QUANTIDADE_CONTEXTO_FM = 5;

enum class ItemContextoFm : uint8_t {
    SINTONIA,
    LARGURA,
    AUDIO_RECEPCAO,
    RDS_DADOS,
    AVANCADO
};

constexpr ItemAjusteFm GRUPO_SINTONIA_FM[] = {
    ItemAjusteFm::MODO_SINTONIA,
    ItemAjusteFm::PASSO_SINTONIA
};

constexpr ItemAjusteFm GRUPO_AUDIO_FM[] = {
    ItemAjusteFm::ESTEREO,
    ItemAjusteFm::SOFTMUTE,
    ItemAjusteFm::HIGHCUT,
    ItemAjusteFm::DEENFASE,
    ItemAjusteFm::NOISE_BLANKER
};

constexpr ItemAjusteFm GRUPO_RDS_FM[] = {
    ItemAjusteFm::RDS
};

constexpr ItemAjusteFm GRUPO_AVANCADO_FM[] = {
    ItemAjusteFm::RF_AGC,
    ItemAjusteFm::MULTIPATH,
    ItemAjusteFm::CHANNEL_EQUALIZER,
    ItemAjusteFm::STEREO_BLEND,
    ItemAjusteFm::STEREO_HIGH_BLEND,
    ItemAjusteFm::LEVEL_OFFSET,
    ItemAjusteFm::BANDWIDTH_OPTIONS
};

const ItemAjusteFm* itensDoGrupoFm(
    GrupoAjustesFm grupo,
    uint8_t& quantidade
) {
    switch (grupo) {
        case GrupoAjustesFm::SINTONIA:
            quantidade = sizeof(GRUPO_SINTONIA_FM) /
                sizeof(GRUPO_SINTONIA_FM[0]);
            return GRUPO_SINTONIA_FM;
        case GrupoAjustesFm::AUDIO_RECEPCAO:
            quantidade = sizeof(GRUPO_AUDIO_FM) /
                sizeof(GRUPO_AUDIO_FM[0]);
            return GRUPO_AUDIO_FM;
        case GrupoAjustesFm::RDS_DADOS:
            quantidade = sizeof(GRUPO_RDS_FM) /
                sizeof(GRUPO_RDS_FM[0]);
            return GRUPO_RDS_FM;
        case GrupoAjustesFm::AVANCADO:
            quantidade = sizeof(GRUPO_AVANCADO_FM) /
                sizeof(GRUPO_AVANCADO_FM[0]);
            return GRUPO_AVANCADO_FM;
    }
    quantidade = 0;
    return nullptr;
}

const char* nomeGrupoFm(GrupoAjustesFm grupo) {
    switch (grupo) {
        case GrupoAjustesFm::SINTONIA:
            return "FM SINTONIA";
        case GrupoAjustesFm::AUDIO_RECEPCAO:
            return "FM ÁUDIO";
        case GrupoAjustesFm::RDS_DADOS:
            return "FM RDS";
        case GrupoAjustesFm::AVANCADO:
            return "FM AVANÇADO";
    }
    return "FM";
}

uint8_t indiceContextoDoGrupoFm(GrupoAjustesFm grupo) {
    switch (grupo) {
        case GrupoAjustesFm::SINTONIA:
            return 0;
        case GrupoAjustesFm::AUDIO_RECEPCAO:
            return 2;
        case GrupoAjustesFm::RDS_DADOS:
            return 3;
        case GrupoAjustesFm::AVANCADO:
            return 4;
    }
    return 0;
}

void preencherLinhaFm(
    ItemListaAlarmesDisplay& item,
    const char* titulo,
    const char* subtitulo,
    const char* valor
) {
    strlcpy(item.titulo, titulo, sizeof(item.titulo));
    strlcpy(item.subtitulo, subtitulo, sizeof(item.subtitulo));
    strlcpy(item.valor, valor, sizeof(item.valor));
}

const char* textoOnOff(bool ligado) {
    return ligado ? "ON" : "OFF";
}

void preencherItemAjusteFm(
    ItemAjusteFm item,
    const AjustesRecepcaoRadioFm& fm,
    ItemListaAlarmesDisplay& destino
) {
    char valor[24] = {};

    switch (item) {
        case ItemAjusteFm::MODO_SINTONIA:
            preencherLinhaFm(
                destino,
                "SINTONIA",
                "Scanner ou manual",
                fm.sintoniaPorScanner ? "SCANNER" : "MANUAL"
            );
            break;
        case ItemAjusteFm::PASSO_SINTONIA:
            snprintf(
                valor,
                sizeof(valor),
                "%u kHz",
                static_cast<unsigned>(fm.passoSintonia10kHz * 10)
            );
            preencherLinhaFm(
                destino, "PASSO", "50, 100 ou 200 kHz", valor
            );
            break;
        case ItemAjusteFm::ESTEREO:
            preencherLinhaFm(
                destino, "ESTÉREO", "Automático ou mono",
                fm.stereoAutomatico ? "AUTO" : "MONO"
            );
            break;
        case ItemAjusteFm::SOFTMUTE:
            preencherLinhaFm(
                destino, "SOFTMUTE", "Suaviza sinal fraco",
                textoOnOff(fm.softmute)
            );
            break;
        case ItemAjusteFm::HIGHCUT:
            preencherLinhaFm(
                destino, "HIGHCUT", "Corte de agudos",
                fm.highcut ? "AUTO" : "OFF"
            );
            break;
        case ItemAjusteFm::DEENFASE:
            snprintf(
                valor, sizeof(valor), "%u µs", fm.deemphasisUs
            );
            preencherLinhaFm(
                destino, "DE-ÊNFASE", "50 ou 75 µs", valor
            );
            break;
        case ItemAjusteFm::NOISE_BLANKER:
            preencherLinhaFm(
                destino, "NOISE BLANKER", "Redução de estalos",
                textoOnOff(fm.noiseBlanker)
            );
            break;
        case ItemAjusteFm::RDS:
            preencherLinhaFm(
                destino, "RDS", "PS/RT quando fornecidos",
                textoOnOff(fm.rds)
            );
            break;
        case ItemAjusteFm::RF_AGC:
            snprintf(
                valor,
                sizeof(valor),
                "%u,%u dBµV",
                static_cast<unsigned>(fm.rfAgcDecimosDbuv / 10),
                static_cast<unsigned>(fm.rfAgcDecimosDbuv % 10)
            );
            preencherLinhaFm(
                destino, "RF AGC", "84,0 a 92,0 dBµV", valor
            );
            break;
        case ItemAjusteFm::MULTIPATH:
            preencherLinhaFm(
                destino, "iMS / MULTIPATH", "Supressão de multipath",
                textoOnOff(fm.multipath)
            );
            break;
        case ItemAjusteFm::CHANNEL_EQUALIZER:
            preencherLinhaFm(
                destino, "CEQ", "Channel Equalizer",
                textoOnOff(fm.channelEqualizer)
            );
            break;
        case ItemAjusteFm::STEREO_BLEND:
            preencherLinhaFm(
                destino, "STEREO BLEND", "Automático ou off",
                fm.stereoBlend ? "AUTO" : "OFF"
            );
            break;
        case ItemAjusteFm::STEREO_HIGH_BLEND:
            preencherLinhaFm(
                destino, "STEREO HIGH BLEND", "Automático ou off",
                fm.stereoHighBlend ? "AUTO" : "OFF"
            );
            break;
        case ItemAjusteFm::LEVEL_OFFSET: {
            const int valorDecimos = fm.levelOffsetDecimosDb;
            snprintf(
                valor,
                sizeof(valor),
                "%s%d,%d dB",
                valorDecimos < 0 ? "-" : "+",
                abs(valorDecimos) / 10,
                abs(valorDecimos) % 10
            );
            preencherLinhaFm(
                destino, "LEVEL OFFSET", "−48,0 a +15,0 dB", valor
            );
            break;
        }
        case ItemAjusteFm::BANDWIDTH_OPTIONS: {
            const char* modo = "IIR";
            if (fm.bandwidthOptions == 2) {
                modo = "DE-ÊNFASE";
            } else if (fm.bandwidthOptions >= 3) {
                modo = "FIR";
            }
            preencherLinhaFm(
                destino, "BANDWIDTH OPTIONS", "IIR, de-ênfase ou FIR",
                modo
            );
            break;
        }
    }
}

const char* tituloEditorAjusteFm(ItemAjusteFm item) {
    switch (item) {
        case ItemAjusteFm::MODO_SINTONIA:
            return "SINTONIA";
        case ItemAjusteFm::PASSO_SINTONIA:
            return "PASSO";
        case ItemAjusteFm::ESTEREO:
            return "ESTÉREO";
        case ItemAjusteFm::SOFTMUTE:
            return "SOFTMUTE";
        case ItemAjusteFm::HIGHCUT:
            return "HIGHCUT";
        case ItemAjusteFm::DEENFASE:
            return "DE-ÊNFASE";
        case ItemAjusteFm::NOISE_BLANKER:
            return "NOISE BLANKER";
        case ItemAjusteFm::RDS:
            return "RDS";
        case ItemAjusteFm::RF_AGC:
            return "RF AGC";
        case ItemAjusteFm::MULTIPATH:
            return "iMS / MULTIPATH";
        case ItemAjusteFm::CHANNEL_EQUALIZER:
            return "CEQ";
        case ItemAjusteFm::STEREO_BLEND:
            return "STEREO BLEND";
        case ItemAjusteFm::STEREO_HIGH_BLEND:
            return "STEREO HIGH BLEND";
        case ItemAjusteFm::LEVEL_OFFSET:
            return "LEVEL OFFSET";
        case ItemAjusteFm::BANDWIDTH_OPTIONS:
            return "BANDWIDTH OPTIONS";
    }
    return "AJUSTE FM";
}

bool itemAjusteFmUsaDriver(ItemAjusteFm item) {
    return
        item != ItemAjusteFm::MODO_SINTONIA &&
        item != ItemAjusteFm::PASSO_SINTONIA;
}

AjusteRadioFm ajusteDriverDoItemFm(ItemAjusteFm item) {
    switch (item) {
        case ItemAjusteFm::ESTEREO:
            return AjusteRadioFm::STEREO_AUTOMATICO;
        case ItemAjusteFm::SOFTMUTE:
            return AjusteRadioFm::SOFTMUTE;
        case ItemAjusteFm::HIGHCUT:
            return AjusteRadioFm::HIGHCUT;
        case ItemAjusteFm::DEENFASE:
            return AjusteRadioFm::DEEMPHASIS;
        case ItemAjusteFm::NOISE_BLANKER:
            return AjusteRadioFm::NOISE_BLANKER;
        case ItemAjusteFm::RDS:
            return AjusteRadioFm::RDS;
        case ItemAjusteFm::RF_AGC:
            return AjusteRadioFm::RF_AGC;
        case ItemAjusteFm::MULTIPATH:
            return AjusteRadioFm::MULTIPATH;
        case ItemAjusteFm::CHANNEL_EQUALIZER:
            return AjusteRadioFm::CHANNEL_EQUALIZER;
        case ItemAjusteFm::STEREO_BLEND:
            return AjusteRadioFm::STEREO_BLEND;
        case ItemAjusteFm::STEREO_HIGH_BLEND:
            return AjusteRadioFm::STEREO_HIGH_BLEND;
        case ItemAjusteFm::LEVEL_OFFSET:
            return AjusteRadioFm::LEVEL_OFFSET;
        case ItemAjusteFm::BANDWIDTH_OPTIONS:
            return AjusteRadioFm::BANDWIDTH_OPTIONS;
        default:
            return AjusteRadioFm::LARGURA_BANDA;
    }
}

int32_t valorDoItemFm(
    ItemAjusteFm item,
    const AjustesRecepcaoRadioFm& fm
) {
    switch (item) {
        case ItemAjusteFm::MODO_SINTONIA:
            return fm.sintoniaPorScanner ? 1 : 0;
        case ItemAjusteFm::PASSO_SINTONIA:
            return fm.passoSintonia10kHz;
        case ItemAjusteFm::ESTEREO:
            return fm.stereoAutomatico ? 1 : 0;
        case ItemAjusteFm::SOFTMUTE:
            return fm.softmute ? 1 : 0;
        case ItemAjusteFm::HIGHCUT:
            return fm.highcut ? 1 : 0;
        case ItemAjusteFm::DEENFASE:
            return fm.deemphasisUs;
        case ItemAjusteFm::NOISE_BLANKER:
            return fm.noiseBlanker ? 1 : 0;
        case ItemAjusteFm::RDS:
            return fm.rds ? 1 : 0;
        case ItemAjusteFm::RF_AGC:
            return fm.rfAgcDecimosDbuv;
        case ItemAjusteFm::MULTIPATH:
            return fm.multipath ? 1 : 0;
        case ItemAjusteFm::CHANNEL_EQUALIZER:
            return fm.channelEqualizer ? 1 : 0;
        case ItemAjusteFm::STEREO_BLEND:
            return fm.stereoBlend ? 1 : 0;
        case ItemAjusteFm::STEREO_HIGH_BLEND:
            return fm.stereoHighBlend ? 1 : 0;
        case ItemAjusteFm::LEVEL_OFFSET:
            return fm.levelOffsetDecimosDb;
        case ItemAjusteFm::BANDWIDTH_OPTIONS:
            return fm.bandwidthOptions;
    }
    return 0;
}

void alterarItemFm(
    ItemAjusteFm item,
    long deslocamento,
    AjustesRecepcaoRadioFm& fm
) {
    switch (item) {
        case ItemAjusteFm::MODO_SINTONIA:
            fm.sintoniaPorScanner = alternarBooleanoPorDetentes(
                fm.sintoniaPorScanner,
                deslocamento
            );
            break;
        case ItemAjusteFm::PASSO_SINTONIA: {
            const uint8_t passos[] = {5, 10, 20};
            uint8_t indice =
                fm.passoSintonia10kHz == 5
                    ? 0
                    : (fm.passoSintonia10kHz == 20 ? 2 : 1);
            long novo = (static_cast<long>(indice) + deslocamento) % 3L;
            if (novo < 0) {
                novo += 3L;
            }
            fm.passoSintonia10kHz = passos[novo];
            break;
        }
        case ItemAjusteFm::ESTEREO:
            fm.stereoAutomatico = alternarBooleanoPorDetentes(
                fm.stereoAutomatico,
                deslocamento
            );
            break;
        case ItemAjusteFm::SOFTMUTE:
            fm.softmute = alternarBooleanoPorDetentes(
                fm.softmute,
                deslocamento
            );
            break;
        case ItemAjusteFm::HIGHCUT:
            fm.highcut = alternarBooleanoPorDetentes(
                fm.highcut,
                deslocamento
            );
            break;
        case ItemAjusteFm::DEENFASE:
            if (deslocamento % 2 != 0) {
                fm.deemphasisUs = fm.deemphasisUs == 50 ? 75 : 50;
            }
            break;
        case ItemAjusteFm::NOISE_BLANKER:
            fm.noiseBlanker = alternarBooleanoPorDetentes(
                fm.noiseBlanker,
                deslocamento
            );
            break;
        case ItemAjusteFm::RDS:
            fm.rds = alternarBooleanoPorDetentes(fm.rds, deslocamento);
            break;
        case ItemAjusteFm::RF_AGC:
            fm.rfAgcDecimosDbuv = static_cast<uint16_t>(constrain(
                static_cast<long>(fm.rfAgcDecimosDbuv) +
                    deslocamento * 10L,
                840L,
                920L
            ));
            break;
        case ItemAjusteFm::MULTIPATH:
            fm.multipath = alternarBooleanoPorDetentes(
                fm.multipath,
                deslocamento
            );
            break;
        case ItemAjusteFm::CHANNEL_EQUALIZER:
            fm.channelEqualizer = alternarBooleanoPorDetentes(
                fm.channelEqualizer,
                deslocamento
            );
            break;
        case ItemAjusteFm::STEREO_BLEND:
            fm.stereoBlend = alternarBooleanoPorDetentes(
                fm.stereoBlend,
                deslocamento
            );
            break;
        case ItemAjusteFm::STEREO_HIGH_BLEND:
            fm.stereoHighBlend = alternarBooleanoPorDetentes(
                fm.stereoHighBlend,
                deslocamento
            );
            break;
        case ItemAjusteFm::LEVEL_OFFSET:
            fm.levelOffsetDecimosDb = static_cast<int16_t>(constrain(
                static_cast<long>(fm.levelOffsetDecimosDb) +
                    deslocamento * 10L,
                -480L,
                150L
            ));
            break;
        case ItemAjusteFm::BANDWIDTH_OPTIONS: {
            long modo =
                (static_cast<long>(fm.bandwidthOptions) - 1L +
                    deslocamento) % 3L;
            if (modo < 0) {
                modo += 3L;
            }
            fm.bandwidthOptions = static_cast<uint8_t>(modo + 1L);
            break;
        }
    }
}

}

void apresentarMenuContextoFm() {
    DadosDisplayConfiguracoes dados;
    dados.vista = VistaConfiguracoes::LISTA;
    snprintf(
        dados.titulo,
        sizeof(dados.titulo),
        "FM %u/%u",
        static_cast<unsigned>(indiceItemContextoFm + 1),
        static_cast<unsigned>(QUANTIDADE_CONTEXTO_FM)
    );

    dados.quantidadeItens = quantidadeLinhasListaFixa(
        QUANTIDADE_CONTEXTO_FM
    );
    dados.itemSelecionado = LINHA_FIXA_SELECAO_LISTA;

    for (uint8_t local = 0; local < dados.quantidadeItens; ++local) {
        char largura[12] = "AUTO";
        size_t indice = 0;
        if (!obterIndiceLinhaListaFixa(
                indiceItemContextoFm,
                QUANTIDADE_CONTEXTO_FM,
                local,
                indice
            )) {
            continue;
        }
        switch (static_cast<ItemContextoFm>(indice)) {
            case ItemContextoFm::SINTONIA:
                preencherLinhaFm(
                    dados.itens[local],
                    "SINTONIA",
                    "Modo e passo de sintonia",
                    "ENTRAR"
                );
                break;
            case ItemContextoFm::LARGURA:
                if (configuracoesUsuario.radioFm.larguraBandaKHz != 0) {
                    snprintf(
                        largura,
                        sizeof(largura),
                        "%u kHz",
                        configuracoesUsuario.radioFm.larguraBandaKHz
                    );
                }
                preencherLinhaFm(
                    dados.itens[local],
                    "LARGURA (BW)",
                    "AUTO e 16 larguras fixas",
                    largura
                );
                break;
            case ItemContextoFm::AUDIO_RECEPCAO:
                preencherLinhaFm(
                    dados.itens[local],
                    "ÁUDIO E RECEPÇÃO",
                    "Estéreo, filtros e de-ênfase",
                    "ENTRAR"
                );
                break;
            case ItemContextoFm::RDS_DADOS:
                preencherLinhaFm(
                    dados.itens[local],
                    "RDS E DADOS",
                    "PS/RT quando fornecidos",
                    textoOnOff(configuracoesUsuario.radioFm.rds)
                );
                break;
            case ItemContextoFm::AVANCADO:
                preencherLinhaFm(
                    dados.itens[local],
                    "AVANÇADO",
                    "AGC, iMS, CEQ e blends",
                    "ENTRAR"
                );
                break;
        }
    }

    mostrarConfiguracoes(dados);
}

void entrarMenuContextoFm(uint8_t indiceInicial) {
    modoInterface = ModoInterface::MENU_CONTEXTUAL_FM;
    indiceItemContextoFm = min(
        indiceInicial,
        static_cast<uint8_t>(QUANTIDADE_CONTEXTO_FM - 1)
    );
    momentoUltimaAtividadeSelecaoMs = millis();
    barraVolumeVisivel = false;
    apresentarMenuContextoFm();
}

void processarControlesMenuContextoFm(
    const LeituraControles& leitura
) {
    const bool evento =
        leitura.deslocamentoEncoderNavegacao != 0 ||
        leitura.deslocamentoEncoderVolume != 0 ||
        leitura.cliqueNavegacaoDetectado ||
        leitura.cliqueVolumeDetectado;
    if (evento) {
        momentoUltimaAtividadeSelecaoMs = millis();
    }

    if (leitura.cliqueNavegacaoDetectado) {
        if (retornoUtilitario == RetornoUtilitario::CONFIGURACOES) {
            retornoUtilitario = RetornoUtilitario::MENU_PRINCIPAL;
            modoInterface = ModoInterface::LISTA_CONFIGURACOES;
            indiceConfiguracaoSelecionada = 3;
            apresentarConfiguracoes();
            return;
        }
        modoInterface = ModoInterface::REPOUSO;
        atualizarApresentacaoRadioFm(true);
        return;
    }

    if (leitura.deslocamentoEncoderNavegacao != 0) {
        return;
    }

    if (leitura.deslocamentoEncoderVolume != 0) {
        long novo =
            (static_cast<long>(indiceItemContextoFm) +
                leitura.deslocamentoEncoderVolume) %
            static_cast<long>(QUANTIDADE_CONTEXTO_FM);
        if (novo < 0) {
            novo += QUANTIDADE_CONTEXTO_FM;
        }
        indiceItemContextoFm = static_cast<uint8_t>(novo);
        apresentarMenuContextoFm();
    }

    if (!leitura.cliqueVolumeDetectado) {
        return;
    }

    switch (static_cast<ItemContextoFm>(indiceItemContextoFm)) {
        case ItemContextoFm::SINTONIA:
            entrarGrupoAjustesFm(GrupoAjustesFm::SINTONIA);
            break;
        case ItemContextoFm::LARGURA:
            entrarSelecaoLarguraFm();
            break;
        case ItemContextoFm::AUDIO_RECEPCAO:
            entrarGrupoAjustesFm(GrupoAjustesFm::AUDIO_RECEPCAO);
            break;
        case ItemContextoFm::RDS_DADOS:
            entrarGrupoAjustesFm(GrupoAjustesFm::RDS_DADOS);
            break;
        case ItemContextoFm::AVANCADO:
            entrarGrupoAjustesFm(GrupoAjustesFm::AVANCADO);
            break;
    }
}

void entrarGrupoAjustesFm(GrupoAjustesFm grupo) {
    modoInterface = ModoInterface::FM_LISTA_GRUPO;
    grupoAjustesFmAtual = grupo;
    indiceItemGrupoFm = 0;
    erroPersistenciaFm = false;
    apresentarListaGrupoFm();
}

void apresentarListaGrupoFm() {
    uint8_t quantidade = 0;
    const ItemAjusteFm* itens =
        itensDoGrupoFm(grupoAjustesFmAtual, quantidade);

    DadosDisplayConfiguracoes dados;
    dados.vista = VistaConfiguracoes::LISTA;
    strlcpy(
        dados.titulo,
        nomeGrupoFm(grupoAjustesFmAtual),
        sizeof(dados.titulo)
    );
    dados.quantidadeItens = quantidadeLinhasListaFixa(quantidade);
    dados.itemSelecionado = LINHA_FIXA_SELECAO_LISTA;
    for (uint8_t local = 0; local < dados.quantidadeItens; ++local) {
        size_t indice = 0;
        if (!obterIndiceLinhaListaFixa(
                indiceItemGrupoFm,
                quantidade,
                local,
                indice
            )) {
            continue;
        }
        preencherItemAjusteFm(
            itens[indice],
            configuracoesUsuario.radioFm,
            dados.itens[local]
        );
    }
    mostrarConfiguracoes(dados);
}

void processarControlesListaGrupoFm(
    const LeituraControles& leitura
) {
    uint8_t quantidade = 0;
    itensDoGrupoFm(grupoAjustesFmAtual, quantidade);

    if (leitura.cliqueNavegacaoDetectado) {
        entrarMenuContextoFm(
            indiceContextoDoGrupoFm(grupoAjustesFmAtual)
        );
        return;
    }

    if (leitura.deslocamentoEncoderNavegacao != 0) {
        return;
    }

    if (leitura.deslocamentoEncoderVolume != 0) {
        long novo =
            (static_cast<long>(indiceItemGrupoFm) +
                leitura.deslocamentoEncoderVolume) %
            static_cast<long>(quantidade);
        if (novo < 0) {
            novo += quantidade;
        }
        indiceItemGrupoFm = static_cast<uint8_t>(novo);
        apresentarListaGrupoFm();
    }

    if (!leitura.cliqueVolumeDetectado) {
        return;
    }

    uint8_t quantidadeAtual = 0;
    const ItemAjusteFm* itens =
        itensDoGrupoFm(grupoAjustesFmAtual, quantidadeAtual);
    iniciarEditorAjusteFm(itens[indiceItemGrupoFm]);
}

void iniciarEditorAjusteFm(ItemAjusteFm item) {
    itemAjusteFmEmEdicao = item;
    ajustesFmEmEdicao = configuracoesUsuario.radioFm;
    valorAjusteFmAnterior = valorDoItemFm(item, ajustesFmEmEdicao);
    erroPersistenciaFm = false;
    modoInterface = ModoInterface::FM_EDITOR_AJUSTE;
    apresentarEditorAjusteFm();
}

void apresentarEditorAjusteFm() {
    ItemListaAlarmesDisplay linha;
    preencherItemAjusteFm(
        itemAjusteFmEmEdicao,
        ajustesFmEmEdicao,
        linha
    );

    DadosDisplayConfiguracoes dados;
    dados.vista = VistaConfiguracoes::VALOR;
    strlcpy(
        dados.titulo,
        tituloEditorAjusteFm(itemAjusteFmEmEdicao),
        sizeof(dados.titulo)
    );
    strlcpy(dados.rotulo, linha.titulo, sizeof(dados.rotulo));
    strlcpy(dados.valor, linha.valor, sizeof(dados.valor));
    strlcpy(
        dados.ajuda,
        erroPersistenciaFm
            ? "Falha ao aplicar; B gira tenta outro valor"
            : "B gira: prévia · A confirma · B clique: cancela",
        sizeof(dados.ajuda)
    );
    mostrarConfiguracoes(dados);
}

void processarControlesEditorAjusteFm(
    const LeituraControles& leitura
) {
    if (leitura.cliqueNavegacaoDetectado) {
        if (itemAjusteFmUsaDriver(itemAjusteFmEmEdicao)) {
            aplicarAjusteRadioFm(
                ajusteDriverDoItemFm(itemAjusteFmEmEdicao),
                valorAjusteFmAnterior
            );
        }
        erroPersistenciaFm = false;
        modoInterface = ModoInterface::FM_LISTA_GRUPO;
        apresentarListaGrupoFm();
        return;
    }

    if (leitura.cliqueVolumeDetectado) {
        const int32_t valorAtual = valorDoItemFm(
            itemAjusteFmEmEdicao,
            ajustesFmEmEdicao
        );
        if (valorAtual == valorAjusteFmAnterior) {
            erroPersistenciaFm = false;
            modoInterface = ModoInterface::FM_LISTA_GRUPO;
            apresentarListaGrupoFm();
            return;
        }

        const AjustesRecepcaoRadioFm anterior =
            configuracoesUsuario.radioFm;
        configuracoesUsuario.radioFm = ajustesFmEmEdicao;

        bool sucesso = true;
        if (itemAjusteFmUsaDriver(itemAjusteFmEmEdicao)) {
            sucesso = aplicarAjusteRadioFmEPersistir(
                ajusteDriverDoItemFm(itemAjusteFmEmEdicao),
                valorAtual
            );
        } else {
            salvarPreferenciasInterface();
        }

        if (!sucesso) {
            configuracoesUsuario.radioFm = anterior;
            aplicarAjusteRadioFm(
                ajusteDriverDoItemFm(itemAjusteFmEmEdicao),
                valorAjusteFmAnterior
            );
            erroPersistenciaFm = true;
            apresentarEditorAjusteFm();
            return;
        }

        erroPersistenciaFm = false;
        modoInterface = ModoInterface::FM_LISTA_GRUPO;
        apresentarListaGrupoFm();
        return;
    }

    if (leitura.deslocamentoEncoderNavegacao == 0) {
        return;
    }

    AjustesRecepcaoRadioFm tentativa = ajustesFmEmEdicao;
    alterarItemFm(
        itemAjusteFmEmEdicao,
        leitura.deslocamentoEncoderNavegacao,
        tentativa
    );
    const int32_t novoValor = valorDoItemFm(
        itemAjusteFmEmEdicao,
        tentativa
    );
    if (novoValor == valorDoItemFm(itemAjusteFmEmEdicao, ajustesFmEmEdicao)) {
        return;
    }

    if (itemAjusteFmUsaDriver(itemAjusteFmEmEdicao)) {
        if (!aplicarAjusteRadioFm(
                ajusteDriverDoItemFm(itemAjusteFmEmEdicao),
                novoValor
            )) {
            erroPersistenciaFm = true;
            apresentarEditorAjusteFm();
            return;
        }
    }

    ajustesFmEmEdicao = tentativa;
    erroPersistenciaFm = false;
    apresentarEditorAjusteFm();
}

void entrarSelecaoLarguraFm() {
    indiceLarguraRadioFm = indiceLarguraFm(
        configuracoesUsuario.radioFm.larguraBandaKHz
    );
    erroPersistenciaFm = false;
    modoInterface = ModoInterface::FM_SELECAO_LARGURA;
    apresentarSelecaoLarguraFm();
}

void apresentarSelecaoLarguraFm() {
    size_t quantidade = 0;
    const uint16_t* larguras = largurasBandaFm(quantidade);

    DadosDisplayConfiguracoes dados;
    dados.vista = VistaConfiguracoes::LISTA;
    strlcpy(dados.titulo, "LARGURA FM", sizeof(dados.titulo));
    dados.quantidadeItens = quantidadeLinhasListaFixa(quantidade);
    dados.itemSelecionado = LINHA_FIXA_SELECAO_LISTA;

    for (uint8_t local = 0; local < dados.quantidadeItens; ++local) {
        size_t indice = 0;
        if (!obterIndiceLinhaListaFixa(
                indiceLarguraRadioFm,
                quantidade,
                local,
                indice
            )) {
            continue;
        }
        const uint16_t largura = larguras[indice];
        char titulo[16] = "AUTO";
        char valor[12] = {};
        if (largura != 0) {
            snprintf(
                titulo, sizeof(titulo), "%u kHz", largura
            );
        }
        if (largura == configuracoesUsuario.radioFm.larguraBandaKHz) {
            strlcpy(valor, "ATUAL", sizeof(valor));
        }
        preencherLinhaFm(
            dados.itens[local],
            titulo,
            indice == 0 ? "Automático" : "Largura fixa",
            valor
        );
    }
    mostrarConfiguracoes(dados);
}

void processarControlesSelecaoLarguraFm(
    const LeituraControles& leitura
) {
    size_t quantidade = 0;
    largurasBandaFm(quantidade);

    if (leitura.cliqueNavegacaoDetectado) {
        erroPersistenciaFm = false;
        entrarMenuContextoFm(1);
        return;
    }

    if (leitura.deslocamentoEncoderNavegacao != 0) {
        return;
    }

    if (leitura.deslocamentoEncoderVolume != 0) {
        long novo =
            (static_cast<long>(indiceLarguraRadioFm) +
                leitura.deslocamentoEncoderVolume) %
            static_cast<long>(quantidade);
        if (novo < 0) {
            novo += quantidade;
        }
        indiceLarguraRadioFm = static_cast<uint8_t>(novo);
        apresentarSelecaoLarguraFm();
    }

    if (!leitura.cliqueVolumeDetectado) {
        return;
    }

    const uint16_t nova = larguraFmPorIndice(indiceLarguraRadioFm);
    if (nova == configuracoesUsuario.radioFm.larguraBandaKHz) {
        erroPersistenciaFm = false;
        entrarMenuContextoFm(1);
        return;
    }

    const uint16_t anterior =
        configuracoesUsuario.radioFm.larguraBandaKHz;
    configuracoesUsuario.radioFm.larguraBandaKHz = nova;
    if (!aplicarAjusteRadioFmEPersistir(
            AjusteRadioFm::LARGURA_BANDA,
            nova
        )) {
        configuracoesUsuario.radioFm.larguraBandaKHz = anterior;
        erroPersistenciaFm = true;
        apresentarSelecaoLarguraFm();
        return;
    }

    erroPersistenciaFm = false;
    entrarMenuContextoFm(1);
}

// =====================================================
// Contexto da Rádio Web (dentro de Configurações)
// =====================================================

namespace {

constexpr uint8_t QUANTIDADE_CONTEXTO_WEB = 2;

bool reconexaoWebDisponivel(const InformacoesRedeWifi& rede) {
    return
        rede.conectado &&
        estadoEquipamento == EstadoEquipamento::RADIO_WEB &&
        !ativacaoRadioPendente;
}

const char* situacaoReconexaoWeb(const InformacoesRedeWifi& rede) {
    if (!rede.ligado) {
        return "Wi-Fi desligado";
    }
    if (!rede.conectado) {
        return "Wi-Fi sem conexão";
    }
    if (estadoEquipamento != EstadoEquipamento::RADIO_WEB) {
        return "Disponível com a Rádio Web ativa";
    }
    if (ativacaoRadioPendente) {
        return "Aguarde a ativação atual";
    }
    return "Sem trocar de estação";
}

}

void apresentarMenuContextoWeb() {
    InformacoesRedeWifi rede;
    obterInformacoesRedeWifi(rede);

    DadosDisplayConfiguracoes dados;
    dados.vista = VistaConfiguracoes::LISTA;
    strlcpy(dados.titulo, "RÁDIO WEB", sizeof(dados.titulo));
    strlcpy(
        dados.indicadorTopoDireito,
        "A: ENTRA · B: VOLTA",
        sizeof(dados.indicadorTopoDireito)
    );
    const bool podeReconectar = reconexaoWebDisponivel(rede);
    dados.quantidadeItens = quantidadeLinhasListaFixa(
        QUANTIDADE_CONTEXTO_WEB
    );
    dados.itemSelecionado = LINHA_FIXA_SELECAO_LISTA;
    for (uint8_t linha = 0; linha < dados.quantidadeItens; ++linha) {
        size_t indice = 0;
        if (!obterIndiceLinhaListaFixa(
                indiceItemContextoWeb,
                QUANTIDADE_CONTEXTO_WEB,
                linha,
                indice
            )) {
            continue;
        }
        if (indice == 0) {
            preencherItemConfiguracao(
                dados.itens[linha],
                "REDE E INTERFACE",
                "SSID, BSSID, IP, canal e sinal",
                "ENTRAR"
            );
        } else {
            preencherItemConfiguracao(
                dados.itens[linha],
                "RECONECTAR ESTAÇÃO ATUAL",
                situacaoReconexaoWeb(rede),
                podeReconectar ? "AGORA" : "INDISPONÍVEL"
            );
        }
    }

    mostrarConfiguracoes(dados);
}

void entrarMenuContextoWeb(uint8_t indiceInicial) {
    modoInterface = ModoInterface::MENU_CONTEXTUAL_WEB;
    indiceItemContextoWeb = min(
        indiceInicial,
        static_cast<uint8_t>(QUANTIDADE_CONTEXTO_WEB - 1)
    );
    momentoUltimaAtividadeSelecaoMs = millis();
    barraVolumeVisivel = false;
    apresentarMenuContextoWeb();
}

void processarControlesMenuContextoWeb(
    const LeituraControles& leitura
) {
    const bool evento =
        leitura.deslocamentoEncoderNavegacao != 0 ||
        leitura.deslocamentoEncoderVolume != 0 ||
        leitura.cliqueNavegacaoDetectado ||
        leitura.cliqueVolumeDetectado;
    if (evento) {
        momentoUltimaAtividadeSelecaoMs = millis();
    }

    if (leitura.cliqueNavegacaoDetectado) {
        modoInterface = ModoInterface::LISTA_CONFIGURACOES;
        indiceConfiguracaoSelecionada = 4;
        apresentarConfiguracoes();
        return;
    }

    if (leitura.deslocamentoEncoderNavegacao != 0) {
        return;
    }

    if (leitura.deslocamentoEncoderVolume != 0) {
        long novo =
            (static_cast<long>(indiceItemContextoWeb) +
                leitura.deslocamentoEncoderVolume) %
            static_cast<long>(QUANTIDADE_CONTEXTO_WEB);
        if (novo < 0) {
            novo += QUANTIDADE_CONTEXTO_WEB;
        }
        indiceItemContextoWeb = static_cast<uint8_t>(novo);
        apresentarMenuContextoWeb();
    }

    if (!leitura.cliqueVolumeDetectado) {
        return;
    }

    if (indiceItemContextoWeb == 0) {
        modoInterface = ModoInterface::INFORMACOES_REDE_WEB;
        apresentarInformacoesRedeWeb();
        return;
    }

    InformacoesRedeWifi rede;
    obterInformacoesRedeWifi(rede);
    if (!reconexaoWebDisponivel(rede)) {
        // Sem conexão ou sem Rádio Web ativa não há o que reconectar. A
        // própria lista mostra o motivo; nenhum comando é enviado.
        apresentarMenuContextoWeb();
        return;
    }

    modoInterface = ModoInterface::REPOUSO;
    barraVolumeVisivel = false;
    solicitarReproducaoRadio(indiceRadioAtual);
}

void apresentarInformacoesRedeWeb() {
    InformacoesRedeWifi rede;
    obterInformacoesRedeWifi(rede);

    DadosDisplayConfiguracoes dados;
    dados.vista = VistaConfiguracoes::LISTA;
    strlcpy(dados.titulo, "REDE E INTERFACE", sizeof(dados.titulo));
    strlcpy(
        dados.indicadorTopoDireito,
        "B: VOLTA",
        sizeof(dados.indicadorTopoDireito)
    );
    dados.quantidadeItens = 4;

    if (!rede.conectado) {
        const char* estado = rede.ligado
            ? "SEM CONEXÃO"
            : "WI-FI DESLIGADO";
        preencherItemConfiguracao(
            dados.itens[0], "REDE", "SSID atual", estado
        );
        preencherItemConfiguracao(
            dados.itens[1], "MAC DO AP", "BSSID", "-"
        );
        preencherItemConfiguracao(
            dados.itens[2], "INTERFACE", "IP local", "-"
        );
        preencherItemConfiguracao(
            dados.itens[3], "CANAL / SINAL", "Canal e RSSI", "-"
        );
    } else {
        char endereco[24];
        snprintf(
            endereco,
            sizeof(endereco),
            "http://%s",
            rede.ip
        );
        char canal[16];
        snprintf(
            canal,
            sizeof(canal),
            "Canal %ld",
            static_cast<long>(rede.canal)
        );
        char sinal[16];
        snprintf(
            sinal,
            sizeof(sinal),
            "%ld dBm",
            static_cast<long>(rede.rssi)
        );
        preencherItemConfiguracao(
            dados.itens[0], "REDE", "SSID atual", rede.ssid
        );
        preencherItemConfiguracao(
            dados.itens[1], "MAC DO AP", "BSSID", rede.bssid
        );
        preencherItemConfiguracao(
            dados.itens[2], "INTERFACE", "IP local", endereco
        );
        preencherItemConfiguracao(
            dados.itens[3], "CANAL / SINAL", canal, sinal
        );
    }

    mostrarConfiguracoes(dados);
}

void processarControlesInformacoesRedeWeb(
    const LeituraControles& leitura
) {
    if (!leitura.cliqueNavegacaoDetectado) {
        return;
    }

    modoInterface = ModoInterface::MENU_CONTEXTUAL_WEB;
    indiceItemContextoWeb = 0;
    apresentarMenuContextoWeb();
}

void entrarListaConfiguracoes() {
    modoInterface = ModoInterface::LISTA_CONFIGURACOES;
    indiceConfiguracaoSelecionada = 0;
    apresentarConfiguracoes();
}

void apresentarConfiguracoes() {
    DadosDisplayConfiguracoes dados;
    dados.vista = VistaConfiguracoes::LISTA;
    const bool ajusteDiretoSelecionado =
        modoInterface == ModoInterface::CONFIGURACOES_RELOGIO &&
        indiceConfiguracaoSelecionada >= 1;
    strlcpy(
        dados.indicadorTopoDireito,
        modoInterface == ModoInterface::CONFIGURAR_ATENUACAO_SOM
            ? "A: SALVA · B: CANCELA"
            : ajusteDiretoSelecionado
                ? "B: AJUSTA · CLIQUE VOLTA"
                : "A: ENTRA · B: VOLTA",
        sizeof(dados.indicadorTopoDireito)
    );

    if (modoInterface == ModoInterface::LISTA_CONFIGURACOES) {
        constexpr uint8_t QUANTIDADE_ITENS_CONFIGURACOES = 6;
        strlcpy(dados.titulo, "CONFIGURAÇÕES", sizeof(dados.titulo));
        dados.quantidadeItens = quantidadeLinhasListaFixa(
            QUANTIDADE_ITENS_CONFIGURACOES
        );
        dados.itemSelecionado = LINHA_FIXA_SELECAO_LISTA;
        for (uint8_t local = 0; local < dados.quantidadeItens; ++local) {
            size_t item = 0;
            if (!obterIndiceLinhaListaFixa(
                    indiceConfiguracaoSelecionada,
                    QUANTIDADE_ITENS_CONFIGURACOES,
                    local,
                    item
                )) {
                continue;
            }
            switch (item) {
                case 0:
                    preencherItemConfiguracao(
                        dados.itens[local],
                        "RELÓGIO",
                        "Hora manual e sincronização",
                        "ENTRAR"
                    );
                    break;
                case 1:
                    preencherItemConfiguracao(
                        dados.itens[local],
                        "TELA",
                        "Repouso e cor da interface",
                        "ENTRAR"
                    );
                    break;
                case 2:
                    preencherItemConfiguracao(
                        dados.itens[local],
                        "SOM",
                        "Atenuação individual das fontes",
                        "ENTRAR"
                    );
                    break;
                case 3:
                    preencherItemConfiguracao(
                        dados.itens[local],
                        "RÁDIO FM",
                        "Mesmo modelo do contexto FM",
                        "ENTRAR"
                    );
                    break;
                case 4:
                    preencherItemConfiguracao(
                        dados.itens[local],
                        "RÁDIO WEB",
                        "Rede, interface e reconexão",
                        "ENTRAR"
                    );
                    break;
                default:
                    preencherItemConfiguracao(
                        dados.itens[local],
                        "SISTEMA",
                        "RTC, NTP, Wi-Fi e memória",
                        "ENTRAR"
                    );
                    break;
            }
        }
    } else if (modoInterface == ModoInterface::CONFIGURACOES_RELOGIO) {
        strlcpy(dados.titulo, "RELÓGIO", sizeof(dados.titulo));
        constexpr uint8_t QUANTIDADE_ITENS_RELOGIO = 7;
        dados.quantidadeItens = quantidadeLinhasListaFixa(
            QUANTIDADE_ITENS_RELOGIO
        );
        dados.itemSelecionado = LINHA_FIXA_SELECAO_LISTA;
        struct tm dataHora = {};
        char horario[12] = "--:--";
        char tempoNixie[16];
        char ajudaNixie[48];
        if (obterDataHoraLocal(dataHora)) {
            snprintf(
                horario,
                sizeof(horario),
                "%02d:%02d",
                dataHora.tm_hour,
                dataHora.tm_min
            );
        }
        for (
            uint8_t local = 0;
            local < dados.quantidadeItens;
            local++
        ) {
            size_t item = 0;
            if (!obterIndiceLinhaListaFixa(
                    indiceConfiguracaoSelecionada,
                    QUANTIDADE_ITENS_RELOGIO,
                    local,
                    item
                )) {
                continue;
            }
            if (item == 0) {
                preencherItemConfiguracao(
                    dados.itens[local],
                    "AJUSTAR HORA",
                    "Preserva a data atual",
                    horario
                );
            } else if (item == 1) {
                preencherItemConfiguracao(
                    dados.itens[local],
                    "SINCRONIZAÇÃO AUTOMÁTICA",
                    "B gira para alterar",
                    configuracoesUsuario.sincronizacaoAutomatica
                        ? "LIGADA"
                        : "DESLIG."
                );
            } else if (item == 2) {
                formatarIntervaloProtecaoNixie(
                    configuracoesUsuario.intervaloProtecaoNixieMin,
                    tempoNixie,
                    sizeof(tempoNixie)
                );
                preencherItemConfiguracao(
                    dados.itens[local],
                    "PROTEÇÃO DOS CÁTODOS",
                    "Intervalo do efeito caça-níqueis",
                    tempoNixie
                );
            } else if (item == 3) {
                formatarDuracaoProtecaoNixie(
                    configuracoesUsuario.duracaoProtecaoNixieMs,
                    tempoNixie,
                    sizeof(tempoNixie)
                );
                preencherItemConfiguracao(
                    dados.itens[local],
                    "DURAÇÃO DA PROTEÇÃO",
                    "Tempo percorrendo os algarismos",
                    tempoNixie
                );
            } else {
                uint32_t valorAtual = 0;
                uint32_t valorPadrao = 0;
                const char* titulo = nullptr;
                const char* explicacao = nullptr;
                if (item == 4) {
                    titulo = "VÁLVULA ACESA";
                    explicacao = "Período ligado real";
                    valorAtual = obterTempoAcesoNixieUs();
                    valorPadrao = NIXIE_TEMPO_ACESO_US;
                } else if (item == 5) {
                    titulo = "TODAS APAGADAS";
                    explicacao = "Período desligado real";
                    valorAtual = obterTempoApagadoNixieUs();
                    valorPadrao = NIXIE_TEMPO_APAGADO_US;
                } else {
                    titulo = "BCD ESTABILIZANDO";
                    explicacao = "Após BCD, antes de ligar";
                    valorAtual = obterIntervaloBcdNixieUs();
                    valorPadrao = NIXIE_INTERVALO_BCD_ESTAVEL_US;
                }
                formatarTempoNixie(
                    valorAtual,
                    tempoNixie,
                    sizeof(tempoNixie)
                );
                snprintf(
                    ajudaNixie,
                    sizeof(ajudaNixie),
                    "%s · padrão %lu µs",
                    explicacao,
                    static_cast<unsigned long>(valorPadrao)
                );
                preencherItemConfiguracao(
                    dados.itens[local],
                    titulo,
                    ajudaNixie,
                    tempoNixie
                );
            }
        }
    } else if (modoInterface == ModoInterface::CONFIGURACOES_TELA) {
        strlcpy(dados.titulo, "TELA", sizeof(dados.titulo));
        constexpr uint8_t QUANTIDADE_ITENS_TELA = 2;
        dados.quantidadeItens = quantidadeLinhasListaFixa(
            QUANTIDADE_ITENS_TELA
        );
        dados.itemSelecionado = LINHA_FIXA_SELECAO_LISTA;
        char repouso[12];
        formatarRepousoTft(
            configuracoesUsuario.repousoTftMinutos,
            repouso,
            sizeof(repouso)
        );
        for (uint8_t linha = 0; linha < dados.quantidadeItens; ++linha) {
            size_t item = 0;
            if (!obterIndiceLinhaListaFixa(
                    indiceConfiguracaoSelecionada,
                    QUANTIDADE_ITENS_TELA,
                    linha,
                    item
                )) {
                continue;
            }
            if (item == 0) {
                preencherItemConfiguracao(
                    dados.itens[linha],
                    "REPOUSO DO TFT",
                    "Som e alarmes continuam ativos",
                    repouso
                );
            } else {
                preencherItemConfiguracao(
                    dados.itens[linha],
                    "COR DA INTERFACE",
                    "Paleta aplicada a todas as telas",
                    nomeTemaTftCurto(configuracoesUsuario.temaTft)
                );
            }
        }
    } else if (modoInterface == ModoInterface::CONFIGURACOES_SOM) {
        strlcpy(dados.titulo, "SOM", sizeof(dados.titulo));
        constexpr uint8_t QUANTIDADE_ITENS_SOM = 3;
        dados.quantidadeItens = quantidadeLinhasListaFixa(
            QUANTIDADE_ITENS_SOM
        );
        dados.itemSelecionado = LINHA_FIXA_SELECAO_LISTA;
        char atenuacao[12];
        for (uint8_t linha = 0; linha < dados.quantidadeItens; linha++) {
            size_t indice = 0;
            if (!obterIndiceLinhaListaFixa(
                    indiceConfiguracaoSelecionada,
                    QUANTIDADE_ITENS_SOM,
                    linha,
                    indice
                )) {
                continue;
            }
            formatarAtenuacaoFonte(
                obterAtenuacaoFonte(
                    configuracoesUsuario,
                    static_cast<FonteAtenuacao>(indice)
                ),
                atenuacao,
                sizeof(atenuacao)
            );
            preencherItemConfiguracao(
                dados.itens[linha],
                nomeFonteAtenuacao(
                    static_cast<FonteAtenuacao>(indice)
                ),
                "Redução adicional da fonte",
                atenuacao
            );
        }
    } else {
        dados.vista = VistaConfiguracoes::VALOR;
        if (modoInterface == ModoInterface::AJUSTE_HORA) {
            strlcpy(dados.titulo, "AJUSTAR HORA", sizeof(dados.titulo));
            strlcpy(
                dados.rotulo,
                campoHoraEmAjuste == 0 ? "HORAS" : "MINUTOS",
                sizeof(dados.rotulo)
            );
            snprintf(
                dados.valor,
                sizeof(dados.valor),
                "%02u:%02u",
                horaEmAjuste,
                minutoEmAjuste
            );
            strlcpy(
                dados.ajuda,
                "A gira: campo · B gira: valor",
                sizeof(dados.ajuda)
            );
        } else if (
            modoInterface == ModoInterface::CONFIGURAR_REPOUSO_TFT
        ) {
            strlcpy(dados.titulo, "REPOUSO DO TFT", sizeof(dados.titulo));
            strlcpy(dados.rotulo, "TEMPO SEM USO", sizeof(dados.rotulo));
            formatarRepousoTft(
                repousoTftEmAjuste,
                dados.valor,
                sizeof(dados.valor)
            );
            strlcpy(
                dados.ajuda,
                "B gira: altera · A confirma",
                sizeof(dados.ajuda)
            );
        } else if (
            modoInterface == ModoInterface::CONFIGURAR_TEMA_TFT
        ) {
            strlcpy(dados.titulo, "COR DA INTERFACE", sizeof(dados.titulo));
            strlcpy(dados.rotulo, "PRÉVIA", sizeof(dados.rotulo));
            strlcpy(
                dados.valor,
                nomeTemaTft(temaTftEmAjuste),
                sizeof(dados.valor)
            );
            strlcpy(
                dados.ajuda,
                "B gira: prévia · A confirma",
                sizeof(dados.ajuda)
            );
        } else {
            snprintf(
                dados.titulo,
                sizeof(dados.titulo),
                "ATENUAÇÃO %s",
                nomeFonteAtenuacao(
                    static_cast<FonteAtenuacao>(
                        indiceConfiguracaoSelecionada
                    )
                )
            );
            strlcpy(
                dados.rotulo,
                nomeFonteAtenuacao(
                    static_cast<FonteAtenuacao>(
                        indiceConfiguracaoSelecionada
                    )
                ),
                sizeof(dados.rotulo)
            );
            formatarAtenuacaoFonte(
                atenuacaoSomEmAjusteDb,
                dados.valor,
                sizeof(dados.valor)
            );
            strlcpy(
                dados.ajuda,
                "B gira: ajusta · A salva",
                sizeof(dados.ajuda)
            );
        }
    }

    mostrarConfiguracoes(dados);
}

void processarControlesConfiguracoes(
    const LeituraControles& leitura
) {
    const bool emLista =
        modoInterface == ModoInterface::LISTA_CONFIGURACOES ||
        modoInterface == ModoInterface::CONFIGURACOES_RELOGIO ||
        modoInterface == ModoInterface::CONFIGURACOES_TELA ||
        modoInterface == ModoInterface::CONFIGURACOES_SOM;

    if (leitura.cliqueNavegacaoDetectado) {
        if (modoInterface == ModoInterface::LISTA_CONFIGURACOES) {
            voltarAoMenuPrincipalPelasConfiguracoes();
        } else if (modoInterface == ModoInterface::CONFIGURACOES_RELOGIO ||
                   modoInterface == ModoInterface::CONFIGURACOES_TELA ||
                   modoInterface == ModoInterface::CONFIGURACOES_SOM) {
            const uint8_t itemPai =
                modoInterface == ModoInterface::CONFIGURACOES_RELOGIO
                    ? 0
                    : (modoInterface == ModoInterface::CONFIGURACOES_TELA
                        ? 1
                        : 2);
            modoInterface = ModoInterface::LISTA_CONFIGURACOES;
            indiceConfiguracaoSelecionada = itemPai;
            apresentarConfiguracoes();
        } else {
            if (modoInterface == ModoInterface::CONFIGURAR_TEMA_TFT) {
                configurarTemaInterfaceTft(temaTftAntesDaPrevia);
            }
            if (modoInterface == ModoInterface::AJUSTE_HORA) {
                retornarDoAjusteHora();
                return;
            } else if (
                modoInterface == ModoInterface::CONFIGURAR_ATENUACAO_SOM
            ) {
                modoInterface = ModoInterface::CONFIGURACOES_SOM;
            } else {
                modoInterface = ModoInterface::CONFIGURACOES_TELA;
            }
            apresentarConfiguracoes();
        }
        return;
    }

    if (emLista && leitura.deslocamentoEncoderVolume != 0) {
        const long quantidade =
            modoInterface == ModoInterface::LISTA_CONFIGURACOES
                ? 6L
                : modoInterface == ModoInterface::CONFIGURACOES_SOM
                    ? 3L
                    : modoInterface == ModoInterface::CONFIGURACOES_RELOGIO
                        ? 7L
                        : 2L;
        long novo =
            (static_cast<long>(indiceConfiguracaoSelecionada) +
                leitura.deslocamentoEncoderVolume) % quantidade;
        if (novo < 0) {
            novo += quantidade;
        }
        indiceConfiguracaoSelecionada = static_cast<uint8_t>(novo);
        apresentarConfiguracoes();
    } else if (
        modoInterface == ModoInterface::AJUSTE_HORA &&
        leitura.deslocamentoEncoderVolume != 0
    ) {
        campoHoraEmAjuste = campoHoraEmAjuste == 0 ? 1 : 0;
        apresentarConfiguracoes();
    }

    if (
        modoInterface == ModoInterface::CONFIGURACOES_RELOGIO &&
        leitura.deslocamentoEncoderNavegacao != 0
    ) {
        if (indiceConfiguracaoSelecionada == 1) {
            const bool novaSincronizacao =
                alternarBooleanoPorDetentes(
                    configuracoesUsuario.sincronizacaoAutomatica,
                    leitura.deslocamentoEncoderNavegacao
                );
            if (
                novaSincronizacao !=
                configuracoesUsuario.sincronizacaoAutomatica
            ) {
                configuracoesUsuario.sincronizacaoAutomatica =
                    novaSincronizacao;
                configurarSincronizacaoAutomaticaRelogio(
                    novaSincronizacao
                );
                salvarPreferenciasInterface();
            }
        } else if (indiceConfiguracaoSelecionada == 2) {
            configuracoesUsuario.intervaloProtecaoNixieMin =
                deslocarOpcaoCircular(
                    configuracoesUsuario.intervaloProtecaoNixieMin,
                    leitura.deslocamentoEncoderNavegacao,
                    OPCOES_INTERVALO_PROTECAO_NIXIE_MIN,
                    sizeof(OPCOES_INTERVALO_PROTECAO_NIXIE_MIN) /
                        sizeof(OPCOES_INTERVALO_PROTECAO_NIXIE_MIN[0]),
                    3
                );
            configurarProtecaoCatodosNixie(
                configuracoesUsuario.intervaloProtecaoNixieMin,
                configuracoesUsuario.duracaoProtecaoNixieMs
            );
            salvarPreferenciasInterface();
        } else if (indiceConfiguracaoSelecionada == 3) {
            configuracoesUsuario.duracaoProtecaoNixieMs =
                deslocarOpcaoCircular(
                    configuracoesUsuario.duracaoProtecaoNixieMs,
                    leitura.deslocamentoEncoderNavegacao,
                    OPCOES_DURACAO_PROTECAO_NIXIE_MS,
                    sizeof(OPCOES_DURACAO_PROTECAO_NIXIE_MS) /
                        sizeof(OPCOES_DURACAO_PROTECAO_NIXIE_MS[0]),
                    1
                );
            configurarProtecaoCatodosNixie(
                configuracoesUsuario.intervaloProtecaoNixieMin,
                configuracoesUsuario.duracaoProtecaoNixieMs
            );
            salvarPreferenciasInterface();
        } else if (indiceConfiguracaoSelecionada == 4) {
            ajustarTempoAcesoNixie(
                leitura.deslocamentoEncoderNavegacao
            );
        } else if (indiceConfiguracaoSelecionada == 5) {
            ajustarTempoApagadoNixie(
                leitura.deslocamentoEncoderNavegacao
            );
        } else if (indiceConfiguracaoSelecionada == 6) {
            ajustarIntervaloBcdNixie(
                leitura.deslocamentoEncoderNavegacao
            );
        }
        apresentarConfiguracoes();
    }

    if (!emLista && leitura.deslocamentoEncoderNavegacao != 0) {
        long deslocamento = leitura.deslocamentoEncoderNavegacao;
        if (modoInterface == ModoInterface::AJUSTE_HORA) {
            if (campoHoraEmAjuste == 0) {
                long valor = (horaEmAjuste + deslocamento) % 24;
                if (valor < 0) valor += 24;
                horaEmAjuste = static_cast<uint8_t>(valor);
            } else {
                long valor = (minutoEmAjuste + deslocamento) % 60;
                if (valor < 0) valor += 60;
                minutoEmAjuste = static_cast<uint8_t>(valor);
            }
        } else if (
            modoInterface == ModoInterface::CONFIGURAR_REPOUSO_TFT
        ) {
            constexpr long quantidade =
                sizeof(OPCOES_REPOUSO_TFT) /
                sizeof(OPCOES_REPOUSO_TFT[0]);
            long indice =
                (indiceOpcaoRepouso(repousoTftEmAjuste) +
                    deslocamento) % quantidade;
            if (indice < 0) indice += quantidade;
            repousoTftEmAjuste = OPCOES_REPOUSO_TFT[indice];
        } else if (modoInterface == ModoInterface::CONFIGURAR_TEMA_TFT) {
            long tema =
                (static_cast<long>(temaTftEmAjuste) + deslocamento) %
                QUANTIDADE_TEMAS_TFT;
            if (tema < 0) tema += QUANTIDADE_TEMAS_TFT;
            temaTftEmAjuste = static_cast<TemaUiTft>(tema);
            configurarTemaInterfaceTft(temaTftEmAjuste);
        } else if (
            modoInterface == ModoInterface::CONFIGURAR_ATENUACAO_SOM
        ) {
            atenuacaoSomEmAjusteDb = static_cast<uint8_t>(constrain(
                static_cast<long>(atenuacaoSomEmAjusteDb) + deslocamento,
                0L,
                static_cast<long>(ATENUACAO_MAXIMA_DB)
            ));
        }
        apresentarConfiguracoes();
    }

    if (!leitura.cliqueVolumeDetectado) {
        return;
    }

    if (modoInterface == ModoInterface::LISTA_CONFIGURACOES) {
        switch (indiceConfiguracaoSelecionada) {
            case 0:
                modoInterface = ModoInterface::CONFIGURACOES_RELOGIO;
                indiceConfiguracaoSelecionada = 0;
                break;
            case 1:
                modoInterface = ModoInterface::CONFIGURACOES_TELA;
                indiceConfiguracaoSelecionada = 0;
                break;
            case 2:
                modoInterface = ModoInterface::CONFIGURACOES_SOM;
                indiceConfiguracaoSelecionada = 0;
                break;
            case 3:
                retornoUtilitario = RetornoUtilitario::CONFIGURACOES;
                entrarMenuContextoFm();
                return;
            case 4:
                entrarMenuContextoWeb();
                return;
            default:
                retornoUtilitario = RetornoUtilitario::CONFIGURACOES;
                modoInterface = ModoInterface::STATUS_SISTEMA;
                apresentarStatusSistema();
                return;
        }
    } else if (modoInterface == ModoInterface::CONFIGURACOES_RELOGIO) {
        if (indiceConfiguracaoSelecionada == 0) {
            struct tm dataHora = {};
            if (obterDataHoraLocal(dataHora)) {
                horaEmAjuste = dataHora.tm_hour;
                minutoEmAjuste = dataHora.tm_min;
            }
            campoHoraEmAjuste = 0;
            modoInterface = ModoInterface::AJUSTE_HORA;
        }
    } else if (modoInterface == ModoInterface::CONFIGURACOES_TELA) {
        if (indiceConfiguracaoSelecionada == 0) {
            repousoTftEmAjuste =
                configuracoesUsuario.repousoTftMinutos;
            modoInterface = ModoInterface::CONFIGURAR_REPOUSO_TFT;
        } else {
            temaTftEmAjuste = configuracoesUsuario.temaTft;
            temaTftAntesDaPrevia = configuracoesUsuario.temaTft;
            modoInterface = ModoInterface::CONFIGURAR_TEMA_TFT;
        }
    } else if (modoInterface == ModoInterface::CONFIGURACOES_SOM) {
        atenuacaoSomEmAjusteDb = obterAtenuacaoFonte(
            configuracoesUsuario,
            static_cast<FonteAtenuacao>(
                indiceConfiguracaoSelecionada
            )
        );
        modoInterface = ModoInterface::CONFIGURAR_ATENUACAO_SOM;
    } else if (modoInterface == ModoInterface::AJUSTE_HORA) {
        if (ajustarHoraLocalRelogio(horaEmAjuste, minutoEmAjuste)) {
            retornarDoAjusteHora();
            return;
        }
    } else if (
        modoInterface == ModoInterface::CONFIGURAR_REPOUSO_TFT
    ) {
        configuracoesUsuario.repousoTftMinutos = repousoTftEmAjuste;
        momentoUltimaAtividadeTftMs = millis();
        salvarPreferenciasInterface();
        modoInterface = ModoInterface::CONFIGURACOES_TELA;
        indiceConfiguracaoSelecionada = 0;
    } else if (modoInterface == ModoInterface::CONFIGURAR_TEMA_TFT) {
        configuracoesUsuario.temaTft = temaTftEmAjuste;
        salvarPreferenciasInterface();
        modoInterface = ModoInterface::CONFIGURACOES_TELA;
        indiceConfiguracaoSelecionada = 1;
    } else if (
        modoInterface == ModoInterface::CONFIGURAR_ATENUACAO_SOM
    ) {
        aplicarAtenuacaoFonte(
            configuracoesUsuario,
            static_cast<FonteAtenuacao>(
                indiceConfiguracaoSelecionada
            ),
            atenuacaoSomEmAjusteDb,
            volumeAtual
        );
        salvarPreferenciasInterface();
        modoInterface = ModoInterface::CONFIGURACOES_SOM;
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

void voltarAoMenuPrincipalPeloChime() {
    encerrarPreviaConfiguracaoChime();
    erroPersistenciaChime = false;
    if (retornoUtilitario == RetornoUtilitario::CONTEXTO_RELOGIO) {
        retornoUtilitario = RetornoUtilitario::MENU_PRINCIPAL;
        entrarMenuContextoRelogio(2);
        return;
    }
    modoInterface = ModoInterface::SELECAO_FONTE;
    itemMenuPrincipalEmSelecao = ItemMenuPrincipal::CHIMES;
    apresentarFonteEmSelecao();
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
                "CHIME ATIVO",
                "Toques automáticos",
                configuracaoChimeEmEdicao.ativo ? "SIM" : "NÃO"
            );
            return;
        case CampoConfiguracaoChime::PERIODICIDADE:
            snprintf(
                valor,
                sizeof(valor),
                "%u MIN",
                configuracaoChimeEmEdicao.intervaloMinutos
            );
            preencherItemConfiguracao(
                item,
                "PERIODICIDADE",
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
                "ARQUIVO DFPLAYER",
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
                "VOLUME DO CHIME",
                "Escala direta de 1 a 21",
                valor
            );
            return;
        case CampoConfiguracaoChime::SILENCIO_NOTURNO:
            preencherItemConfiguracao(
                item,
                "SILÊNCIO NOTURNO",
                "Bloqueia toques no intervalo",
                configuracaoChimeEmEdicao.silencioNoturno
                    ? "SIM"
                    : "NÃO"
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
                "INÍCIO DO SILÊNCIO",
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
                "FIM DO SILÊNCIO",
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
    strlcpy(dados.titulo, "CHIME", sizeof(dados.titulo));
    strlcpy(
        dados.indicadorTopoDireito,
        "A: ENTRA · B: VOLTA",
        sizeof(dados.indicadorTopoDireito)
    );

    if (modoInterface == ModoInterface::LISTA_CHIME) {
        dados.vista = VistaConfiguracoes::LISTA;
        dados.quantidadeItens = quantidadeLinhasListaFixa(
            QUANTIDADE_CAMPOS_CHIME
        );
        dados.itemSelecionado = LINHA_FIXA_SELECAO_LISTA;
        for (uint8_t linha = 0; linha < dados.quantidadeItens; linha++) {
            size_t indice = 0;
            if (!obterIndiceLinhaListaFixa(
                    indiceChimeSelecionado,
                    QUANTIDADE_CAMPOS_CHIME,
                    linha,
                    indice
                )) {
                continue;
            }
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
                strlcpy(dados.rotulo, "CHIME ATIVO", sizeof(dados.rotulo));
                strlcpy(
                    dados.valor,
                    configuracaoChimeEmEdicao.ativo ? "SIM" : "NÃO",
                    sizeof(dados.valor)
                );
                strlcpy(dados.ajuda, "B gira: altera", sizeof(dados.ajuda));
                break;
            case CampoConfiguracaoChime::PERIODICIDADE:
                strlcpy(dados.rotulo, "PERIODICIDADE", sizeof(dados.rotulo));
                snprintf(
                    dados.valor,
                    sizeof(dados.valor),
                    "%u MIN",
                    configuracaoChimeEmEdicao.intervaloMinutos
                );
                strlcpy(
                    dados.ajuda,
                    "Opções: 1, 5, 15, 30 e 60 min",
                    sizeof(dados.ajuda)
                );
                break;
            case CampoConfiguracaoChime::ARQUIVO_DFPLAYER:
                strlcpy(dados.rotulo, "ARQUIVO DFPLAYER", sizeof(dados.rotulo));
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
                strlcpy(dados.rotulo, "VOLUME DO CHIME", sizeof(dados.rotulo));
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
                strlcpy(dados.rotulo, "SILÊNCIO NOTURNO", sizeof(dados.rotulo));
                strlcpy(
                    dados.valor,
                    configuracaoChimeEmEdicao.silencioNoturno
                        ? "SIM"
                        : "NÃO",
                    sizeof(dados.valor)
                );
                strlcpy(dados.ajuda, "B gira: altera", sizeof(dados.ajuda));
                break;
            case CampoConfiguracaoChime::INICIO_SILENCIO:
                strlcpy(dados.rotulo, "INÍCIO DO SILÊNCIO", sizeof(dados.rotulo));
                snprintf(
                    dados.valor,
                    sizeof(dados.valor),
                    "%02u:00",
                    configuracaoChimeEmEdicao.inicioSilencioHora
                );
                strlcpy(dados.ajuda, "B gira: ajusta a hora", sizeof(dados.ajuda));
                break;
            case CampoConfiguracaoChime::FIM_SILENCIO:
                strlcpy(dados.rotulo, "FIM DO SILÊNCIO", sizeof(dados.rotulo));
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
            voltarAoMenuPrincipalPeloChime();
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
            long novo =
                (static_cast<long>(indiceChimeSelecionado) +
                    leitura.deslocamentoEncoderVolume) %
                QUANTIDADE_CAMPOS_CHIME;
            if (novo < 0) {
                novo += QUANTIDADE_CAMPOS_CHIME;
            }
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

bool interfaceEmEdicao() {
    switch (modoInterface) {
        case ModoInterface::AJUSTE_HORA:
        case ModoInterface::CONFIGURAR_REPOUSO_TFT:
        case ModoInterface::CONFIGURAR_TEMA_TFT:
        case ModoInterface::CONFIGURAR_ATENUACAO_SOM:
        case ModoInterface::EDITOR_ALARME:
        case ModoInterface::EDITOR_CAMPO_ALARME:
        case ModoInterface::DIAS_ALARME:
        case ModoInterface::DATA_ALARME:
        case ModoInterface::NOME_ALARME:
        case ModoInterface::CONFIRMAR_SAIDA_ALARME:
        case ModoInterface::AVISO_ALARME_SALVO:
        case ModoInterface::CONFIRMAR_EXCLUSAO_ALARME:
        case ModoInterface::CONFIGURAR_CHIME:
        case ModoInterface::AJUSTE_BRILHO_NIXIE:
        case ModoInterface::FM_EDITOR_AJUSTE:
            return true;
        default:
            return false;
    }
}

void processarRepousoTft() {
    if (
        tftEmRepouso ||
        configuracoesUsuario.repousoTftMinutos == 0
    ) {
        return;
    }

    if (interfaceEmEdicao()) {
        // O editor nunca é descartado nem apagado por inatividade. Ao sair
        // dele, o temporizador recomeça do zero.
        momentoUltimaAtividadeTftMs = millis();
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

void acordarTftDoRepouso() {
    if (!tftEmRepouso || sistemaDesligado) {
        return;
    }

    tftEmRepouso = false;
    momentoUltimaAtividadeTftMs = millis();
    configurarTftLigado(true);
    // Garante resposta também no modo de contingência sem tarefa dedicada.
    processarDisplay();
    Serial.println("TFT acordado por pressao longa do botao A.");
}

// =====================================================
// Interface local de alarmes — editor por foco
// =====================================================

namespace {

void encerrarPreviaAlarme();

const char* nomeFonteAlarme(FonteAlarmeConfiguravel fonte) {
    switch (fonte) {
        case FonteAlarmeConfiguravel::RADIO_FM:
            return "RÁDIO FM";
        case FonteAlarmeConfiguravel::RADIO_WEB:
            return "RÁDIO WEB";
        case FonteAlarmeConfiguravel::DFPLAYER:
            return "DFPLAYER";
        case FonteAlarmeConfiguravel::SOM_PADRAO:
            return "SOM PADRÃO";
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
        strlcpy(destino, "SEG-SEX", tamanho);
        return;
    }
    if (mascara == 0b01000001) {
        strlcpy(destino, "FIM DE SEMANA", tamanho);
        return;
    }
    if (mascara == 0b01111111) {
        strlcpy(destino, "TODOS OS DIAS", tamanho);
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
        strlcpy(destino, "NENHUM DIA", tamanho);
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
    const char* fonte = "SEM ÁUDIO";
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
    dados.quantidadeItens = quantidadeLinhasListaFixa(total);
    dados.itemSelecionado = LINHA_FIXA_SELECAO_LISTA;
    for (uint8_t linha = 0; linha < dados.quantidadeItens; linha++) {
        size_t indice = 0;
        if (!obterIndiceLinhaListaFixa(
                indiceAlarmeSelecionado,
                total,
                linha,
                indice
            )) {
            continue;
        }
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
            strlcpy(item.valor, "CRIAR", sizeof(item.valor));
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
            alarme.ativo ? "ATIVO" : "OFF",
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
            "SALVAR",
            "DESCARTAR",
            "CONTINUAR EDITANDO"
        };
        strlcpy(
            dados.rotuloCampo,
            "ALTERAÇÕES PENDENTES",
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
                ? "NÃO FOI POSSÍVEL SALVAR · RASCUNHO MANTIDO"
                : "A gira: opção · A confirma · B descarta",
            sizeof(dados.ajudaCampo)
        );
        mostrarConfiguracaoAlarmes(dados);
        return;
    }

    if (modoInterface == ModoInterface::AVISO_ALARME_SALVO) {
        strlcpy(
            dados.rotuloCampo,
            "ALARME",
            sizeof(dados.rotuloCampo)
        );
        strlcpy(
            dados.valorCampo,
            "SALVO",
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
            "DATA ÚNICA",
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
                ? "DATA/HORA DEVE ESTAR NO FUTURO"
                : "A gira: campo · B altera · A confirma",
            sizeof(dados.ajudaCampo)
        );
        mostrarConfiguracaoAlarmes(dados);
        return;
    }

    switch (campo) {
        case CampoEditorAlarme::HORA:
            strlcpy(dados.rotuloCampo, "HORÁRIO", sizeof(dados.rotuloCampo));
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
            strlcpy(dados.rotuloCampo, "REPETIÇÃO", sizeof(dados.rotuloCampo));
            if (modoInterface == ModoInterface::EDITOR_CAMPO_ALARME) {
                static constexpr const char* OPCOES[] = {
                    "SEG-SEX",
                    "SÁB-DOM",
                    "TODOS",
                    "PERSONALIZADO",
                    "DATA ÚNICA"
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
            strlcpy(dados.rotuloCampo, "FONTE", sizeof(dados.rotuloCampo));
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
            strlcpy(dados.rotuloCampo, "ARQUIVO DFPLAYER", sizeof(dados.rotuloCampo));
            SomDfPlayer som;
            if (obterSomDfPlayer(alarmeExibido.somDfPlayer, som)) {
                snprintf(
                    dados.valorCampo,
                    sizeof(dados.valorCampo),
                    "%03u.MP3",
                    som.numero
                );
            } else {
                strlcpy(dados.valorCampo, "INDISPONÍVEL", sizeof(dados.valorCampo));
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
            strlcpy(dados.rotuloCampo, "VOLUME DO ALARME", sizeof(dados.rotuloCampo));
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
            strlcpy(dados.rotuloCampo, "TEMPO MÁXIMO", sizeof(dados.rotuloCampo));
            snprintf(dados.valorCampo, sizeof(dados.valorCampo), "%u MIN", alarmeExibido.duracaoMinutos);
            strlcpy(
                dados.ajudaCampo,
                modoInterface == ModoInterface::EDITOR_CAMPO_ALARME
                    ? "B gira: duração · A confirma · B clique cancela"
                    : "A pressiona para editar",
                sizeof(dados.ajudaCampo)
            );
            break;
        case CampoEditorAlarme::ATIVO:
            strlcpy(dados.rotuloCampo, "ATIVO", sizeof(dados.rotuloCampo));
            strlcpy(dados.valorCampo, alarmeExibido.ativo ? "SIM" : "NÃO", sizeof(dados.valorCampo));
            strlcpy(
                dados.ajudaCampo,
                modoInterface == ModoInterface::EDITOR_CAMPO_ALARME
                    ? "B gira: SIM/NÃO · A confirma · B clique cancela"
                    : "A pressiona para editar",
                sizeof(dados.ajudaCampo)
            );
            break;
        case CampoEditorAlarme::NOME:
            strlcpy(dados.rotuloCampo, "NOME", sizeof(dados.rotuloCampo));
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
            strlcpy(dados.rotuloCampo, "AÇÃO", sizeof(dados.rotuloCampo));
            strlcpy(dados.valorCampo, "EXCLUIR ALARME", sizeof(dados.valorCampo));
            strlcpy(dados.ajudaCampo, "A pressiona · exige confirmação", sizeof(dados.ajudaCampo));
            break;
    }

    mostrarConfiguracaoAlarmes(dados);
}

void encerrarInterfaceAlarmes() {
    encerrarPreviaAlarme();
    erroPersistenciaAlarme = false;
    if (retornoUtilitario == RetornoUtilitario::CONTEXTO_RELOGIO) {
        retornoUtilitario = RetornoUtilitario::MENU_PRINCIPAL;
        entrarMenuContextoRelogio(1);
        return;
    }
    modoInterface = ModoInterface::SELECAO_FONTE;
    itemMenuPrincipalEmSelecao = ItemMenuPrincipal::ALARMES;
    apresentarFonteEmSelecao();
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
                long novo =
                    (static_cast<long>(indiceAlarmeSelecionado) +
                        leitura.deslocamentoEncoderVolume) % total;
                if (novo < 0) {
                    novo += total;
                }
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
        long novo =
            (static_cast<long>(indiceCampoAlarme) +
                leitura.deslocamentoEncoderVolume) %
            quantidadeCampos;
        if (novo < 0) {
            novo += quantidadeCampos;
        }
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

void alternarDesligamentoSistema() {
    if (sistemaDesligado) {
        religarSistemaNoRelogio();
    } else {
        desligarSistemaMantendoRelogioNixie();
    }
}

void processarSistemaDesligado(const LeituraControles& leitura) {
    const bool solicitouSilencioChime =
        leitura.deslocamentoEncoderNavegacao != 0 ||
        leitura.cliqueVolumeDetectado ||
        leitura.cliqueNavegacaoDetectado;

    // RTC, Nixies, alarmes e chimes formam o núcleo que continua ativo. O
    // DFPlayer precisa ser processado para que o BUSY encerre corretamente um
    // chime, e os alarmes podem acordar temporariamente a fonte configurada.
    processarDfPlayer();
    processarRelogio();
    processarNixies();
    processarAgendamentoAlarmes();
    processarChimeHorario();

    // Desligado continua sendo um modo de relógio. Fora de um alarme, o giro
    // de A ajusta diretamente as Nixies sem acordar ou renderizar o TFT.
    if (
        !alarmeEmExecucao &&
        leitura.deslocamentoEncoderVolume != 0
    ) {
        ajustarBrilhoNixie(
            leitura.deslocamentoEncoderVolume
        );
    }

    if (alarmeEmExecucao) {
        if (leitura.cliqueNavegacaoDetectado) {
            cancelarCadeiaSonecaAlarme();
            finalizarExecucaoAlarme(true, true);
        } else if (leitura.cliqueVolumeDetectado) {
            agendarSonecaAlarme();
        } else {
            if (leitura.deslocamentoEncoderVolume != 0) {
                processarAjusteVolume(
                    leitura.deslocamentoEncoderVolume
                );
            }
            processarExecucaoAlarme();
        }

        if (alarmeEmExecucao) {
            if (alarmeAtualUsaRadioWeb()) {
                supervisionarWifi();
            } else if (alarmeAtualUsaRadioFm()) {
                processarRadioFm();
            }
            atualizarIndicadorEstadoAudio();
            return;
        }
    }

    // A ou B durante o alarme pode religar o equipamento no modo Relógio.
    // Nesse caso, não execute o fechamento normal do modo Desligado abaixo.
    if (!sistemaDesligado) {
        return;
    }

    if (chimeEmExecucao) {
        if (solicitouSilencioChime) {
            finalizarChimeHorario();
        } else {
            return;
        }
    }

    // Um evento pode ter acordado Rádio Web/FM apenas durante sua execução.
    // Depois que ele termina, as fontes voltam ao standby sem passar pelo
    // estado nem pela interface do Relógio.
    if (
        estadoEquipamento != EstadoEquipamento::DESLIGADO ||
        ativacaoRadioPendente ||
        ativacaoRadioFmPendente
    ) {
        colocarFontesSistemaEmStandby();
        estadoEquipamento = EstadoEquipamento::DESLIGADO;
        modoInterface = ModoInterface::REPOUSO;
        barraVolumeVisivel = false;
    }
    apagarIndicadorLed();
    tftEmRepouso = true;
    configurarTftLigado(false);
}

void desligarSistemaMantendoRelogioNixie() {
    if (sistemaDesligado) {
        return;
    }

    sistemaDesligado = true;
    tftEmRepouso = true;
    configurarTftLigado(false);
    // Garante a aplicação também quando a tarefa dedicada do display não
    // pôde ser criada e o firmware opera no modo de contingência pelo loop.
    processarDisplay();

    // Um alarme em curso continua tocando, mas ao terminar deve retornar ao
    // estado Desligado em vez de restaurar a fonte anterior.
    if (alarmeEmExecucao) {
        estadoAntesDoAlarme = EstadoEquipamento::DESLIGADO;
    }

    // Um alarme conserva seu caminho até o fim. O chime usa saída direta do
    // DFPlayer, portanto as fontes normais podem entrar em standby sem
    // interrompê-lo.
    if (!alarmeEmExecucao) {
        if (!chimeEmExecucao) {
            finalizarPreviaChime();
        }
        colocarFontesSistemaEmStandby();
        estadoEquipamento = EstadoEquipamento::DESLIGADO;
        modoInterface = ModoInterface::REPOUSO;
        barraVolumeVisivel = false;
    }
    Serial.println(
        "Sistema desligado; RTC e relogio Nixie permanecem ativos."
    );
}

void religarSistemaNoRelogio() {
    if (!sistemaDesligado) {
        return;
    }

    sistemaDesligado = false;
    if (alarmeEmExecucao) {
        estadoAntesDoAlarme = EstadoEquipamento::RELOGIO;
        tftEmRepouso = false;
        momentoUltimaAtividadeTftMs = millis();
        configurarTftLigado(true);
        processarDisplay();
        Serial.println("Sistema religado durante alarme.");
        return;
    }
    modoInterface = ModoInterface::REPOUSO;
    estadoEquipamento = EstadoEquipamento::RELOGIO;
    barraVolumeVisivel = false;
    tftEmRepouso = false;
    momentoUltimaAtividadeTftMs = millis();
    configurarTftLigado(true);
    mostrarTelaRelogio();
    processarDisplay();
    Serial.println("Sistema religado no modo Relogio.");
}

void entrarEstadoRelogio() {
    if (chimeEmExecucao) {
        finalizarChimeHorario();
    }
    finalizarPreviaChime();

    modoInterface = ModoInterface::REPOUSO;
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
            "NENHUMA RÁDIO CADASTRADA · USE A INTERFACE WEB"
        );
        return;
    }

    bool saindoDoRadioFm =
        estadoEquipamento == EstadoEquipamento::RADIO_FM;

    mostrarMensagem("INICIANDO RÁDIO WEB...");
    ativacaoRadioPendente = true;
    ativacaoRadioFmPendente = false;
    navegacaoFmDurantePowerDown = 0;
    momentoNavegacaoFmDurantePowerDownUs = 0;
    sequenciaNavegacaoFmDurantePowerDown = 0;
    estadoEquipamento = EstadoEquipamento::RELOGIO;
    modoInterface = ModoInterface::REPOUSO;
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
        "PREPARANDO ÁUDIO E CONECTANDO WI-FI..."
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
            "CONECTANDO AO WI-FI..."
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
    modoInterface = ModoInterface::REPOUSO;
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
        if (configuracoesUsuario.radioFm.sintoniaPorScanner) {
            navegarRadioFm(
                navegacaoFmDurantePowerDown,
                momentoNavegacaoFmDurantePowerDownUs,
                sequenciaNavegacaoFmDurantePowerDown
            );
        } else {
            sintonizarPassosRadioFm(
                navegacaoFmDurantePowerDown,
                configuracoesUsuario.radioFm.passoSintonia10kHz,
                momentoNavegacaoFmDurantePowerDownUs,
                sequenciaNavegacaoFmDurantePowerDown
            );
        }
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
        mostrarMensagem("FALHA NO CHAVEAMENTO DE ÁUDIO");
        return;
    }

    reativarServidorWeb();

    estadoEquipamento = EstadoEquipamento::RADIO_WEB;
    ativacaoRadioPendente = false;
    modoInterface = ModoInterface::REPOUSO;
    barraVolumeVisivel = false;
    configurarDetalhesRadioWeb(false);

    solicitarReproducaoRadio(indiceRadioAtual);

    Serial.println("Estado do equipamento: Radio Web.");
}

void entrarModoSelecaoRadio() {
    if (!sincronizarRadioAtualComCatalogo()) {
        mostrarMensagem(
            "NENHUMA RÁDIO CADASTRADA · USE A INTERFACE WEB"
        );
        return;
    }

    modoInterface = ModoInterface::SELECAO_RADIO;
    configurarDetalhesRadioWeb(false);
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
    modoInterface = ModoInterface::REPOUSO;
    configurarDetalhesRadioWeb(false);
    barraVolumeVisivel = false;

    if (indiceRadioEmSelecao == indiceRadioAtual) {
        atualizarDisplayEstadoAudio(true);
    } else {
        solicitarReproducaoRadio(indiceRadioEmSelecao);
    }

    Serial.println("Radio confirmada; modo: repouso.");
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

    long novoIndice =
        indiceRadioEmSelecao + deslocamentoEncoder;

    // O resto preserva todos os passos e mantém a navegação circular.
    novoIndice %= quantidadeRadios;

    if (novoIndice < 0) {
        novoIndice += quantidadeRadios;
    }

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
// Retorno automático da navegação para o repouso
// =====================================================

void cancelarSelecaoRadio() {
    modoInterface = ModoInterface::REPOUSO;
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
        "Seleção cancelada por inatividade; modo: repouso"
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

    mostrarMensagem("WI-FI PRONTO · ABRINDO ESTAÇÃO...");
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
        modoInterface != ModoInterface::REPOUSO ||
        barraVolumeVisivel
    ) {
        return;
    }

    switch (statusAudio.estado) {
        case EstadoAudio::CONECTANDO:
            mostrarMensagem("CONECTANDO À ESTAÇÃO...");
            break;

        case EstadoAudio::BUFFERIZANDO:
            mostrarMensagem("BUFFERIZANDO ÁUDIO...");
            break;

        case EstadoAudio::TOCANDO:
        case EstadoAudio::DEGRADADO:
            mostrarRadioNoDisplay(indiceRadioAtual);
            break;

        case EstadoAudio::RECONECTANDO:
            mostrarMensagem("RECONECTANDO À ESTAÇÃO...");
            break;

        case EstadoAudio::ERRO:
            mostrarMensagem("FALHA AO ABRIR A ESTAÇÃO");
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
        modoInterface != ModoInterface::REPOUSO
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
