#ifndef DISPLAY_RADIO_H
#define DISPLAY_RADIO_H

#include <Arduino.h>

#include "src/nucleo/configuracao.h"
#include "src/nucleo/configuracoes_usuario.h"
#include "src/nucleo/layout_relogio.h"
#include "src/rede/previsao_clima.h"

void iniciarDisplay();

// Mantem a splash intacta durante o boot e libera a primeira tela somente
// depois que os demais modulos terminarem a inicializacao.
void finalizarSplashDisplay();

void mostrarConfiguracaoWifi(
    const String& nomeRede,
    const String& endereco
);

void mostrarMensagem(const String& mensagem);

void mostrarNomeRadio(
    const String& nome,
    uint8_t estrelas,
    const char* estado,
    bool mutada,
    uint8_t posicao,
    uint8_t quantidade
);

void mostrarVolume(int volume);

enum class VistaConfiguracaoAlarmes : uint8_t {
    LISTA,
    EDITOR,
    EDITOR_CAMPO,
    DATA_UNICA,
    CONFIRMAR_SAIDA,
    AVISO_SALVO,
    DIAS_PERSONALIZADOS,
    EDITAR_NOME,
    CONFIRMAR_EXCLUSAO
};

constexpr size_t MAXIMO_ITENS_ALARMES_VISIVEIS = 4;
constexpr size_t MAXIMO_ITENS_CONFIGURACOES = 10;

struct ItemListaAlarmesDisplay {
    char titulo[36] = {};
    char subtitulo[56] = {};
    char valor[24] = {};
};

struct DadosDisplayConfiguracaoAlarmes {
    VistaConfiguracaoAlarmes vista =
        VistaConfiguracaoAlarmes::LISTA;
    char indicadorTopoDireito[32] = {};
    ItemListaAlarmesDisplay itens[MAXIMO_ITENS_ALARMES_VISIVEIS];
    uint8_t quantidadeItens = 0;
    uint8_t itemSelecionado = 0;
    char horarioResumo[6] = {};
    char resumo[64] = {};
    char estadoResumo[5] = {};
    char rotuloCampo[24] = {};
    char valorCampo[40] = {};
    char ajudaCampo[72] = {};
    uint8_t campoAtual = 0;
    uint8_t quantidadeCampos = 0;
    uint8_t mascaraDias = 0;
    uint8_t diaSelecionado = 0;
    bool confirmarExclusao = false;
    bool erroPersistencia = false;
    uint32_t sequenciaEventoEncoder = 0;
    uint32_t momentoEventoEncoderUs = 0;
};

// Atualiza somente o modelo. A tarefa do display executa o desenho e mantém
// transferências SPI fora do caminho crítico dos encoders.
void mostrarConfiguracaoAlarmes(
    const DadosDisplayConfiguracaoAlarmes& dados
);

enum class VistaConfiguracoes : uint8_t {
    LISTA,
    VALOR
};

struct DadosDisplayConfiguracoes {
    VistaConfiguracoes vista = VistaConfiguracoes::LISTA;
    char titulo[24] = {};
    char indicadorTopoDireito[32] = {};
    ItemListaAlarmesDisplay itens[MAXIMO_ITENS_CONFIGURACOES];
    uint8_t quantidadeItens = 0;
    uint8_t itemSelecionado = 0;
    char rotulo[28] = {};
    char valor[40] = {};
    char ajuda[72] = {};
};

void mostrarConfiguracoes(const DadosDisplayConfiguracoes& dados);

// Atualiza somente o modelo; a tarefa dedicada recompõe a tela com a nova
// paleta fora do caminho crítico dos encoders.
void configurarAparenciaRelogioTft(const AparenciaRelogio& aparencia);
bool publicarLayoutRelogio(const LayoutRelogio& layout, bool radio = false);
bool obterPreviaLayoutRelogio(const LayoutRelogio& layout, bool climaAgora,
    CaixaLayoutRelogio* caixas, CaixaLayoutRelogio* contornos, uint16_t* pixels, const AparenciaRelogio* tema, const bool* mostrarProvedor, bool radio = false);

// Ajusta o PWM do backlight sem alterar o estado de repouso da tela.
// O valor persistente fica entre 1% e 100%; repouso força 0% temporariamente.
void configurarBrilhoTft(uint8_t percentual);
void configurarTftLigado(bool ligado);
// Ajusta a inversao do painel com o servico do display ativo.
void configurarInversaoCoresTft(bool invertidas);

// Troca o TFT para a tela permanente do estado Relógio.
void mostrarTelaRelogio();

// Invalida o próximo alarme em cache depois de uma alteração persistida.
void sincronizarRelogioTftComAlarmes();

// Ilustração de transição usada enquanto o Rádio Web conecta o stream.

// Sobrepõe temporariamente a interface enquanto um alarme está tocando.
void mostrarAlarme(
    const String& nome,
    int volume,
    uint8_t minutosSoneca
);

/*
 * Mantém compatibilidade como caminho de contingência no loop(). Quando o
 * serviço dedicado foi criado, somente a tarefa do display faz a atualização.
 */
void processarDisplay();


// ===== Backend TFT (ui_tft.cpp) =====
#if RADIO_UI_TFT_POC

enum class TelaUiTftPoc : uint8_t {
    MENSAGEM,
    CONFIGURACAO_WIFI,
    RADIO_WEB,
    RELOGIO,
    ALARME,
    CONFIGURACAO_ALARMES,
    CONFIGURACOES
};

enum class VistaAlarmesUiTft : uint8_t {
    LISTA,
    EDITOR,
    EDITOR_CAMPO,
    DATA_UNICA,
    CONFIRMAR_SAIDA,
    AVISO_SALVO,
    DIAS_PERSONALIZADOS,
    EDITAR_NOME,
    CONFIRMAR_EXCLUSAO
};

constexpr size_t MAXIMO_ITENS_ALARMES_UI_TFT = 4;

struct ItemAlarmesUiTft {
    char titulo[36] = {};
    char subtitulo[56] = {};
    char valor[24] = {};
};

struct EstadoUiTftPoc {
    TelaUiTftPoc tela = TelaUiTftPoc::MENSAGEM;
    uint32_t revisao = 0;
    uint32_t momentoAlteracaoMs = 0;
    char titulo[24] = {};
    char indicadorTopoDireito[32] = {};
    char mensagem[96] = {};
    uint8_t minutosSonecaAlarme = 0;
    char estacao[64] = {};
    char codec[16] = {};
    char estadoWeb[48] = {};
    bool radioWebMutada = false;
    uint8_t estrelasWeb = 0;
    uint8_t posicaoRadioWeb = 0;
    uint8_t quantidadeRadiosWeb = 0;
    char data[6] = {};
    VistaAlarmesUiTft vistaAlarmes = VistaAlarmesUiTft::LISTA;
    ItemAlarmesUiTft itensAlarmes[MAXIMO_ITENS_ALARMES_UI_TFT];
    uint8_t quantidadeItensAlarmes = 0;
    uint8_t itemAlarmeSelecionado = 0;
    char horarioResumoAlarme[6] = {};
    char resumoAlarme[64] = {};
    char estadoResumoAlarme[5] = {};
    char rotuloCampoAlarme[24] = {};
    char valorCampoAlarme[40] = {};
    char ajudaCampoAlarme[72] = {};
    uint8_t campoAtualAlarme = 0;
    uint8_t quantidadeCamposAlarme = 0;
    uint8_t mascaraDiasAlarme = 0;
    uint8_t diaSelecionadoAlarme = 0;
    bool confirmarExclusaoAlarme = false;
    bool erroPersistenciaAlarme = false;
    uint32_t sequenciaEventoEncoderAlarme = 0;
    uint32_t momentoEventoEncoderAlarmeUs = 0;
    uint32_t bitrate = 0;
    uint32_t bufferMs = 0;
    uint32_t bufferBytes = 0;
    uint32_t bufferTotalBytes = 0;
    bool wifiLigado = false;
    bool wifiConectado = false;
    bool dadosWebValidos = false;
    bool somenteMedidor = false;
    uint8_t audioNivel = 0;
    uint16_t posicaoVu = 0; // 0 a 1000, exclusiva do ponteiro de áudio.
    bool audioSaturado = false;
    int16_t audioPicoDecimosDb = -960;
    int16_t wifiRssi = 0;
    char wifiSsid[33] = {};
    char wifiIp[16] = {};
    bool horarioDisponivel = false;
    uint8_t hora = 0;
    uint8_t minuto = 0;
    uint8_t segundo = 0;
    char dataRelogio[40] = {};
    bool climaAgora = false;
    FontePrevisaoClima fontePrevisao = FontePrevisaoClima::NENHUMA;
    ColunaPrevisaoClima colunasClima[QUANTIDADE_COLUNAS_PREVISAO_CLIMA];
    bool alarmeHabilitado = false;
    bool proximoAlarmeDisponivel = false;
    char proximoAlarmeHorario[6] = {};
    char proximoAlarmeDia[16] = {};
    bool chimeAtivo = false;
    bool coracaoAceso = false;
    bool climaValido = false;
    int16_t temperaturaDecimosC = 0;
    uint8_t umidadePercentual = 0;
    int16_t volume = 0;
    AparenciaRelogio aparenciaRelogio = {};
    LayoutRelogio layoutRelogio = {};
    uint8_t brilhoTftPercentual = BRILHO_TFT_PADRAO_PERCENTUAL;
    bool tftLigado = true;
    bool coresInvertidas = TFT_CORES_INVERTIDAS;
    bool configuracoesEmLista = true;
    ItemAlarmesUiTft itensConfiguracoes[MAXIMO_ITENS_CONFIGURACOES];
    uint8_t quantidadeItensConfiguracoes = 0;
    uint8_t itemConfiguracaoSelecionado = 0;
    char rotuloConfiguracao[28] = {};
    char valorConfiguracao[40] = {};
    char ajudaConfiguracao[72] = {};
};

struct MetricasUiTftPoc {
    bool disponivel = false;
    uint32_t atualizacoes = 0;
    uint32_t camposRedesenhados = 0;
    uint32_t duracaoUltimaUs = 0;
    uint32_t duracaoMaximaUs = 0;
    uint32_t duracaoMediaUs = 0;
    uint32_t latenciaUltimaMs = 0;
    uint32_t latenciaAlarmesUltimaUs = 0;
    uint32_t latenciaAlarmesMaximaUs = 0;
    uint32_t latenciaAlarmesP95Us = 0;
    uint32_t amostrasLatenciaAlarmes = 0;
    int32_t variacaoHeapBytes = 0;
    int32_t variacaoPsramBytes = 0;
};

bool iniciarUiTftPoc();
void animarUiTftPoc();
void processarUiTftPoc(const EstadoUiTftPoc& estado);
bool renderizarPreviaLayoutRelogio(const EstadoUiTftPoc& estado,
    CaixaLayoutRelogio* caixas, CaixaLayoutRelogio* contornos, uint16_t* pixels);
MetricasUiTftPoc obterMetricasUiTftPoc();

#endif

#endif
