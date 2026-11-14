#ifndef DISPLAY_RADIO_H
#define DISPLAY_RADIO_H

#include <Arduino.h>

#include "src/nucleo/configuracao.h"
#include "src/nucleo/configuracoes_usuario.h"

// ===== Tema e paleta do TFT =====

struct PaletaUiTft {
    uint16_t primaria;
    uint16_t secundaria;
    uint16_t atenuada;
    uint16_t superficie;
    uint16_t fundo;
};

// Gerada a partir de docs/ui_handoff/kit_referencia/config/ui_tokens.json.
// Outras paletas permanecem fora do firmware ate a etapa de configuracao.
constexpr PaletaUiTft PALETA_UI_TFT_LARANJA = {
    //0xFD49,
    0xFC80,  // Laranja principal (teste)
    0xA240,
    0x8180,
    0x30E0,  // superficie: RGB  49,  28, 0
    0x0000
};

constexpr PaletaUiTft PALETA_UI_TFT_VERDE = {
    0x8F8F, 0x654B, 0x32C6, 0x08C1, 0x0000
};

constexpr PaletaUiTft PALETA_UI_TFT_AZUL = {
    0x8E5F, 0x64D8, 0x328D, 0x0883, 0x0000
};

constexpr PaletaUiTft PALETA_UI_TFT_BRANCO = {
    0xE73C, 0xAD75, 0x630C, 0x18C3, 0x0000
};

constexpr PaletaUiTft PALETA_UI_TFT_VERMELHO = {
    0xFC0F, 0xBAEA, 0x6186, 0x1861, 0x0000
};

// Tema monocromatico completo. Cada papel visual conserva a mesma matiz
// laranja, reduzindo apenas a luminosidade: destaque, texto secundario,
// informacao atenuada, superficies e fundo. Assim permanecem visiveis as
// barras, os cartoes e suas bordas, como nos demais temas.
constexpr PaletaUiTft PALETA_UI_TFT_APENAS_LARANJA = {
    0xFC80,  // primaria:   RGB 255, 146, 0
    0xBB60,  // secundaria: RGB 189, 109, 0
    0x7A40,  // atenuada:   RGB 123,  73, 0
    0x30E0,  // superficie: RGB  49,  28, 0
    0x1060   // fundo:      RGB  16,  12, 0
};

inline const PaletaUiTft& obterPaletaUiTft(TemaUiTft tema) {
    switch (tema) {
        case TemaUiTft::VERDE:
            return PALETA_UI_TFT_VERDE;
        case TemaUiTft::AZUL:
            return PALETA_UI_TFT_AZUL;
        case TemaUiTft::BRANCO:
            return PALETA_UI_TFT_BRANCO;
        case TemaUiTft::VERMELHO:
            return PALETA_UI_TFT_VERMELHO;
        case TemaUiTft::APENAS_LARANJA:
            return PALETA_UI_TFT_APENAS_LARANJA;
        case TemaUiTft::LARANJA:
        default:
            return PALETA_UI_TFT_LARANJA;
    }
}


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
    int indiceAtual,
    int quantidadeRadios,
    uint8_t estrelas
);

void mostrarSelecaoRadio(
    const String& nome,
    int indiceSelecionado,
    int quantidadeRadios,
    uint8_t estrelas
);

// Alterna apenas a apresentação TFT entre a tela principal do Rádio Web e
// os dados da rede. Não reinicia Wi-Fi, streaming ou servidor web.
void configurarDetalhesRadioWeb(bool exibir);

struct DadosDisplayRadioFm {
    uint16_t frequencia10kHz = 0;
    const char* nomeEstacao = "";
    const char* radioTexto = "";
    const char* estado = "";
    bool nomeEstacaoValido = false;
    bool radioTextoValido = false;
    bool buscando = false;
    bool buscaConcluida = false;
    bool qualidadeValida = false;
    int16_t nivelDecimosDbuv = 0;
    bool larguraBandaValida = false;
    uint16_t larguraBandaDecimosKHz = 0;
    bool pilotoEstereo = false;
    bool pilotoEstereoValido = false;
    bool detalhesTecnicos = false;
    uint32_t sequenciaEventoEncoder = 0;
    uint32_t momentoEventoEncoderUs = 0;
};

// Atualiza o modelo da tela FM. A implementação do display não acessa o
// driver TEF6686; recebe apenas dados já tratados pelo coordenador principal.
void mostrarRadioFm(const DadosDisplayRadioFm& dados);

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
    ItemListaAlarmesDisplay itens[MAXIMO_ITENS_ALARMES_VISIVEIS];
    uint8_t quantidadeItens = 0;
    uint8_t itemSelecionado = 0;
    char rotulo[28] = {};
    char valor[40] = {};
    char ajuda[72] = {};
};

void mostrarConfiguracoes(const DadosDisplayConfiguracoes& dados);

// Apenas atualizam o modelo; a tarefa dedicada executa os comandos SPI.
void configurarTemaInterfaceTft(TemaUiTft tema);
// Ajusta o PWM do backlight sem alterar o estado de repouso da tela.
// O valor persistente fica entre 1% e 100%; repouso força 0% temporariamente.
void configurarBrilhoTft(uint8_t percentual);
void configurarTftLigado(bool ligado);
// Ajusta a inversao e a ordem RGB/BGR do painel com o servico do display
// ativo. A mudanca so e aplicada no proximo ciclo da tarefa do TFT.
void configurarInversaoCoresTft(bool invertidas);
void configurarOrdemCoresTft(bool bgr);

// Troca o TFT para a tela permanente do estado Relógio.
void mostrarTelaRelogio();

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
    RADIO_FM,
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
    char faixa[128] = {};
    char codec[16] = {};
    char estadoWeb[48] = {};
    uint8_t estrelasWeb = 0;
    char data[64] = {};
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
    char psFm[25] = {};
    char radioTextoFm[193] = {};
    char estadoFm[64] = {};
    uint16_t frequenciaFm10kHz = 0;
    int16_t sinalFmDecimosDbuv = 0;
    uint16_t larguraBandaFmDecimosKHz = 0;
    bool sinalFmValido = false;
    bool larguraBandaFmValida = false;
    bool pilotoEstereoFm = false;
    bool pilotoEstereoFmValido = false;
    bool detalhesTecnicosFm = false;
    bool psFmValido = false;
    bool radioTextoFmValido = false;
    bool fmBuscando = false;
    bool fmBuscaConcluida = false;
    uint32_t sequenciaEventoEncoderFm = 0;
    uint32_t momentoEventoEncoderFmUs = 0;
    uint32_t bitrate = 0;
    uint32_t bufferBytes = 0;
    uint32_t bufferTotalBytes = 0;
    uint32_t bufferMs = 0;
    bool wifiConectado = false;
    bool dadosWebValidos = false;
    bool selecaoWeb = false;
    bool detalhesRedeWeb = false;
    int16_t wifiRssi = 0;
    uint8_t wifiCanal = 0;
    char wifiSsid[33] = {};
    char wifiBssid[18] = {};
    char wifiIp[16] = {};
    bool horarioDisponivel = false;
    uint8_t hora = 0;
    uint8_t minuto = 0;
    uint8_t segundo = 0;
    bool proximoAlarmeDisponivel = false;
    char proximoAlarmeHorario[6] = {};
    char proximoAlarmeRecorrencia[16] = {};
    char proximoAlarmeFonte[16] = {};
    bool rtcRespondendo = false;
    bool sincronizacaoNtpValida = false;
    uint8_t quantidadeAlarmes = 0;
    bool chimeAtivo = false;
    bool climaValido = false;
    int16_t temperaturaDecimosC = 0;
    uint8_t umidadePercentual = 0;
    int16_t volume = 0;
    bool volumeSobreposto = false;
    TemaUiTft tema = TemaUiTft::LARANJA;
    uint8_t brilhoTftPercentual = BRILHO_TFT_PADRAO_PERCENTUAL;
    bool tftLigado = true;
    bool coresInvertidas = TFT_CORES_INVERTIDAS;
    bool ordemCoresBgr = TFT_ORDEM_CORES_BGR;
    bool configuracoesEmLista = true;
    ItemAlarmesUiTft itensConfiguracoes[MAXIMO_ITENS_ALARMES_UI_TFT];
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
    uint32_t latenciaBuscandoUltimaUs = 0;
    uint32_t latenciaBuscandoMaximaUs = 0;
    uint32_t latenciaBuscandoP95Us = 0;
    uint32_t amostrasLatenciaBuscando = 0;
    uint32_t latenciaResultadoUltimaUs = 0;
    uint32_t latenciaResultadoMaximaUs = 0;
    uint32_t latenciaResultadoP95Us = 0;
    uint32_t amostrasLatenciaResultado = 0;
    uint32_t latenciaAlarmesUltimaUs = 0;
    uint32_t latenciaAlarmesMaximaUs = 0;
    uint32_t latenciaAlarmesP95Us = 0;
    uint32_t amostrasLatenciaAlarmes = 0;
    int32_t variacaoHeapBytes = 0;
    int32_t variacaoPsramBytes = 0;
};

bool iniciarUiTftPoc();
void processarUiTftPoc(const EstadoUiTftPoc& estado);
MetricasUiTftPoc obterMetricasUiTftPoc();

#endif

#endif
