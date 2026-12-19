#pragma once

#include <stdint.h>

enum ElementoLayoutRelogio : uint8_t {
    LAYOUT_CHIME,
    LAYOUT_WIFI,
    LAYOUT_SEGUNDOS,
    LAYOUT_DIVISOR,
    LAYOUT_ICONE_AGORA,
    LAYOUT_TEMPERATURA_AGORA,
    LAYOUT_ICONE_PERIODO_0,
    LAYOUT_ICONE_PERIODO_1,
    LAYOUT_ICONE_PERIODO_2,
    LAYOUT_TEMPERATURA_PERIODO_0,
    LAYOUT_TEMPERATURA_PERIODO_1,
    LAYOUT_TEMPERATURA_PERIODO_2,
    LAYOUT_HORAS,
    LAYOUT_MINUTOS,
    LAYOUT_DATA,
    LAYOUT_SENSOR,
    LAYOUT_ICONE_ALARME,
    LAYOUT_PROXIMO_ALARME,
    LAYOUT_CLIMA_RODAPE,
    LAYOUT_PROVEDOR,
    LAYOUT_LINHA_CABECALHO,
    LAYOUT_LINHA_RODAPE,
    LAYOUT_DIVISOR_ALARME,
    LAYOUT_DIVISOR_WIFI,
    LAYOUT_ROTULO_PERIODO_0,
    LAYOUT_ROTULO_PERIODO_1,
    LAYOUT_ROTULO_PERIODO_2,
    LAYOUT_DIVISOR_PERIODO_1,
    LAYOUT_DIVISOR_PERIODO_2,
    LAYOUT_DIVISOR_AGORA,
    LAYOUT_AGORA_CHUVA,
    LAYOUT_AGORA_UMIDADE,
    LAYOUT_AGORA_VENTO,
    LAYOUT_CORACAO,
    LAYOUT_RADIO_ESTACAO,
    LAYOUT_RADIO_ESTADO,
    LAYOUT_RADIO_ESTRELAS,
    LAYOUT_RADIO_CODEC,
    LAYOUT_RADIO_BITRATE,
    LAYOUT_RADIO_BUFFER,
    LAYOUT_RADIO_VOLUME,
    LAYOUT_RADIO_BARRA,
    LAYOUT_RADIO_POSICAO,
    LAYOUT_RADIO_SINAL,
    LAYOUT_ICONE_SENSOR,
    LAYOUT_ICONE_SPEED,
    LAYOUT_ICONE_CODEC,
    LAYOUT_ICONE_MEMORY,
    QUANTIDADE_ELEMENTOS_LAYOUT
};

// Os IDs da primeira versão permanecem no começo do registro e do blob NVS.
constexpr uint8_t QUANTIDADE_ELEMENTOS_LAYOUT_LEGADO = LAYOUT_HORAS;
constexpr uint8_t QUANTIDADE_ELEMENTOS_LAYOUT_SEM_ROTULOS = LAYOUT_ROTULO_PERIODO_0;
constexpr uint8_t QUANTIDADE_ELEMENTOS_LAYOUT_SEM_DIVISORES_ADICIONAIS = LAYOUT_DIVISOR_PERIODO_1;
constexpr uint8_t QUANTIDADE_ELEMENTOS_LAYOUT_SEM_INDICADORES_AGORA = LAYOUT_AGORA_CHUVA;
constexpr uint8_t QUANTIDADE_ELEMENTOS_LAYOUT_SEM_CORACAO = LAYOUT_CORACAO;

constexpr uint8_t QUANTIDADE_ELEMENTOS_RELOGIO = LAYOUT_RADIO_ESTACAO; // Registro original.
constexpr uint8_t QUANTIDADE_ELEMENTOS_RADIO_LEGADO = LAYOUT_ICONE_SENSOR;
constexpr uint8_t LAYOUT_SENSOR_OFFSET_X = 18;
// O blob anterior incluía seis ícones Material retirados desta coleção.
constexpr uint8_t QUANTIDADE_ELEMENTOS_MATERIAL_LEGADO = QUANTIDADE_ELEMENTOS_LAYOUT + 6;

constexpr uint8_t quantidadeElementosLayout(bool radio) {
    return radio ? QUANTIDADE_ELEMENTOS_LAYOUT :
        QUANTIDADE_ELEMENTOS_RELOGIO + (QUANTIDADE_ELEMENTOS_LAYOUT - LAYOUT_ICONE_SENSOR);
}

// Os índices persistidos ficam estáveis; o relógio omite os campos exclusivos do rádio na API.
constexpr ElementoLayoutRelogio elementoLayoutPorIndice(uint8_t indice, bool radio) {
    return static_cast<ElementoLayoutRelogio>(radio || indice < QUANTIDADE_ELEMENTOS_RELOGIO ?
        indice : indice + LAYOUT_ICONE_SENSOR - LAYOUT_RADIO_ESTACAO);
}

constexpr bool elementoLayoutIcone(ElementoLayoutRelogio elemento) {
    return elemento == LAYOUT_CHIME || elemento == LAYOUT_WIFI ||
        elemento == LAYOUT_ICONE_ALARME || elemento == LAYOUT_PROVEDOR ||
        elemento == LAYOUT_CORACAO || elemento == LAYOUT_RADIO_ESTRELAS ||
        elemento == LAYOUT_ICONE_AGORA ||
        (elemento >= LAYOUT_ICONE_PERIODO_0 && elemento <= LAYOUT_ICONE_PERIODO_2) ||
        elemento >= LAYOUT_ICONE_SENSOR;
}

constexpr bool campoRadioTextoVariavel(ElementoLayoutRelogio elemento) {
    return elemento == LAYOUT_RADIO_ESTADO ||
        elemento == LAYOUT_RADIO_VOLUME || elemento == LAYOUT_RADIO_POSICAO;
}

enum class GrupoLayoutRelogio : uint8_t { COMUM, AGORA, PERIODOS, RADIO };

struct DescritorLayoutRelogio {
    const char* id;
    const char* nome;
    GrupoLayoutRelogio grupo;
    int largura;
    int altura;
};

struct PosicaoLayoutRelogio {
    int16_t x = -1;  // -1 usa a posição original, calculada com as métricas ativas.
    int16_t y = -1;
    int16_t oculto = 0;
};

struct LayoutRelogio {
    PosicaoLayoutRelogio elementos[QUANTIDADE_ELEMENTOS_LAYOUT]{};

    constexpr LayoutRelogio() {
        elementos[LAYOUT_CORACAO].oculto = 1;
        for (uint8_t i = LAYOUT_RADIO_ESTACAO; i < QUANTIDADE_ELEMENTOS_LAYOUT; ++i) {
            elementos[i].oculto = 1;
        }
        elementos[LAYOUT_ICONE_SENSOR].oculto = 0;
    }
};

struct CaixaLayoutRelogio {
    int16_t x;
    int16_t y;
    int16_t largura;
    int16_t altura;
};

const DescritorLayoutRelogio& descritorLayoutRelogio(ElementoLayoutRelogio elemento);
bool layoutRelogioValido(const LayoutRelogio& layout);
bool layoutsRelogioIguais(const LayoutRelogio& a, const LayoutRelogio& b);
LayoutRelogio layoutPadraoRadio();
LayoutRelogio carregarLayoutRelogio(bool radio = false);
bool salvarLayoutRelogio(const LayoutRelogio& layout, bool radio = false);
bool layoutUsaPrevisao(const LayoutRelogio& layout);
void migrarIconeSensorLayout(LayoutRelogio& layout);
