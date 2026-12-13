#include "src/render/display_radio.h"

#if RADIO_UI_TFT_POC

#include <Arduino_GFX_Library.h>
#include <cstring>

#include "docs/wifi_icons_18x18.h"
#include "src/nucleo/configuracoes_usuario.h"
#include "src/render/icones_bitmap.h"
#include "src/render/icones_clima.h"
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

const FontesPequenasRelogio* fontesPequenasRelogio = &FONTES_PEQUENAS_RELOGIO[1];
const FonteAa* fonteHorarioRelogio = &FONTE_AA_NOTO_56_PESO500;
const FonteAa* fonteSegundosRelogio = &FONTE_AA_NOTO_21_PESO500;

constexpr int ALTURA_CABECALHO = 22;
constexpr int TOPO_RODAPE = 122;
constexpr int ALTURA_RODAPE = TFT_ALTURA - TOPO_RODAPE;
constexpr size_t MAXIMO_GLIFOS = 96;

constexpr int CABECALHO_X = 9;
constexpr int CABECALHO_LINHA_Y = 31;
constexpr int CABECALHO_LINHA_LARGURA = 411;

constexpr int CABECALHO_DATA_X = 27;
constexpr int CABECALHO_DATA_Y = 7;
constexpr int CABECALHO_DATA_LARGURA = 150;
constexpr int CABECALHO_DATA_ALTURA = 20;
constexpr int CABECALHO_DATA_BASELINE = 21;

constexpr int CABECALHO_DIVISOR_1_X = 184;
constexpr int CABECALHO_DIVISOR_2_X = 292;
constexpr int CABECALHO_DIVISOR_3_X = 379;
constexpr int CABECALHO_DIVISOR_Y = 8;
constexpr int CABECALHO_DIVISOR_ALTURA = 15;

constexpr int CABECALHO_TEMP_ICONE_X = 199;
constexpr int CABECALHO_TEMP_ICONE_Y = 5;
constexpr int CABECALHO_TEMP_X = 224;
constexpr int CABECALHO_TEMP_Y = 7;
constexpr int CABECALHO_TEMP_LARGURA = 60;
constexpr int CABECALHO_TEMP_ALTURA = 20;
constexpr int CABECALHO_TEMP_BASELINE = 21;

constexpr int CABECALHO_UMIDADE_ICONE_X = 307;
constexpr int CABECALHO_UMIDADE_ICONE_Y = 5;
constexpr int CABECALHO_UMIDADE_X = 332;
constexpr int CABECALHO_UMIDADE_Y = 7;
constexpr int CABECALHO_UMIDADE_LARGURA = 39;
constexpr int CABECALHO_UMIDADE_ALTURA = 20;
constexpr int CABECALHO_UMIDADE_BASELINE = 21;

constexpr int CABECALHO_CHIME_X = 395;
constexpr int CABECALHO_CHIME_Y = 7;
constexpr int CABECALHO_CHIME_LARGURA = 18;
constexpr int CABECALHO_CHIME_ALTURA = 19;
constexpr int CABECALHO_CHIME_ICONE_X = 397;
constexpr int CABECALHO_CHIME_ICONE_Y = 7;

constexpr int CONTEUDO_X = 10;
constexpr int CONTEUDO_Y = 34;
constexpr int CONTEUDO_LARGURA = 408;
constexpr int CONTEUDO_ALTURA = 64;

constexpr int RODAPE_X = 10;
constexpr int RODAPE_Y = 101;
constexpr int RODAPE_LARGURA = 408;
constexpr int RODAPE_ALTURA = 29;
constexpr int RODAPE_RAIO = 6;
constexpr int RODAPE_DIVISOR_Y = 108;
constexpr int RODAPE_DIVISOR_ALTURA = 15;

constexpr int REL_LINHA_X = 10;
constexpr int REL_LINHA_SUPERIOR_Y = 27;
constexpr int REL_LINHA_INFERIOR_Y = 119;
constexpr int REL_LINHA_LARGURA = 408;
constexpr int REL_LINHA_FIM_X = REL_LINHA_X + REL_LINHA_LARGURA;
constexpr int REL_CABECALHO_DESCRICAO_GAP = 8;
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
constexpr int REL_TEMPERATURA_CLIMA_ALTURA = 18;
constexpr int REL_TEMPERATURA_CLIMA_BASELINE = 110;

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
constexpr int REL_RODAPE_WIFI_ICONE_Y = 122;
constexpr int REL_RODAPE_PROVEDOR_FIM_X = REL_RODAPE_WIFI_ICONE_X - 10;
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
    REL_LINHA_FIM_X <= TFT_LARGURA && REL_RODAPE_PROVEDOR_LARGURA >= ICON_HOME_PIN_GOOGLE_W,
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
constexpr int WEB_NOME_BASELINE = 64;
constexpr int WEB_ESTADO_X = 10;
constexpr int WEB_ESTADO_Y = 68;
constexpr int WEB_ESTADO_LARGURA = 270;
constexpr int WEB_ESTADO_ALTURA = 14;
constexpr int WEB_ESTADO_BASELINE = 78;
constexpr int WEB_ESTRELAS_X = 105;
constexpr int WEB_ESTRELAS_Y = 83;
constexpr int WEB_DIVISOR_X = 282;
constexpr int WEB_DIVISOR_Y = 46;
constexpr int WEB_DIVISOR_ALTURA = 41;
constexpr int WEB_META_LABEL_X = 300;
constexpr int WEB_META_VALOR_X = 350;
constexpr int WEB_META_VALOR_LARGURA = 58;
constexpr int WEB_META_ALTURA = 15;
constexpr int WEB_CODEC_Y = 41;
constexpr int WEB_CODEC_BASELINE = 51;
constexpr int WEB_BITRATE_Y = 58;
constexpr int WEB_BITRATE_BASELINE = 68;
constexpr int WEB_BUFFER_Y = 75;
constexpr int WEB_BUFFER_BASELINE = 85;

constexpr int WEB_RODAPE_VOL_X = 22;
constexpr int WEB_RODAPE_VOL_Y = 107;
constexpr int WEB_RODAPE_VOL_LARGURA = 30;
constexpr int WEB_RODAPE_VOL_ALTURA = 15;
constexpr int WEB_RODAPE_VOL_BASELINE = 119;
constexpr int WEB_RODAPE_VOLUME_X = 54;
constexpr int WEB_RODAPE_VOLUME_Y = 104;
constexpr int WEB_RODAPE_VOLUME_LARGURA = 55;
constexpr int WEB_RODAPE_VOLUME_ALTURA = 22;
constexpr int WEB_RODAPE_VOLUME_BASELINE = 121;
constexpr int WEB_RODAPE_DIVISOR_1_X = 115;
constexpr int WEB_RODAPE_BARRA_X = 127;
constexpr int WEB_RODAPE_BARRA_Y = 112;
constexpr int WEB_RODAPE_BARRA_SEGMENTOS = 21;
constexpr int WEB_RODAPE_BARRA_LARGURA = 2;
constexpr int WEB_RODAPE_BARRA_ALTURA = 7;
constexpr int WEB_RODAPE_DIVISOR_2_X = 270;
constexpr int WEB_RODAPE_POSICAO_X = 209;
constexpr int WEB_RODAPE_POSICAO_Y = 107;
constexpr int WEB_RODAPE_POSICAO_LARGURA = 60;
constexpr int WEB_RODAPE_POSICAO_ALTURA = 15;
constexpr int WEB_RODAPE_POSICAO_BASELINE = 120;
constexpr int WEB_RODAPE_WIFI_X = 286;
constexpr int WEB_RODAPE_WIFI_Y = 107;
constexpr int WEB_RODAPE_WIFI_LARGURA = 120;
constexpr int WEB_RODAPE_WIFI_ALTURA = 15;
constexpr int WEB_RODAPE_WIFI_BASELINE = 120;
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
uint8_t escalarCanalCor(uint8_t valor, uint8_t percentual) {
    return static_cast<uint8_t>(
        (static_cast<uint16_t>(valor) * percentual + 50U) / 100U
    );
}

uint16_t corLaranjaRgb565(uint8_t verde6, uint8_t intensidade = 100) {
    const uint8_t vermelho5 = escalarCanalCor(31, intensidade);
    verde6 = escalarCanalCor(
        constrain(
            verde6,
            COR_TFT_CANAL_VERDE_MINIMO,
            COR_TFT_CANAL_VERDE_MAXIMO
        ),
        intensidade
    );
    return static_cast<uint16_t>(vermelho5 << 11) |
        static_cast<uint16_t>(verde6 << 5);
}

PaletaUiTft criarPaletaUiTft(uint8_t verdeBase6, uint8_t verdeDestaque6) {
    return {
        corLaranjaRgb565(verdeBase6),
        corLaranjaRgb565(verdeDestaque6),
        corLaranjaRgb565(verdeBase6, 76),
        corLaranjaRgb565(verdeBase6, 45),
        corLaranjaRgb565(verdeBase6, 20),
        0
    };
}

PaletaUiTft paletaUiTftPadrao() {
    return criarPaletaUiTft(
        COR_TFT_BASE_VERDE_PADRAO,
        COR_TFT_DESTAQUE_VERDE_PADRAO
    );
}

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
uint8_t corBaseVerde6Aplicada = COR_TFT_BASE_VERDE_PADRAO;
uint8_t corDestaqueVerde6Aplicada = COR_TFT_DESTAQUE_VERDE_PADRAO;
PaletaUiTft paletaAtual = paletaUiTftPadrao();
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

    if (destino == nullptr) {
        tft.startWrite();
        // writeAddrWindow() preserva a transacao ate o ultimo writePixels().
        tft.writeAddrWindow(x, y, largura, altura);
    }
    for (int linha = 0; linha < altura; ++linha) {
        for (int coluna = 0; coluna < largura; ++coluna) {
            linhaCampo[coluna] = fundo;
        }
        const int yAbsoluto = y + linha;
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
        if (destino == nullptr) {
            tft.writePixels(linhaCampo, largura);
        } else {
            memcpy(
                destino + (y + linha) * larguraDestino + x,
                linhaCampo,
                largura * sizeof(uint16_t)
            );
        }
    }
    if (destino == nullptr) {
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
        tft.fillRect(x, y, largura, altura, fundo);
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
    const int bytesPorLinha = alfa8 ? largura : (largura + 1) / 2;
    uint16_t paletaAlfa[16];
    for (uint8_t alfa = 0; alfa < 16; ++alfa) {
        paletaAlfa[alfa] = misturarCor(fundo, cor, alfa);
    }

    tft.startWrite();
    tft.writeAddrWindow(x, y, largura, altura);
    for (int linha = 0; linha < altura; ++linha) {
        for (int coluna = 0; coluna < largura; ++coluna) {
            const int indice = linha * bytesPorLinha + coluna / 2;
            const uint8_t empacotado = pgm_read_byte(bitmap + indice);
            const uint8_t alfa = alfa8
                ? pgm_read_byte(bitmap + linha * largura + coluna) >> 4
                : ((coluna & 1) ? empacotado & 0x0F : empacotado >> 4);
            linhaCampo[coluna] = paletaAlfa[alfa];
        }
        tft.writePixels(linhaCampo, largura);
    }
    tft.endWrite();
}

void desenharAvaliacaoEstrelas(const EstadoUiTftPoc& estado) {
    for (uint8_t indice = 0; indice < 5; ++indice) {
        const bool preenchida = indice < min(
            estado.estrelasWeb,
            static_cast<uint8_t>(5)
        );
        desenharIconeAlpha(
            preenchida ? ICON_STAR_FILLED_A4 : ICON_STAR_OUTLINE_A4,
            ICON_STAR_W,
            ICON_STAR_H,
            WEB_ESTRELAS_X + indice * ICON_STAR_W,
            WEB_ESTRELAS_Y,
            preenchida ? paletaAtual.destaque : paletaAtual.atenuada,
            paletaAtual.fundo
        );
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
        selecionado ? paletaAtual.primaria : paletaAtual.atenuada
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
    tft.drawFastVLine(132, 30, 80, paletaAtual.primaria);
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

void desenharCabecalhoPrincipal(const EstadoUiTftPoc& estado);

void desenharDataCabecalhoPrincipal(const EstadoUiTftPoc& estado);
void desenharTemperaturaCabecalhoPrincipal(const EstadoUiTftPoc& estado);
void desenharUmidadeCabecalhoPrincipal(const EstadoUiTftPoc& estado);
void desenharChimeCabecalhoPrincipal(const EstadoUiTftPoc& estado);

void desenharBaseRodapeCompartilhado() {
    tft.fillRoundRect(
        RODAPE_X,
        RODAPE_Y,
        RODAPE_LARGURA,
        RODAPE_ALTURA,
        RODAPE_RAIO,
        paletaAtual.superficie
    );
    tft.drawRoundRect(
        RODAPE_X,
        RODAPE_Y,
        RODAPE_LARGURA,
        RODAPE_ALTURA,
        RODAPE_RAIO,
        paletaAtual.atenuada
    );
}

void desenharDivisorRodape(int x) {
    tft.fillRect(
        x,
        RODAPE_DIVISOR_Y,
        1,
        RODAPE_DIVISOR_ALTURA,
        paletaAtual.destaque
    );
}

void desenharEstacaoRadioWeb(const EstadoUiTftPoc& estado) {
    const char* estacao = estado.estacao[0] ? estado.estacao : "-";
    desenharTextoBaseline(
        estacao,
        WEB_NOME_X,
        WEB_NOME_Y,
        WEB_NOME_LARGURA,
        WEB_NOME_ALTURA,
        WEB_NOME_BASELINE,
        FONTE_AA_DESTAQUE,
        paletaAtual.destaque,
        paletaAtual.fundo,
        true
    );
}

void desenharEstadoRadioWeb(const EstadoUiTftPoc& estado) {
    const char* texto = estado.radioWebMutada && estado.dadosWebValidos
        ? "Mudo"
        : estado.estadoWeb[0] ? estado.estadoWeb : "-";
    desenharTextoBaseline(
        texto,
        WEB_ESTADO_X,
        WEB_ESTADO_Y,
        WEB_ESTADO_LARGURA,
        WEB_ESTADO_ALTURA,
        WEB_ESTADO_BASELINE,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.fundo,
        true
    );
}

void desenharEstrelasRadioWeb(const EstadoUiTftPoc& estado) {
    tft.fillRect(
        WEB_NOME_X,
        WEB_ESTRELAS_Y,
        WEB_NOME_LARGURA,
        ICON_STAR_H,
        paletaAtual.fundo
    );
    desenharAvaliacaoEstrelas(estado);
}

void desenharCodecRadioWeb(const EstadoUiTftPoc& estado) {
    desenharTextoBaseline(
        "Codec",
        WEB_META_LABEL_X,
        WEB_CODEC_Y,
        WEB_META_VALOR_X - WEB_META_LABEL_X,
        WEB_META_ALTURA,
        WEB_CODEC_BASELINE,
        FONTE_AA_PEQUENA,
        paletaAtual.secundaria,
        paletaAtual.fundo
    );
    desenharTextoBaseline(
        estado.dadosWebValidos && estado.codec[0] ? estado.codec : "-",
        WEB_META_VALOR_X,
        WEB_CODEC_Y,
        WEB_META_VALOR_LARGURA,
        WEB_META_ALTURA,
        WEB_CODEC_BASELINE,
        FONTE_AA_PEQUENA,
        paletaAtual.destaque,
        paletaAtual.fundo,
        false,
        true
    );
}

void desenharBitrateRadioWeb(const EstadoUiTftPoc& estado) {
    char valor[20];
    if (estado.dadosWebValidos && estado.bitrate > 0) {
        const uint32_t kbps = estado.bitrate > 1000
            ? (estado.bitrate + 500) / 1000
            : estado.bitrate;
        snprintf(
            valor,
            sizeof(valor),
            "%lu kbps",
            static_cast<unsigned long>(kbps)
        );
    } else {
        strlcpy(valor, "-", sizeof(valor));
    }
    desenharTextoBaseline(
        "Bitrate",
        WEB_META_LABEL_X,
        WEB_BITRATE_Y,
        WEB_META_VALOR_X - WEB_META_LABEL_X,
        WEB_META_ALTURA,
        WEB_BITRATE_BASELINE,
        FONTE_AA_PEQUENA,
        paletaAtual.secundaria,
        paletaAtual.fundo
    );
    desenharTextoBaseline(
        valor,
        WEB_META_VALOR_X,
        WEB_BITRATE_Y,
        WEB_META_VALOR_LARGURA,
        WEB_META_ALTURA,
        WEB_BITRATE_BASELINE,
        FONTE_AA_PEQUENA,
        paletaAtual.destaque,
        paletaAtual.fundo,
        false,
        true
    );
}

void desenharBufferRadioWeb(const EstadoUiTftPoc& estado) {
    char valor[16];
    if (estado.dadosWebValidos) {
        snprintf(
            valor,
            sizeof(valor),
            "%lu,%lu s",
            static_cast<unsigned long>(estado.bufferMs / 1000),
            static_cast<unsigned long>((estado.bufferMs % 1000) / 100)
        );
    } else {
        strlcpy(valor, "-", sizeof(valor));
    }
    desenharTextoBaseline(
        "Buffer",
        WEB_META_LABEL_X,
        WEB_BUFFER_Y,
        WEB_META_VALOR_X - WEB_META_LABEL_X,
        WEB_META_ALTURA,
        WEB_BUFFER_BASELINE,
        FONTE_AA_PEQUENA,
        paletaAtual.secundaria,
        paletaAtual.fundo
    );
    desenharTextoBaseline(
        valor,
        WEB_META_VALOR_X,
        WEB_BUFFER_Y,
        WEB_META_VALOR_LARGURA,
        WEB_META_ALTURA,
        WEB_BUFFER_BASELINE,
        FONTE_AA_PEQUENA,
        paletaAtual.destaque,
        paletaAtual.fundo,
        false,
        true
    );
}

void desenharVolumeRodapeRadioWeb(const EstadoUiTftPoc& estado) {
    char valor[8];
    snprintf(
        valor,
        sizeof(valor),
        "%d/%d",
        constrain(estado.volume, VOLUME_MINIMO, VOLUME_MAXIMO),
        VOLUME_MAXIMO
    );
    desenharTextoBaseline(
        valor,
        WEB_RODAPE_VOLUME_X,
        WEB_RODAPE_VOLUME_Y,
        WEB_RODAPE_VOLUME_LARGURA,
        WEB_RODAPE_VOLUME_ALTURA,
        WEB_RODAPE_VOLUME_BASELINE,
        FONTE_AA_NORMAL,
        paletaAtual.destaque,
        paletaAtual.superficie
    );
}

void desenharBarraVolumeRodapeRadioWeb(const EstadoUiTftPoc& estado) {
    const int volume = constrain(
        estado.volume,
        VOLUME_MINIMO,
        VOLUME_MAXIMO
    );
    const uint16_t corInativa = misturarCor(
        paletaAtual.superficie,
        paletaAtual.destaque,
        3
    );
    for (int segmento = 0; segmento < WEB_RODAPE_BARRA_SEGMENTOS; ++segmento) {
        const int x = WEB_RODAPE_BARRA_X + segmento * 7 / 2;
        tft.fillRect(
            x,
            WEB_RODAPE_BARRA_Y,
            WEB_RODAPE_BARRA_LARGURA,
            WEB_RODAPE_BARRA_ALTURA,
            segmento < volume ? paletaAtual.destaque : corInativa
        );
    }
}

void desenharPosicaoRodapeRadioWeb(const EstadoUiTftPoc& estado) {
    char posicao[8];
    snprintf(
        posicao,
        sizeof(posicao),
        "%u/%u",
        estado.posicaoRadioWeb,
        estado.quantidadeRadiosWeb
    );
    desenharTextoBaseline(
        posicao,
        WEB_RODAPE_POSICAO_X,
        WEB_RODAPE_POSICAO_Y,
        WEB_RODAPE_POSICAO_LARGURA,
        WEB_RODAPE_POSICAO_ALTURA,
        WEB_RODAPE_POSICAO_BASELINE,
        FONTE_AA_PEQUENA,
        paletaAtual.destaque,
        paletaAtual.superficie,
        true
    );
}

void desenharWifiRodapeRadioWeb(const EstadoUiTftPoc& estado) {
    char wifi[24];
    if (estado.wifiConectado) {
        snprintf(wifi, sizeof(wifi), "Wi-Fi %d dBm", estado.wifiRssi);
    } else {
        strlcpy(wifi, "Wi-Fi --", sizeof(wifi));
    }
    desenharTextoBaseline(
        wifi,
        WEB_RODAPE_WIFI_X,
        WEB_RODAPE_WIFI_Y,
        WEB_RODAPE_WIFI_LARGURA,
        WEB_RODAPE_WIFI_ALTURA,
        WEB_RODAPE_WIFI_BASELINE,
        FONTE_AA_PEQUENA,
        paletaAtual.secundaria,
        paletaAtual.superficie,
        false,
        true
    );
}

void desenharRodapeRadioWeb(const EstadoUiTftPoc& estado) {
    desenharBaseRodapeCompartilhado();
    desenharTextoBaseline(
        "VOL",
        WEB_RODAPE_VOL_X,
        WEB_RODAPE_VOL_Y,
        WEB_RODAPE_VOL_LARGURA,
        WEB_RODAPE_VOL_ALTURA,
        WEB_RODAPE_VOL_BASELINE,
        FONTE_AA_PEQUENA,
        paletaAtual.secundaria,
        paletaAtual.superficie
    );
    desenharDivisorRodape(WEB_RODAPE_DIVISOR_1_X);
    desenharDivisorRodape(WEB_RODAPE_DIVISOR_2_X);
    desenharVolumeRodapeRadioWeb(estado);
    desenharBarraVolumeRodapeRadioWeb(estado);
    desenharPosicaoRodapeRadioWeb(estado);
    desenharWifiRodapeRadioWeb(estado);
}

void desenharRadioWeb(const EstadoUiTftPoc& estado) {
    desenharCabecalhoPrincipal(estado);
    tft.fillRect(
        CONTEUDO_X,
        CONTEUDO_Y,
        CONTEUDO_LARGURA,
        CONTEUDO_ALTURA,
        paletaAtual.fundo
    );
    tft.fillRect(
        WEB_DIVISOR_X,
        WEB_DIVISOR_Y,
        1,
        WEB_DIVISOR_ALTURA,
        paletaAtual.destaque
    );
    desenharEstacaoRadioWeb(estado);
    desenharEstadoRadioWeb(estado);
    desenharEstrelasRadioWeb(estado);
    desenharCodecRadioWeb(estado);
    desenharBitrateRadioWeb(estado);
    desenharBufferRadioWeb(estado);
    desenharRodapeRadioWeb(estado);
}

uint32_t atualizarRadioWebParcial(
    const EstadoUiTftPoc& estado,
    const EstadoUiTftPoc& anterior
) {
    uint32_t campos = 0;
    if (
        estado.horarioDisponivel != anterior.horarioDisponivel ||
        strcmp(estado.titulo, anterior.titulo) != 0 ||
        strcmp(estado.data, anterior.data) != 0
    ) {
        desenharDataCabecalhoPrincipal(estado);
        ++campos;
    }
    if (
        estado.climaValido != anterior.climaValido ||
        estado.temperaturaDecimosC != anterior.temperaturaDecimosC
    ) {
        desenharTemperaturaCabecalhoPrincipal(estado);
        ++campos;
    }
    if (
        estado.climaValido != anterior.climaValido ||
        estado.umidadePercentual != anterior.umidadePercentual
    ) {
        desenharUmidadeCabecalhoPrincipal(estado);
        ++campos;
    }
    if (estado.chimeAtivo != anterior.chimeAtivo) {
        desenharChimeCabecalhoPrincipal(estado);
        ++campos;
    }
    if (strcmp(estado.estacao, anterior.estacao) != 0) {
        desenharEstacaoRadioWeb(estado);
        ++campos;
    }
    if (
        strcmp(estado.estadoWeb, anterior.estadoWeb) != 0 ||
        estado.radioWebMutada != anterior.radioWebMutada
    ) {
        desenharEstadoRadioWeb(estado);
        ++campos;
    }
    if (estado.estrelasWeb != anterior.estrelasWeb) {
        desenharEstrelasRadioWeb(estado);
        ++campos;
    }
    if (
        estado.dadosWebValidos != anterior.dadosWebValidos ||
        strcmp(estado.codec, anterior.codec) != 0
    ) {
        desenharCodecRadioWeb(estado);
        ++campos;
    }
    if (
        estado.dadosWebValidos != anterior.dadosWebValidos ||
        estado.bitrate != anterior.bitrate
    ) {
        desenharBitrateRadioWeb(estado);
        ++campos;
    }
    if (
        estado.dadosWebValidos != anterior.dadosWebValidos ||
        estado.bufferMs != anterior.bufferMs
    ) {
        desenharBufferRadioWeb(estado);
        ++campos;
    }
    if (estado.volume != anterior.volume) {
        desenharVolumeRodapeRadioWeb(estado);
        desenharBarraVolumeRodapeRadioWeb(estado);
        campos += 2;
    }
    if (
        estado.posicaoRadioWeb != anterior.posicaoRadioWeb ||
        estado.quantidadeRadiosWeb != anterior.quantidadeRadiosWeb
    ) {
        desenharPosicaoRodapeRadioWeb(estado);
        ++campos;
    }
    if (
        estado.wifiConectado != anterior.wifiConectado ||
        estado.wifiRssi != anterior.wifiRssi
    ) {
        desenharWifiRodapeRadioWeb(estado);
        ++campos;
    }
    return campos;
}

void desenharDataCabecalhoPrincipal(const EstadoUiTftPoc& estado) {
    char data[64];
    if (estado.horarioDisponivel) {
        snprintf(
            data,
            sizeof(data),
            "%s, %s",
            estado.titulo,
            estado.data
        );
    } else {
        strlcpy(data, estado.titulo, sizeof(data));
    }
    const FonteAa& fonte = textoVisivelCabe(
        data,
        FONTE_AA_NORMAL,
        CABECALHO_DATA_LARGURA,
        CABECALHO_DATA_ALTURA
    ) ? FONTE_AA_NORMAL : FONTE_AA_PEQUENA;
    desenharTextoBaseline(
        data,
        CABECALHO_DATA_X,
        CABECALHO_DATA_Y,
        CABECALHO_DATA_LARGURA,
        CABECALHO_DATA_ALTURA,
        CABECALHO_DATA_BASELINE,
        fonte,
        paletaAtual.secundaria,
        paletaAtual.fundo
    );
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

void desenharTemperaturaCabecalhoPrincipal(const EstadoUiTftPoc& estado) {
    char temperatura[24];
    formatarTemperaturaSensorTft(estado, temperatura, sizeof(temperatura));
    const FonteAa& fonte = textoVisivelCabe(
        temperatura,
        FONTE_AA_NORMAL,
        CABECALHO_TEMP_LARGURA,
        CABECALHO_TEMP_ALTURA
    ) ? FONTE_AA_NORMAL : FONTE_AA_PEQUENA;
    desenharTextoBaseline(
        temperatura,
        CABECALHO_TEMP_X,
        CABECALHO_TEMP_Y,
        CABECALHO_TEMP_LARGURA,
        CABECALHO_TEMP_ALTURA,
        CABECALHO_TEMP_BASELINE,
        fonte,
        paletaAtual.destaque,
        paletaAtual.fundo
    );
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

void desenharUmidadeCabecalhoPrincipal(const EstadoUiTftPoc& estado) {
    char umidade[8];
    formatarUmidadeSensorTft(estado, umidade, sizeof(umidade));
    desenharTextoBaseline(
        umidade,
        CABECALHO_UMIDADE_X,
        CABECALHO_UMIDADE_Y,
        CABECALHO_UMIDADE_LARGURA,
        CABECALHO_UMIDADE_ALTURA,
        CABECALHO_UMIDADE_BASELINE,
        FONTE_AA_NORMAL,
        paletaAtual.destaque,
        paletaAtual.fundo
    );
}

void desenharChimeCabecalhoPrincipal(const EstadoUiTftPoc& estado) {
    tft.fillRect(
        CABECALHO_CHIME_X,
        CABECALHO_CHIME_Y,
        CABECALHO_CHIME_LARGURA,
        CABECALHO_CHIME_ALTURA,
        paletaAtual.fundo
    );
    if (estado.chimeAtivo) {
        desenharIconeAlpha(
            ICON_BELL_A4,
            ICON_BELL_W,
            ICON_BELL_H,
            CABECALHO_CHIME_ICONE_X,
            CABECALHO_CHIME_ICONE_Y,
            paletaAtual.destaque,
            paletaAtual.fundo
        );
    }
}

void desenharCabecalhoPrincipal(const EstadoUiTftPoc& estado) {
    desenharIconeAlpha(
        ICON_TEMPERATURA_24_A4,
        ICON_CLIMA_W,
        ICON_CLIMA_H,
        CABECALHO_TEMP_ICONE_X,
        CABECALHO_TEMP_ICONE_Y,
        paletaAtual.secundaria,
        paletaAtual.fundo
    );
    desenharIconeAlpha(
        ICON_UMIDADE_24_A4,
        ICON_CLIMA_W,
        ICON_CLIMA_H,
        CABECALHO_UMIDADE_ICONE_X,
        CABECALHO_UMIDADE_ICONE_Y,
        paletaAtual.secundaria,
        paletaAtual.fundo
    );
    desenharDataCabecalhoPrincipal(estado);
    desenharTemperaturaCabecalhoPrincipal(estado);
    desenharUmidadeCabecalhoPrincipal(estado);
    desenharChimeCabecalhoPrincipal(estado);
    tft.fillRect(
        CABECALHO_DIVISOR_1_X,
        CABECALHO_DIVISOR_Y,
        1,
        CABECALHO_DIVISOR_ALTURA,
        paletaAtual.destaque
    );
    tft.fillRect(
        CABECALHO_DIVISOR_2_X,
        CABECALHO_DIVISOR_Y,
        1,
        CABECALHO_DIVISOR_ALTURA,
        paletaAtual.destaque
    );
    tft.fillRect(
        CABECALHO_DIVISOR_3_X,
        CABECALHO_DIVISOR_Y,
        1,
        CABECALHO_DIVISOR_ALTURA,
        paletaAtual.destaque
    );
    tft.fillRect(
        CABECALHO_X,
        CABECALHO_LINHA_Y,
        CABECALHO_LINHA_LARGURA,
        1,
        paletaAtual.destaque
    );
}

void desenharSensorCabecalhoRelogio(const EstadoUiTftPoc& estado) {
    char temperatura[24];
    char umidade[8];
    char texto[36];
    formatarTemperaturaSensorTft(estado, temperatura, sizeof(temperatura));
    formatarUmidadeSensorTft(estado, umidade, sizeof(umidade));
    snprintf(texto, sizeof(texto), "%s  %s", temperatura, umidade);

    const CaixaTextoVisivel caixaData = medirTextoVisivel(
        estado.dataRelogio, fontesPequenasRelogio->texto14
    );
    const int larguraData = caixaData.valida ? caixaData.direita - caixaData.esquerda : 0;
    const int inicioSensor = REL_LINHA_X + larguraData + REL_CABECALHO_DESCRICAO_GAP;
    const int largura = REL_LINHA_FIM_X - inicioSensor;
    if (largura <= 0) {
        return;
    }
    const FonteAa& fonte = fontesPequenasRelogio->texto13;
    const uint16_t cor = coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO];
    const uint16_t fundo = coresRelogio[FUNDO_RELOGIO];
    desenharTextoVisivel(
        texto, inicioSensor, 0, largura, REL_LINHA_SUPERIOR_Y, fonte, cor, fundo,
        false, true
    );
    const CaixaTextoVisivel caixaSensor = medirTextoVisivel(texto, fonte);
    const int xIcone = REL_LINHA_FIM_X - (caixaSensor.direita - caixaSensor.esquerda)
        - REL_CABECALHO_SENSOR_GAP - ICON_HOME_SENSOR_W;
    if (xIcone >= inicioSensor) {
        desenharIconeAlpha(
            ICON_HOME_SENSOR_A4, ICON_HOME_SENSOR_W, ICON_HOME_SENSOR_H,
            xIcone, (REL_LINHA_SUPERIOR_Y - ICON_HOME_SENSOR_H) / 2, cor, fundo
        );
    }
}

void desenharCabecalhoRelogio(const EstadoUiTftPoc& estado) {
    tft.fillRect(0, 0, TFT_LARGURA, REL_LINHA_SUPERIOR_Y + 1, coresRelogio[FUNDO_RELOGIO]);
    desenharTextoVisivel(
        estado.dataRelogio, REL_LINHA_X, 0, REL_LINHA_LARGURA, REL_LINHA_SUPERIOR_Y,
        fontesPequenasRelogio->texto14, coresRelogio[DATA_TEMPERATURAS_RELOGIO],
        coresRelogio[FUNDO_RELOGIO]
    );
    desenharSensorCabecalhoRelogio(estado);
    tft.fillRect(
        REL_LINHA_X,
        REL_LINHA_SUPERIOR_Y,
        REL_LINHA_LARGURA,
        1,
        coresRelogio[DIVISORES_RELOGIO]
    );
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

void desenharChimeCorpoRelogio(const EstadoUiTftPoc& estado) {
    tft.fillRect(
        REL_CHIME_X, REL_CHIME_Y, ICON_BELL_COMPACTO_W, ICON_BELL_COMPACTO_H,
        coresRelogio[FUNDO_RELOGIO]
    );
    if (estado.chimeAtivo) {
        desenharIconeAlpha(
            ICON_BELL_COMPACTO_A4, ICON_BELL_COMPACTO_W, ICON_BELL_COMPACTO_H,
            REL_CHIME_X, REL_CHIME_Y,
            coresRelogio[ALARME_CHIME_RELOGIO], coresRelogio[FUNDO_RELOGIO]
        );
    }
}

void desenharGrupoRelogio(const EstadoUiTftPoc& estado) {
    const LayoutHorarioRelogio layout = prepararLayoutHorarioRelogio();
    tft.fillRect(
        REL_HORARIO_X,
        REL_CORPO_Y,
        REL_DIVISOR_CLIMA_1_X - REL_HORARIO_X - REL_HORARIO_MARGEM_DIVISOR,
        REL_CORPO_ALTURA,
        coresRelogio[FUNDO_RELOGIO]
    );
    desenharParHorarioRelogio(
        estado.horarioDisponivel, estado.hora, REL_HORARIO_X, layout.baseGrupo,
        *fonteHorarioRelogio, HORAS_RELOGIO
    );
    desenharParHorarioRelogio(
        estado.horarioDisponivel, estado.minuto, layout.xMinutos, layout.baseGrupo,
        *fonteHorarioRelogio, MINUTOS_RELOGIO
    );
    desenharParHorarioRelogio(
        estado.horarioDisponivel, estado.segundo, layout.xSegundos, layout.baseGrupo,
        *fonteSegundosRelogio, SEGUNDOS_RELOGIO
    );
    desenharChimeCorpoRelogio(estado);
}

void desenharSegundosRelogio(const EstadoUiTftPoc& estado) {
    const LayoutHorarioRelogio layout = prepararLayoutHorarioRelogio();
    desenharParHorarioRelogio(
        estado.horarioDisponivel, estado.segundo, layout.xSegundos, layout.baseGrupo,
        *fonteSegundosRelogio, SEGUNDOS_RELOGIO
    );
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
        atual.icone != anterior.icone;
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

uint16_t corClimaAtenuada(uint16_t cor) {
    return misturarCor(coresRelogio[FUNDO_RELOGIO], cor, 7);
}

void desenharIconePrevisaoRelogio(const ColunaPrevisaoClima& coluna, int x, int y) {
    const bool condicaoAtenuada =
        !coluna.condicaoDisponivel || coluna.obsoleta;
    const uint16_t ambar = condicaoAtenuada
        ? corClimaAtenuada(coresRelogio[TINTA_CLIMA_AMBAR])
        : coresRelogio[TINTA_CLIMA_AMBAR];
    const uint16_t texto = condicaoAtenuada
        ? corClimaAtenuada(coresRelogio[TINTA_CLIMA_TEXTO])
        : coresRelogio[TINTA_CLIMA_TEXTO];
    const uint16_t destaque = condicaoAtenuada
        ? corClimaAtenuada(coresRelogio[TINTA_CLIMA_DESTAQUE])
        : coresRelogio[TINTA_CLIMA_DESTAQUE];
    desenharIconeClima(
        tft,
        coluna.icone,
        x,
        y,
        ambar,
        texto,
        destaque,
        coresRelogio[FUNDO_RELOGIO]
    );
}

void desenharColunaClimaRelogio(
    const ColunaPrevisaoClima& coluna,
    size_t indice
) {
    const int x = REL_COLUNA_X[indice];
    const int largura = REL_COLUNA_LARGURA[indice];
    tft.fillRect(
        x,
        REL_CORPO_Y,
        largura,
        REL_CORPO_ALTURA,
        coresRelogio[FUNDO_RELOGIO]
    );

    desenharTextoVisivelNaBaseline(
        coluna.rotulo,
        REL_COLUNA_CENTRO_X[indice],
        REL_ROTULO_CLIMA_BASELINE,
        fontesPequenasRelogio->texto13,
        coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO],
        coresRelogio[FUNDO_RELOGIO]
    );

    desenharIconePrevisaoRelogio(coluna, REL_ICONE_CLIMA_X[indice], REL_ICONE_CLIMA_Y);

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
        largura - 4,
        REL_TEMPERATURA_CLIMA_ALTURA
    ) ? fontesPequenasRelogio->texto15 : fontesPequenasRelogio->texto13;
    desenharTextoVisivelNaBaseline(
        temperatura,
        REL_COLUNA_CENTRO_X[indice],
        REL_TEMPERATURA_CLIMA_BASELINE,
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
    tft.fillRect(
        REL_DIVISOR_CLIMA_2_X,
        REL_DIVISOR_CLIMA_Y,
        1,
        REL_DIVISOR_CLIMA_ALTURA,
        coresRelogio[DIVISORES_RELOGIO]
    );
    tft.fillRect(
        REL_DIVISOR_CLIMA_3_X,
        REL_DIVISOR_CLIMA_Y,
        1,
        REL_DIVISOR_CLIMA_ALTURA,
        coresRelogio[DIVISORES_RELOGIO]
    );
}

void desenharClimaAgora(const ColunaPrevisaoClima& clima) {
    constexpr int PAINEL_X = REL_DIVISOR_CLIMA_1_X + 1;
    constexpr int CENTRO_Y = REL_DIVISOR_CLIMA_Y + REL_DIVISOR_CLIMA_ALTURA / 2;
    constexpr int ICONE_X = REL_DIVISOR_CLIMA_1_X + 12;
    constexpr int TEMPERATURA_X = ICONE_X + REL_ICONE_CLIMA_LARGURA + 2;
    constexpr int INDICADORES_X = 324;
    constexpr int ESPACO_UNIDADE = 2;
    constexpr int ESPACO_INDICADORES = 8;
    constexpr int LARGURA_SINAL = 10;

    const uint16_t fundo = coresRelogio[FUNDO_RELOGIO];
    const uint16_t cor = coresRelogio[DATA_TEMPERATURAS_RELOGIO];
    const uint16_t corRotulos = coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO];
    tft.fillRect(PAINEL_X, REL_CORPO_Y, TFT_LARGURA - PAINEL_X, REL_CORPO_ALTURA, fundo);
    desenharIconePrevisaoRelogio(clima, ICONE_X, CENTRO_Y - REL_ICONE_CLIMA_ALTURA / 2);

    const FonteAa& fonteUnidade = fontesPequenasRelogio->pequena;
    const FonteAa& fonteIndicadores = fontesPequenasRelogio->pequena;
    const FonteAa& fonteGrande = FONTE_AA_NOTO_44_PESO500;
    const CaixaTextoVisivel caixaReferencia = medirTextoVisivel("28", fonteGrande);
    const int alturaReferencia = caixaReferencia.base - caixaReferencia.topo;

    if (clima.temperaturaMinimaDisponivel) {
        const int temperatura = clima.temperaturaMinimaC;
        const int x = TEMPERATURA_X + (temperatura < 0 ? LARGURA_SINAL : 0);
        char digitos[5];
        snprintf(digitos, sizeof(digitos), "%d", abs(temperatura));
        const FonteAa* fonte = &fonteGrande;
        CaixaTextoVisivel caixa = medirTextoVisivel(digitos, *fonte);
        const CaixaTextoVisivel caixaUnidade = medirTextoVisivel("°C", fonteUnidade);
        if (x + caixa.direita - caixa.esquerda + ESPACO_UNIDADE +
            caixaUnidade.direita - caixaUnidade.esquerda > INDICADORES_X - ESPACO_INDICADORES) {
            fonte = &FONTE_AA_NOTO_21_PESO500;
            caixa = medirTextoVisivel(digitos, *fonte);
        }
        const int topo = CENTRO_Y - (caixa.base - caixa.topo) / 2;
        if (temperatura < 0) {
            tft.fillRect(TEMPERATURA_X, CENTRO_Y, LARGURA_SINAL - 3, 2, cor);
        }
        desenharTextoNaCaixaVisivel(digitos, x, topo, *fonte, cor, fundo);
        desenharTextoNaCaixaVisivel(
            "°C", x + caixa.direita - caixa.esquerda + ESPACO_UNIDADE, topo,
            fonteUnidade, cor, fundo
        );
    } else {
        desenharTextoNaCaixaVisivel("--°C", TEMPERATURA_X, CENTRO_Y - 6, fonteUnidade, cor, fundo);
    }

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
    const char* rotulos[] = {"Chuva 1 h", "Umidade", "Vento"};
    const char* valores[] = {chuva, umidade, vento};
    const CaixaTextoVisivel caixaLinha = medirTextoVisivel("100%", fonteIndicadores);
    const int topoIndicadores = CENTRO_Y - alturaReferencia / 2;
    const int passoLinha = (alturaReferencia - (caixaLinha.base - caixaLinha.topo)) / 2;
    for (int indice = 0; indice < 3; ++indice) {
        const int baseline = topoIndicadores - caixaLinha.topo + indice * passoLinha;
        const CaixaTextoVisivel caixaValor = medirTextoVisivel(valores[indice], fonteIndicadores);
        const int xValor = REL_LINHA_FIM_X - (caixaValor.direita - caixaValor.esquerda);
        const CaixaTextoVisivel caixaRotulo = medirTextoVisivel(rotulos[indice], fonteIndicadores);
        desenharTextoNaCaixaVisivel(
            rotulos[indice], INDICADORES_X, baseline + caixaRotulo.topo,
            fonteIndicadores, corRotulos, fundo
        );
        desenharTextoNaCaixaVisivel(
            valores[indice], xValor, baseline + caixaValor.topo, fonteIndicadores, cor, fundo
        );
    }
}

void desenharConteudoRelogio(const EstadoUiTftPoc& estado) {
    tft.fillRect(0, REL_CORPO_Y, TFT_LARGURA, REL_CORPO_ALTURA, coresRelogio[FUNDO_RELOGIO]);
    desenharGrupoRelogio(estado);
    if (estado.climaAgora) {
        desenharClimaAgora(estado.colunasClima[0]);
    } else {
        desenharClimaPorPeriodos(estado);
    }
    tft.fillRect(
        REL_DIVISOR_CLIMA_1_X, REL_DIVISOR_CLIMA_Y, 1, REL_DIVISOR_CLIMA_ALTURA,
        coresRelogio[DIVISORES_RELOGIO]
    );
}

void desenharIconeAlarmeRelogio(const EstadoUiTftPoc& estado) {
    tft.fillRect(
        REL_RODAPE_ICONE_X,
        REL_RODAPE_ICONE_Y,
        ICON_ALARM_CLOCK_W,
        ICON_ALARM_CLOCK_H,
        coresRelogio[FUNDO_RELOGIO]
    );
    desenharIconeAlpha(
        ICON_ALARM_CLOCK_A4,
        ICON_ALARM_CLOCK_W,
        ICON_ALARM_CLOCK_H,
        REL_RODAPE_ICONE_X,
        REL_RODAPE_ICONE_Y,
        coresRelogio[ALARME_CHIME_RELOGIO],
        coresRelogio[FUNDO_RELOGIO]
    );
}

void desenharConteudoProximoAlarmeRelogio(const EstadoUiTftPoc& estado) {
    const uint16_t fundo = coresRelogio[FUNDO_RELOGIO];
    const FonteAa& fonte = fontesPequenasRelogio->texto15;
    int x = REL_RODAPE_HORARIO_X;

    if (estado.proximoAlarmeDisponivel) {
        char dia[24];
        snprintf(dia, sizeof(dia), "%s às ", estado.proximoAlarmeDia);
        const int larguraDia = larguraTexto(dia, fonte);
        desenharTextoBaseline(
            dia, x, REL_RODAPE_INFO_Y, larguraDia, REL_RODAPE_INFO_ALTURA,
            REL_RODAPE_HORARIO_BASELINE, fonte,
            coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO], fundo
        );
        x += larguraDia;
    }
    desenharTextoBaseline(
        estado.proximoAlarmeDisponivel ? estado.proximoAlarmeHorario : "--:--",
        x, REL_RODAPE_INFO_Y, REL_RODAPE_DIVISOR_ALARME_X - x,
        REL_RODAPE_INFO_ALTURA, REL_RODAPE_HORARIO_BASELINE, fonte,
        coresRelogio[ALARME_CHIME_RELOGIO], fundo
    );
}

void desenharClimaRodapeRelogio(const ColunaPrevisaoClima& clima) {
    const char* descricao = clima.condicaoDisponivel ? descricaoIconeClima(clima.icone) : nullptr;
    char textoComUmidade[48];
    const char* texto = descricao != nullptr ? descricao : "";
    if (clima.umidadePercentual >= 0) {
        snprintf(textoComUmidade, sizeof(textoComUmidade), "%s%s%u%%", texto,
            descricao != nullptr ? "  " : "", static_cast<unsigned>(clima.umidadePercentual));
        texto = textoComUmidade;
    }

    const uint16_t cor = coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO];
    const uint16_t fundo = coresRelogio[FUNDO_RELOGIO];
    tft.fillRect(REL_RODAPE_CLIMA_X, REL_RODAPE_INFO_Y, REL_RODAPE_CLIMA_LARGURA,
        REL_RODAPE_INFO_ALTURA, fundo);
    desenharTextoVisivelNaBaseline(
        texto, (REL_RODAPE_DIVISOR_ALARME_X + REL_RODAPE_DIVISOR_WIFI_X) / 2,
        REL_RODAPE_INFO_BASELINE, fontesPequenasRelogio->pequena, cor, fundo
    );
}

void desenharProvedorRodapeRelogio(FontePrevisaoClima fonte) {
    const uint16_t fundo = coresRelogio[FUNDO_RELOGIO];
    tft.fillRect(
        REL_RODAPE_PROVEDOR_X, REL_RODAPE_INFO_Y, REL_RODAPE_PROVEDOR_LARGURA,
        REL_RODAPE_INFO_ALTURA, fundo
    );
    if (fonte == FontePrevisaoClima::GOOGLE) {
        desenharIconeAlpha(
            ICON_HOME_PIN_GOOGLE_A4, ICON_HOME_PIN_GOOGLE_W, ICON_HOME_PIN_GOOGLE_H,
            REL_RODAPE_PROVEDOR_FIM_X - ICON_HOME_PIN_GOOGLE_W,
            REL_RODAPE_INFO_Y + (REL_RODAPE_INFO_ALTURA - ICON_HOME_PIN_GOOGLE_H) / 2,
            coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO], fundo
        );
    } else if (fonte == FontePrevisaoClima::OPEN_METEO) {
        desenharTextoBaseline(
            "O-M", REL_RODAPE_PROVEDOR_X, REL_RODAPE_INFO_Y, REL_RODAPE_PROVEDOR_LARGURA,
            REL_RODAPE_INFO_ALTURA, REL_RODAPE_INFO_BASELINE, fontesPequenasRelogio->pequena,
            COR_PROVEDOR_OPEN_METEO, fundo, false, true
        );
    }
}

void desenharIndicadorWifiRelogio(const EstadoUiTftPoc& estado) {
    desenharIconeAlpha(
        estado.wifiLigado ? ICON_WIFI_ON_ALPHA : ICON_WIFI_OFF_ALPHA,
        WIFI_ICON_WIDTH,
        WIFI_ICON_HEIGHT,
        REL_RODAPE_WIFI_ICONE_X,
        REL_RODAPE_WIFI_ICONE_Y,
        coresRelogio[INFORMACOES_SECUNDARIAS_RELOGIO],
        coresRelogio[FUNDO_RELOGIO],
        true
    );
}

void desenharRodapeRelogio(const EstadoUiTftPoc& estado) {
    tft.fillRect(
        0,
        REL_LINHA_INFERIOR_Y,
        TFT_LARGURA,
        TFT_ALTURA - REL_LINHA_INFERIOR_Y,
        coresRelogio[FUNDO_RELOGIO]
    );
    tft.fillRect(
        REL_LINHA_X,
        REL_LINHA_INFERIOR_Y,
        REL_LINHA_LARGURA,
        1,
        coresRelogio[DIVISORES_RELOGIO]
    );
    desenharIconeAlarmeRelogio(estado);
    desenharConteudoProximoAlarmeRelogio(estado);
    tft.fillRect(
        REL_RODAPE_DIVISOR_ALARME_X, REL_RODAPE_DIVISOR_Y, 1,
        REL_RODAPE_DIVISOR_ALTURA, coresRelogio[DIVISORES_RELOGIO]
    );
    tft.fillRect(
        REL_RODAPE_DIVISOR_WIFI_X, REL_RODAPE_DIVISOR_Y, 1,
        REL_RODAPE_DIVISOR_ALTURA, coresRelogio[DIVISORES_RELOGIO]
    );
    desenharClimaRodapeRelogio(estado.colunasClima[0]);
    desenharProvedorRodapeRelogio(estado.colunasClima[0].fonte);
    desenharIndicadorWifiRelogio(estado);
}

void desenharRelogio(const EstadoUiTftPoc& estado) {
    desenharCabecalhoRelogio(estado);
    desenharConteudoRelogio(estado);
    desenharRodapeRelogio(estado);
}

uint32_t atualizarRelogioParcial(
    const EstadoUiTftPoc& estado,
    const EstadoUiTftPoc& anterior
) {
    uint32_t campos = 0;
    const bool grupoHorarioMudou =
        estado.horarioDisponivel != anterior.horarioDisponivel ||
        estado.hora != anterior.hora ||
        estado.minuto != anterior.minuto;
    if (grupoHorarioMudou) {
        desenharGrupoRelogio(estado);
        ++campos;
    } else if (estado.segundo != anterior.segundo) {
        desenharSegundosRelogio(estado);
        ++campos;
    }
    const bool descricaoClimaMudou =
        estado.colunasClima[0].condicaoDisponivel !=
            anterior.colunasClima[0].condicaoDisponivel ||
        estado.colunasClima[0].icone != anterior.colunasClima[0].icone ||
        estado.colunasClima[0].umidadePercentual != anterior.colunasClima[0].umidadePercentual;
    if (strcmp(estado.dataRelogio, anterior.dataRelogio) != 0) {
        desenharCabecalhoRelogio(estado);
        ++campos;
    } else if (
        estado.climaValido != anterior.climaValido ||
        estado.temperaturaDecimosC != anterior.temperaturaDecimosC ||
        estado.umidadePercentual != anterior.umidadePercentual
    ) {
        desenharSensorCabecalhoRelogio(estado);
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
    if (!grupoHorarioMudou && estado.chimeAtivo != anterior.chimeAtivo) {
        desenharChimeCorpoRelogio(estado);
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
            desenharIconeAlarmeRelogio(estado);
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

void desenharAlarmeAtivo(const EstadoUiTftPoc& estado) {
    desenharCabecalho("Alarme", estado.horarioDisponivel ? estado.indicadorTopoDireito : "");
    desenharIconeAlpha(
        ICON_ALARM_CLOCK_A4,
        ICON_ALARM_CLOCK_W,
        ICON_ALARM_CLOCK_H,
        66, 58,
        paletaAtual.primaria,
        paletaAtual.fundo
    );
    tft.drawFastVLine(138, 31, 79, paletaAtual.primaria);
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

uint32_t atualizarCoresConfiguracao(
    const EstadoUiTftPoc& estado,
    const EstadoUiTftPoc& anterior,
    bool corBaseMudou,
    bool corDestaqueMudou
) {
    uint32_t campos = 0;
    if (corBaseMudou) {
        desenharCabecalho(estado.titulo, estado.indicadorTopoDireito);
        tft.drawRoundRect(34, 34, 360, 68, 5, paletaAtual.atenuada);
        desenharRotuloConfiguracao(estado);
        desenharAjudaConfiguracao(estado);
        desenharRodape("A: confirma", "B: cancela");
        campos += 5;
    }
    if (
        corDestaqueMudou ||
        strcmp(estado.valorConfiguracao, anterior.valorConfiguracao) != 0
    ) {
        desenharValorConfiguracao(estado);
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

}  // namespace

bool iniciarUiTftPoc() {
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

void processarUiTftPoc(const EstadoUiTftPoc& estado) {
    if (!disponivel) {
        return;
    }

    const bool corBaseMudou =
        estado.corBaseVerde6 != corBaseVerde6Aplicada;
    const bool corDestaqueMudou =
        estado.corDestaqueVerde6 != corDestaqueVerde6Aplicada;
    const bool coresMudaram = corBaseMudou || corDestaqueMudou;
    if (coresMudaram) {
        corBaseVerde6Aplicada = estado.corBaseVerde6;
        corDestaqueVerde6Aplicada = estado.corDestaqueVerde6;
        paletaAtual = criarPaletaUiTft(
            corBaseVerde6Aplicada,
            corDestaqueVerde6Aplicada
        );
    }

    bool aparenciaRelogioMudou = false;
    for (size_t indice = 0; indice < QUANTIDADE_CORES_APARENCIA; ++indice) {
        const uint16_t cor = corRgb565(estado.aparenciaRelogio.cores[indice]);
        aparenciaRelogioMudou |= coresRelogio[indice] != cor;
        coresRelogio[indice] = cor;
    }
    // Os pesos recebidos da API ou da NVS já foram validados.
    const PesosFontesRelogio& pesos = estado.aparenciaRelogio.fontes;
    const auto* fontesPequenas = &FONTES_PEQUENAS_RELOGIO[(pesos.textosPequenos - 400) / 100];
    const bool orbitron = estado.aparenciaRelogio.familiaHorario == FamiliaHorarioRelogio::ORBITRON;
    const auto* fontesDigitos = orbitron ? FONTES_DIGITOS_ORBITRON : FONTES_DIGITOS_NOTO;
    const uint32_t* tamanhos = orbitron ? TAMANHOS_HORARIO_ORBITRON : TAMANHOS_HORARIO_NOTO_SANS;
    const size_t quantidadeTamanhos = orbitron
        ? sizeof(TAMANHOS_HORARIO_ORBITRON) / sizeof(*tamanhos)
        : sizeof(TAMANHOS_HORARIO_NOTO_SANS) / sizeof(*tamanhos);
    const uint32_t tamanho = tamanhoHorarioValido(
        estado.aparenciaRelogio.familiaHorario, estado.aparenciaRelogio.tamanhoHorario
    ) ? estado.aparenciaRelogio.tamanhoHorario :
        tamanhoHorarioPadrao(estado.aparenciaRelogio.familiaHorario);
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
    const bool aparenciaDaTelaMudou = coresMudaram ||
        (estado.tela == TelaUiTftPoc::RELOGIO && aparenciaRelogioMudou);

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

    const bool podeAtualizarParcial =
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
        possuiEstadoAnterior &&
        !acordando &&
        estado.tela == TelaUiTftPoc::CONFIGURACAO_ALARMES &&
        estadoAnterior.tela == TelaUiTftPoc::CONFIGURACAO_ALARMES &&
        estado.vistaAlarmes != estadoAnterior.vistaAlarmes;
    const bool composicaoConfiguracoesMudou =
        possuiEstadoAnterior &&
        !acordando &&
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
    const bool telaInteiraMudou =
        !possuiEstadoAnterior ||
        acordando ||
        estado.tela != estadoAnterior.tela;
    const bool redesenharAparencia =
        possuiEstadoAnterior &&
        !acordando &&
        aparenciaDaTelaMudou &&
        estado.tela == estadoAnterior.tela &&
        !composicaoAlarmesMudou &&
        !composicaoConfiguracoesMudou;
    const uint32_t inicioUs = micros();
    uint32_t camposRedesenhados = 0;
    if (composicaoAlarmesMudou) {
        limparConteudoTela();
        desenharConfiguracaoAlarmes(estado);
        camposRedesenhados = 1;
    } else if (composicaoConfiguracoesMudou) {
        limparConteudoTela();
        desenharConfiguracoes(estado);
        camposRedesenhados = 1;
    } else if (redesenharAparencia) {
        if (
            estado.tela == TelaUiTftPoc::CONFIGURACOES &&
            !estado.configuracoesEmLista
        ) {
            camposRedesenhados = atualizarCoresConfiguracao(
                estado,
                estadoAnterior,
                corBaseMudou,
                corDestaqueMudou
            );
        } else {
            desenharEstado(estado);
            camposRedesenhados = 1;
        }
    } else if (atualizacaoParcialWeb) {
        camposRedesenhados = atualizarRadioWebParcial(estado, estadoAnterior);
    } else if (atualizacaoParcialRelogio) {
        camposRedesenhados = atualizarRelogioParcial(estado, estadoAnterior);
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
        if (telaInteiraMudou) {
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

MetricasUiTftPoc obterMetricasUiTftPoc() {
    return metricas;
}

#endif
