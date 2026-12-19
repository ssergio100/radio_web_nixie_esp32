#include "src/render/estudio.h"
#include "src/render/display_radio.h"

#if RADIO_UI_TFT_POC

#include <Arduino_GFX_Library.h>
#include <cstring>
#include <freertos/semphr.h>

#include "src/render/wifi_icons_14x14.h"
#include "src/nucleo/configuracoes_usuario.h"
#include "src/render/icones_bitmap.h"
#include "src/render/radio_material_icons.h"
#include "src/render/google_weather_v4.h"
#include "src/render/minecraft_428x142.h"
#include "src/render/ui_tft_fontes_aa.h"
#include "docs/nova_interface/conectando/tela_conectando_428x142.h"

namespace {

uint16_t coresRelogio[QUANTIDADE_CORES_APARENCIA];

struct FontesPequenasRelogio {
    const FonteAa& pequena;
    const FonteAa& texto13;
    const FonteAa& texto14;
    const FonteAa& texto15;
};

const FontesPequenasRelogio FONTES_PEQUENAS_RELOGIO[] = {
    {FONTE_AA_PEQUENA, FONTE_AA_RELOGIO_13, FONTE_AA_RELOGIO_14,
     FONTE_AA_RELOGIO_15},
    {FONTE_AA_PEQUENA_MEDIUM, FONTE_AA_RELOGIO_13_MEDIUM, FONTE_AA_RELOGIO_14_MEDIUM,
     FONTE_AA_RELOGIO_15_MEDIUM},
    {FONTE_AA_PEQUENA_PESO600, FONTE_AA_RELOGIO_13_PESO600, FONTE_AA_RELOGIO_14_PESO600,
     FONTE_AA_RELOGIO_15_PESO600},
    {FONTE_AA_PEQUENA_PESO700, FONTE_AA_RELOGIO_13_PESO700, FONTE_AA_RELOGIO_14_PESO700,
     FONTE_AA_RELOGIO_15_PESO700}
};
const FonteAa* const FONTES_DIGITOS_NOTO[][4] = {
    {&FONTE_AA_NOTO_21_PESO400, &FONTE_AA_NOTO_21_PESO500,
     &FONTE_AA_NOTO_21_PESO600, &FONTE_AA_NOTO_21_PESO700},
    {&FONTE_AA_NOTO_44_PESO400, &FONTE_AA_NOTO_44_PESO500,
     &FONTE_AA_NOTO_44_PESO600, &FONTE_AA_NOTO_44_PESO700},
    {&FONTE_AA_NOTO_50_PESO400, &FONTE_AA_NOTO_50_PESO500,
     &FONTE_AA_NOTO_50_PESO600, &FONTE_AA_NOTO_50_PESO700},
    {&FONTE_AA_NOTO_56_PESO400, &FONTE_AA_NOTO_56_PESO500,
     &FONTE_AA_NOTO_56_PESO600, &FONTE_AA_NOTO_56_PESO700}
};
const FonteAa* const FONTES_DIGITOS_ORBITRON[][4] = {
    {&FONTE_AA_ORBITRON_21_PESO400, &FONTE_AA_ORBITRON_21_PESO500,
     &FONTE_AA_ORBITRON_21_PESO600, &FONTE_AA_ORBITRON_21_PESO700},
    {&FONTE_AA_ORBITRON_32_PESO400, &FONTE_AA_ORBITRON_32_PESO500,
     &FONTE_AA_ORBITRON_32_PESO600, &FONTE_AA_ORBITRON_32_PESO700},
    {&FONTE_AA_ORBITRON_36_PESO400, &FONTE_AA_ORBITRON_36_PESO500,
     &FONTE_AA_ORBITRON_36_PESO600, &FONTE_AA_ORBITRON_36_PESO700},
    {&FONTE_AA_ORBITRON_38_PESO400, &FONTE_AA_ORBITRON_38_PESO500,
     &FONTE_AA_ORBITRON_38_PESO600, &FONTE_AA_ORBITRON_38_PESO700},
    {&FONTE_AA_ORBITRON_40_PESO400, &FONTE_AA_ORBITRON_40_PESO500,
     &FONTE_AA_ORBITRON_40_PESO600, &FONTE_AA_ORBITRON_40_PESO700},
    {&FONTE_AA_ORBITRON_53_PESO400, &FONTE_AA_ORBITRON_53_PESO500,
     &FONTE_AA_ORBITRON_53_PESO600, &FONTE_AA_ORBITRON_53_PESO700}
};

AparenciaIconesClima aparenciaIconesRelogio;
const FontesPequenasRelogio* fontesPequenasRelogio = &FONTES_PEQUENAS_RELOGIO[1];
const FonteAa* fonteHorarioRelogio = &FONTE_AA_NOTO_56_PESO500;
const FonteAa* fonteSegundosRelogio = &FONTE_AA_NOTO_21_PESO500;

constexpr int ALTURA_CABECALHO = 22;
constexpr int TOPO_RODAPE = 122;
constexpr int ALTURA_RODAPE = TFT_ALTURA - TOPO_RODAPE;
constexpr size_t MAXIMO_GLIFOS = 96;









constexpr int REL_LINHA_X = 10;
constexpr int REL_LINHA_SUPERIOR_Y = 27;
constexpr int REL_LINHA_INFERIOR_Y = 119;
constexpr int REL_LINHA_LARGURA = 408;
constexpr int REL_LINHA_FIM_X = REL_LINHA_X + REL_LINHA_LARGURA;
constexpr int REL_CABECALHO_SENSOR_GAP = 6;

constexpr int REL_CORPO_Y = 28;
constexpr int REL_CORPO_ALTURA = 91;

constexpr int REL_HORARIO_X = 10;
constexpr int REL_HORARIO_ESPACO_MINUTOS = 2;
constexpr int REL_HORARIO_ESPACO_SEGUNDOS = 3;
constexpr int REL_HORARIO_MARGEM_DIVISOR = 6;

constexpr int REL_DIVISOR_CLIMA_1_X = 189;
constexpr int REL_CHIME_GAP_DIVISOR = 10;
constexpr int REL_CHIME_X = REL_DIVISOR_CLIMA_1_X - REL_CHIME_GAP_DIVISOR - ICON_BELL_COMPACTO_W;
constexpr int REL_DIVISOR_CLIMA_2_X = 267;
constexpr int REL_DIVISOR_CLIMA_3_X = 345;
constexpr int REL_DIVISOR_CLIMA_Y = 36;
constexpr int REL_DIVISOR_CLIMA_ALTURA = 76;
constexpr int REL_CHIME_Y = REL_DIVISOR_CLIMA_Y;

constexpr int REL_COLUNA_X[QUANTIDADE_COLUNAS_PREVISAO_CLIMA] = {
    190,
    268,
    346
};
constexpr int REL_COLUNA_LARGURA[QUANTIDADE_COLUNAS_PREVISAO_CLIMA] = {
    77,
    77,
    77
};
constexpr int REL_COLUNA_CENTRO_X[QUANTIDADE_COLUNAS_PREVISAO_CLIMA] = {
    228,
    306,
    384
};
constexpr int REL_ICONE_CLIMA_X[QUANTIDADE_COLUNAS_PREVISAO_CLIMA] = {
    204,
    282,
    360
};
constexpr int REL_ICONE_CLIMA_LARGURA = 48;
constexpr int REL_ICONE_CLIMA_ALTURA = 42;
constexpr int REL_ICONE_CLIMA_Y = 54;
constexpr int REL_ROTULO_CLIMA_BASELINE = 47;
constexpr int REL_ROTULO_CLIMA_ALTURA = 14;
constexpr int REL_TEMPERATURA_CLIMA_ALTURA = 18;
constexpr int REL_TEMPERATURA_CLIMA_BASELINE = 110;

#include "src/render/clima_agora_indicadores.inc"

constexpr int REL_AGORA_CENTRO_Y = REL_DIVISOR_CLIMA_Y + REL_DIVISOR_CLIMA_ALTURA / 2;
constexpr int REL_AGORA_ICONE_X = REL_DIVISOR_CLIMA_1_X + 12;
constexpr int REL_AGORA_TEMPERATURA_X = REL_AGORA_ICONE_X + TAMANHO_GOOGLE_V4_AGORA + 6;
constexpr int REL_AGORA_DIVISOR_X = 351;
constexpr int REL_AGORA_DIVISOR_ALTURA = 40;
constexpr int REL_AGORA_INDICADORES_X = 357;
constexpr int REL_AGORA_VALORES_X = REL_AGORA_INDICADORES_X + 18;
constexpr int REL_AGORA_SIMBOLO_TAMANHO = 14;
static_assert(RADIO_ICON_WIDTH == REL_AGORA_SIMBOLO_TAMANHO &&
    RADIO_ICON_HEIGHT == REL_AGORA_SIMBOLO_TAMANHO &&
    WIFI_ICON_WIDTH == REL_AGORA_SIMBOLO_TAMANHO &&
    WIFI_ICON_HEIGHT == REL_AGORA_SIMBOLO_TAMANHO);
constexpr int REL_AGORA_TEMPERATURA_ALTURA = 38;
constexpr int REL_AGORA_INDICADOR_ALTURA = 16;
constexpr int REL_AGORA_INDICADORES_Y = REL_AGORA_CENTRO_Y - 3 * REL_AGORA_INDICADOR_ALTURA / 2;
constexpr int REL_AGORA_INDICADOR_LARGURA = REL_LINHA_FIM_X - REL_AGORA_INDICADORES_X;
constexpr int REL_AGORA_VALOR_OFFSET_X = REL_AGORA_VALORES_X - REL_AGORA_INDICADORES_X;

constexpr int REL_RODAPE_ICONE_X = 10;
constexpr int REL_RODAPE_ICONE_Y = 122;
constexpr int REL_RODAPE_HORARIO_X = 40;
constexpr int REL_RODAPE_HORARIO_BASELINE = 135;
constexpr int REL_RODAPE_DIVISOR_Y = 125;
constexpr int REL_RODAPE_DIVISOR_ALTURA = 13;
constexpr int REL_RODAPE_DIVISOR_ALARME_X = REL_DIVISOR_CLIMA_1_X;
constexpr int REL_RODAPE_INFO_Y = 120;
constexpr int REL_RODAPE_INFO_ALTURA = 22;
constexpr int REL_RODAPE_INFO_BASELINE = 134;
constexpr int REL_RODAPE_DIVISOR_WIFI_X = REL_DIVISOR_CLIMA_3_X;
constexpr int REL_RODAPE_CLIMA_X = REL_RODAPE_DIVISOR_ALARME_X + 1;
constexpr int REL_RODAPE_CLIMA_LARGURA = REL_RODAPE_DIVISOR_WIFI_X - REL_RODAPE_CLIMA_X;
constexpr int REL_RODAPE_PROVEDOR_X = REL_RODAPE_DIVISOR_WIFI_X + 1;
constexpr int REL_RODAPE_WIFI_ICONE_LARGURA = WIFI_ICON_WIDTH;
constexpr int REL_RODAPE_WIFI_ICONE_X = REL_LINHA_FIM_X - REL_RODAPE_WIFI_ICONE_LARGURA;
constexpr int REL_RODAPE_WIFI_AREA_LARGURA = 18;
constexpr int REL_RODAPE_WIFI_ICONE_Y = 122 + (REL_RODAPE_WIFI_AREA_LARGURA - WIFI_ICON_HEIGHT) / 2;
constexpr int REL_RODAPE_PROVEDOR_FIM_X = REL_LINHA_FIM_X - REL_RODAPE_WIFI_AREA_LARGURA - 10;
constexpr int REL_RODAPE_PROVEDOR_LARGURA = REL_RODAPE_PROVEDOR_FIM_X - REL_RODAPE_PROVEDOR_X;
constexpr uint16_t COR_PROVEDOR_OPEN_METEO = corRgb565(0x00, 0xBC, 0xEF);

static_assert(
    REL_CORPO_Y + REL_CORPO_ALTURA == REL_LINHA_INFERIOR_Y,
    "O body deve terminar antes do divisor do footer."
);
static_assert(
    REL_RODAPE_HORARIO_X ==
        REL_RODAPE_ICONE_X + ICON_ALARM_CLOCK_W + 10,
    "O horario do alarme deve ficar 10 px apos o icone."
);
static_assert(
    REL_LINHA_FIM_X <= TFT_LARGURA && REL_RODAPE_PROVEDOR_LARGURA >= ICON_GOOGLE_W,
    "O Wi-Fi deve caber até o fim da linha do rodapé."
);
static_assert(
    REL_CHIME_X >= REL_HORARIO_X &&
        REL_CHIME_X + ICON_BELL_COMPACTO_W <= REL_DIVISOR_CLIMA_1_X - REL_HORARIO_MARGEM_DIVISOR &&
        REL_CHIME_Y + ICON_BELL_COMPACTO_H <= REL_CORPO_Y + REL_CORPO_ALTURA,
    "O chime deve caber no canto da área do horário."
);
static_assert(
    REL_COLUNA_X[2] + REL_COLUNA_LARGURA[2] <= TFT_LARGURA,
    "A terceira coluna meteorologica deve caber no painel."
);
static_assert(
    REL_COLUNA_LARGURA[0] == REL_COLUNA_LARGURA[1] &&
    REL_COLUNA_LARGURA[1] == REL_COLUNA_LARGURA[2],
    "As tres colunas meteorologicas devem ter a mesma largura."
);
static_assert(
    REL_DIVISOR_CLIMA_1_X + 1 == REL_COLUNA_X[0] &&
    REL_COLUNA_X[0] + REL_COLUNA_LARGURA[0] == REL_DIVISOR_CLIMA_2_X &&
    REL_DIVISOR_CLIMA_2_X + 1 == REL_COLUNA_X[1] &&
    REL_COLUNA_X[1] + REL_COLUNA_LARGURA[1] == REL_DIVISOR_CLIMA_3_X &&
    REL_DIVISOR_CLIMA_3_X + 1 == REL_COLUNA_X[2],
    "Divisores e colunas meteorologicas devem permanecer contiguos."
);
static_assert(
    REL_ICONE_CLIMA_X[0] + REL_ICONE_CLIMA_LARGURA <=
        REL_DIVISOR_CLIMA_2_X &&
    REL_ICONE_CLIMA_X[1] + REL_ICONE_CLIMA_LARGURA <=
        REL_DIVISOR_CLIMA_3_X &&
    REL_ICONE_CLIMA_X[2] + REL_ICONE_CLIMA_LARGURA <= TFT_LARGURA,
    "Os icones meteorologicos devem respeitar os divisores."
);

constexpr int WEB_NOME_X = 10;
constexpr int WEB_NOME_Y = 38;
constexpr int WEB_NOME_LARGURA = 270;
constexpr int WEB_NOME_ALTURA = 31;
constexpr int WEB_ESTADO_X = 10;
constexpr int WEB_ESTADO_Y = 68;
constexpr int WEB_ESTADO_LARGURA = 270;
constexpr int WEB_ESTADO_ALTURA = 14;
constexpr int WEB_ESTRELAS_X = 105;
constexpr int WEB_ESTRELAS_Y = 83;
constexpr int WEB_META_LABEL_X = 300;
constexpr int WEB_META_VALOR_X = 350;
constexpr int WEB_META_VALOR_LARGURA = 58;
constexpr int WEB_META_ALTURA = 15;
constexpr int WEB_CODEC_Y = 41;
constexpr int WEB_BITRATE_Y = 58;
constexpr int WEB_BUFFER_Y = 75;

constexpr int WEB_RODAPE_BARRA_X = 127;
constexpr int WEB_RODAPE_BARRA_SEGMENTOS = 21;
constexpr int WEB_RODAPE_BARRA_LARGURA = 2;
constexpr int WEB_RODAPE_BARRA_ALTURA = 7;
constexpr int WEB_RODAPE_POSICAO_X = 209;
constexpr int WEB_RODAPE_POSICAO_LARGURA = 60;
constexpr int WEB_RODAPE_POSICAO_ALTURA = 15;
constexpr int WEB_RODAPE_WIFI_X = 286;

constexpr DescritorLayoutRelogio ELEMENTOS_LAYOUT[QUANTIDADE_ELEMENTOS_LAYOUT] = {
    {"chime", "Chime", GrupoLayoutRelogio::COMUM, ICON_BELL_COMPACTO_W, ICON_BELL_COMPACTO_H},
    {"wifi", "Wi-Fi", GrupoLayoutRelogio::COMUM, WIFI_ICON_WIDTH, WIFI_ICON_HEIGHT},
    // O maior par usa 36 px no Orbitron; a maior altura é 17 px no Noto Sans.
    {"segundos", "Segundos", GrupoLayoutRelogio::COMUM, 36, 17},
    {"divisor", "Divisor entre relógio e clima", GrupoLayoutRelogio::COMUM, 1, REL_DIVISOR_CLIMA_ALTURA},
    {"agoraIcone", "Ícone climático", GrupoLayoutRelogio::AGORA, REL_ICONE_CLIMA_LARGURA, REL_ICONE_CLIMA_ALTURA},
    {"agoraTemperatura", "Temperatura externa", GrupoLayoutRelogio::AGORA,
     73, 33},
    {"periodo0Icone", "Ícone atual", GrupoLayoutRelogio::PERIODOS, REL_ICONE_CLIMA_LARGURA, REL_ICONE_CLIMA_ALTURA},
    {"periodo1Icone", "Ícone do próximo período", GrupoLayoutRelogio::PERIODOS, REL_ICONE_CLIMA_LARGURA, REL_ICONE_CLIMA_ALTURA},
    {"periodo2Icone", "Ícone do último período", GrupoLayoutRelogio::PERIODOS, REL_ICONE_CLIMA_LARGURA, REL_ICONE_CLIMA_ALTURA},
    {"periodo0Temperatura", "Temperatura atual", GrupoLayoutRelogio::PERIODOS, REL_COLUNA_LARGURA[0] - 4, REL_TEMPERATURA_CLIMA_ALTURA},
    {"periodo1Temperatura", "Temperatura do próximo período", GrupoLayoutRelogio::PERIODOS, REL_COLUNA_LARGURA[1] - 4, REL_TEMPERATURA_CLIMA_ALTURA},
    {"periodo2Temperatura", "Temperatura do último período", GrupoLayoutRelogio::PERIODOS, REL_COLUNA_LARGURA[2] - 4, REL_TEMPERATURA_CLIMA_ALTURA},
    {"horas", "Horas", GrupoLayoutRelogio::COMUM, 66, 42},
    {"minutos", "Minutos", GrupoLayoutRelogio::COMUM, 66, 42},
    {"data", "Data", GrupoLayoutRelogio::COMUM, 1, 1},
    {"sensor", "Temperatura e umidade internas", GrupoLayoutRelogio::COMUM, 1, 1},
    {"iconeAlarme", "Ícone do alarme", GrupoLayoutRelogio::COMUM, ICON_ALARM_CLOCK_W, ICON_ALARM_CLOCK_H},
    {"proximoAlarme", "Dia e hora do próximo alarme", GrupoLayoutRelogio::COMUM,
     REL_RODAPE_DIVISOR_ALARME_X - REL_RODAPE_HORARIO_X, 1},
    // A folga horizontal desse texto depende da condição e da umidade atuais.
    {"climaRodape", "Condição e umidade externas", GrupoLayoutRelogio::COMUM, 1, 1},
    {"provedor", "Provedor do clima", GrupoLayoutRelogio::COMUM, REL_RODAPE_PROVEDOR_LARGURA, 1},
    {"linhaCabecalho", "Linha do cabeçalho", GrupoLayoutRelogio::COMUM, REL_LINHA_LARGURA, 1},
    {"linhaRodape", "Linha do rodapé", GrupoLayoutRelogio::COMUM, REL_LINHA_LARGURA, 1},
    {"divisorAlarme", "Divisor após o alarme", GrupoLayoutRelogio::COMUM, 1, REL_RODAPE_DIVISOR_ALTURA},
    {"divisorWifi", "Divisor do Wi-Fi", GrupoLayoutRelogio::COMUM, 1, REL_RODAPE_DIVISOR_ALTURA},
    {"periodo0Rotulo", "Título Agora", GrupoLayoutRelogio::PERIODOS, 1, REL_ROTULO_CLIMA_ALTURA},
    {"periodo1Rotulo", "Título do próximo período", GrupoLayoutRelogio::PERIODOS, 1, REL_ROTULO_CLIMA_ALTURA},
    {"periodo2Rotulo", "Título do último período", GrupoLayoutRelogio::PERIODOS, 1, REL_ROTULO_CLIMA_ALTURA},
    {"divisorPeriodo1", "Divisor após o período atual", GrupoLayoutRelogio::PERIODOS, 1, REL_DIVISOR_CLIMA_ALTURA},
    {"divisorPeriodo2", "Divisor após o próximo período", GrupoLayoutRelogio::PERIODOS, 1, REL_DIVISOR_CLIMA_ALTURA},
    {"divisorAgora", "Divisor dos indicadores atuais", GrupoLayoutRelogio::AGORA, 1, REL_AGORA_DIVISOR_ALTURA},
    {"agoraChuva", "Probabilidade de chuva", GrupoLayoutRelogio::AGORA,
     REL_AGORA_INDICADOR_LARGURA, REL_AGORA_INDICADOR_ALTURA},
    {"agoraUmidade", "Umidade externa", GrupoLayoutRelogio::AGORA,
     REL_AGORA_INDICADOR_LARGURA, REL_AGORA_INDICADOR_ALTURA},
    {"agoraVento", "Velocidade do vento", GrupoLayoutRelogio::AGORA,
     REL_AGORA_INDICADOR_LARGURA, REL_AGORA_INDICADOR_ALTURA},
    {"coracao", "Coração", GrupoLayoutRelogio::COMUM, 1, 1},
    {"radioEstacao", "Emissora", GrupoLayoutRelogio::RADIO, 1, 1},
    {"radioEstado", "Estado da reprodução", GrupoLayoutRelogio::RADIO, 1, 1},
    {"radioEstrelas", "Favoritos", GrupoLayoutRelogio::RADIO, 5 * ICON_STAR_W, ICON_STAR_H},
    {"radioCodec", "Codec", GrupoLayoutRelogio::RADIO, WEB_META_VALOR_X + WEB_META_VALOR_LARGURA - WEB_META_LABEL_X, WEB_META_ALTURA},
    {"radioBitrate", "Bitrate", GrupoLayoutRelogio::RADIO, WEB_META_VALOR_X + WEB_META_VALOR_LARGURA - WEB_META_LABEL_X, WEB_META_ALTURA},
    {"radioBuffer", "Buffer", GrupoLayoutRelogio::RADIO, WEB_META_VALOR_X + WEB_META_VALOR_LARGURA - WEB_META_LABEL_X, WEB_META_ALTURA},
    {"radioVolume", "Volume", GrupoLayoutRelogio::RADIO, 1, 1},
    {"radioBarra", "Barra de volume", GrupoLayoutRelogio::RADIO, (WEB_RODAPE_BARRA_SEGMENTOS - 1) * 7 / 2 + WEB_RODAPE_BARRA_LARGURA, WEB_RODAPE_BARRA_ALTURA},
    {"radioPosicao", "Posição da emissora", GrupoLayoutRelogio::RADIO, 1, 1},
    {"radioSinal", "Wi-Fi (dBm)", GrupoLayoutRelogio::RADIO, 1, 1},
    {"iconeSensor", "Casa (sensor interno)", GrupoLayoutRelogio::COMUM, ICON_HOME_SENSOR_W, ICON_HOME_SENSOR_H - 2},
    {"speed", "speed", GrupoLayoutRelogio::COMUM, RADIO_ICON_WIDTH, RADIO_ICON_HEIGHT},
    {"codec", "codec", GrupoLayoutRelogio::COMUM, RADIO_ICON_WIDTH, RADIO_ICON_HEIGHT},
    {"memory", "memory", GrupoLayoutRelogio::COMUM, RADIO_ICON_WIDTH, RADIO_ICON_HEIGHT}
};
constexpr size_t QUANTIDADE_AMOSTRAS_LATENCIA = 64;
static_assert(
    MINECRAFT_WIDTH == TFT_LARGURA && MINECRAFT_HEIGHT == TFT_ALTURA &&
    sizeof(minecraft_pixels) / sizeof(minecraft_pixels[0]) ==
        TFT_LARGURA * TFT_ALTURA,
    "Splash Minecraft incompativel com o NV3007"
);
static_assert(
    TELA_CONECTANDO_LARGURA == TFT_LARGURA &&
    TELA_CONECTANDO_ALTURA == TFT_ALTURA &&
    sizeof(TELA_CONECTANDO_RGB565) / sizeof(TELA_CONECTANDO_RGB565[0]) ==
        TFT_LARGURA * TFT_ALTURA,
    "Tela Conectando incompativel com o NV3007"
);

Arduino_DataBus* barramentoTft = new Arduino_ESP32SPI(
    PIN_TFT_DC,
    PIN_TFT_CS,
    PIN_TFT_SCK,
    PIN_TFT_MOSI,
    GFX_NOT_DEFINED,
    FSPI,
    true
);

Arduino_NV3007 tft(
    barramentoTft,
    PIN_TFT_RST,
    1,
    false,
    142,
    428,
    12,
    0,
    14,
    0,
    nv3007_279_init_operations,
    sizeof(nv3007_279_init_operations)
);

bool disponivel = false;
bool possuiEstadoAnterior = false;
bool tftLigadoAplicado = true;
bool coresInvertidasAplicadas = TFT_CORES_INVERTIDAS;
bool pwmBacklightDisponivel = false;
uint8_t brilhoTftAplicado = BRILHO_TFT_PADRAO_PERCENTUAL;
struct PaletaUiTft {
    uint16_t primaria;
    uint16_t destaque;
    uint16_t secundaria;
    uint16_t atenuada;
    uint16_t superficie;
    uint16_t fundo;
};

PaletaUiTft paletaAtual{};
EstadoUiTftPoc estadoAnterior;
MetricasUiTftPoc metricas;
uint64_t somaDuracoesUs = 0;
uint16_t linhaCampo[TFT_LARGURA];
uint16_t faixaComposta[TFT_LARGURA * ALTURA_CABECALHO];
uint32_t ultimaSequenciaAlarmesMedida = 0;

struct HistoricoLatencia {
    uint32_t valores[QUANTIDADE_AMOSTRAS_LATENCIA] = {};
    size_t quantidade = 0;
    size_t proxima = 0;
};

HistoricoLatencia historicoAlarmes;

struct GlifoPosicionado {
    GlifoFonteAa glifo;
    int16_t x;
    int16_t y;
};

GlifoPosicionado glifosCampo[MAXIMO_GLIFOS];

uint32_t converterBrilhoParaDuty(uint8_t percentual) {
    constexpr uint32_t DUTY_MAXIMO =
        (uint32_t{1} << RESOLUCAO_PWM_TFT_BL_BITS) - 1U;
    const uint32_t duty =
        (static_cast<uint32_t>(percentual) * DUTY_MAXIMO + 50U) / 100U;
    return TFT_BL_ATIVO_EM_HIGH ? duty : DUTY_MAXIMO - duty;
}

void aplicarBacklight(uint8_t percentual, bool ligado) {
    const uint8_t brilho = ligado
        ? constrain(
            percentual,
            BRILHO_TFT_MINIMO_PERCENTUAL,
            BRILHO_TFT_MAXIMO_PERCENTUAL
        )
        : 0;
    if (pwmBacklightDisponivel) {
        ledcWrite(PIN_TFT_BL, converterBrilhoParaDuty(brilho));
    } else {
        const bool ativo = brilho > 0;
        digitalWrite(
            PIN_TFT_BL,
            ativo == TFT_BL_ATIVO_EM_HIGH ? HIGH : LOW
        );
    }
}

void iniciarBacklight() {
    pinMode(PIN_TFT_BL, OUTPUT);
    digitalWrite(PIN_TFT_BL, TFT_BL_ATIVO_EM_HIGH ? LOW : HIGH);
    pwmBacklightDisponivel = ledcAttach(
        PIN_TFT_BL,
        FREQUENCIA_PWM_TFT_BL_HZ,
        RESOLUCAO_PWM_TFT_BL_BITS
    );
    aplicarBacklight(BRILHO_TFT_PADRAO_PERCENTUAL, true);
}

uint32_t calcularPercentil95(const HistoricoLatencia& historico) {
    if (historico.quantidade == 0) {
        return 0;
    }
    uint32_t ordenadas[QUANTIDADE_AMOSTRAS_LATENCIA];
    for (size_t indice = 0; indice < historico.quantidade; ++indice) {
        ordenadas[indice] = historico.valores[indice];
    }
    for (size_t indice = 1; indice < historico.quantidade; ++indice) {
        const uint32_t valor = ordenadas[indice];
        size_t posicao = indice;
        while (posicao > 0 && ordenadas[posicao - 1] > valor) {
            ordenadas[posicao] = ordenadas[posicao - 1];
            --posicao;
        }
        ordenadas[posicao] = valor;
    }
    const size_t ordem = (historico.quantidade * 95 + 99) / 100;
    return ordenadas[ordem - 1];
}

void registrarAmostraLatencia(
    HistoricoLatencia& historico,
    uint32_t valorUs,
    uint32_t& ultimaUs,
    uint32_t& maximaUs,
    uint32_t& percentil95Us,
    uint32_t& quantidadeTotal
) {
    historico.valores[historico.proxima] = valorUs;
    historico.proxima =
        (historico.proxima + 1) % QUANTIDADE_AMOSTRAS_LATENCIA;
    if (historico.quantidade < QUANTIDADE_AMOSTRAS_LATENCIA) {
        ++historico.quantidade;
    }
    ultimaUs = valorUs;
    maximaUs = max(maximaUs, valorUs);
    ++quantidadeTotal;
    percentil95Us = calcularPercentil95(historico);
}

const GlifoFonteAa* localizarGlifo(
    const FonteAa& fonte,
    uint16_t codigo,
    GlifoFonteAa& destino
) {
    for (uint16_t indice = 0; indice < fonte.quantidadeGlifos; ++indice) {
        memcpy_P(&destino, fonte.glifos + indice, sizeof(destino));
        if (destino.codigo == codigo) {
            return fonte.glifos + indice;
        }
    }
    return codigo == '?' ? nullptr : localizarGlifo(fonte, '?', destino);
}

uint16_t proximoCodigoUtf8(const char*& texto) {
    const uint8_t primeiro = static_cast<uint8_t>(*texto++);
    if (primeiro < 0x80) {
        return primeiro;
    }
    if ((primeiro & 0xE0) == 0xC0 && *texto != '\0') {
        const uint8_t segundo = static_cast<uint8_t>(*texto++);
        return static_cast<uint16_t>(
            ((primeiro & 0x1F) << 6) | (segundo & 0x3F)
        );
    }
    while ((*texto & 0xC0) == 0x80) {
        ++texto;
    }
    return '?';
}

uint16_t misturarCor(uint16_t fundo, uint16_t frente, uint8_t alfa) {
    const uint8_t fundoR = (fundo >> 11) & 0x1F;
    const uint8_t fundoG = (fundo >> 5) & 0x3F;
    const uint8_t fundoB = fundo & 0x1F;
    const uint8_t frenteR = (frente >> 11) & 0x1F;
    const uint8_t frenteG = (frente >> 5) & 0x3F;
    const uint8_t frenteB = frente & 0x1F;
    const uint8_t r =
        (fundoR * (15 - alfa) + frenteR * alfa + 7) / 15;
    const uint8_t g =
        (fundoG * (15 - alfa) + frenteG * alfa + 7) / 15;
    const uint8_t b =
        (fundoB * (15 - alfa) + frenteB * alfa + 7) / 15;
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

uint16_t larguraTexto(
    const char* texto,
    const FonteAa& fonte,
    int ajusteAvanco = 0
) {
    uint16_t largura = 0;
    const char* cursor = texto;
    while (*cursor != '\0') {
        GlifoFonteAa glifo;
        const uint16_t codigo = proximoCodigoUtf8(cursor);
        if (localizarGlifo(fonte, codigo, glifo) != nullptr) {
            largura += max(1, glifo.avanco + ajusteAvanco);
        }
    }
    return largura;
}

struct CaixaTextoVisivel {
    int esquerda = 0;
    int topo = 0;
    int direita = 0;
    int base = 0;
    bool valida = false;
};

CaixaTextoVisivel medirTextoVisivel(
    const char* texto,
    const FonteAa& fonte,
    int ajusteAvanco = 0
) {
    CaixaTextoVisivel caixa;
    int cursorX = 0;
    const char* cursor = texto;
    while (*cursor != '\0') {
        GlifoFonteAa glifo;
        const uint16_t codigo = proximoCodigoUtf8(cursor);
        if (localizarGlifo(fonte, codigo, glifo) == nullptr) {
            continue;
        }
        if (glifo.largura > 0 && glifo.altura > 0) {
            const int esquerda = cursorX + glifo.deslocamentoX;
            const int direita = esquerda + glifo.largura;
            const int topo = glifo.deslocamentoY;
            const int base = topo + glifo.altura;
            if (!caixa.valida) {
                caixa = {esquerda, topo, direita, base, true};
            } else {
                caixa.esquerda = min(caixa.esquerda, esquerda);
                caixa.topo = min(caixa.topo, topo);
                caixa.direita = max(caixa.direita, direita);
                caixa.base = max(caixa.base, base);
            }
        }
        cursorX += max(1, glifo.avanco + ajusteAvanco);
    }
    return caixa;
}

bool textoVisivelCabe(
    const char* texto,
    const FonteAa& fonte,
    int largura,
    int altura,
    int ajusteAvanco = 0
) {
    const CaixaTextoVisivel caixa = medirTextoVisivel(
        texto,
        fonte,
        ajusteAvanco
    );
    return
        caixa.valida &&
        caixa.direita - caixa.esquerda <= largura &&
        caixa.base - caixa.topo <= altura;
}

int ajusteAvancoParaCaber(
    const char* texto,
    const FonteAa& fonte,
    int largura,
    int altura,
    int ajusteMinimo
) {
    for (int ajuste = 0; ajuste >= ajusteMinimo; --ajuste) {
        if (textoVisivelCabe(texto, fonte, largura, altura, ajuste)) {
            return ajuste;
        }
    }
    return ajusteMinimo;
}

const FonteAa& maiorFonteVisivel(
    const char* texto,
    int largura,
    int altura,
    bool numerica = false
) {
    if (numerica && textoVisivelCabe(texto, FONTE_AA_RELOGIO, largura, altura)) {
        return FONTE_AA_RELOGIO;
    }
    if (numerica && textoVisivelCabe(texto, FONTE_AA_FREQUENCIA, largura, altura)) {
        return FONTE_AA_FREQUENCIA;
    }
    if (textoVisivelCabe(texto, FONTE_AA_VALOR, largura, altura)) {
        return FONTE_AA_VALOR;
    }
    if (textoVisivelCabe(texto, FONTE_AA_DESTAQUE, largura, altura)) {
        return FONTE_AA_DESTAQUE;
    }
    if (textoVisivelCabe(texto, FONTE_AA_NORMAL, largura, altura)) {
        return FONTE_AA_NORMAL;
    }
    return FONTE_AA_PEQUENA;
}

const FonteAa& fonteQueCabe(
    const char* texto,
    int largura,
    int altura,
    bool permitirValor = false
) {
    if (
        permitirValor &&
        FONTE_AA_VALOR.ascendente + FONTE_AA_VALOR.descendente <= altura &&
        larguraTexto(texto, FONTE_AA_VALOR) <= largura
    ) {
        return FONTE_AA_VALOR;
    }
    if (
        FONTE_AA_DESTAQUE.ascendente + FONTE_AA_DESTAQUE.descendente <= altura &&
        larguraTexto(texto, FONTE_AA_DESTAQUE) <= largura
    ) {
        return FONTE_AA_DESTAQUE;
    }
    if (
        FONTE_AA_NORMAL.ascendente + FONTE_AA_NORMAL.descendente <= altura &&
        larguraTexto(texto, FONTE_AA_NORMAL) <= largura
    ) {
        return FONTE_AA_NORMAL;
    }
    return FONTE_AA_PEQUENA;
}

// A composição usa as mesmas primitivas para o SPI, uma região recortada e a prévia RGB565.
struct AreasSujasRelogio {
    CaixaLayoutRelogio areas[16];
    size_t quantidade = 0;
};

// O TFT e a prévia serializam o uso dos buffers de linha, fontes e destino.
const CaixaLayoutRelogio* recorteRelogio = nullptr;
AreasSujasRelogio* areasSujasRelogio = nullptr;
uint16_t* pixelsPreviaRelogio = nullptr;
SemaphoreHandle_t mutexRenderRelogio = nullptr;
const LayoutRelogio* layoutEmDesenho = nullptr;
bool pintandoElementosMovidos = false;
bool compondoRadio = false;
CaixaLayoutRelogio limitesRadio[QUANTIDADE_ELEMENTOS_LAYOUT]{};
CaixaLayoutRelogio* limiteElementoRadio = nullptr;

bool caixasIntersectam(const CaixaLayoutRelogio& a, const CaixaLayoutRelogio& b) {
    return a.largura > 0 && a.altura > 0 && b.largura > 0 && b.altura > 0 &&
        a.x < b.x + b.largura && b.x < a.x + a.largura &&
        a.y < b.y + b.altura && b.y < a.y + a.altura;
}

void ampliarCaixa(CaixaLayoutRelogio& caixa, int x, int y, int largura, int altura) {
    if (!caixa.largura || !caixa.altura) {
        caixa = {static_cast<int16_t>(x), static_cast<int16_t>(y),
            static_cast<int16_t>(largura), static_cast<int16_t>(altura)};
        return;
    }
    const int direita = max(caixa.x + caixa.largura, x + largura);
    const int base = max(caixa.y + caixa.altura, y + altura);
    caixa.x = min(static_cast<int>(caixa.x), x);
    caixa.y = min(static_cast<int>(caixa.y), y);
    caixa.largura = direita - caixa.x;
    caixa.altura = base - caixa.y;
}

CaixaLayoutRelogio caixaRelogio(int x, int y, int largura, int altura) {
    return {static_cast<int16_t>(x), static_cast<int16_t>(y),
            static_cast<int16_t>(largura), static_cast<int16_t>(altura)};
}

CaixaLayoutRelogio* contornosPreviaRelogio = nullptr;
CaixaLayoutRelogio* contornoAtualRelogio = nullptr;

class CapturaContornoRelogio {
public:
    explicit CapturaContornoRelogio(ElementoLayoutRelogio elemento) : anterior(contornoAtualRelogio) {
        if (contornosPreviaRelogio != nullptr) {
            contornoAtualRelogio = &contornosPreviaRelogio[elemento];
        }
    }

    ~CapturaContornoRelogio() {
        contornoAtualRelogio = anterior;
    }

private:
    CaixaLayoutRelogio* const anterior;
};

void registrarContornoRelogio(int x, int y, int largura, int altura) {
    if (contornoAtualRelogio == nullptr) {
        return;
    }
    auto& caixa = *contornoAtualRelogio;
    if (caixa.largura == 0) {
        caixa = caixaRelogio(x, y, largura, altura);
        return;
    }
    const int esquerda = min(x, static_cast<int>(caixa.x));
    const int topo = min(y, static_cast<int>(caixa.y));
    caixa = caixaRelogio(esquerda, topo, max(x + largura, caixa.x + caixa.largura) - esquerda,
        max(y + altura, caixa.y + caixa.altura) - topo);
}

void registrarLinhaVisivelRelogio(int x, int y, const uint16_t* pixels, int largura, uint16_t fundo) {
    if (contornoAtualRelogio == nullptr) {
        return;
    }
    int inicio = 0;
    while (inicio < largura && pixels[inicio] == fundo) {
        ++inicio;
    }
    int fim = largura;
    while (fim > inicio && pixels[fim - 1] == fundo) {
        --fim;
    }
    if (inicio < fim) {
        registrarContornoRelogio(x + inicio, y, fim - inicio, 1);
    }
}

void incluirAreaSuja(CaixaLayoutRelogio caixa) {
    auto& conjunto = *areasSujasRelogio;
    for (size_t i = 0; i < conjunto.quantidade;) {
        const auto atual = conjunto.areas[i];
        if (caixa.x >= atual.x + atual.largura || atual.x >= caixa.x + caixa.largura ||
            caixa.y >= atual.y + atual.altura || atual.y >= caixa.y + caixa.altura) {
            ++i;
            continue;
        }
        const int esquerda = min(caixa.x, atual.x);
        const int topo = min(caixa.y, atual.y);
        caixa = caixaRelogio(esquerda, topo,
            max(caixa.x + caixa.largura, atual.x + atual.largura) - esquerda,
            max(caixa.y + caixa.altura, atual.y + atual.altura) - topo);
        conjunto.areas[i] = conjunto.areas[--conjunto.quantidade];
        i = 0;
    }
    if (conjunto.quantidade == sizeof(conjunto.areas) / sizeof(conjunto.areas[0])) {
        conjunto.quantidade = 1;
        conjunto.areas[0] = caixaRelogio(0, 0, TFT_LARGURA, TFT_ALTURA);
        return;
    }
    conjunto.areas[conjunto.quantidade++] = caixa;
}

CaixaLayoutRelogio areaDePinturaRelogio(int x, int y, int largura, int altura) {
    if (largura <= 0 || altura <= 0) {
        return {};
    }
    if (limiteElementoRadio != nullptr) ampliarCaixa(*limiteElementoRadio, x, y, largura, altura);
    if (areasSujasRelogio != nullptr) {
        if (compondoRadio) {
            const int direita = min(TFT_LARGURA, x + largura);
            const int base = min(TFT_ALTURA, y + altura);
            x = max(0, x);
            y = max(0, y);
            largura = direita - x;
            altura = base - y;
            if (largura <= 0 || altura <= 0) return {};
        }
        incluirAreaSuja(caixaRelogio(x, y, largura, altura));
        return {};
    }
    if (recorteRelogio == nullptr && pixelsPreviaRelogio == nullptr) {
        return caixaRelogio(x, y, largura, altura);
    }
    const auto limite = recorteRelogio != nullptr
        ? *recorteRelogio : caixaRelogio(0, 0, TFT_LARGURA, TFT_ALTURA);
    const int esquerda = max(x, static_cast<int>(limite.x));
    const int topo = max(y, static_cast<int>(limite.y));
    const int direita = min(x + largura, limite.x + limite.largura);
    const int base = min(y + altura, limite.y + limite.altura);
    return caixaRelogio(esquerda, topo, max(0, direita - esquerda), max(0, base - topo));
}

void preencherAreaRelogio(int x, int y, int largura, int altura, uint16_t cor) {
    if (pintandoElementosMovidos && cor == coresRelogio[FUNDO_RELOGIO] &&
        !(compondoRadio && areasSujasRelogio != nullptr)) {
        return;
    }
    const auto area = areaDePinturaRelogio(x, y, largura, altura);
    if (area.largura == 0 || area.altura == 0) {
        return;
    }
    if (pixelsPreviaRelogio == nullptr) {
        tft.fillRect(area.x, area.y, area.largura, area.altura, cor);
        return;
    }
    for (int linha = area.y; linha < area.y + area.altura; ++linha) {
        auto* destino = pixelsPreviaRelogio + linha * TFT_LARGURA + area.x;
        for (int coluna = 0; coluna < area.largura; ++coluna) {
            destino[coluna] = cor;
        }
    }
}

void pintarLinhaRelogio(int x, int y, const uint16_t* pixels, int largura) {
    const auto area = areaDePinturaRelogio(x, y, largura, 1);
    if (area.largura == 0 || area.altura == 0) {
        return;
    }
    const auto* inicio = pixels + (area.x - x);
    const uint16_t fundo = coresRelogio[FUNDO_RELOGIO];
    if (pintandoElementosMovidos) {
        // A camada já tem fundo. Envia apenas os trechos visíveis do elemento.
        if (pixelsPreviaRelogio == nullptr) {
            tft.startWrite();
        }
        int coluna = 0;
        while (coluna < area.largura) {
            while (coluna < area.largura && inicio[coluna] == fundo) {
                ++coluna;
            }
            const int esquerda = coluna;
            while (coluna < area.largura && inicio[coluna] != fundo) {
                ++coluna;
            }
            if (coluna == esquerda) {
                break;
            }
            const int xVisivel = area.x + esquerda;
            const int larguraVisivel = coluna - esquerda;
            const auto* trecho = inicio + esquerda;
            if (pixelsPreviaRelogio != nullptr) {
                registrarContornoRelogio(xVisivel, y, larguraVisivel, 1);
                memcpy(pixelsPreviaRelogio + y * TFT_LARGURA + xVisivel,
                    trecho, larguraVisivel * sizeof(uint16_t));
            } else {
                tft.writeAddrWindow(xVisivel, y, larguraVisivel, 1);
                tft.writePixels(const_cast<uint16_t*>(trecho), larguraVisivel);
            }
        }
        if (pixelsPreviaRelogio == nullptr) {
            tft.endWrite();
        }
        return;
    }
    if (pixelsPreviaRelogio != nullptr) {
        registrarLinhaVisivelRelogio(area.x, y, inicio, area.largura, fundo);
        memcpy(pixelsPreviaRelogio + y * TFT_LARGURA + area.x, inicio, area.largura * sizeof(uint16_t));
    } else {
        tft.startWrite();
        tft.writeAddrWindow(area.x, y, area.largura, 1);
        tft.writePixels(const_cast<uint16_t*>(inicio), area.largura);
        tft.endWrite();
    }
}

void desenharTexto(
    const char* texto,
    int x,
    int y,
    int largura,
    int altura,
    const FonteAa& fonte,
    uint16_t cor,
    uint16_t fundo,
    bool centralizar = false,
    bool alinharDireita = false,
    int ajusteAvanco = 0,
    int deslocamentoVertical = 0,
    int deslocamentoHorizontal = 0,
    uint16_t* destino = nullptr,
    int larguraDestino = 0
) {
    if (largura <= 0 || altura <= 0 || largura > TFT_LARGURA) {
        return;
    }

    const auto area = destino == nullptr ? areaDePinturaRelogio(x, y, largura, altura)
        : caixaRelogio(x, y, largura, altura);
    if (area.largura == 0 || area.altura == 0) {
        return;
    }

    int cursorX = x + deslocamentoHorizontal;
    const int medida = larguraTexto(texto, fonte, ajusteAvanco);
    if (centralizar) {
        cursorX += max(0, (largura - medida) / 2);
    } else if (alinharDireita) {
        cursorX += max(0, largura - medida);
    }

    const int alturaLinha = fonte.ascendente + fonte.descendente;
    const int linhaBase =
        y + max(0, (altura - alturaLinha) / 2) + fonte.ascendente +
        deslocamentoVertical;
    const char* cursor = texto;
    size_t quantidade = 0;
    uint16_t paletaAlfa[16];
    for (uint8_t alfa = 0; alfa < 16; ++alfa) {
        paletaAlfa[alfa] = misturarCor(fundo, cor, alfa);
    }

    while (*cursor != '\0' && quantidade < MAXIMO_GLIFOS) {
        GlifoFonteAa glifo;
        const uint16_t codigo = proximoCodigoUtf8(cursor);
        if (localizarGlifo(fonte, codigo, glifo) == nullptr) {
            continue;
        }
        const int avanco = max(1, glifo.avanco + ajusteAvanco);
        if (cursorX + avanco > x + largura) {
            break;
        }
        glifosCampo[quantidade++] = {
            glifo,
            static_cast<int16_t>(cursorX + glifo.deslocamentoX),
            static_cast<int16_t>(linhaBase + glifo.deslocamentoY)
        };
        cursorX += avanco;
    }

    const bool janelaCompleta = destino == nullptr && pixelsPreviaRelogio == nullptr && !pintandoElementosMovidos;
    if (janelaCompleta) {
        tft.startWrite();
        // writeAddrWindow() preserva a transacao ate o ultimo writePixels().
        tft.writeAddrWindow(area.x, area.y, area.largura, area.altura);
    }
    for (int yAbsoluto = area.y; yAbsoluto < area.y + area.altura; ++yAbsoluto) {
        for (int coluna = 0; coluna < largura; ++coluna) {
            linhaCampo[coluna] = fundo;
        }
        for (size_t indice = 0; indice < quantidade; ++indice) {
            const GlifoPosicionado& posicionado = glifosCampo[indice];
            const GlifoFonteAa& glifo = posicionado.glifo;
            const int linhaGlifo = yAbsoluto - posicionado.y;
            if (linhaGlifo < 0 || linhaGlifo >= glifo.altura) {
                continue;
            }
            for (int coluna = 0; coluna < glifo.largura; ++coluna) {
                const int destino = posicionado.x - x + coluna;
                if (destino < 0 || destino >= largura) {
                    continue;
                }
                const uint32_t pixel =
                    static_cast<uint32_t>(linhaGlifo) * glifo.largura + coluna;
                const uint8_t empacotado = pgm_read_byte(
                    fonte.bitmap + glifo.offset + pixel / 2
                );
                const uint8_t alfa =
                    (pixel & 1) ? (empacotado & 0x0F) : (empacotado >> 4);
                linhaCampo[destino] = paletaAlfa[alfa];
            }
        }
        if (destino == nullptr && pintandoElementosMovidos) {
            pintarLinhaRelogio(area.x, yAbsoluto, linhaCampo + area.x - x, area.largura);
        } else if (janelaCompleta) {
            tft.writePixels(linhaCampo + area.x - x, area.largura);
        } else if (destino == nullptr) {
            registrarLinhaVisivelRelogio(area.x, yAbsoluto, linhaCampo + area.x - x, area.largura, fundo);
            memcpy(pixelsPreviaRelogio + yAbsoluto * TFT_LARGURA + area.x,
                linhaCampo + area.x - x, area.largura * sizeof(uint16_t));
        } else {
            memcpy(
                destino + yAbsoluto * larguraDestino + x,
                linhaCampo,
                largura * sizeof(uint16_t)
            );
        }
    }
    if (janelaCompleta) {
        tft.endWrite();
    }
}

void comporTextoFaixa(
    const char* texto,
    int x,
    int largura,
    int altura,
    const FonteAa& fonte,
    uint16_t cor,
    uint16_t fundo,
    bool centralizar = false,
    bool alinharDireita = false
) {
    desenharTexto(
        texto, x, 0, largura, altura, fonte, cor, fundo,
        centralizar, alinharDireita, 0, 0, 0,
        faixaComposta, TFT_LARGURA
    );
}

void prepararFaixaComposta(int altura, uint16_t fundo) {
    const size_t quantidadePixels = TFT_LARGURA * altura;
    for (size_t indice = 0; indice < quantidadePixels; ++indice) {
        faixaComposta[indice] = fundo;
    }
}

void enviarFaixaComposta(int y, int altura) {
    tft.startWrite();
    tft.writeAddrWindow(0, y, TFT_LARGURA, altura);
    tft.writePixels(faixaComposta, TFT_LARGURA * altura);
    tft.endWrite();
}

void desenharTextoVisivel(
    const char* texto,
    int x,
    int y,
    int largura,
    int altura,
    const FonteAa& fonte,
    uint16_t cor,
    uint16_t fundo,
    bool centralizar = false,
    bool alinharDireita = false,
    int ajusteAvanco = 0
) {
    const CaixaTextoVisivel caixa = medirTextoVisivel(
        texto,
        fonte,
        ajusteAvanco
    );
    if (!caixa.valida) {
        preencherAreaRelogio(x, y, largura, altura, fundo);
        return;
    }

    const int larguraVisivel = caixa.direita - caixa.esquerda;
    const int alturaVisivel = caixa.base - caixa.topo;
    int esquerdaVisivel = x;
    if (centralizar) {
        esquerdaVisivel = x + max(0, (largura - larguraVisivel) / 2);
    } else if (alinharDireita) {
        esquerdaVisivel = x + max(0, largura - larguraVisivel);
    }
    const int topoVisivel = y + max(0, (altura - alturaVisivel) / 2);
    const int alturaLinha = fonte.ascendente + fonte.descendente;
    const int basePadrao =
        max(0, (altura - alturaLinha) / 2) + fonte.ascendente;

    desenharTexto(
        texto,
        x,
        y,
        largura,
        altura,
        fonte,
        cor,
        fundo,
        false,
        false,
        ajusteAvanco,
        topoVisivel - y - caixa.topo - basePadrao,
        esquerdaVisivel - x - caixa.esquerda
    );
}

bool desenharTextoNaCaixaVisivel(
    const char* texto,
    int esquerdaVisivel,
    int topoVisivel,
    const FonteAa& fonte,
    uint16_t cor,
    uint16_t fundo
) {
    const CaixaTextoVisivel caixa = medirTextoVisivel(texto, fonte);
    if (!caixa.valida) {
        return false;
    }
    desenharTextoVisivel(
        texto,
        esquerdaVisivel,
        topoVisivel,
        caixa.direita - caixa.esquerda,
        caixa.base - caixa.topo,
        fonte,
        cor,
        fundo
    );
    return true;
}

bool desenharTextoVisivelNaBaseline(
    const char* texto,
    int centroX,
    int baseline,
    const FonteAa& fonte,
    uint16_t cor,
    uint16_t fundo
) {
    const CaixaTextoVisivel caixa = medirTextoVisivel(texto, fonte);
    if (!caixa.valida) {
        return false;
    }
    const int largura = caixa.direita - caixa.esquerda;
    return desenharTextoNaCaixaVisivel(
        texto,
        centroX - largura / 2,
        baseline + caixa.topo,
        fonte,
        cor,
        fundo
    );
}

void desenharTextoBaseline(
    const char* texto,
    int x,
    int y,
    int largura,
    int altura,
    int baseline,
    const FonteAa& fonte,
    uint16_t cor,
    uint16_t fundo,
    bool centralizar = false,
    bool alinharDireita = false
) {
    const int alturaLinha = fonte.ascendente + fonte.descendente;
    const int basePadrao =
        max(0, (altura - alturaLinha) / 2) + fonte.ascendente;
    desenharTexto(
        texto,
        x,
        y,
        largura,
        altura,
        fonte,
        cor,
        fundo,
        centralizar,
        alinharDireita,
        0,
        baseline - y - basePadrao
    );
}

void desenharIconeAlpha(
    const uint8_t* bitmap,
    int largura,
    int altura,
    int x,
    int y,
    uint16_t cor,
    uint16_t fundo,
    bool alfa8 = false
) {
    const auto area = areaDePinturaRelogio(x, y, largura, altura);
    if (area.largura == 0 || area.altura == 0) {
        return;
    }
    const int bytesPorLinha = alfa8 ? largura : (largura + 1) / 2;
    uint16_t paletaAlfa[16];
    for (uint8_t alfa = 0; alfa < 16; ++alfa) {
        paletaAlfa[alfa] = misturarCor(fundo, cor, alfa);
    }

    const bool janelaCompleta = pixelsPreviaRelogio == nullptr && !pintandoElementosMovidos;
    if (janelaCompleta) {
        tft.startWrite();
        tft.writeAddrWindow(area.x, area.y, area.largura, area.altura);
    }
    for (int linha = area.y - y; linha < area.y - y + area.altura; ++linha) {
        for (int coluna = area.x - x; coluna < area.x - x + area.largura; ++coluna) {
            const int indice = linha * bytesPorLinha + coluna / 2;
            const uint8_t empacotado = pgm_read_byte(bitmap + indice);
            const uint8_t alfa = alfa8
                ? pgm_read_byte(bitmap + linha * largura + coluna) >> 4
                : ((coluna & 1) ? empacotado & 0x0F : empacotado >> 4);
            linhaCampo[coluna] = paletaAlfa[alfa];
        }
        if (pintandoElementosMovidos) {
            pintarLinhaRelogio(area.x, y + linha, linhaCampo + area.x - x, area.largura);
        } else if (pixelsPreviaRelogio != nullptr) {
            registrarLinhaVisivelRelogio(area.x, y + linha, linhaCampo + area.x - x, area.largura, fundo);
            memcpy(pixelsPreviaRelogio + (y + linha) * TFT_LARGURA + area.x,
                linhaCampo + area.x - x, area.largura * sizeof(uint16_t));
        } else {
            tft.writePixels(linhaCampo + area.x - x, area.largura);
        }
    }
    if (janelaCompleta) {
        tft.endWrite();
    }
}

void textoAuto(
    const char* texto,
    int x,
    int y,
    int largura,
    int altura,
    uint16_t cor,
    uint16_t fundo,
    bool centralizar = false,
    bool alinharDireita = false,
    bool permitirValor = false
) {
    const FonteAa& fonte = fonteQueCabe(
        texto[0] == '\0' ? "-" : texto,
        largura,
        altura,
        permitirValor
    );
    desenharTexto(
        texto[0] == '\0' ? "-" : texto,
        x,
        y,
        largura,
        altura,
        fonte,
        cor,
        fundo,
        centralizar,
        alinharDireita
    );
}

void desenharCabecalho(const char* titulo, const char* indicador = "") {
    const char* tituloVisivel = titulo[0] == '\0' ? "-" : titulo;
    const char* indicadorVisivel = indicador[0] == '\0' ? "-" : indicador;
    const FonteAa& fonteTitulo = fonteQueCabe(
        tituloVisivel,
        200,
        ALTURA_CABECALHO
    );
    const FonteAa& fonteIndicador = fonteQueCabe(
        indicadorVisivel,
        TFT_LARGURA - 220,
        ALTURA_CABECALHO
    );
    prepararFaixaComposta(ALTURA_CABECALHO, paletaAtual.superficie);
    comporTextoFaixa(
        tituloVisivel,
        8, 200, ALTURA_CABECALHO,
        fonteTitulo,
        paletaAtual.primaria,
        paletaAtual.superficie
    );
    comporTextoFaixa(
        indicadorVisivel,
        212, TFT_LARGURA - 220, ALTURA_CABECALHO,
        fonteIndicador,
        paletaAtual.atenuada,
        paletaAtual.superficie,
        true
    );
    enviarFaixaComposta(0, ALTURA_CABECALHO);
}

void desenharRodape(const char* esquerda, const char* direita = "") {
    prepararFaixaComposta(ALTURA_RODAPE, paletaAtual.superficie);
    comporTextoFaixa(
        esquerda,
        8, 205, ALTURA_RODAPE,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.superficie
    );
    comporTextoFaixa(
        direita,
        215, TFT_LARGURA - 223, ALTURA_RODAPE,
        FONTE_AA_PEQUENA,
        paletaAtual.primaria,
        paletaAtual.superficie,
        true
    );
    enviarFaixaComposta(TOPO_RODAPE, ALTURA_RODAPE);
}

void limparConteudoTela() {
    tft.fillRect(
        0,
        ALTURA_CABECALHO,
        TFT_LARGURA,
        TOPO_RODAPE - ALTURA_CABECALHO,
        paletaAtual.fundo
    );
}

void desenharCartao(
    int x,
    int y,
    int largura,
    int altura,
    bool selecionado = false
) {
    tft.fillRoundRect(
        x,
        y,
        largura,
        altura,
        5,
        selecionado ? paletaAtual.superficie : paletaAtual.fundo
    );
    tft.drawRoundRect(
        x,
        y,
        largura,
        altura,
        5,
        selecionado ? paletaAtual.primaria : coresRelogio[DIVISORES_RELOGIO]
    );
}

constexpr uint8_t MAXIMO_LINHAS_LISTA = 2;
constexpr int TOPO_LISTA = ALTURA_CABECALHO + 2;
constexpr int ALTURA_ITEM_LISTA = 47;

void desenharLinhaLista(
    const ItemAlarmesUiTft& item,
    uint8_t indice,
    bool foco
) {
    const int y = TOPO_LISTA + indice * ALTURA_ITEM_LISTA;
    const uint16_t fundo = foco
        ? paletaAtual.superficie
        : paletaAtual.fundo;
    tft.fillRect(0, y, TFT_LARGURA, ALTURA_ITEM_LISTA - 3, fundo);
    if (foco) {
        tft.fillRect(0, y, 4, ALTURA_ITEM_LISTA - 3, paletaAtual.primaria);
    }
    desenharTextoVisivel(
        item.titulo,
        12, y + 2, 250, 21,
        FONTE_AA_NORMAL,
        foco ? paletaAtual.primaria : paletaAtual.secundaria,
        fundo
    );
    desenharTextoVisivel(
        item.subtitulo,
        12, y + 25, 404, 16,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        fundo
    );
    desenharTextoVisivel(
        item.valor,
        282, y + 2, 134, 21,
        foco ? FONTE_AA_NORMAL : FONTE_AA_PEQUENA,
        foco ? paletaAtual.destaque : paletaAtual.secundaria,
        fundo,
        false,
        true
    );
}

void desenharLista(
    const ItemAlarmesUiTft* itens,
    uint8_t quantidade,
    uint8_t selecionado
) {
    const uint8_t linhas = min(quantidade, MAXIMO_LINHAS_LISTA);
    limparConteudoTela();
    for (uint8_t indice = 0; indice < linhas; ++indice) {
        desenharLinhaLista(itens[indice], indice, indice == selecionado);
    }
}

bool itensListaIguais(
    const ItemAlarmesUiTft* atual,
    const ItemAlarmesUiTft* anterior,
    uint8_t quantidade
) {
    for (uint8_t indice = 0; indice < quantidade; ++indice) {
        if (
            strcmp(atual[indice].titulo, anterior[indice].titulo) != 0 ||
            strcmp(atual[indice].subtitulo, anterior[indice].subtitulo) != 0 ||
            strcmp(atual[indice].valor, anterior[indice].valor) != 0
        ) {
            return false;
        }
    }
    return true;
}

uint32_t atualizarListaParcial(
    const ItemAlarmesUiTft* itens,
    uint8_t quantidade,
    uint8_t selecionado,
    const ItemAlarmesUiTft* itensAnteriores,
    uint8_t quantidadeAnterior,
    uint8_t selecionadoAnterior
) {
    if (
        quantidade != quantidadeAnterior ||
        !itensListaIguais(itens, itensAnteriores, quantidade)
    ) {
        desenharLista(itens, quantidade, selecionado);
        return 1;
    }
    if (selecionado == selecionadoAnterior) {
        return 0;
    }
    if (selecionadoAnterior < quantidade) {
        desenharLinhaLista(
            itens[selecionadoAnterior],
            selecionadoAnterior,
            false
        );
    }
    if (selecionado < quantidade) {
        desenharLinhaLista(itens[selecionado], selecionado, true);
    }
    return 2;
}

void desenharMensagem(const EstadoUiTftPoc& estado) {
    desenharCabecalho(estado.titulo, "");
    desenharCartao(34, 43, TFT_LARGURA - 68, 52, false);
    const bool falha =
        strstr(estado.mensagem, "FALHA") != nullptr ||
        strstr(estado.mensagem, "Falha") != nullptr ||
        strstr(estado.mensagem, "ERRO") != nullptr ||
        strstr(estado.mensagem, "Erro") != nullptr;
    if (falha) {
        tft.drawTriangle(50, 80, 64, 52, 78, 80, paletaAtual.primaria);
        desenharTexto("!", 56, 58, 16, 18, FONTE_AA_NORMAL, paletaAtual.primaria, paletaAtual.fundo, true);
    } else {
        for (uint8_t indice = 0; indice < 8; ++indice) {
            const int x = 64 + (indice % 2 == 0 ? (indice < 4 ? -10 : 10) : 0);
            const int y = 68 + (indice % 2 != 0 ? (indice < 4 ? -10 : 10) : 0);
            tft.fillCircle(x, y, indice == 0 ? 3 : 2, paletaAtual.primaria);
        }
    }
    textoAuto(
        estado.mensagem,
        84,
        49,
        TFT_LARGURA - 130,
        40,
        paletaAtual.primaria,
        paletaAtual.fundo,
        true,
        false,
        true
    );
    desenharRodape("Tela não interativa", "");
}

void desenharWifi(const EstadoUiTftPoc& estado) {
    desenharCabecalho("Conecte-se à rede", "Wi-Fi");
    tft.drawFastVLine(132, 30, 80, coresRelogio[DIVISORES_RELOGIO]);
    tft.drawLine(45, 53, 74, 35, paletaAtual.primaria);
    tft.drawLine(74, 35, 103, 53, paletaAtual.primaria);
    tft.drawLine(54, 68, 74, 56, paletaAtual.primaria);
    tft.drawLine(74, 56, 94, 68, paletaAtual.primaria);
    tft.drawLine(64, 82, 74, 76, paletaAtual.primaria);
    tft.drawLine(74, 76, 84, 82, paletaAtual.primaria);
    tft.fillCircle(74, 94, 4, paletaAtual.primaria);
    desenharCartao(146, 31, 264, 35, false);
    desenharTexto("Rede", 157, 33, 64, 13, FONTE_AA_PEQUENA, paletaAtual.atenuada, paletaAtual.fundo);
    textoAuto(estado.wifiSsid, 157, 44, 242, 18, paletaAtual.destaque, paletaAtual.fundo);
    desenharCartao(146, 72, 264, 36, false);
    desenharTexto("Abra no navegador", 157, 74, 160, 13, FONTE_AA_PEQUENA, paletaAtual.atenuada, paletaAtual.fundo);
    textoAuto(estado.wifiIp, 157, 86, 242, 18, paletaAtual.primaria, paletaAtual.fundo);
    desenharRodape("Aguardando configuração", "");
}

void formatarTemperaturaSensorTft(const EstadoUiTftPoc& estado, char* temperatura, size_t tamanho) {
    if (estado.climaValido) {
        const int32_t decimos = estado.temperaturaDecimosC;
        const uint32_t absoluto = static_cast<uint32_t>(
            decimos < 0 ? -decimos : decimos
        );
        snprintf(
            temperatura,
            tamanho,
            "%s%lu,%lu°C",
            decimos < 0 ? "-" : "",
            static_cast<unsigned long>(absoluto / 10),
            static_cast<unsigned long>(absoluto % 10)
        );
    } else {
        strlcpy(temperatura, "--°C", tamanho);
    }
}

void formatarUmidadeSensorTft(const EstadoUiTftPoc& estado, char* umidade, size_t tamanho) {
    if (estado.climaValido) {
        snprintf(
            umidade,
            tamanho,
            "%u%%",
            static_cast<unsigned>(estado.umidadePercentual)
        );
    } else {
        strlcpy(umidade, "--%", tamanho);
    }
}

bool posicionarElementoLayout(ElementoLayoutRelogio elemento, CaixaLayoutRelogio& caixa);
bool aplicarPosicaoLayout(ElementoLayoutRelogio elemento, CaixaLayoutRelogio& caixa);

void desenharLinhaLayoutRelogio(ElementoLayoutRelogio elemento) {
    CaixaLayoutRelogio caixa;
    if (posicionarElementoLayout(elemento, caixa)) {
        const CapturaContornoRelogio captura(elemento);
        if (coresRelogio[DIVISORES_RELOGIO] != coresRelogio[FUNDO_RELOGIO]) {
            registrarContornoRelogio(caixa.x, caixa.y, caixa.largura, caixa.altura);
        }
        preencherAreaRelogio(caixa.x, caixa.y, caixa.largura, caixa.altura, coresRelogio[DIVISORES_RELOGIO]);
    }
}

// A máscara da casa tem uma linha transparente no topo e outra na base.
constexpr int ALTURA_VISIVEL_ICONE_SENSOR = ICON_HOME_SENSOR_H - 2;

static_assert(LAYOUT_SENSOR_OFFSET_X == ICON_HOME_SENSOR_W + REL_CABECALHO_SENSOR_GAP);

struct LayoutSensorCabecalhoRelogio {
    char texto[36];
    CaixaLayoutRelogio caixa;
    CaixaLayoutRelogio caixaIcone;
};

LayoutSensorCabecalhoRelogio prepararLayoutSensorCabecalhoRelogio(const EstadoUiTftPoc& estado) {
    LayoutSensorCabecalhoRelogio layout{};
    char temperatura[24];
    char umidade[8];
    formatarTemperaturaSensorTft(estado, temperatura, sizeof(temperatura));
    formatarUmidadeSensorTft(estado, umidade, sizeof(umidade));
    snprintf(layout.texto, sizeof(layout.texto), "%s  %s", temperatura, umidade);

    const auto texto = medirTextoVisivel(layout.texto, fontesPequenasRelogio->texto13);
    const int largura = max(1, texto.direita - texto.esquerda);
    const int altura = max(1, texto.base - texto.topo);
    const int x = REL_LINHA_FIM_X - largura;
    const int topo = max(0, (REL_LINHA_SUPERIOR_Y - altura) / 2);
    const int topoIcone = (REL_LINHA_SUPERIOR_Y - ICON_HOME_SENSOR_H) / 2 + 1;
    layout.caixa = caixaRelogio(x, topo, largura, altura);
    layout.caixaIcone = caixaRelogio(x - LAYOUT_SENSOR_OFFSET_X, topoIcone,
        ICON_HOME_SENSOR_W, ALTURA_VISIVEL_ICONE_SENSOR);
    return layout;
}

void desenharSensorCabecalhoRelogio(const EstadoUiTftPoc& estado) {
    const auto layout = prepararLayoutSensorCabecalhoRelogio(estado);
    auto caixa = layout.caixa;
    if (!aplicarPosicaoLayout(LAYOUT_SENSOR, caixa)) return;
    const CapturaContornoRelogio captura(LAYOUT_SENSOR);
    const int x = min(static_cast<int>(caixa.x), TFT_LARGURA - caixa.largura);
    const int y = min(static_cast<int>(caixa.y), TFT_ALTURA - caixa.altura);
    desenharTextoNaCaixaVisivel(layout.texto, x, y, fontesPequenasRelogio->texto13,
        coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO], coresRelogio[FUNDO_RELOGIO]);
}

void desenharIconeSensorRelogio(const EstadoUiTftPoc& estado) {
    auto caixa = prepararLayoutSensorCabecalhoRelogio(estado).caixaIcone;
    if (!aplicarPosicaoLayout(LAYOUT_ICONE_SENSOR, caixa)) return;
    const CapturaContornoRelogio captura(LAYOUT_ICONE_SENSOR);
    desenharIconeAlpha(ICON_HOME_SENSOR_A4 + (ICON_HOME_SENSOR_W + 1) / 2,
        caixa.largura, caixa.altura, caixa.x, caixa.y,
        coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO], coresRelogio[FUNDO_RELOGIO]);
}

void desenharIconeMaterialLayout(ElementoLayoutRelogio elemento) {
    static const uint8_t* const icones[] = {
        icon_speed, icon_codec, icon_memory
    };
    CaixaLayoutRelogio caixa;
    if (!posicionarElementoLayout(elemento, caixa)) return;
    const CapturaContornoRelogio captura(elemento);
    desenharIconeAlpha(icones[elemento - LAYOUT_ICONE_SPEED], caixa.largura, caixa.altura,
        caixa.x, caixa.y, coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO],
        coresRelogio[FUNDO_RELOGIO], true);
}

void desenharIconesMaterialLayout() {
    for (uint8_t i = LAYOUT_ICONE_SPEED; i <= LAYOUT_ICONE_MEMORY; ++i) {
        desenharIconeMaterialLayout(static_cast<ElementoLayoutRelogio>(i));
    }
}

CaixaLayoutRelogio caixaPadraoDataRelogio(const char* texto) {
    const auto medida = medirTextoVisivel(texto, fontesPequenasRelogio->texto14);
    const int altura = max(1, medida.base - medida.topo);
    return caixaRelogio(REL_LINHA_X, max(0, (REL_LINHA_SUPERIOR_Y - altura) / 2),
        max(1, medida.direita - medida.esquerda), altura);
}

void desenharDataLayoutRelogio(const EstadoUiTftPoc& estado) {
    auto caixa = caixaPadraoDataRelogio(estado.dataRelogio);
    if (!aplicarPosicaoLayout(LAYOUT_DATA, caixa)) {
        return;
    }
    const CapturaContornoRelogio captura(LAYOUT_DATA);
    const int x = min(static_cast<int>(caixa.x), TFT_LARGURA - caixa.largura);
    const int y = min(static_cast<int>(caixa.y), TFT_ALTURA - caixa.altura);
    desenharTextoNaCaixaVisivel(
        estado.dataRelogio, x, y,
        fontesPequenasRelogio->texto14, coresRelogio[DATA_TEMPERATURAS_RELOGIO],
        coresRelogio[FUNDO_RELOGIO]
    );
}

void desenharCabecalhoRelogio(const EstadoUiTftPoc& estado) {
    preencherAreaRelogio(0, 0, TFT_LARGURA, REL_LINHA_SUPERIOR_Y + 1, coresRelogio[FUNDO_RELOGIO]);
    desenharDataLayoutRelogio(estado);
    desenharSensorCabecalhoRelogio(estado);
    desenharIconeSensorRelogio(estado);
    desenharLinhaLayoutRelogio(LAYOUT_LINHA_CABECALHO);
}

struct LayoutHorarioRelogio {
    int xMinutos;
    int xSegundos;
    int baseGrupo;
};

LayoutHorarioRelogio prepararLayoutHorarioRelogio() {
    // As máscaras tabulares dão a todos os pares as mesmas largura e altura.
    const CaixaTextoVisivel caixa = medirTextoVisivel("00", *fonteHorarioRelogio);
    const int larguraPar = caixa.direita - caixa.esquerda;
    const int altura = caixa.base - caixa.topo;
    const int xMinutos = REL_HORARIO_X + larguraPar + REL_HORARIO_ESPACO_MINUTOS;
    return {
        xMinutos,
        xMinutos + larguraPar + REL_HORARIO_ESPACO_SEGUNDOS,
        REL_CORPO_Y + (REL_CORPO_ALTURA + altura) / 2
    };
}

CaixaLayoutRelogio caixaPadraoLayout(ElementoLayoutRelogio elemento) {
    const auto& descritor = ELEMENTOS_LAYOUT[elemento];
    int x = 0;
    int y = 0;
    switch (elemento) {
        case LAYOUT_CHIME: x = REL_CHIME_X; y = REL_CHIME_Y; break;
        case LAYOUT_CORACAO:
            return caixaRelogio(REL_HORARIO_X, REL_LINHA_INFERIOR_Y - ICON_CORACAO_H - 5,
                ICON_CORACAO_W, ICON_CORACAO_H);
        case LAYOUT_WIFI: x = REL_RODAPE_WIFI_ICONE_X; y = REL_RODAPE_WIFI_ICONE_Y; break;
        case LAYOUT_HORAS:
        case LAYOUT_MINUTOS:
        case LAYOUT_SEGUNDOS: {
            const auto horario = prepararLayoutHorarioRelogio();
            const bool segundos = elemento == LAYOUT_SEGUNDOS;
            const auto digitos = medirTextoVisivel("00", segundos ? *fonteSegundosRelogio : *fonteHorarioRelogio);
            const int inicio = segundos ? horario.xSegundos :
                (elemento == LAYOUT_MINUTOS ? horario.xMinutos : REL_HORARIO_X);
            return caixaRelogio(inicio, horario.baseGrupo - (digitos.base - digitos.topo),
                digitos.direita - digitos.esquerda, digitos.base - digitos.topo);
        }
        case LAYOUT_DIVISOR: x = REL_DIVISOR_CLIMA_1_X; y = REL_DIVISOR_CLIMA_Y; break;
        case LAYOUT_DIVISOR_PERIODO_1: x = REL_DIVISOR_CLIMA_2_X; y = REL_DIVISOR_CLIMA_Y; break;
        case LAYOUT_DIVISOR_PERIODO_2: x = REL_DIVISOR_CLIMA_3_X; y = REL_DIVISOR_CLIMA_Y; break;
        case LAYOUT_DIVISOR_AGORA:
            x = REL_AGORA_DIVISOR_X;
            y = REL_AGORA_CENTRO_Y - REL_AGORA_DIVISOR_ALTURA / 2;
            break;
        case LAYOUT_AGORA_CHUVA:
        case LAYOUT_AGORA_UMIDADE:
        case LAYOUT_AGORA_VENTO:
            x = REL_AGORA_INDICADORES_X;
            y = REL_AGORA_INDICADORES_Y + (elemento - LAYOUT_AGORA_CHUVA) * REL_AGORA_INDICADOR_ALTURA;
            break;
        case LAYOUT_ICONE_AGORA:
            return caixaRelogio(REL_AGORA_ICONE_X, REL_AGORA_CENTRO_Y - TAMANHO_GOOGLE_V4_AGORA / 2,
                TAMANHO_GOOGLE_V4_AGORA, TAMANHO_GOOGLE_V4_AGORA);
        case LAYOUT_TEMPERATURA_AGORA:
            return caixaRelogio(REL_AGORA_TEMPERATURA_X, REL_AGORA_CENTRO_Y - REL_AGORA_TEMPERATURA_ALTURA / 2,
                REL_AGORA_DIVISOR_X - REL_AGORA_TEMPERATURA_X, REL_AGORA_TEMPERATURA_ALTURA);
        case LAYOUT_ICONE_PERIODO_0:
        case LAYOUT_ICONE_PERIODO_1:
        case LAYOUT_ICONE_PERIODO_2:
            x = REL_ICONE_CLIMA_X[elemento - LAYOUT_ICONE_PERIODO_0];
            y = REL_ICONE_CLIMA_Y;
            break;
        case LAYOUT_TEMPERATURA_PERIODO_0:
        case LAYOUT_TEMPERATURA_PERIODO_1:
        case LAYOUT_TEMPERATURA_PERIODO_2:
            x = REL_COLUNA_CENTRO_X[elemento - LAYOUT_TEMPERATURA_PERIODO_0] - descritor.largura / 2;
            y = REL_TEMPERATURA_CLIMA_BASELINE - descritor.altura;
            break;
        case LAYOUT_DATA: x = REL_LINHA_X; break;
        case LAYOUT_SENSOR: x = REL_LINHA_FIM_X - descritor.largura; break;
        case LAYOUT_ICONE_SENSOR: x = REL_LINHA_FIM_X - descritor.largura; break;
        case LAYOUT_ICONE_SPEED: case LAYOUT_ICONE_CODEC: case LAYOUT_ICONE_MEMORY: {
            // Conserva as posições padrão dos três ícones que permaneceram.
            constexpr uint8_t posicoes[] = {0, 4, 6};
            x = REL_LINHA_X + posicoes[elemento - LAYOUT_ICONE_SPEED] * 20;
            y = 91;
            break;
        }
        case LAYOUT_ICONE_ALARME: x = REL_RODAPE_ICONE_X; y = REL_RODAPE_ICONE_Y; break;
        case LAYOUT_PROXIMO_ALARME: x = REL_RODAPE_HORARIO_X; y = REL_RODAPE_INFO_Y; break;
        case LAYOUT_CLIMA_RODAPE: x = REL_RODAPE_CLIMA_X; y = REL_RODAPE_INFO_Y; break;
        case LAYOUT_PROVEDOR: x = REL_RODAPE_PROVEDOR_X; y = REL_RODAPE_INFO_Y; break;
        case LAYOUT_LINHA_CABECALHO: x = REL_LINHA_X; y = REL_LINHA_SUPERIOR_Y; break;
        case LAYOUT_LINHA_RODAPE: x = REL_LINHA_X; y = REL_LINHA_INFERIOR_Y; break;
        case LAYOUT_DIVISOR_ALARME: x = REL_RODAPE_DIVISOR_ALARME_X; y = REL_RODAPE_DIVISOR_Y; break;
        case LAYOUT_DIVISOR_WIFI: x = REL_RODAPE_DIVISOR_WIFI_X; y = REL_RODAPE_DIVISOR_Y; break;
        case LAYOUT_ROTULO_PERIODO_0:
        case LAYOUT_ROTULO_PERIODO_1:
        case LAYOUT_ROTULO_PERIODO_2:
            x = REL_COLUNA_CENTRO_X[elemento - LAYOUT_ROTULO_PERIODO_0] - descritor.largura / 2;
            y = REL_ROTULO_CLIMA_BASELINE - descritor.altura;
            break;
        case LAYOUT_RADIO_ESTACAO:
            return caixaRelogio(WEB_NOME_X, WEB_NOME_Y, WEB_NOME_LARGURA, WEB_NOME_ALTURA);
        case LAYOUT_RADIO_ESTADO: x = WEB_ESTADO_X; y = WEB_ESTADO_Y; break;
        case LAYOUT_RADIO_ESTRELAS: x = WEB_ESTRELAS_X; y = WEB_ESTRELAS_Y; break;
        case LAYOUT_RADIO_CODEC: x = WEB_META_LABEL_X; y = WEB_CODEC_Y; break;
        case LAYOUT_RADIO_BITRATE: x = WEB_META_LABEL_X; y = WEB_BITRATE_Y; break;
        case LAYOUT_RADIO_BUFFER: x = WEB_META_LABEL_X; y = WEB_BUFFER_Y; break;
        case LAYOUT_RADIO_VOLUME: x = 10; y = 123; break;
        case LAYOUT_RADIO_BARRA: x = WEB_RODAPE_BARRA_X; y = 128; break;
        case LAYOUT_RADIO_POSICAO: x = WEB_RODAPE_POSICAO_X; y = 124; break;
        case LAYOUT_RADIO_SINAL:
            return caixaRelogio(WEB_RODAPE_WIFI_X, 124,
                WEB_META_VALOR_X + WEB_META_VALOR_LARGURA - WEB_META_LABEL_X, WEB_META_ALTURA);
        case QUANTIDADE_ELEMENTOS_LAYOUT: break;
    }
    const bool textoRodape = elemento >= LAYOUT_PROXIMO_ALARME && elemento <= LAYOUT_PROVEDOR;
    return caixaRelogio(x, y, descritor.largura, textoRodape ? REL_RODAPE_INFO_ALTURA : descritor.altura);
}

bool aplicarPosicaoLayout(ElementoLayoutRelogio elemento, CaixaLayoutRelogio& caixa) {
    if (layoutEmDesenho == nullptr) {
        return true;
    }
    const auto& posicao = layoutEmDesenho->elementos[elemento];
    if (posicao.oculto) {
        return false;
    }
    const bool movido = (posicao.x >= 0 && posicao.x != caixa.x) ||
        (posicao.y >= 0 && posicao.y != caixa.y);
    if (!compondoRadio && areasSujasRelogio == nullptr && movido != pintandoElementosMovidos) {
        return false;
    }
    if (posicao.x >= 0) {
        caixa.x = posicao.x;
    }
    if (posicao.y >= 0) {
        caixa.y = posicao.y;
    }
    return true;
}

bool posicionarElementoLayout(ElementoLayoutRelogio elemento, CaixaLayoutRelogio& caixa) {
    caixa = caixaPadraoLayout(elemento);
    return aplicarPosicaoLayout(elemento, caixa);
}

void desenharParHorarioRelogio(
    bool horarioDisponivel,
    uint8_t valor,
    int x,
    int base,
    const FonteAa& fonte,
    CorAparenciaRelogio cor
) {
    char texto[4] = "--";
    const FonteAa* fontePar = &FONTE_AA_PEQUENA;
    if (horarioDisponivel) {
        snprintf(texto, sizeof(texto), "%02u", static_cast<unsigned>(valor));
        fontePar = &fonte;
    }
    const CaixaTextoVisivel caixa = medirTextoVisivel(texto, *fontePar);
    desenharTextoNaCaixaVisivel(
        texto, x, base - (caixa.base - caixa.topo), *fontePar,
        coresRelogio[cor], coresRelogio[FUNDO_RELOGIO]
    );
}

void desenharChimeCorpoRelogio(const EstadoUiTftPoc& estado, bool limparInativo = false) {
    CaixaLayoutRelogio caixa;
    if (!posicionarElementoLayout(LAYOUT_CHIME, caixa)) {
        return;
    }
    const CapturaContornoRelogio captura(LAYOUT_CHIME);
    if (estado.chimeAtivo) {
        desenharIconeAlpha(
            ICON_BELL_COMPACTO_A4, ICON_BELL_COMPACTO_W, ICON_BELL_COMPACTO_H,
            caixa.x, caixa.y,
            coresRelogio[ALARME_CHIME_RELOGIO], coresRelogio[FUNDO_RELOGIO]
        );
    } else if (limparInativo) {
        preencherAreaRelogio(caixa.x, caixa.y, caixa.largura, caixa.altura, coresRelogio[FUNDO_RELOGIO]);
    }
}

void desenharCoracaoRelogio(const EstadoUiTftPoc& estado) {
    CaixaLayoutRelogio caixa;
    if (!estado.coracaoAceso || !posicionarElementoLayout(LAYOUT_CORACAO, caixa)) {
        return;
    }
    const CapturaContornoRelogio captura(LAYOUT_CORACAO);
    const int x = min(static_cast<int>(caixa.x), TFT_LARGURA - caixa.largura);
    const int y = min(static_cast<int>(caixa.y), TFT_ALTURA - caixa.altura);
    desenharIconeAlpha(ICON_CORACAO_A4, caixa.largura, caixa.altura, x, y,
        coresRelogio[SEGUNDOS_RELOGIO], coresRelogio[FUNDO_RELOGIO]);
}

uint32_t desenharParEditavelRelogio(
    const EstadoUiTftPoc& estado, ElementoLayoutRelogio elemento,
    const EstadoUiTftPoc* anterior = nullptr
) {
    const bool segundos = elemento == LAYOUT_SEGUNDOS;
    const bool horas = elemento == LAYOUT_HORAS;
    const auto campo = segundos ? &EstadoUiTftPoc::segundo :
        (horas ? &EstadoUiTftPoc::hora : &EstadoUiTftPoc::minuto);
    const uint8_t valor = estado.*campo;
    const bool mudouDisponibilidade = anterior != nullptr &&
        estado.horarioDisponivel != anterior->horarioDisponivel;
    if (anterior != nullptr && !mudouDisponibilidade &&
        (!estado.horarioDisponivel || valor == anterior->*campo)) {
        return 0;
    }

    CaixaLayoutRelogio caixa;
    if (!posicionarElementoLayout(elemento, caixa)) {
        return 0;
    }
    const CapturaContornoRelogio captura(elemento);
    const auto cor = segundos ? SEGUNDOS_RELOGIO : (horas ? HORAS_RELOGIO : MINUTOS_RELOGIO);
    const auto& fonte = segundos ? *fonteSegundosRelogio : *fonteHorarioRelogio;
    const uint16_t fundo = coresRelogio[FUNDO_RELOGIO];

    if (anterior == nullptr || mudouDisponibilidade) {
        if (mudouDisponibilidade) {
            // Os traços de indisponibilidade usam outra fonte e uma caixa menor.
            preencherAreaRelogio(caixa.x, caixa.y, caixa.largura, caixa.altura, fundo);
        }
        desenharParHorarioRelogio(
            estado.horarioDisponivel, valor, caixa.x, caixa.y + caixa.altura, fonte, cor);
        return 2;
    }

    // Os dez glifos têm o mesmo avanço e a mesma altura em cada fonte do relógio.
    const int largura = caixa.largura / 2;
    const uint8_t valorAnterior = anterior->*campo;
    const uint8_t atual[] = {static_cast<uint8_t>(valor / 10), static_cast<uint8_t>(valor % 10)};
    const uint8_t antigos[] = {static_cast<uint8_t>(valorAnterior / 10), static_cast<uint8_t>(valorAnterior % 10)};
    uint32_t digitos = 0;
    for (int indice = 0; indice < 2; ++indice) {
        if (atual[indice] == antigos[indice]) {
            continue;
        }
        const char digito[] = {static_cast<char>('0' + atual[indice]), '\0'};
        desenharTextoNaCaixaVisivel(
            digito, caixa.x + indice * largura, caixa.y, fonte, coresRelogio[cor], fundo);
        ++digitos;
    }
    return digitos;
}

void desenharGrupoRelogio(const EstadoUiTftPoc& estado) {
    preencherAreaRelogio(
        REL_HORARIO_X, REL_CORPO_Y,
        REL_DIVISOR_CLIMA_1_X - REL_HORARIO_X - REL_HORARIO_MARGEM_DIVISOR,
        REL_CORPO_ALTURA, coresRelogio[FUNDO_RELOGIO]
    );
    desenharParEditavelRelogio(estado, LAYOUT_HORAS);
    desenharParEditavelRelogio(estado, LAYOUT_MINUTOS);
    desenharParEditavelRelogio(estado, LAYOUT_SEGUNDOS);
    desenharChimeCorpoRelogio(estado);
    desenharCoracaoRelogio(estado);
}

bool colunaClimaMudou(
    const ColunaPrevisaoClima& atual,
    const ColunaPrevisaoClima& anterior
) {
    return
        strcmp(atual.rotulo, anterior.rotulo) != 0 ||
        atual.rotuloDisponivel != anterior.rotuloDisponivel ||
        atual.temperaturaMinimaDisponivel !=
            anterior.temperaturaMinimaDisponivel ||
        atual.temperaturaMaximaDisponivel !=
            anterior.temperaturaMaximaDisponivel ||
        atual.condicaoDisponivel != anterior.condicaoDisponivel ||
        atual.obsoleta != anterior.obsoleta ||
        atual.temperaturaMinimaC != anterior.temperaturaMinimaC ||
        atual.temperaturaMaximaC != anterior.temperaturaMaximaC ||
        atual.iconeV4 != anterior.iconeV4;
}

void formatarTemperaturaColuna(
    const ColunaPrevisaoClima& coluna,
    size_t indice,
    char* destino,
    size_t tamanho
) {
    if (
        !coluna.temperaturaMinimaDisponivel &&
        !coluna.temperaturaMaximaDisponivel
    ) {
        strlcpy(destino, indice == 0 ? "--°C" : "--", tamanho);
        return;
    }
    if (indice == 0) {
        snprintf(
            destino,
            tamanho,
            "%d°C",
            static_cast<int>(coluna.temperaturaMinimaC)
        );
        return;
    }
    if (coluna.temperaturaMinimaC == coluna.temperaturaMaximaC) {
        snprintf(
            destino,
            tamanho,
            "%d°",
            static_cast<int>(coluna.temperaturaMinimaC)
        );
        return;
    }
    snprintf(
        destino,
        tamanho,
        "%d-%d°",
        static_cast<int>(coluna.temperaturaMinimaC),
        static_cast<int>(coluna.temperaturaMaximaC)
    );
}

uint16_t interpolarCorIcone(uint16_t a, uint16_t b, int peso) {
    const auto canal = [peso](int origem, int destino) {
        return (origem * (256 - peso) + destino * peso + 128) >> 8;
    };
    return (canal(a >> 11, b >> 11) << 11) |
        (canal((a >> 5) & 63, (b >> 5) & 63) << 5) | canal(a & 31, b & 31);
}

// Amplia o raster pequeno quando o pacote FFat ainda não está disponível.
template<class ComporLinha>
void ampliarIconeAgora(const CaixaLayoutRelogio& caixa, const CaixaLayoutRelogio& area,
    uint16_t fundo, int origemX, int larguraOriginal, ComporLinha compor
) {
    uint16_t linhas[2][REL_ICONE_CLIMA_LARGURA];
    int indices[] = {-1, -1};
    const int alturaDestino = caixa.largura * REL_ICONE_CLIMA_ALTURA / larguraOriginal;
    const int topo = caixa.y + (caixa.altura - alturaDestino) / 2;
    const bool janelaCompleta = recorteRelogio == nullptr && pixelsPreviaRelogio == nullptr &&
        !pintandoElementosMovidos;
    if (janelaCompleta) {
        tft.startWrite();
        tft.writeAddrWindow(caixa.x, caixa.y, caixa.largura, caixa.altura);
    }
    for (int y = area.y; y < area.y + area.altura; ++y) {
        if (y < topo || y >= topo + alturaDestino) {
            for (int x = 0; x < caixa.largura; ++x) linhaCampo[x] = fundo;
        } else {
            const int yFp = (y - topo) * (REL_ICONE_CLIMA_ALTURA - 1) * 256 / (alturaDestino - 1);
            const int y0 = yFp >> 8;
            const int y1 = min(y0 + 1, REL_ICONE_CLIMA_ALTURA - 1);
            const int necessarias[] = {y0, y1};
            for (const int linha : necessarias) {
                if (indices[linha & 1] != linha) {
                    compor(linha, linhas[linha & 1]);
                    indices[linha & 1] = linha;
                }
            }
            const uint16_t* linha0 = linhas[y0 & 1];
            const uint16_t* linha1 = linhas[y1 & 1];
            for (int x = 0; x < caixa.largura; ++x) {
                const int xFp = x * (larguraOriginal - 1) * 256 / (caixa.largura - 1);
                const int x0 = origemX + (xFp >> 8);
                const int x1 = min(x0 + 1, origemX + larguraOriginal - 1);
                linhaCampo[x] = interpolarCorIcone(
                    interpolarCorIcone(linha0[x0], linha0[x1], xFp & 255),
                    interpolarCorIcone(linha1[x0], linha1[x1], xFp & 255), yFp & 255);
            }
        }
        if (janelaCompleta) {
            tft.writePixels(linhaCampo, caixa.largura);
        } else {
            pintarLinhaRelogio(caixa.x, y, linhaCampo, caixa.largura);
        }
    }
    if (janelaCompleta) {
        tft.endWrite();
    }
}

void desenharIconePrevisaoRelogio(const ColunaPrevisaoClima& coluna, ElementoLayoutRelogio elemento) {
    CaixaLayoutRelogio caixa;
    if (!posicionarElementoLayout(elemento, caixa)) {
        return;
    }
    const bool grande = elemento == LAYOUT_ICONE_AGORA;
    if (grande) {
        caixa.x = min(static_cast<int>(caixa.x), TFT_LARGURA - caixa.largura);
        caixa.y = min(static_cast<int>(caixa.y), TFT_ALTURA - caixa.altura);
    }
    const CapturaContornoRelogio captura(elemento);
    const auto area = areaDePinturaRelogio(caixa.x, caixa.y, caixa.largura, caixa.altura);
    if (area.largura == 0 || area.altura == 0) {
        return;
    }
    const bool condicaoAtenuada =
        !coluna.condicaoDisponivel || coluna.obsoleta;
    const auto icone = coluna.iconeV4;
    static_assert(LARGURA_GOOGLE_WEATHER_V4 == REL_ICONE_CLIMA_LARGURA &&
        ALTURA_GOOGLE_WEATHER_V4 == REL_ICONE_CLIMA_ALTURA);
    const uint8_t* nativo = grande ? carregarIconeGoogleV4Grande(icone) : nullptr;
    PintorGoogleV4 pintor(icone, nativo);
    const uint16_t fundo = coresRelogio[FUNDO_RELOGIO];
    if (grande && nativo == nullptr) {
        constexpr int MARGEM_V4 = (LARGURA_GOOGLE_WEATHER_V4 - ALTURA_GOOGLE_WEATHER_V4) / 2;
        const bool desconhecido = icone == IconeGoogleV4::DESCONHECIDO;
        ampliarIconeAgora(caixa, area, fundo, desconhecido ? 0 : MARGEM_V4,
            desconhecido ? LARGURA_GOOGLE_WEATHER_V4 : ALTURA_GOOGLE_WEATHER_V4,
            [&](int linha, uint16_t* destino) {
                pintor.comporLinha(linha, destino, fundo, aparenciaIconesRelogio, condicaoAtenuada);
            });
        return;
    }
    const bool janelaCompleta = recorteRelogio == nullptr && pixelsPreviaRelogio == nullptr &&
        !pintandoElementosMovidos;
    if (janelaCompleta) {
        tft.startWrite();
        tft.writeAddrWindow(caixa.x, caixa.y, caixa.largura, caixa.altura);
    }
    for (int y = area.y; y < area.y + area.altura; ++y) {
        pintor.comporLinha(y - caixa.y, linhaCampo, fundo, aparenciaIconesRelogio, condicaoAtenuada);
        if (janelaCompleta) {
            tft.writePixels(linhaCampo, caixa.largura);
        } else {
            pintarLinhaRelogio(caixa.x, y, linhaCampo, caixa.largura);
        }
    }
    if (janelaCompleta) {
        tft.endWrite();
    }
}

void desenharTemperaturaPeriodo(const ColunaPrevisaoClima& coluna, size_t indice);

CaixaLayoutRelogio caixaPadraoRotuloPeriodo(const CaixaTextoVisivel& texto, size_t indice) {
    const int largura = texto.valida ? texto.direita - texto.esquerda : 1;
    return caixaRelogio(REL_COLUNA_CENTRO_X[indice] - largura / 2,
        REL_ROTULO_CLIMA_BASELINE - REL_ROTULO_CLIMA_ALTURA, largura, REL_ROTULO_CLIMA_ALTURA);
}

void desenharRotuloPeriodo(const ColunaPrevisaoClima& coluna, size_t indice) {
    const FonteAa& fonte = fontesPequenasRelogio->texto13;
    const CaixaTextoVisivel medida = medirTextoVisivel(coluna.rotulo, fonte);
    if (!medida.valida) {
        return;
    }
    auto caixa = caixaPadraoRotuloPeriodo(medida, indice);
    const auto elemento = static_cast<ElementoLayoutRelogio>(LAYOUT_ROTULO_PERIODO_0 + indice);
    if (!aplicarPosicaoLayout(elemento, caixa)) {
        return;
    }
    const CapturaContornoRelogio captura(elemento);
    const int x = min(static_cast<int>(caixa.x), TFT_LARGURA - caixa.largura);
    desenharTextoNaCaixaVisivel(
        coluna.rotulo, x, caixa.y + caixa.altura + medida.topo, fonte,
        coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO], coresRelogio[FUNDO_RELOGIO]
    );
}

void desenharColunaClimaRelogio(
    const ColunaPrevisaoClima& coluna,
    size_t indice
) {
    const int x = REL_COLUNA_X[indice];
    const int largura = REL_COLUNA_LARGURA[indice];
    preencherAreaRelogio(
        x,
        REL_CORPO_Y,
        largura,
        REL_CORPO_ALTURA,
        coresRelogio[FUNDO_RELOGIO]
    );

    desenharRotuloPeriodo(coluna, indice);

    desenharIconePrevisaoRelogio(coluna, static_cast<ElementoLayoutRelogio>(LAYOUT_ICONE_PERIODO_0 + indice));

    desenharTemperaturaPeriodo(coluna, indice);
}

void desenharTemperaturaPeriodo(const ColunaPrevisaoClima& coluna, size_t indice) {
    CaixaLayoutRelogio caixa;
    const auto elemento = static_cast<ElementoLayoutRelogio>(LAYOUT_TEMPERATURA_PERIODO_0 + indice);
    if (!posicionarElementoLayout(elemento, caixa)) {
        return;
    }
    const CapturaContornoRelogio captura(elemento);
    char temperatura[16];
    formatarTemperaturaColuna(
        coluna,
        indice,
        temperatura,
        sizeof(temperatura)
    );
    const FonteAa& fonteTemperatura = textoVisivelCabe(
        temperatura,
        fontesPequenasRelogio->texto15,
        caixa.largura,
        REL_TEMPERATURA_CLIMA_ALTURA
    ) ? fontesPequenasRelogio->texto15 : fontesPequenasRelogio->texto13;
    desenharTextoVisivelNaBaseline(
        temperatura,
        caixa.x + caixa.largura / 2,
        caixa.y + caixa.altura,
        fonteTemperatura,
        coresRelogio[DATA_TEMPERATURAS_RELOGIO],
        coresRelogio[FUNDO_RELOGIO]
    );
}

void desenharClimaPorPeriodos(const EstadoUiTftPoc& estado) {
    for (
        size_t indice = 0;
        indice < QUANTIDADE_COLUNAS_PREVISAO_CLIMA;
        ++indice
    ) {
        desenharColunaClimaRelogio(estado.colunasClima[indice], indice);
    }
    desenharLinhaLayoutRelogio(LAYOUT_DIVISOR_PERIODO_1);
    desenharLinhaLayoutRelogio(LAYOUT_DIVISOR_PERIODO_2);
}

void desenharTemperaturaAgora(const ColunaPrevisaoClima& clima) {
    CaixaLayoutRelogio posicao;
    if (!posicionarElementoLayout(LAYOUT_TEMPERATURA_AGORA, posicao)) {
        return;
    }
    const CapturaContornoRelogio captura(LAYOUT_TEMPERATURA_AGORA);
    constexpr int ESPACO_UNIDADE = 2;
    constexpr int ESPACO_INDICADORES = 5;
    constexpr int LARGURA_SINAL = 10;
    const int TEMPERATURA_X = min(static_cast<int>(posicao.x), TFT_LARGURA - posicao.largura);
    const int CENTRO_Y = min(static_cast<int>(posicao.y), TFT_ALTURA - posicao.altura) + posicao.altura / 2;
    const uint16_t fundo = coresRelogio[FUNDO_RELOGIO];
    const uint16_t cor = coresRelogio[DATA_TEMPERATURAS_RELOGIO];
    const FonteAa& fonteUnidade = fontesPequenasRelogio->pequena;
    const FonteAa& fonteGrande = FONTE_AA_NOTO_50_PESO500;

    if (clima.temperaturaMinimaDisponivel) {
        const int temperatura = clima.temperaturaMinimaC;
        const int x = TEMPERATURA_X + (temperatura < 0 ? LARGURA_SINAL : 0);
        char digitos[5];
        snprintf(digitos, sizeof(digitos), "%d", abs(temperatura));
        const FonteAa* fonte = &fonteGrande;
        CaixaTextoVisivel caixa = medirTextoVisivel(digitos, *fonte);
        const CaixaTextoVisivel caixaUnidade = medirTextoVisivel("°C", fonteUnidade);
        const int limiteDigitos = TEMPERATURA_X + posicao.largura - ESPACO_INDICADORES -
            (caixaUnidade.direita - caixaUnidade.esquerda + ESPACO_UNIDADE);
        if (x + caixa.direita - caixa.esquerda > limiteDigitos) {
            fonte = &FONTE_AA_NOTO_44_PESO500;
            caixa = medirTextoVisivel(digitos, *fonte);
        }
        if (x + caixa.direita - caixa.esquerda > limiteDigitos) {
            fonte = &FONTE_AA_NOTO_21_PESO500;
            caixa = medirTextoVisivel(digitos, *fonte);
        }
        const int topo = CENTRO_Y - (caixa.base - caixa.topo) / 2;
        if (temperatura < 0) {
            if (cor != fundo) {
                registrarContornoRelogio(TEMPERATURA_X, CENTRO_Y, LARGURA_SINAL - 3, 2);
            }
            preencherAreaRelogio(TEMPERATURA_X, CENTRO_Y, LARGURA_SINAL - 3, 2, cor);
        }
        desenharTextoNaCaixaVisivel(digitos, x, topo, *fonte, cor, fundo);
        desenharTextoNaCaixaVisivel(
            "°C", x + caixa.direita - caixa.esquerda + ESPACO_UNIDADE, topo,
            fonteUnidade, cor, fundo
        );
    } else {
        desenharTextoNaCaixaVisivel("--°C", TEMPERATURA_X, CENTRO_Y - 6, fonteUnidade, cor, fundo);
    }

}

void desenharIndicadoresClimaAgora(const ColunaPrevisaoClima& clima, int componente = -1) {
    const uint16_t fundo = coresRelogio[FUNDO_RELOGIO];
    const uint16_t cor = coresRelogio[DATA_TEMPERATURAS_RELOGIO];
    const uint16_t corIcones = coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO];
    const FonteAa& fonteIndicadores = fontesPequenasRelogio->pequena;
    char chuva[6] = "--";
    char umidade[6] = "--";
    char vento[12] = "--";
    if (clima.precipitacaoPercentual >= 0) {
        snprintf(chuva, sizeof(chuva), "%d%%", static_cast<int>(clima.precipitacaoPercentual));
    }
    if (clima.umidadePercentual >= 0) {
        snprintf(umidade, sizeof(umidade), "%d%%", static_cast<int>(clima.umidadePercentual));
    }
    if (clima.ventoKmh >= 0) {
        snprintf(vento, sizeof(vento), "%d km/h", static_cast<int>(clima.ventoKmh));
    }
    const uint8_t* simbolos[] = {ICONE_AGORA_CHUVA, ICONE_AGORA_UMIDADE, ICONE_AGORA_VENTO};
    const char* valores[] = {chuva, umidade, vento};
    for (int indice = 0; indice < 3; ++indice) {
        if (componente >= 0 && componente != indice) continue;
        const auto elemento = static_cast<ElementoLayoutRelogio>(LAYOUT_AGORA_CHUVA + indice);
        CaixaLayoutRelogio caixa;
        if (!posicionarElementoLayout(elemento, caixa)) {
            continue;
        }
        const CapturaContornoRelogio captura(elemento);
        desenharIconeAlpha(
            simbolos[indice], REL_AGORA_SIMBOLO_TAMANHO, REL_AGORA_SIMBOLO_TAMANHO,
            caixa.x, caixa.y + 1, corIcones, fundo, true
        );
        const int larguraValor = caixa.largura - REL_AGORA_VALOR_OFFSET_X;
        const int ajuste = ajusteAvancoParaCaber(
            valores[indice], fonteIndicadores, larguraValor, caixa.altura, -3);
        desenharTextoVisivel(
            valores[indice], caixa.x + REL_AGORA_VALOR_OFFSET_X, caixa.y, larguraValor, caixa.altura,
            fonteIndicadores, cor, fundo, false, true, ajuste
        );
    }
}

void desenharClimaAgora(const ColunaPrevisaoClima& clima) {
    constexpr int PAINEL_X = REL_DIVISOR_CLIMA_1_X + 1;
    preencherAreaRelogio(PAINEL_X, REL_CORPO_Y, TFT_LARGURA - PAINEL_X, REL_CORPO_ALTURA,
        coresRelogio[FUNDO_RELOGIO]);
    desenharIconePrevisaoRelogio(clima, LAYOUT_ICONE_AGORA);
    desenharTemperaturaAgora(clima);
    desenharLinhaLayoutRelogio(LAYOUT_DIVISOR_AGORA);
    desenharIndicadoresClimaAgora(clima);
}

void desenharConteudoRelogio(const EstadoUiTftPoc& estado) {
    preencherAreaRelogio(0, REL_CORPO_Y, TFT_LARGURA, REL_CORPO_ALTURA, coresRelogio[FUNDO_RELOGIO]);
    desenharGrupoRelogio(estado);
    if (estado.climaAgora) {
        desenharClimaAgora(estado.colunasClima[0]);
    } else {
        desenharClimaPorPeriodos(estado);
    }
    desenharLinhaLayoutRelogio(LAYOUT_DIVISOR);
}

void desenharIconeAlarmeRelogio() {
    CaixaLayoutRelogio caixa;
    if (!posicionarElementoLayout(LAYOUT_ICONE_ALARME, caixa)) {
        return;
    }
    const CapturaContornoRelogio captura(LAYOUT_ICONE_ALARME);
    preencherAreaRelogio(
        caixa.x,
        caixa.y,
        ICON_ALARM_CLOCK_W,
        ICON_ALARM_CLOCK_H,
        coresRelogio[FUNDO_RELOGIO]
    );
    desenharIconeAlpha(
        ICON_ALARM_CLOCK_A4,
        ICON_ALARM_CLOCK_W,
        ICON_ALARM_CLOCK_H,
        caixa.x,
        caixa.y,
        coresRelogio[ALARME_CHIME_RELOGIO],
        coresRelogio[FUNDO_RELOGIO]
    );
}

int alcanceVerticalRodape(const CaixaTextoVisivel& texto, int baseline) {
    return texto.valida ? max(1, baseline - REL_RODAPE_INFO_Y + texto.base) : 1;
}

void formatarDiaProximoAlarme(const EstadoUiTftPoc& estado, char* dia, size_t tamanho) {
    if (estado.proximoAlarmeDisponivel) {
        snprintf(dia, tamanho, "%s às ", estado.proximoAlarmeDia);
    } else {
        dia[0] = '\0';
    }
}

int alcanceProximoAlarme(const char* dia, const char* horario, const FonteAa& fonte) {
    return max(
        alcanceVerticalRodape(medirTextoVisivel(dia, fonte), REL_RODAPE_HORARIO_BASELINE),
        alcanceVerticalRodape(medirTextoVisivel(horario, fonte), REL_RODAPE_HORARIO_BASELINE)
    );
}

void desenharConteudoProximoAlarmeRelogio(const EstadoUiTftPoc& estado) {
    CaixaLayoutRelogio caixa;
    if (!posicionarElementoLayout(LAYOUT_PROXIMO_ALARME, caixa)) {
        return;
    }
    const CapturaContornoRelogio captura(LAYOUT_PROXIMO_ALARME);
    const uint16_t fundo = coresRelogio[FUNDO_RELOGIO];
    const FonteAa& fonte = fontesPequenasRelogio->texto15;
    char dia[24];
    formatarDiaProximoAlarme(estado, dia, sizeof(dia));
    const char* horario = estado.proximoAlarmeDisponivel ? estado.proximoAlarmeHorario : "--:--";
    const int y = min(static_cast<int>(caixa.y), TFT_ALTURA - alcanceProximoAlarme(dia, horario, fonte));
    const int altura = min(static_cast<int>(caixa.altura), TFT_ALTURA - y);
    const int baseline = y + (REL_RODAPE_HORARIO_BASELINE - REL_RODAPE_INFO_Y);
    const int larguraDia = larguraTexto(dia, fonte);
    if (larguraDia > 0) {
        desenharTextoBaseline(
            dia, caixa.x, y, larguraDia, altura, baseline, fonte,
            coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO], fundo
        );
    }
    desenharTextoBaseline(
        horario, caixa.x + larguraDia, y, caixa.largura - larguraDia, altura,
        baseline, fonte, coresRelogio[ALARME_CHIME_RELOGIO], fundo
    );
}

void formatarClimaRodapeRelogio(const ColunaPrevisaoClima& clima, char* texto, size_t tamanho) {
    const char* descricao = clima.descricao;
    const char* condicao = descricao != nullptr ? descricao : "";
    if (clima.umidadePercentual >= 0) {
        snprintf(texto, tamanho, "%s%s%u%%", condicao,
            descricao != nullptr ? "  " : "", static_cast<unsigned>(clima.umidadePercentual));
    } else {
        strlcpy(texto, condicao, tamanho);
    }
}

CaixaLayoutRelogio caixaPadraoClimaRodape(const CaixaTextoVisivel& texto) {
    const int largura = texto.valida ? texto.direita - texto.esquerda : 1;
    const int centro = (REL_RODAPE_DIVISOR_ALARME_X + REL_RODAPE_DIVISOR_WIFI_X) / 2;
    return caixaRelogio(centro - largura / 2, REL_RODAPE_INFO_Y, largura, REL_RODAPE_INFO_ALTURA);
}

void desenharClimaRodapeRelogio(const ColunaPrevisaoClima& clima) {
    char texto[48];
    formatarClimaRodapeRelogio(clima, texto, sizeof(texto));
    const FonteAa& fonte = fontesPequenasRelogio->pequena;
    const CaixaTextoVisivel medida = medirTextoVisivel(texto, fonte);
    const auto padrao = caixaPadraoClimaRodape(medida);
    auto posicao = padrao;
    if (!aplicarPosicaoLayout(LAYOUT_CLIMA_RODAPE, posicao)) {
        return;
    }
    const CapturaContornoRelogio captura(LAYOUT_CLIMA_RODAPE);
    const uint16_t fundo = coresRelogio[FUNDO_RELOGIO];
    if (posicao.x == padrao.x && posicao.y == padrao.y) {
        preencherAreaRelogio(REL_RODAPE_CLIMA_X, REL_RODAPE_INFO_Y, REL_RODAPE_CLIMA_LARGURA,
            REL_RODAPE_INFO_ALTURA, fundo);
    }
    if (medida.valida) {
        const int x = min(static_cast<int>(posicao.x), TFT_LARGURA - posicao.largura);
        const int y = min(static_cast<int>(posicao.y),
            TFT_ALTURA - alcanceVerticalRodape(medida, REL_RODAPE_INFO_BASELINE));
        const int baseline = y + (REL_RODAPE_INFO_BASELINE - REL_RODAPE_INFO_Y);
        desenharTextoNaCaixaVisivel(texto, x, baseline + medida.topo, fonte,
            coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO], fundo);
    }
}

int alcanceProvedorRodape(FontePrevisaoClima fonte) {
    if (fonte == FontePrevisaoClima::GOOGLE) {
        return (REL_RODAPE_INFO_ALTURA - ICON_GOOGLE_H) / 2 + ICON_GOOGLE_H;
    }
    if (fonte == FontePrevisaoClima::OPEN_METEO) {
        return alcanceVerticalRodape(
            medirTextoVisivel("O-M", fontesPequenasRelogio->pequena), REL_RODAPE_INFO_BASELINE);
    }
    return 1;
}

void desenharProvedorRodapeRelogio(FontePrevisaoClima fonte) {
    CaixaLayoutRelogio caixa;
    if (!posicionarElementoLayout(LAYOUT_PROVEDOR, caixa)) {
        return;
    }
    const CapturaContornoRelogio captura(LAYOUT_PROVEDOR);
    const uint16_t fundo = coresRelogio[FUNDO_RELOGIO];
    const int y = min(static_cast<int>(caixa.y), TFT_ALTURA - alcanceProvedorRodape(fonte));
    const int altura = min(static_cast<int>(caixa.altura), TFT_ALTURA - y);
    preencherAreaRelogio(
        caixa.x, y, caixa.largura, altura, fundo
    );
    if (fonte == FontePrevisaoClima::GOOGLE) {
        const int iconeX = caixa.x + caixa.largura - ICON_GOOGLE_W;
        const int iconeY = y + (caixa.altura - ICON_GOOGLE_H) / 2;
        const int fundoR = (fundo >> 11) * 255 / 31;
        const int fundoG = ((fundo >> 5) & 63) * 255 / 63;
        const int fundoB = (fundo & 31) * 255 / 31;
        for (int linha = 0; linha < ICON_GOOGLE_H; ++linha) {
            for (int coluna = 0; coluna < ICON_GOOGLE_W; ++coluna) {
                const uint32_t pixel = pgm_read_dword(ICON_GOOGLE_ARGB + linha * ICON_GOOGLE_W + coluna);
                const int transparencia = 255 - (pixel >> 24);
                const int r = ((pixel >> 16) & 255) + (fundoR * transparencia + 127) / 255;
                const int g = ((pixel >> 8) & 255) + (fundoG * transparencia + 127) / 255;
                const int b = (pixel & 255) + (fundoB * transparencia + 127) / 255;
                linhaCampo[coluna] = corRgb565(r, g, b);
            }
            pintarLinhaRelogio(iconeX, iconeY + linha, linhaCampo, ICON_GOOGLE_W);
        }
    } else if (fonte == FontePrevisaoClima::OPEN_METEO) {
        desenharTextoBaseline(
            "O-M", caixa.x, y, caixa.largura,
            altura, y + (REL_RODAPE_INFO_BASELINE - REL_RODAPE_INFO_Y), fontesPequenasRelogio->pequena,
            COR_PROVEDOR_OPEN_METEO, fundo, false, true
        );
    }
}

void desenharIndicadorWifiRelogio(const EstadoUiTftPoc& estado) {
    CaixaLayoutRelogio caixa;
    if (!posicionarElementoLayout(LAYOUT_WIFI, caixa)) {
        return;
    }
    const CapturaContornoRelogio captura(LAYOUT_WIFI);
    desenharIconeAlpha(
        estado.wifiLigado ? ICON_WIFI_ON_ALPHA : ICON_WIFI_OFF_ALPHA,
        WIFI_ICON_WIDTH,
        WIFI_ICON_HEIGHT,
        caixa.x,
        caixa.y,
        coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO],
        coresRelogio[FUNDO_RELOGIO],
        true
    );
}

void desenharRodapeRelogio(const EstadoUiTftPoc& estado) {
    preencherAreaRelogio(
        0,
        REL_LINHA_INFERIOR_Y,
        TFT_LARGURA,
        TFT_ALTURA - REL_LINHA_INFERIOR_Y,
        coresRelogio[FUNDO_RELOGIO]
    );
    desenharLinhaLayoutRelogio(LAYOUT_LINHA_RODAPE);
    desenharIconeAlarmeRelogio();
    desenharConteudoProximoAlarmeRelogio(estado);
    desenharLinhaLayoutRelogio(LAYOUT_DIVISOR_ALARME);
    desenharLinhaLayoutRelogio(LAYOUT_DIVISOR_WIFI);
    desenharClimaRodapeRelogio(estado.colunasClima[0]);
    desenharProvedorRodapeRelogio(estado.colunasClima[0].fonte);
    desenharIndicadorWifiRelogio(estado);
}

void desenharRelogio(const EstadoUiTftPoc& estado) {
    layoutEmDesenho = &estado.layoutRelogio;
    desenharCabecalhoRelogio(estado);
    desenharConteudoRelogio(estado);
    desenharRodapeRelogio(estado);
    desenharIconesMaterialLayout();

    // Os elementos deslocados formam uma camada estável sobre o desenho original.
    pintandoElementosMovidos = true;
    desenharDataLayoutRelogio(estado);
    desenharSensorCabecalhoRelogio(estado);
    desenharIconeSensorRelogio(estado);
    desenharLinhaLayoutRelogio(LAYOUT_LINHA_CABECALHO);
    desenharParEditavelRelogio(estado, LAYOUT_HORAS);
    desenharParEditavelRelogio(estado, LAYOUT_MINUTOS);
    desenharParEditavelRelogio(estado, LAYOUT_SEGUNDOS);
    desenharChimeCorpoRelogio(estado);
    desenharCoracaoRelogio(estado);
    if (estado.climaAgora) {
        desenharIconePrevisaoRelogio(estado.colunasClima[0], LAYOUT_ICONE_AGORA);
        desenharTemperaturaAgora(estado.colunasClima[0]);
        desenharLinhaLayoutRelogio(LAYOUT_DIVISOR_AGORA);
        desenharIndicadoresClimaAgora(estado.colunasClima[0]);
    } else {
        for (size_t indice = 0; indice < QUANTIDADE_COLUNAS_PREVISAO_CLIMA; ++indice) {
            desenharRotuloPeriodo(estado.colunasClima[indice], indice);
            desenharIconePrevisaoRelogio(estado.colunasClima[indice],
                static_cast<ElementoLayoutRelogio>(LAYOUT_ICONE_PERIODO_0 + indice));
            desenharTemperaturaPeriodo(estado.colunasClima[indice], indice);
        }
        desenharLinhaLayoutRelogio(LAYOUT_DIVISOR_PERIODO_1);
        desenharLinhaLayoutRelogio(LAYOUT_DIVISOR_PERIODO_2);
    }
    desenharLinhaLayoutRelogio(LAYOUT_DIVISOR);
    desenharLinhaLayoutRelogio(LAYOUT_LINHA_RODAPE);
    desenharIconeAlarmeRelogio();
    desenharConteudoProximoAlarmeRelogio(estado);
    desenharLinhaLayoutRelogio(LAYOUT_DIVISOR_ALARME);
    desenharLinhaLayoutRelogio(LAYOUT_DIVISOR_WIFI);
    desenharClimaRodapeRelogio(estado.colunasClima[0]);
    desenharProvedorRodapeRelogio(estado.colunasClima[0].fonte);
    desenharIndicadorWifiRelogio(estado);
    desenharIconesMaterialLayout();
    pintandoElementosMovidos = false;
    layoutEmDesenho = nullptr;
}

uint32_t atualizarRelogioParcial(
    const EstadoUiTftPoc& estado,
    const EstadoUiTftPoc& anterior
) {
    uint32_t campos = 0;
    campos += desenharParEditavelRelogio(estado, LAYOUT_HORAS, &anterior);
    campos += desenharParEditavelRelogio(estado, LAYOUT_MINUTOS, &anterior);
    campos += desenharParEditavelRelogio(estado, LAYOUT_SEGUNDOS, &anterior);
    const bool descricaoClimaMudou =
        estado.colunasClima[0].condicaoDisponivel !=
            anterior.colunasClima[0].condicaoDisponivel ||
        estado.colunasClima[0].descricao != anterior.colunasClima[0].descricao ||
        estado.colunasClima[0].umidadePercentual != anterior.colunasClima[0].umidadePercentual;
    if (strcmp(estado.dataRelogio, anterior.dataRelogio) != 0) {
        desenharCabecalhoRelogio(estado);
        ++campos;
    } else if (
        estado.climaValido != anterior.climaValido ||
        estado.temperaturaDecimosC != anterior.temperaturaDecimosC ||
        estado.umidadePercentual != anterior.umidadePercentual
    ) {
        if (areasSujasRelogio == nullptr) {
            // No layout padrão, apaga os pixels que sobrariam se o valor encurtasse.
            const auto layoutAnterior = prepararLayoutSensorCabecalhoRelogio(anterior);
            const auto caixaAnterior = layoutAnterior.caixa;
            const auto iconeAnterior = layoutAnterior.caixaIcone;
            preencherAreaRelogio(caixaAnterior.x, caixaAnterior.y, caixaAnterior.largura,
                caixaAnterior.altura, coresRelogio[FUNDO_RELOGIO]);
            preencherAreaRelogio(iconeAnterior.x, iconeAnterior.y, iconeAnterior.largura,
                iconeAnterior.altura, coresRelogio[FUNDO_RELOGIO]);
        }
        desenharSensorCabecalhoRelogio(estado);
        desenharIconeSensorRelogio(estado);
        ++campos;
    }
    if (descricaoClimaMudou) {
        desenharClimaRodapeRelogio(estado.colunasClima[0]);
        ++campos;
    }
    if (estado.colunasClima[0].fonte != anterior.colunasClima[0].fonte) {
        desenharProvedorRodapeRelogio(estado.colunasClima[0].fonte);
        ++campos;
    }
    if (estado.chimeAtivo != anterior.chimeAtivo) {
        desenharChimeCorpoRelogio(estado, true);
        ++campos;
    }
    if (estado.coracaoAceso != anterior.coracaoAceso) {
        desenharCoracaoRelogio(estado);
        ++campos;
    }
    const ColunaPrevisaoClima& clima = estado.colunasClima[0];
    const ColunaPrevisaoClima& climaAnterior = anterior.colunasClima[0];
    if (estado.climaAgora) {
        if (!anterior.climaAgora || colunaClimaMudou(clima, climaAnterior) ||
            clima.umidadePercentual != climaAnterior.umidadePercentual ||
            clima.precipitacaoPercentual != climaAnterior.precipitacaoPercentual ||
            clima.ventoKmh != climaAnterior.ventoKmh) {
            desenharClimaAgora(clima);
            ++campos;
        }
    } else if (anterior.climaAgora) {
        desenharClimaPorPeriodos(estado);
        ++campos;
    } else {
        for (
            size_t indice = 0;
            indice < QUANTIDADE_COLUNAS_PREVISAO_CLIMA;
            ++indice
        ) {
            if (
                colunaClimaMudou(
                    estado.colunasClima[indice],
                    anterior.colunasClima[indice]
                )
            ) {
                desenharColunaClimaRelogio(
                    estado.colunasClima[indice],
                    indice
                );
                ++campos;
            }
        }
    }
    if (
        estado.proximoAlarmeDisponivel != anterior.proximoAlarmeDisponivel ||
        strcmp(
            estado.proximoAlarmeHorario,
            anterior.proximoAlarmeHorario
        ) != 0 ||
        strcmp(
            estado.proximoAlarmeDia,
            anterior.proximoAlarmeDia
        ) != 0
    ) {
        if (
            estado.proximoAlarmeDisponivel !=
            anterior.proximoAlarmeDisponivel
        ) {
            desenharIconeAlarmeRelogio();
            ++campos;
        }
        desenharConteudoProximoAlarmeRelogio(estado);
        ++campos;
    }
    if (estado.wifiLigado != anterior.wifiLigado) {
        desenharIndicadorWifiRelogio(estado);
        ++campos;
    }
    return campos;
}

uint32_t recomporRelogioParcial(const EstadoUiTftPoc& estado, const EstadoUiTftPoc& anterior) {
    const LayoutRelogio padrao;
    if (layoutsRelogioIguais(estado.layoutRelogio, padrao)) {
        return atualizarRelogioParcial(estado, anterior);
    }
    // O mesmo atualizador enumera as pinturas dos dois estados sem tocar no SPI.
    AreasSujasRelogio sujas;
    areasSujasRelogio = &sujas;
    layoutEmDesenho = &anterior.layoutRelogio;
    atualizarRelogioParcial(anterior, estado);
    layoutEmDesenho = &estado.layoutRelogio;
    atualizarRelogioParcial(estado, anterior);
    layoutEmDesenho = nullptr;
    areasSujasRelogio = nullptr;
    for (size_t indice = 0; indice < sujas.quantidade; ++indice) {
        recorteRelogio = &sujas.areas[indice];
        desenharRelogio(estado);
    }
    recorteRelogio = nullptr;
    return sujas.quantidade;
}

bool elementoRadioVisivel(const EstadoUiTftPoc& estado, ElementoLayoutRelogio elemento) {
    if (estado.layoutRelogio.elementos[elemento].oculto) return false;
    const auto grupo = ELEMENTOS_LAYOUT[elemento].grupo;
    return grupo == GrupoLayoutRelogio::COMUM || grupo == GrupoLayoutRelogio::RADIO ||
        (estado.climaAgora ? grupo == GrupoLayoutRelogio::AGORA : grupo == GrupoLayoutRelogio::PERIODOS);
}

const char* textoCampoRadio(const EstadoUiTftPoc& estado, ElementoLayoutRelogio elemento,
    char* valor, size_t tamanho) {
    switch (elemento) {
        case LAYOUT_RADIO_ESTADO: return estado.radioWebMutada && estado.dadosWebValidos ? "Mudo" :
            (estado.estadoWeb[0] ? estado.estadoWeb : "-");
        case LAYOUT_RADIO_VOLUME:
            snprintf(valor, tamanho, "VOL  %d/%d",
                constrain(estado.volume, VOLUME_MINIMO, VOLUME_MAXIMO), VOLUME_MAXIMO);
            break;
        case LAYOUT_RADIO_POSICAO:
            snprintf(valor, tamanho, "%u/%u", estado.posicaoRadioWeb, estado.quantidadeRadiosWeb);
            break;
        default: break;
    }
    return valor;
}

CaixaLayoutRelogio caixaPadraoTextoRadio(ElementoLayoutRelogio elemento, const char* texto,
    const FonteAa& fonte) {
    auto caixa = caixaPadraoLayout(elemento);
    int largura = 98;
    int altura = 18;
    int baseline = 136;
    bool centralizar = false;
    switch (elemento) {
        case LAYOUT_RADIO_ESTADO:
            largura = WEB_ESTADO_LARGURA;
            altura = WEB_ESTADO_ALTURA;
            baseline = 78;
            centralizar = true;
            break;
        case LAYOUT_RADIO_POSICAO:
            largura = WEB_RODAPE_POSICAO_LARGURA;
            altura = WEB_RODAPE_POSICAO_ALTURA;
            centralizar = true;
            break;
        default: break;
    }
    const auto medida = medirTextoVisivel(texto, fonte);
    caixa.largura = min(largura, max(1, medida.direita - medida.esquerda));
    caixa.altura = min(altura, max(1, medida.base - medida.topo));
    if (centralizar) caixa.x += (largura - caixa.largura) / 2;
    caixa.y = constrain(baseline + medida.topo, 0, TFT_ALTURA - caixa.altura);
    return caixa;
}

void desenharCampoRadio(const EstadoUiTftPoc& estado, ElementoLayoutRelogio elemento) {
    const uint16_t fundo = coresRelogio[FUNDO_RELOGIO];
    const uint16_t cor = coresRelogio[DATA_TEMPERATURAS_RELOGIO];
    const uint16_t destaque = coresRelogio[HORAS_RELOGIO];
    const uint16_t secundario = coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO];
    const FonteAa& pequena = fontesPequenasRelogio->pequena;
    char valor[32] = "-";
    if (campoRadioTextoVariavel(elemento)) {
        const FonteAa& fonte = pequena;
        const char* texto = textoCampoRadio(estado, elemento, valor, sizeof(valor));
        auto caixa = caixaPadraoTextoRadio(elemento, texto, fonte);
        if (!aplicarPosicaoLayout(elemento, caixa)) return;
        const CapturaContornoRelogio captura(elemento);
        const int x = min(static_cast<int>(caixa.x), TFT_LARGURA - caixa.largura);
        const int y = min(static_cast<int>(caixa.y), TFT_ALTURA - caixa.altura);
        desenharTextoVisivel(texto, x, y, caixa.largura, caixa.altura, fonte,
            elemento == LAYOUT_RADIO_ESTADO ? secundario : cor, fundo);
        return;
    }
    CaixaLayoutRelogio caixa;
    if (!posicionarElementoLayout(elemento, caixa)) return;
    if (elemento == LAYOUT_RADIO_SINAL || elemento == LAYOUT_RADIO_ESTACAO) {
        // Mantém válidas as posições anteriores ao uso da caixa fixa.
        caixa.x = min(static_cast<int>(caixa.x), TFT_LARGURA - caixa.largura);
        caixa.y = min(static_cast<int>(caixa.y), TFT_ALTURA - caixa.altura);
    }
    const CapturaContornoRelogio captura(elemento);
    switch (elemento) {
        case LAYOUT_RADIO_ESTACAO: {
            char nome[sizeof(estado.estacao) + 3];
            strlcpy(nome, estado.estacao[0] ? estado.estacao : "-", sizeof(nome));
            const auto& fonte = fonteQueCabe(nome, caixa.largura, caixa.altura);
            // Somente nomes que excedem a menor fonte precisam ser abreviados.
            if (larguraTexto(nome, fonte) > caixa.largura) {
                size_t fim = strlen(nome);
                do {
                    do {
                        --fim;
                    } while (fim > 0 && (static_cast<uint8_t>(nome[fim]) & 0xC0) == 0x80);
                    memcpy(nome + fim, "...", 4);
                } while (fim > 0 && larguraTexto(nome, fonte) > caixa.largura);
            }
            desenharTexto(nome, caixa.x, caixa.y, caixa.largura, caixa.altura,
                fonte, destaque, fundo, true);
            return;
        }
        case LAYOUT_RADIO_ESTRELAS:
            for (uint8_t i = 0; i < 5; ++i) {
                const bool preenchida = i < estado.estrelasWeb;
                desenharIconeAlpha(preenchida ? ICON_STAR_FILLED_A4 : ICON_STAR_OUTLINE_A4,
                    ICON_STAR_W, ICON_STAR_H, caixa.x + i * ICON_STAR_W, caixa.y,
                    preenchida ? destaque : secundario, fundo);
            }
            return;
        case LAYOUT_RADIO_CODEC:
            if (estado.dadosWebValidos && estado.codec[0]) strlcpy(valor, estado.codec, sizeof(valor));
            break;
        case LAYOUT_RADIO_BITRATE:
            if (estado.dadosWebValidos && estado.bitrate > 0) {
                const uint32_t kbps = estado.bitrate > 1000 ? (estado.bitrate + 500) / 1000 : estado.bitrate;
                snprintf(valor, sizeof(valor), "%lu kbps", static_cast<unsigned long>(kbps));
            }
            break;
        case LAYOUT_RADIO_BUFFER:
            if (estado.dadosWebValidos) snprintf(valor, sizeof(valor), "%lu,%lu s",
                static_cast<unsigned long>(estado.bufferMs / 1000),
                static_cast<unsigned long>(estado.bufferMs % 1000 / 100));
            break;
        case LAYOUT_RADIO_SINAL:
            if (estado.wifiConectado) snprintf(valor, sizeof(valor), "%d dBm", estado.wifiRssi);
            break;
        case LAYOUT_RADIO_BARRA: {
            const auto area = areaDePinturaRelogio(caixa.x, caixa.y, caixa.largura, caixa.altura);
            if (!area.largura || !area.altura) return;
            const uint16_t inativa = misturarCor(fundo, destaque, 3);
            for (int i = 0; i < WEB_RODAPE_BARRA_SEGMENTOS; ++i) {
                const int x = caixa.x + i * 7 / 2;
                const uint16_t corSegmento = i < estado.volume ? destaque : inativa;
                registrarContornoRelogio(x, caixa.y, WEB_RODAPE_BARRA_LARGURA, caixa.altura);
                preencherAreaRelogio(x, caixa.y, WEB_RODAPE_BARRA_LARGURA, caixa.altura, corSegmento);
            }
            return;
        }
        default: return;
    }
    desenharTexto(valor, caixa.x + 50, caixa.y, caixa.largura - 50, caixa.altura,
        pequena, cor, fundo, false, true);
}

void desenharElementoCompartilhado(const EstadoUiTftPoc& estado, ElementoLayoutRelogio elemento,
    const EstadoUiTftPoc* anterior = nullptr) {
    switch (elemento) {
        case LAYOUT_HORAS: case LAYOUT_MINUTOS: case LAYOUT_SEGUNDOS:
            desenharParEditavelRelogio(estado, elemento, anterior); break;
        case LAYOUT_DATA: desenharDataLayoutRelogio(estado); break;
        case LAYOUT_SENSOR: desenharSensorCabecalhoRelogio(estado); break;
        case LAYOUT_ICONE_SENSOR: desenharIconeSensorRelogio(estado); break;
        case LAYOUT_ICONE_SPEED: case LAYOUT_ICONE_CODEC: case LAYOUT_ICONE_MEMORY:
            desenharIconeMaterialLayout(elemento); break;
        case LAYOUT_CHIME: desenharChimeCorpoRelogio(estado); break;
        case LAYOUT_CORACAO: desenharCoracaoRelogio(estado); break;
        case LAYOUT_WIFI: desenharIndicadorWifiRelogio(estado); break;
        case LAYOUT_ICONE_ALARME: desenharIconeAlarmeRelogio(); break;
        case LAYOUT_PROXIMO_ALARME: desenharConteudoProximoAlarmeRelogio(estado); break;
        case LAYOUT_CLIMA_RODAPE: desenharClimaRodapeRelogio(estado.colunasClima[0]); break;
        case LAYOUT_PROVEDOR: desenharProvedorRodapeRelogio(estado.colunasClima[0].fonte); break;
        case LAYOUT_ICONE_AGORA: desenharIconePrevisaoRelogio(estado.colunasClima[0], elemento); break;
        case LAYOUT_TEMPERATURA_AGORA: desenharTemperaturaAgora(estado.colunasClima[0]); break;
        case LAYOUT_ICONE_PERIODO_0: case LAYOUT_ICONE_PERIODO_1: case LAYOUT_ICONE_PERIODO_2:
            desenharIconePrevisaoRelogio(estado.colunasClima[elemento - LAYOUT_ICONE_PERIODO_0], elemento); break;
        case LAYOUT_TEMPERATURA_PERIODO_0: case LAYOUT_TEMPERATURA_PERIODO_1: case LAYOUT_TEMPERATURA_PERIODO_2:
            desenharTemperaturaPeriodo(estado.colunasClima[elemento - LAYOUT_TEMPERATURA_PERIODO_0],
                elemento - LAYOUT_TEMPERATURA_PERIODO_0); break;
        case LAYOUT_ROTULO_PERIODO_0: case LAYOUT_ROTULO_PERIODO_1: case LAYOUT_ROTULO_PERIODO_2:
            desenharRotuloPeriodo(estado.colunasClima[elemento - LAYOUT_ROTULO_PERIODO_0],
                elemento - LAYOUT_ROTULO_PERIODO_0); break;
        case LAYOUT_AGORA_CHUVA: case LAYOUT_AGORA_UMIDADE: case LAYOUT_AGORA_VENTO:
            desenharIndicadoresClimaAgora(estado.colunasClima[0], elemento - LAYOUT_AGORA_CHUVA); break;
        default:
            if (elemento >= LAYOUT_RADIO_ESTACAO) desenharCampoRadio(estado, elemento);
            else desenharLinhaLayoutRelogio(elemento);
            break;
    }
}

bool elementoRadioMudou(ElementoLayoutRelogio elemento, const EstadoUiTftPoc& estado,
    const EstadoUiTftPoc& anterior) {
    const auto& clima = estado.colunasClima[0];
    const auto& climaAnterior = anterior.colunasClima[0];
    switch (elemento) {
        case LAYOUT_HORAS: return estado.hora != anterior.hora || estado.horarioDisponivel != anterior.horarioDisponivel;
        case LAYOUT_MINUTOS: return estado.minuto != anterior.minuto || estado.horarioDisponivel != anterior.horarioDisponivel;
        case LAYOUT_SEGUNDOS: return estado.segundo != anterior.segundo || estado.horarioDisponivel != anterior.horarioDisponivel;
        case LAYOUT_DATA: return strcmp(estado.dataRelogio, anterior.dataRelogio) != 0;
        case LAYOUT_ICONE_SENSOR: case LAYOUT_SENSOR: return estado.climaValido != anterior.climaValido ||
            estado.temperaturaDecimosC != anterior.temperaturaDecimosC || estado.umidadePercentual != anterior.umidadePercentual;
        case LAYOUT_CHIME: return estado.chimeAtivo != anterior.chimeAtivo;
        case LAYOUT_CORACAO: return estado.coracaoAceso != anterior.coracaoAceso;
        case LAYOUT_WIFI: return estado.wifiLigado != anterior.wifiLigado;
        case LAYOUT_PROXIMO_ALARME: return estado.proximoAlarmeDisponivel != anterior.proximoAlarmeDisponivel ||
            strcmp(estado.proximoAlarmeHorario, anterior.proximoAlarmeHorario) != 0 ||
            strcmp(estado.proximoAlarmeDia, anterior.proximoAlarmeDia) != 0;
        case LAYOUT_CLIMA_RODAPE: return clima.condicaoDisponivel != climaAnterior.condicaoDisponivel ||
            clima.descricao != climaAnterior.descricao || clima.umidadePercentual != climaAnterior.umidadePercentual;
        case LAYOUT_PROVEDOR: return clima.fonte != climaAnterior.fonte;
        case LAYOUT_ICONE_AGORA: case LAYOUT_TEMPERATURA_AGORA: return colunaClimaMudou(clima, climaAnterior);
        case LAYOUT_AGORA_CHUVA: return clima.precipitacaoPercentual != climaAnterior.precipitacaoPercentual;
        case LAYOUT_AGORA_UMIDADE: return clima.umidadePercentual != climaAnterior.umidadePercentual;
        case LAYOUT_AGORA_VENTO: return clima.ventoKmh != climaAnterior.ventoKmh;
        case LAYOUT_ICONE_PERIODO_0: case LAYOUT_ICONE_PERIODO_1: case LAYOUT_ICONE_PERIODO_2:
        case LAYOUT_TEMPERATURA_PERIODO_0: case LAYOUT_TEMPERATURA_PERIODO_1: case LAYOUT_TEMPERATURA_PERIODO_2:
        case LAYOUT_ROTULO_PERIODO_0: case LAYOUT_ROTULO_PERIODO_1: case LAYOUT_ROTULO_PERIODO_2: {
            const int indice = elemento >= LAYOUT_ROTULO_PERIODO_0 ? elemento - LAYOUT_ROTULO_PERIODO_0 :
                (elemento >= LAYOUT_TEMPERATURA_PERIODO_0 ? elemento - LAYOUT_TEMPERATURA_PERIODO_0 :
                elemento - LAYOUT_ICONE_PERIODO_0);
            return colunaClimaMudou(estado.colunasClima[indice], anterior.colunasClima[indice]);
        }
        case LAYOUT_RADIO_ESTACAO: return strcmp(estado.estacao, anterior.estacao) != 0;
        case LAYOUT_RADIO_ESTADO: return strcmp(estado.estadoWeb, anterior.estadoWeb) != 0 ||
            estado.radioWebMutada != anterior.radioWebMutada || estado.dadosWebValidos != anterior.dadosWebValidos;
        case LAYOUT_RADIO_ESTRELAS: return estado.estrelasWeb != anterior.estrelasWeb;
        case LAYOUT_RADIO_CODEC: return estado.dadosWebValidos != anterior.dadosWebValidos ||
            strcmp(estado.codec, anterior.codec) != 0;
        case LAYOUT_RADIO_BITRATE: return estado.dadosWebValidos != anterior.dadosWebValidos || estado.bitrate != anterior.bitrate;
        case LAYOUT_RADIO_BUFFER: return estado.dadosWebValidos != anterior.dadosWebValidos || estado.bufferMs != anterior.bufferMs;
        case LAYOUT_RADIO_VOLUME: case LAYOUT_RADIO_BARRA: return estado.volume != anterior.volume;
        case LAYOUT_RADIO_POSICAO: return estado.posicaoRadioWeb != anterior.posicaoRadioWeb ||
            estado.quantidadeRadiosWeb != anterior.quantidadeRadiosWeb;
        case LAYOUT_RADIO_SINAL: return estado.wifiConectado != anterior.wifiConectado || estado.wifiRssi != anterior.wifiRssi;
        default: return false;
    }
}

void desenharRadioWeb(const EstadoUiTftPoc& estado) {
    preencherAreaRelogio(0, 0, TFT_LARGURA, TFT_ALTURA, coresRelogio[FUNDO_RELOGIO]);
    compondoRadio = pintandoElementosMovidos = true;
    layoutEmDesenho = &estado.layoutRelogio;
    const bool previa = pixelsPreviaRelogio != nullptr;
    for (uint8_t i = 0; i < QUANTIDADE_ELEMENTOS_LAYOUT; ++i) {
        const auto elemento = static_cast<ElementoLayoutRelogio>(i);
        if (!previa) limitesRadio[i] = {};
        if (!elementoRadioVisivel(estado, elemento)) continue;
        if (!previa) limiteElementoRadio = &limitesRadio[i];
        desenharElementoCompartilhado(estado, elemento);
    }
    limiteElementoRadio = nullptr;
    layoutEmDesenho = nullptr;
    compondoRadio = pintandoElementosMovidos = false;
}

uint32_t atualizarRadioWebParcial(const EstadoUiTftPoc& estado, const EstadoUiTftPoc& anterior) {
    if (estado.climaAgora != anterior.climaAgora) {
        desenharRadioWeb(estado);
        return 1;
    }
    AreasSujasRelogio sujas;
    compondoRadio = pintandoElementosMovidos = true;
    areasSujasRelogio = &sujas;
    for (uint8_t i = 0; i < QUANTIDADE_ELEMENTOS_LAYOUT; ++i) {
        const auto elemento = static_cast<ElementoLayoutRelogio>(i);
        if (!elementoRadioVisivel(estado, elemento) || !elementoRadioMudou(elemento, estado, anterior)) continue;
        limiteElementoRadio = &limitesRadio[i];
        layoutEmDesenho = &anterior.layoutRelogio;
        desenharElementoCompartilhado(anterior, elemento, &estado);
        // Os pares de dígitos conservam o limite completo mesmo quando só um muda.
        if (elemento != LAYOUT_HORAS && elemento != LAYOUT_MINUTOS && elemento != LAYOUT_SEGUNDOS) {
            limitesRadio[i] = {};
        }
        layoutEmDesenho = &estado.layoutRelogio;
        desenharElementoCompartilhado(estado, elemento, &anterior);
    }
    limiteElementoRadio = nullptr;
    areasSujasRelogio = nullptr;
    layoutEmDesenho = &estado.layoutRelogio;
    for (size_t i = 0; i < sujas.quantidade; ++i) {
        recorteRelogio = &sujas.areas[i];
        pintandoElementosMovidos = false;
        preencherAreaRelogio(recorteRelogio->x, recorteRelogio->y, recorteRelogio->largura,
            recorteRelogio->altura, coresRelogio[FUNDO_RELOGIO]);
        uint8_t intersectam[QUANTIDADE_ELEMENTOS_LAYOUT];
        uint8_t quantidade = 0;
        for (uint8_t j = 0; j < QUANTIDADE_ELEMENTOS_LAYOUT; ++j) {
            const auto elemento = static_cast<ElementoLayoutRelogio>(j);
            if (elementoRadioVisivel(estado, elemento) && caixasIntersectam(limitesRadio[j], *recorteRelogio)) {
                intersectam[quantidade++] = j;
            }
        }
        pintandoElementosMovidos = quantidade > 1;
        for (uint8_t j = 0; j < quantidade; ++j) {
            desenharElementoCompartilhado(estado, static_cast<ElementoLayoutRelogio>(intersectam[j]));
        }
    }
    recorteRelogio = nullptr;
    layoutEmDesenho = nullptr;
    compondoRadio = pintandoElementosMovidos = false;
    return sujas.quantidade;
}

void desenharAlarmeAtivo(const EstadoUiTftPoc& estado) {
    desenharCabecalho("Alarme", estado.horarioDisponivel ? estado.indicadorTopoDireito : "");
    desenharIconeAlpha(
        ICON_ALARM_CLOCK_A4,
        ICON_ALARM_CLOCK_W,
        ICON_ALARM_CLOCK_H,
        66, 58,
        coresRelogio[ALARME_CHIME_RELOGIO],
        paletaAtual.fundo
    );
    tft.drawFastVLine(138, 31, 79, coresRelogio[DIVISORES_RELOGIO]);
    textoAuto(estado.mensagem, 154, 35, 254, 42, paletaAtual.destaque, paletaAtual.fundo, true, false, true);
    char resumo[64];
    snprintf(
        resumo,
        sizeof(resumo),
        "Vol. %d · adiado %u min",
        estado.volume,
        estado.minutosSonecaAlarme
    );
    desenharTexto(resumo, 154, 80, 254, 25, FONTE_AA_NORMAL, paletaAtual.primaria, paletaAtual.fundo, true);
    desenharRodape("A: adiar / silenciar", "B: cancelar");
}

void desenharDiaAlarme(const EstadoUiTftPoc& estado, uint8_t dia) {
    static constexpr const char* DIAS[] = {
        "Dom", "Seg", "Ter", "Qua", "Qui", "Sex", "Sáb"
    };
    const int x = 9 + dia * 60;
    const bool marcado = (estado.mascaraDiasAlarme & (1U << dia)) != 0;
    const bool foco = dia == estado.diaSelecionadoAlarme;
    desenharCartao(x, 58, 52, 32, foco);
    desenharTexto(
        DIAS[dia],
        x + 2, 62, 48, 24,
        FONTE_AA_PEQUENA,
        marcado ? paletaAtual.primaria : paletaAtual.atenuada,
        foco ? paletaAtual.superficie : paletaAtual.fundo,
        true
    );
}

void desenharAjudaDiasAlarme(const EstadoUiTftPoc& estado) {
    desenharTexto(
        estado.ajudaCampoAlarme,
        10, 97, 408, 18,
        FONTE_AA_PEQUENA,
        paletaAtual.secundaria,
        paletaAtual.fundo,
        true
    );
}

void desenharDiasAlarme(const EstadoUiTftPoc& estado) {
    desenharTexto(
        "Dias personalizados",
        10, 28, 408, 20,
        FONTE_AA_NORMAL,
        paletaAtual.primaria,
        paletaAtual.fundo,
        true
    );
    for (uint8_t dia = 0; dia < 7; ++dia) {
        desenharDiaAlarme(estado, dia);
    }
    desenharAjudaDiasAlarme(estado);
}

void desenharListaAlarmes(const EstadoUiTftPoc& estado) {
    const uint8_t quantidade = min(
        estado.quantidadeItensAlarmes,
        static_cast<uint8_t>(2)
    );
    desenharLista(
        estado.itensAlarmes,
        quantidade,
        min(
            estado.itemAlarmeSelecionado,
            quantidade > 0
                ? static_cast<uint8_t>(quantidade - 1)
                : static_cast<uint8_t>(0)
        )
    );
}

void desenharRotuloCampoAlarme(const EstadoUiTftPoc& estado) {
    desenharTexto(
        estado.rotuloCampoAlarme,
        56, 40, 316, 18,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.fundo,
        true
    );
}

void desenharValorCampoAlarme(const EstadoUiTftPoc& estado) {
    textoAuto(
        estado.valorCampoAlarme,
        56, 58, 316, 34,
        paletaAtual.destaque,
        paletaAtual.fundo,
        true,
        false,
        true
    );
}

void desenharAjudaCampoAlarme(const EstadoUiTftPoc& estado) {
    desenharTexto(
        estado.ajudaCampoAlarme,
        20, 102, 388, 17,
        FONTE_AA_PEQUENA,
        paletaAtual.secundaria,
        paletaAtual.fundo,
        true
    );
}

void desenharCampoAlarme(const EstadoUiTftPoc& estado) {
    desenharCartao(42, 35, 344, 66, false);
    desenharRotuloCampoAlarme(estado);
    desenharValorCampoAlarme(estado);
    desenharAjudaCampoAlarme(estado);
}

void desenharErroPersistenciaAlarme(const EstadoUiTftPoc& estado) {
    desenharTexto(
        estado.erroPersistenciaAlarme ? "Falha ao salvar" : "",
        100, 103, 228, 16,
        FONTE_AA_PEQUENA,
        paletaAtual.primaria,
        paletaAtual.fundo,
        true
    );
}

void desenharConfiguracaoAlarmes(const EstadoUiTftPoc& estado) {
    desenharCabecalho(estado.titulo, estado.indicadorTopoDireito);
    switch (estado.vistaAlarmes) {
        case VistaAlarmesUiTft::LISTA:
            desenharListaAlarmes(estado);
            break;
        case VistaAlarmesUiTft::EDITOR:
            desenharCampoAlarme(estado);
            break;
        case VistaAlarmesUiTft::DIAS_PERSONALIZADOS:
            desenharDiasAlarme(estado);
            break;
        case VistaAlarmesUiTft::CONFIRMAR_EXCLUSAO:
            desenharCampoAlarme(estado);
            desenharCartao(87, 45, 254, 58, true);
            desenharTexto("Excluir alarme?", 98, 49, 232, 20, FONTE_AA_NORMAL, paletaAtual.primaria, paletaAtual.superficie, true);
            desenharTexto("A: não          B: sim", 98, 74, 232, 18, FONTE_AA_PEQUENA, paletaAtual.primaria, paletaAtual.superficie, true);
            break;
        case VistaAlarmesUiTft::CONFIRMAR_SAIDA:
        case VistaAlarmesUiTft::AVISO_SALVO:
        case VistaAlarmesUiTft::EDITOR_CAMPO:
        case VistaAlarmesUiTft::DATA_UNICA:
        case VistaAlarmesUiTft::EDITAR_NOME:
        default:
            desenharCampoAlarme(estado);
            break;
    }
    if (estado.erroPersistenciaAlarme) {
        desenharErroPersistenciaAlarme(estado);
    }
    switch (estado.vistaAlarmes) {
        case VistaAlarmesUiTft::LISTA:
            desenharRodape("A: gira · entra", "B: volta");
            break;
        case VistaAlarmesUiTft::DIAS_PERSONALIZADOS:
            desenharRodape("A: gira · marca", "B: volta");
            break;
        case VistaAlarmesUiTft::EDITOR:
            desenharRodape("A: gira · entra", "B: ajusta · volta");
            break;
        default:
            desenharRodape("A: confirma", "B: cancela / volta");
            break;
    }
}

bool ehMenuHorizontal(const EstadoUiTftPoc& estado) {
    if (!estado.configuracoesEmLista) {
        return false;
    }
    return
        strcmp(estado.titulo, "Menu principal") == 0 ||
        strcmp(estado.titulo, "Configurações") == 0 ||
        strcmp(estado.titulo, "Áudio") == 0 ||
        strcmp(estado.titulo, "Nixies") == 0 ||
        strcmp(estado.titulo, "Relógio") == 0;
}

constexpr int MENU_MARGEM_HORIZONTAL = 6;
constexpr int MENU_LATERAL_LARGURA = 104;
constexpr int MENU_CENTRAL_X = 112;
constexpr int MENU_CENTRAL_LARGURA = 204;

void desenharItemLateralMenu(
    const char* texto,
    int x
) {
    if (texto == nullptr || texto[0] == '\0') {
        return;
    }
    const int ajusteAvanco = ajusteAvancoParaCaber(
        texto,
        FONTE_AA_PEQUENA,
        MENU_LATERAL_LARGURA,
        34,
        -2
    );
    desenharTextoVisivel(
        texto,
        x, 42, MENU_LATERAL_LARGURA, 34,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.fundo,
        true,
        false,
        ajusteAvanco
    );
}

void desenharConteudoMenuHorizontal(
    const EstadoUiTftPoc& estado,
    bool limparTudo = false
) {
    if (limparTudo) {
        limparConteudoTela();
    } else {
        tft.fillRect(
            0,
            ALTURA_CABECALHO,
            MENU_CENTRAL_X,
            TOPO_RODAPE - ALTURA_CABECALHO,
            paletaAtual.fundo
        );
        tft.fillRect(
            MENU_CENTRAL_X + MENU_CENTRAL_LARGURA,
            ALTURA_CABECALHO,
            TFT_LARGURA - MENU_CENTRAL_X - MENU_CENTRAL_LARGURA,
            TOPO_RODAPE - ALTURA_CABECALHO,
            paletaAtual.fundo
        );
    }

    const uint8_t quantidade = estado.quantidadeItensConfiguracoes;
    if (quantidade == 0) {
        return;
    }
    const uint8_t selecionado = min(
        estado.itemConfiguracaoSelecionado,
        static_cast<uint8_t>(quantidade - 1)
    );
    if (selecionado > 0) {
        desenharItemLateralMenu(
            estado.itensConfiguracoes[selecionado - 1].titulo,
            MENU_MARGEM_HORIZONTAL
        );
    }
    if (selecionado + 1 < quantidade) {
        desenharItemLateralMenu(
            estado.itensConfiguracoes[selecionado + 1].titulo,
            TFT_LARGURA - MENU_MARGEM_HORIZONTAL - MENU_LATERAL_LARGURA
        );
    }

    tft.fillRoundRect(
        MENU_CENTRAL_X, 31, MENU_CENTRAL_LARGURA, 75, 7,
        paletaAtual.superficie
    );
    tft.drawRoundRect(
        MENU_CENTRAL_X, 31, MENU_CENTRAL_LARGURA, 75, 7,
        paletaAtual.primaria
    );
    const char* titulo = estado.itensConfiguracoes[selecionado].titulo;
    constexpr int CONTEUDO_CENTRAL_X = MENU_CENTRAL_X + 8;
    constexpr int CONTEUDO_CENTRAL_LARGURA = MENU_CENTRAL_LARGURA - 16;
    const int ajusteAvanco = ajusteAvancoParaCaber(
        titulo,
        FONTE_AA_DESTAQUE,
        CONTEUDO_CENTRAL_LARGURA,
        34,
        -4
    );
    desenharTextoVisivel(
        titulo,
        CONTEUDO_CENTRAL_X, 43, CONTEUDO_CENTRAL_LARGURA, 34,
        FONTE_AA_DESTAQUE,
        paletaAtual.primaria,
        paletaAtual.superficie,
        true,
        false,
        ajusteAvanco
    );

    const ItemAlarmesUiTft& itemSelecionado =
        estado.itensConfiguracoes[selecionado];
    char complementoComposto[84];
    const char* complemento =
        itemSelecionado.valor[0] != '\0'
            ? itemSelecionado.valor
            : itemSelecionado.subtitulo;
    if (strcmp(estado.titulo, "Nixies") == 0) {
        snprintf(
            complementoComposto,
            sizeof(complementoComposto),
            "%s · %s",
            itemSelecionado.subtitulo,
            itemSelecionado.valor
        );
        complemento = complementoComposto;
    }
    desenharTextoVisivel(
        complemento,
        CONTEUDO_CENTRAL_X, 78, CONTEUDO_CENTRAL_LARGURA, 16,
        FONTE_AA_PEQUENA,
        paletaAtual.secundaria,
        paletaAtual.superficie,
        true
    );
}

void desenharMenuHorizontal(const EstadoUiTftPoc& estado) {
    desenharCabecalho(estado.titulo, estado.indicadorTopoDireito);
    desenharConteudoMenuHorizontal(estado, true);
    const bool menuNixies = strcmp(estado.titulo, "Nixies") == 0;
    const bool menuRestaurar =
        menuNixies &&
        strcmp(
            estado.itensConfiguracoes[
                estado.itemConfiguracaoSelecionado
            ].titulo,
            "Restaurar"
        ) == 0;
    desenharRodape(
        menuRestaurar
            ? "A: volta"
            : menuNixies
            ? "A: gira · volta"
            : "A: girar · navegar",
        menuRestaurar
            ? "B: restaura"
            : menuNixies
            ? "B: ajusta · volta"
            : "A: entrar · B: voltar"
    );
}

void desenharRotuloConfiguracao(const EstadoUiTftPoc& estado) {
    desenharTexto(
        estado.rotuloConfiguracao,
        48, 39, 332, 18,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.fundo,
        true
    );
}

void desenharValorConfiguracao(const EstadoUiTftPoc& estado) {
    textoAuto(
        estado.valorConfiguracao,
        48, 57, 332, 36,
        paletaAtual.destaque,
        paletaAtual.fundo,
        true,
        false,
        true
    );
}

void desenharAjudaConfiguracao(const EstadoUiTftPoc& estado) {
    desenharTexto(
        estado.ajudaConfiguracao,
        20, 103, 388, 16,
        FONTE_AA_PEQUENA,
        paletaAtual.secundaria,
        paletaAtual.fundo,
        true
    );
}

void desenharCampoConfiguracao(const EstadoUiTftPoc& estado) {
    desenharCartao(34, 34, 360, 68, false);
    desenharRotuloConfiguracao(estado);
    desenharValorConfiguracao(estado);
    desenharAjudaConfiguracao(estado);
}

void desenharConfiguracoes(const EstadoUiTftPoc& estado) {
    if (ehMenuHorizontal(estado)) {
        desenharMenuHorizontal(estado);
        return;
    }
    desenharCabecalho(estado.titulo, estado.indicadorTopoDireito);
    if (estado.configuracoesEmLista) {
        desenharLista(
            estado.itensConfiguracoes,
            estado.quantidadeItensConfiguracoes,
            min(
                estado.itemConfiguracaoSelecionado,
                estado.quantidadeItensConfiguracoes > 0
                    ? static_cast<uint8_t>(
                        estado.quantidadeItensConfiguracoes - 1
                    )
                    : static_cast<uint8_t>(0)
            )
        );
        desenharRodape("A: gira · entra", "B: volta");
        return;
    }
    desenharCampoConfiguracao(estado);
    desenharRodape("A: confirma", "B: cancela");
}

uint32_t atualizarConfiguracoesParcial(
    const EstadoUiTftPoc& estado,
    const EstadoUiTftPoc& anterior
) {
    uint32_t campos = 0;
    if (
        strcmp(estado.titulo, anterior.titulo) != 0 ||
        strcmp(
            estado.indicadorTopoDireito,
            anterior.indicadorTopoDireito
        ) != 0
    ) {
        desenharCabecalho(estado.titulo, estado.indicadorTopoDireito);
        ++campos;
    }

    if (ehMenuHorizontal(estado)) {
        if (
            estado.itemConfiguracaoSelecionado !=
                anterior.itemConfiguracaoSelecionado ||
            estado.quantidadeItensConfiguracoes !=
                anterior.quantidadeItensConfiguracoes ||
            !itensListaIguais(
                estado.itensConfiguracoes,
                anterior.itensConfiguracoes,
                estado.quantidadeItensConfiguracoes
            )
        ) {
            desenharConteudoMenuHorizontal(estado);
            ++campos;
        }
        return campos;
    }

    if (estado.configuracoesEmLista) {
        campos += atualizarListaParcial(
            estado.itensConfiguracoes,
            estado.quantidadeItensConfiguracoes,
            estado.itemConfiguracaoSelecionado,
            anterior.itensConfiguracoes,
            anterior.quantidadeItensConfiguracoes,
            anterior.itemConfiguracaoSelecionado
        );
        return campos;
    }

    if (
        strcmp(
            estado.rotuloConfiguracao,
            anterior.rotuloConfiguracao
        ) != 0
    ) {
        desenharRotuloConfiguracao(estado);
        ++campos;
    }
    if (
        strcmp(estado.valorConfiguracao, anterior.valorConfiguracao) != 0
    ) {
        desenharValorConfiguracao(estado);
        ++campos;
    }
    if (
        strcmp(estado.ajudaConfiguracao, anterior.ajudaConfiguracao) != 0
    ) {
        desenharAjudaConfiguracao(estado);
        ++campos;
    }
    return campos;
}

uint32_t atualizarConfiguracaoAlarmesParcial(
    const EstadoUiTftPoc& estado,
    const EstadoUiTftPoc& anterior
) {
    uint32_t campos = 0;
    if (
        strcmp(estado.titulo, anterior.titulo) != 0 ||
        strcmp(
            estado.indicadorTopoDireito,
            anterior.indicadorTopoDireito
        ) != 0
    ) {
        desenharCabecalho(estado.titulo, estado.indicadorTopoDireito);
        ++campos;
    }

    if (estado.vistaAlarmes == VistaAlarmesUiTft::LISTA) {
        campos += atualizarListaParcial(
            estado.itensAlarmes,
            estado.quantidadeItensAlarmes,
            estado.itemAlarmeSelecionado,
            anterior.itensAlarmes,
            anterior.quantidadeItensAlarmes,
            anterior.itemAlarmeSelecionado
        );
    } else if (
        estado.vistaAlarmes == VistaAlarmesUiTft::DIAS_PERSONALIZADOS
    ) {
        for (uint8_t dia = 0; dia < 7; ++dia) {
            const uint8_t mascara = static_cast<uint8_t>(1U << dia);
            if (
                dia == estado.diaSelecionadoAlarme ||
                dia == anterior.diaSelecionadoAlarme ||
                (estado.mascaraDiasAlarme & mascara) !=
                    (anterior.mascaraDiasAlarme & mascara)
            ) {
                desenharDiaAlarme(estado, dia);
                ++campos;
            }
        }
        if (
            strcmp(estado.ajudaCampoAlarme, anterior.ajudaCampoAlarme) != 0
        ) {
            desenharAjudaDiasAlarme(estado);
            ++campos;
        }
    } else if (
        estado.vistaAlarmes != VistaAlarmesUiTft::CONFIRMAR_EXCLUSAO
    ) {
        if (
            strcmp(
                estado.rotuloCampoAlarme,
                anterior.rotuloCampoAlarme
            ) != 0
        ) {
            desenharRotuloCampoAlarme(estado);
            ++campos;
        }
        if (
            strcmp(estado.valorCampoAlarme, anterior.valorCampoAlarme) != 0
        ) {
            desenharValorCampoAlarme(estado);
            ++campos;
        }
        if (
            strcmp(estado.ajudaCampoAlarme, anterior.ajudaCampoAlarme) != 0
        ) {
            desenharAjudaCampoAlarme(estado);
            ++campos;
        }
    }

    if (
        estado.erroPersistenciaAlarme != anterior.erroPersistenciaAlarme
    ) {
        if (estado.erroPersistenciaAlarme) {
            desenharErroPersistenciaAlarme(estado);
        } else if (
            estado.vistaAlarmes == VistaAlarmesUiTft::DIAS_PERSONALIZADOS
        ) {
            desenharAjudaDiasAlarme(estado);
        } else if (estado.vistaAlarmes == VistaAlarmesUiTft::LISTA) {
            desenharErroPersistenciaAlarme(estado);
        } else {
            desenharAjudaCampoAlarme(estado);
        }
        ++campos;
    }
    return campos;
}

void desenharImagemCompletaRgb565(const uint16_t* pixels) {
    tft.startWrite();
    tft.writeAddrWindow(0, 0, TFT_LARGURA, TFT_ALTURA);
    for (int y = 0; y < TFT_ALTURA; ++y) {
        const size_t inicio = static_cast<size_t>(y) * TFT_LARGURA;
        for (int x = 0; x < TFT_LARGURA; ++x) {
            linhaCampo[x] = pgm_read_word(&pixels[inicio + x]);
        }
        tft.writePixels(linhaCampo, TFT_LARGURA);
    }
    tft.endWrite();
}

void desenharSplash() {
    desenharImagemCompletaRgb565(minecraft_pixels);
}

void desenharEstado(const EstadoUiTftPoc& estado) {
    switch (estado.tela) {
        case TelaUiTftPoc::CONFIGURACAO_WIFI:
            desenharWifi(estado);
            break;
        case TelaUiTftPoc::CONECTANDO_RADIO_WEB:
            desenharImagemCompletaRgb565(TELA_CONECTANDO_RGB565);
            break;
        case TelaUiTftPoc::RADIO_WEB:
            desenharRadioWeb(estado);
            break;
        case TelaUiTftPoc::RELOGIO:
            desenharRelogio(estado);
            break;
        case TelaUiTftPoc::ALARME:
            desenharAlarmeAtivo(estado);
            break;
        case TelaUiTftPoc::CONFIGURACAO_ALARMES:
            desenharConfiguracaoAlarmes(estado);
            break;
        case TelaUiTftPoc::CONFIGURACOES:
            desenharConfiguracoes(estado);
            break;
        case TelaUiTftPoc::MENSAGEM:
        default:
            desenharMensagem(estado);
            break;
    }
}

bool configurarRenderRelogio(const AparenciaRelogio& aparencia) {
    bool aparenciaRelogioMudou = false;
    for (size_t indice = 0; indice < QUANTIDADE_CORES_APARENCIA; ++indice) {
        const uint16_t cor = corRgb565(aparencia.cores[indice]);
        aparenciaRelogioMudou |= coresRelogio[indice] != cor;
        coresRelogio[indice] = cor;
    }
    aparenciaRelogioMudou |= memcmp(aparenciaIconesRelogio.coresV4, aparencia.iconesClima.coresV4,
        sizeof(aparencia.iconesClima.coresV4)) != 0;
    aparenciaIconesRelogio = aparencia.iconesClima;
    // Os pesos recebidos da API ou da NVS já foram validados.
    const PesosFontesRelogio& pesos = aparencia.fontes;
    const auto* fontesPequenas = &FONTES_PEQUENAS_RELOGIO[(pesos.textosPequenos - 400) / 100];
    const bool orbitron = aparencia.familiaHorario == FamiliaHorarioRelogio::ORBITRON;
    const auto* fontesDigitos = orbitron ? FONTES_DIGITOS_ORBITRON : FONTES_DIGITOS_NOTO;
    const uint32_t* tamanhos = orbitron ? TAMANHOS_HORARIO_ORBITRON : TAMANHOS_HORARIO_NOTO_SANS;
    const size_t quantidadeTamanhos = orbitron
        ? sizeof(TAMANHOS_HORARIO_ORBITRON) / sizeof(*tamanhos)
        : sizeof(TAMANHOS_HORARIO_NOTO_SANS) / sizeof(*tamanhos);
    const uint32_t tamanho = tamanhoHorarioValido(
        aparencia.familiaHorario, aparencia.tamanhoHorario
    ) ? aparencia.tamanhoHorario :
        tamanhoHorarioPadrao(aparencia.familiaHorario);
    size_t indiceTamanho = quantidadeTamanhos - 1;
    for (size_t indice = 0; indice < quantidadeTamanhos; ++indice) {
        if (tamanhos[indice] == tamanho) {
            indiceTamanho = indice;
            break;
        }
    }
    const auto* fonteHorario = fontesDigitos[indiceTamanho + 1][(pesos.horasMinutos - 400) / 100];
    const auto* fonteSegundos = fontesDigitos[0][(pesos.textosPequenos - 400) / 100];
    aparenciaRelogioMudou |= fontesPequenasRelogio != fontesPequenas ||
        fonteHorarioRelogio != fonteHorario || fonteSegundosRelogio != fonteSegundos;
    fontesPequenasRelogio = fontesPequenas;
    fonteHorarioRelogio = fonteHorario;
    fonteSegundosRelogio = fonteSegundos;
    return aparenciaRelogioMudou;
}

}  // namespace

const DescritorLayoutRelogio& descritorLayoutRelogio(ElementoLayoutRelogio elemento) {
    return ELEMENTOS_LAYOUT[elemento];
}

bool iniciarUiTftPoc() {
    mutexRenderRelogio = xSemaphoreCreateMutex();
    const uint32_t heapAntes = ESP.getFreeHeap();
    const uint32_t psramAntes = ESP.getFreePsram();
    Serial.println("NV3007: preparando backlight GPIO46.");
    iniciarBacklight();
    Serial.printf(
        "NV3007: iniciando painel 142x428 a %lu Hz.\n",
        static_cast<unsigned long>(FREQUENCIA_SPI_TFT_HZ)
    );
    Serial.flush();
    const bool iniciou = tft.begin(FREQUENCIA_SPI_TFT_HZ);
    Serial.printf("NV3007: tft.begin=%s.\n", iniciou ? "OK" : "FALHA");
    Serial.flush();
    if (!iniciou) {
        disponivel = false;
        metricas.disponivel = false;
        aplicarBacklight(0, false);
        return false;
    }

    // Repete explicitamente a mesma sequencia do exemplo validado no painel.
    // begin() ja aplica a rotacao do construtor, mas esta chamada tambem
    // restabelece offsets e MADCTL antes das preferencias de cor.
    tft.setRotation(1);
    tft.invertDisplay(TFT_CORES_INVERTIDAS);
    tft.setTextWrap(false);
    disponivel =
        tft.width() == TFT_LARGURA && tft.height() == TFT_ALTURA;
    metricas.disponivel = disponivel;
    metricas.variacaoHeapBytes =
        static_cast<int32_t>(ESP.getFreeHeap()) -
        static_cast<int32_t>(heapAntes);
    metricas.variacaoPsramBytes =
        static_cast<int32_t>(ESP.getFreePsram()) -
        static_cast<int32_t>(psramAntes);
    if (disponivel) {
        Serial.println("NV3007: desenhando splash.");
        Serial.flush();
        desenharSplash();
        Serial.println("NV3007: splash concluida.");
        Serial.flush();
    }
    Serial.printf(
        "TFT NV3007 2.79: %s, %dx%d, SPI %lu Hz, heap %+ld bytes, "
        "PSRAM %+ld bytes.\n",
        disponivel ? "iniciado" : "falha/dimensoes inesperadas",
        tft.width(),
        tft.height(),
        static_cast<unsigned long>(FREQUENCIA_SPI_TFT_HZ),
        static_cast<long>(metricas.variacaoHeapBytes),
        static_cast<long>(metricas.variacaoPsramBytes)
    );
    return disponivel;
}

static void processarUiTftPocProtegido(const EstadoUiTftPoc& estado) {
    if (!disponivel) {
        return;
    }

    const bool coresMudaram = !possuiEstadoAnterior ||
        memcmp(estado.aparenciaRelogio.cores, estadoAnterior.aparenciaRelogio.cores,
            sizeof(estado.aparenciaRelogio.cores)) != 0;
    const bool aparenciaRelogioMudou = configurarRenderRelogio(estado.aparenciaRelogio);
    if (coresMudaram) {
        const uint16_t fundo = coresRelogio[FUNDO_RELOGIO];
        const uint16_t secundaria = coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO];
        paletaAtual = {
            coresRelogio[DATA_TEMPERATURAS_RELOGIO],
            coresRelogio[HORAS_RELOGIO],
            secundaria,
            misturarCor(fundo, secundaria, 10),
            misturarCor(fundo, secundaria, 2),
            fundo
        };
    }

    const bool telaTemLayout = estado.tela == TelaUiTftPoc::RELOGIO ||
        estado.tela == TelaUiTftPoc::RADIO_WEB;
    const bool aparenciaDaTelaMudou = coresMudaram || (telaTemLayout &&
        (aparenciaRelogioMudou || !layoutsRelogioIguais(estado.layoutRelogio, estadoAnterior.layoutRelogio)));

    const bool inversaoMudou =
        estado.coresInvertidas != coresInvertidasAplicadas;
    if (inversaoMudou) {
        tft.invertDisplay(estado.coresInvertidas);
        coresInvertidasAplicadas = estado.coresInvertidas;
    }

    const bool acordando = !tftLigadoAplicado && estado.tftLigado;
    const bool backlightMudou =
        !possuiEstadoAnterior ||
        estado.tftLigado != tftLigadoAplicado ||
        estado.brilhoTftPercentual != brilhoTftAplicado;
    if (backlightMudou && !acordando) {
        aplicarBacklight(estado.brilhoTftPercentual, estado.tftLigado);
        tftLigadoAplicado = estado.tftLigado;
        brilhoTftAplicado = estado.brilhoTftPercentual;
    }
    if (!estado.tftLigado) {
        estadoAnterior = estado;
        possuiEstadoAnterior = true;
        return;
    }

    if (
        possuiEstadoAnterior &&
        !acordando &&
        estado.revisao == estadoAnterior.revisao
    ) {
        return;
    }

    static bool usavaEstudio = false;
    const bool usarEstudio = telaTemLayout && estudioAtivo();
    const bool podeAtualizarParcial =
        usarEstudio == usavaEstudio &&
        possuiEstadoAnterior &&
        !acordando &&
        !aparenciaDaTelaMudou;
    if (
        podeAtualizarParcial &&
        estado.tela == TelaUiTftPoc::CONECTANDO_RADIO_WEB &&
        estadoAnterior.tela == TelaUiTftPoc::CONECTANDO_RADIO_WEB
    ) {
        estadoAnterior = estado;
        return;
    }
    const bool atualizacaoParcialWeb =
        podeAtualizarParcial &&
        estado.tela == TelaUiTftPoc::RADIO_WEB &&
        estadoAnterior.tela == TelaUiTftPoc::RADIO_WEB;
    const bool atualizacaoParcialRelogio =
        podeAtualizarParcial &&
        estado.tela == TelaUiTftPoc::RELOGIO &&
        estadoAnterior.tela == TelaUiTftPoc::RELOGIO;
    const bool atualizacaoParcialAlarmes =
        podeAtualizarParcial &&
        estado.tela == TelaUiTftPoc::CONFIGURACAO_ALARMES &&
        estadoAnterior.tela == TelaUiTftPoc::CONFIGURACAO_ALARMES &&
        estado.vistaAlarmes == estadoAnterior.vistaAlarmes;
    const bool atualizacaoParcialConfiguracoes =
        podeAtualizarParcial &&
        estado.tela == TelaUiTftPoc::CONFIGURACOES &&
        estadoAnterior.tela == TelaUiTftPoc::CONFIGURACOES &&
        estado.configuracoesEmLista ==
            estadoAnterior.configuracoesEmLista &&
        ehMenuHorizontal(estado) == ehMenuHorizontal(estadoAnterior);

    const bool composicaoAlarmesMudou =
        podeAtualizarParcial &&
        estado.tela == TelaUiTftPoc::CONFIGURACAO_ALARMES &&
        estadoAnterior.tela == TelaUiTftPoc::CONFIGURACAO_ALARMES &&
        estado.vistaAlarmes != estadoAnterior.vistaAlarmes;
    const bool composicaoConfiguracoesMudou =
        podeAtualizarParcial &&
        estado.tela == TelaUiTftPoc::CONFIGURACOES &&
        estadoAnterior.tela == TelaUiTftPoc::CONFIGURACOES &&
        (
            estado.configuracoesEmLista != estadoAnterior.configuracoesEmLista ||
            ehMenuHorizontal(estado) != ehMenuHorizontal(estadoAnterior) ||
            (
                estado.configuracoesEmLista &&
                estado.quantidadeItensConfiguracoes !=
                    estadoAnterior.quantidadeItensConfiguracoes
            )
        );
    const bool telaInteiraMudou = !podeAtualizarParcial ||
        estado.tela != estadoAnterior.tela;
    const uint32_t inicioUs = micros();
    uint32_t camposRedesenhados = 0;
    usavaEstudio = usarEstudio && desenharEstudio(estado, telaInteiraMudou,
        [](int x, int y, int largura, int altura, const uint16_t* pixels) {
            tft.startWrite();
            tft.writeAddrWindow(x, y, largura, altura);
            for (int j = y; j < y + altura; ++j) {
                memcpy(linhaCampo, pixels + j * TFT_LARGURA + x, largura * sizeof(uint16_t));
                tft.writePixels(linhaCampo, largura);
            }
            tft.endWrite();
        });
    if (usavaEstudio) {
        camposRedesenhados = 1;
    } else if (composicaoAlarmesMudou) {
        limparConteudoTela();
        desenharConfiguracaoAlarmes(estado);
        camposRedesenhados = 1;
    } else if (composicaoConfiguracoesMudou) {
        limparConteudoTela();
        desenharConfiguracoes(estado);
        camposRedesenhados = 1;
    } else if (atualizacaoParcialWeb) {
        camposRedesenhados = atualizarRadioWebParcial(estado, estadoAnterior);
    } else if (atualizacaoParcialRelogio) {
        camposRedesenhados = recomporRelogioParcial(estado, estadoAnterior);
    } else if (atualizacaoParcialAlarmes) {
        camposRedesenhados = atualizarConfiguracaoAlarmesParcial(
            estado,
            estadoAnterior
        );
    } else if (atualizacaoParcialConfiguracoes) {
        camposRedesenhados = atualizarConfiguracoesParcial(
            estado,
            estadoAnterior
        );
    } else {
        if (telaInteiraMudou && !telaTemLayout && estado.tela != TelaUiTftPoc::CONECTANDO_RADIO_WEB) {
            tft.fillScreen(paletaAtual.fundo);
        }
        desenharEstado(estado);
        camposRedesenhados = 1;
    }
    if (acordando) {
        aplicarBacklight(estado.brilhoTftPercentual, true);
        tftLigadoAplicado = true;
        brilhoTftAplicado = estado.brilhoTftPercentual;
    }
    const uint32_t fimUs = micros();
    const uint32_t duracaoUs = fimUs - inicioUs;
    metricas.atualizacoes++;
    metricas.camposRedesenhados += camposRedesenhados;
    metricas.duracaoUltimaUs = duracaoUs;
    metricas.duracaoMaximaUs = max(metricas.duracaoMaximaUs, duracaoUs);
    somaDuracoesUs += duracaoUs;
    metricas.duracaoMediaUs = static_cast<uint32_t>(
        somaDuracoesUs / metricas.atualizacoes
    );
    metricas.latenciaUltimaMs =
        estado.momentoAlteracaoMs == 0
            ? 0
            : millis() - estado.momentoAlteracaoMs;

    if (
        estado.tela == TelaUiTftPoc::CONFIGURACAO_ALARMES &&
        camposRedesenhados > 0 &&
        estado.sequenciaEventoEncoderAlarme != 0 &&
        estado.sequenciaEventoEncoderAlarme !=
            ultimaSequenciaAlarmesMedida
    ) {
        ultimaSequenciaAlarmesMedida =
            estado.sequenciaEventoEncoderAlarme;
        registrarAmostraLatencia(
            historicoAlarmes,
            fimUs - estado.momentoEventoEncoderAlarmeUs,
            metricas.latenciaAlarmesUltimaUs,
            metricas.latenciaAlarmesMaximaUs,
            metricas.latenciaAlarmesP95Us,
            metricas.amostrasLatenciaAlarmes
        );
    }
    estadoAnterior = estado;
    possuiEstadoAnterior = true;
}

void processarUiTftPoc(const EstadoUiTftPoc& estado) {
    if (mutexRenderRelogio == nullptr) {
        processarUiTftPocProtegido(estado);
        return;
    }
    if (xSemaphoreTake(mutexRenderRelogio, portMAX_DELAY) == pdTRUE) {
        processarUiTftPocProtegido(estado);
        xSemaphoreGive(mutexRenderRelogio);
    }
}

bool renderizarPreviaLayoutRelogio(const EstadoUiTftPoc& estado,
    CaixaLayoutRelogio* caixas, CaixaLayoutRelogio* contornos, uint16_t* pixels
) {
    if (mutexRenderRelogio == nullptr ||
        xSemaphoreTake(mutexRenderRelogio, pdMS_TO_TICKS(100)) != pdTRUE) {
        return false;
    }
    const auto iconesAnteriores = aparenciaIconesRelogio;
    const auto* pequenas = fontesPequenasRelogio;
    const auto* horario = fonteHorarioRelogio;
    const auto* segundos = fonteSegundosRelogio;
    uint16_t cores[QUANTIDADE_CORES_APARENCIA];
    memcpy(cores, coresRelogio, sizeof(cores));
    configurarRenderRelogio(estado.aparenciaRelogio);
    const bool radio = estado.tela == TelaUiTftPoc::RADIO_WEB;
    for (uint8_t indice = 0; indice < QUANTIDADE_ELEMENTOS_LAYOUT; ++indice) {
        const auto elemento = static_cast<ElementoLayoutRelogio>(indice);
        caixas[indice] = caixaPadraoLayout(elemento);
        if (radio && campoRadioTextoVariavel(elemento)) {
            char valor[32] = "-";
            const char* texto = textoCampoRadio(estado, elemento, valor, sizeof(valor));
            const auto& fonte = fontesPequenasRelogio->pequena;
            caixas[indice] = caixaPadraoTextoRadio(elemento, texto, fonte);
        }
    }
    caixas[LAYOUT_DATA] = caixaPadraoDataRelogio(estado.dataRelogio);
    const auto sensor = prepararLayoutSensorCabecalhoRelogio(estado);
    caixas[LAYOUT_SENSOR] = sensor.caixa;
    caixas[LAYOUT_ICONE_SENSOR] = sensor.caixaIcone;
    char climaRodape[48];
    formatarClimaRodapeRelogio(estado.colunasClima[0], climaRodape, sizeof(climaRodape));
    const auto medidaClima = medirTextoVisivel(climaRodape, fontesPequenasRelogio->pequena);
    caixas[LAYOUT_CLIMA_RODAPE] = caixaPadraoClimaRodape(medidaClima);
    caixas[LAYOUT_CLIMA_RODAPE].altura = alcanceVerticalRodape(medidaClima, REL_RODAPE_INFO_BASELINE);
    char dia[24];
    formatarDiaProximoAlarme(estado, dia, sizeof(dia));
    caixas[LAYOUT_PROXIMO_ALARME].altura = alcanceProximoAlarme(
        dia, estado.proximoAlarmeDisponivel ? estado.proximoAlarmeHorario : "--:--",
        fontesPequenasRelogio->texto15);
    caixas[LAYOUT_PROVEDOR].altura = alcanceProvedorRodape(estado.colunasClima[0].fonte);
    for (size_t indice = 0; indice < QUANTIDADE_COLUNAS_PREVISAO_CLIMA; ++indice) {
        caixas[LAYOUT_ROTULO_PERIODO_0 + indice] = caixaPadraoRotuloPeriodo(
            medirTextoVisivel(estado.colunasClima[indice].rotulo, fontesPequenasRelogio->texto13), indice);
    }
    contornosPreviaRelogio = contornos;
    pixelsPreviaRelogio = pixels;
    if (estado.tela == TelaUiTftPoc::RADIO_WEB) desenharRadioWeb(estado);
    else desenharRelogio(estado);
    pixelsPreviaRelogio = nullptr;
    contornosPreviaRelogio = nullptr;
    memcpy(coresRelogio, cores, sizeof(cores));
    aparenciaIconesRelogio = iconesAnteriores;
    fontesPequenasRelogio = pequenas;
    fonteHorarioRelogio = horario;
    fonteSegundosRelogio = segundos;
    xSemaphoreGive(mutexRenderRelogio);
    return true;
}

MetricasUiTftPoc obterMetricasUiTftPoc() {
    return metricas;
}

#endif
