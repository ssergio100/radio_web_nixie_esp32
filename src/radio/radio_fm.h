#ifndef RADIO_FM_H
#define RADIO_FM_H

#include <Arduino.h>

// Ajustes de recepção FM persistidos. O tipo pertence à fachada de FM; a
// configuração do usuário apenas o agrega.
struct AjustesRecepcaoRadioFm {
    bool sintoniaPorScanner = true;
    uint16_t larguraBandaKHz = 0;
    bool stereoAutomatico = true;
    bool multipath = true;
    bool noiseBlanker = true;
    bool softmute = true;
    bool highcut = true;
    uint8_t passoSintonia10kHz = 10;
    bool rds = true;
    bool channelEqualizer = true;
    uint16_t deemphasisUs = 50;
    uint16_t rfAgcDecimosDbuv = 920;
    bool stereoBlend = true;
    bool stereoHighBlend = true;
    int16_t levelOffsetDecimosDb = 0;
    uint8_t bandwidthOptions = 1;
};

enum class EstadoRadioFm : uint8_t {
    INDISPONIVEL,
    REPOUSO,
    ATIVO,
    BUSCANDO,
    ERRO
};

struct StatusRadioFm {
    EstadoRadioFm estado = EstadoRadioFm::INDISPONIVEL;
    uint16_t frequencia10kHz = 0;
    int16_t nivelDecimosDbuv = 0;
    bool qualidadeValida = false;
    // Valor real da leitura de qualidade do TEF6686, em 0,1 kHz.
    uint16_t larguraBandaDecimosKHz = 0;
    bool larguraBandaValida = false;
    bool pilotoEstereo = false;
    bool pilotoEstereoValido = false;
    char nomeEstacao[25] = {};
    char radioTexto[193] = {};
    bool nomeEstacaoValido = false;
    bool radioTextoValido = false;
    char ultimoErro[64] = {};
    uint32_t sequenciaEventoEncoder = 0;
    uint32_t momentoEventoEncoderUs = 0;
    uint32_t revisao = 0;
};

// Eleva GPA4, inicializa somente o receptor TEF6686 e preserva a frequência
// anterior em RAM. Display, encoders, Wi-Fi e o restante permanecem sob
// responsabilidade do programa principal.
bool iniciarRadioFm(int volumeInterface);

bool ativarRadioFm(int volumeInterface);
void desativarRadioFm();
void ajustarVolumeRadioFm(int volumeInterface);
void configurarAtenuacaoRadioFm(uint8_t atenuacaoDb);
void configurarAjustesRadioFm(const AjustesRecepcaoRadioFm& ajustes);

// Tabela única de larguras de banda FM, incluindo 0 (automático). É montada a
// partir de RadioTef6686::largurasBandaSuportadas() para não divergir do driver.
const uint16_t* largurasBandaFm(size_t& quantidade);
uint8_t indiceLarguraFm(uint16_t larguraKHz);
uint16_t larguraFmPorIndice(uint8_t indice);

constexpr uint8_t QUANTIDADE_AJUSTES_RADIO_FM = 12;
constexpr uint8_t QUANTIDADE_AJUSTES_AVANCADOS_RADIO_FM = 5;

struct ItemListaAlarmesDisplay;

// Preenchem o modelo de apresentação dos ajustes de recepção. O tipo do item
// pertence ao display; a fachada FM só conhece a referência.
void preencherAjustePrincipalRadioFm(
    uint8_t indice,
    const AjustesRecepcaoRadioFm& fm,
    ItemListaAlarmesDisplay& item
);
void preencherAjusteAvancadoRadioFm(
    uint8_t indice,
    const AjustesRecepcaoRadioFm& fm,
    ItemListaAlarmesDisplay& item
);

enum class AjusteRadioFm : uint8_t {
    LARGURA_BANDA,
    STEREO_AUTOMATICO,
    MULTIPATH,
    NOISE_BLANKER,
    SOFTMUTE,
    HIGHCUT,
    RDS,
    CHANNEL_EQUALIZER,
    DEEMPHASIS,
    RF_AGC,
    STEREO_BLEND,
    STEREO_HIGH_BLEND,
    LEVEL_OFFSET,
    BANDWIDTH_OPTIONS
};

// Aplica um único ajuste no receptor já ativo. Não grava NVS.
bool aplicarAjusteRadioFm(AjusteRadioFm ajuste, int32_t valor);

// Sintonia manual: cada detente avança o passo informado (5=50 kHz,
// 10=100 kHz ou 20=200 kHz), sem executar o scanner de emissoras.
void sintonizarPassosRadioFm(
    long deslocamento,
    uint8_t passo10kHz,
    uint32_t momentoEventoEncoderUs = 0,
    uint32_t sequenciaEventoEncoder = 0
);

// Cada detente procura a estação seguinte (positivo) ou anterior (negativo).
// As etapas ficam enfileiradas para movimentos rápidos não perderem passos.
void navegarRadioFm(
    long deslocamento,
    uint32_t momentoEventoEncoderUs = 0,
    uint32_t sequenciaEventoEncoder = 0
);

// Executa no máximo uma etapa da busca e uma consulta periódica por chamada.
// Retorna true quando alguma informação visível mudou.
bool processarRadioFm();

StatusRadioFm obterStatusRadioFm();

#endif
