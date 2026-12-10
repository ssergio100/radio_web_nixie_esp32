#ifndef CONFIGURACOES_USUARIO_H
#define CONFIGURACOES_USUARIO_H

#include <Arduino.h>

#include "src/audio/amplificador_tpa2016d2.h"
#include "src/nucleo/configuracao.h"
#include "src/perifericos/nixie.h"

// Calibracao usada no exemplo radio_nv3007_nixie: vermelho RGB565 fixo em
// 31, azul em 0 e ajuste independente do verde de 6 bits para a interface e
// para os valores de maior destaque.
constexpr uint8_t COR_TFT_CANAL_VERDE_MINIMO = 0;
constexpr uint8_t COR_TFT_CANAL_VERDE_MAXIMO = 63;
constexpr uint8_t COR_TFT_BASE_VERDE_PADRAO = 30;
constexpr uint8_t COR_TFT_DESTAQUE_VERDE_PADRAO = 38;

constexpr uint16_t corRgb565(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>(
        ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
    );
}

// Cores fixas temporarias da interface Relogio. Ajuste estas constantes
// para alterar somente essa tela, sem passar pela paleta dinamica do tema.
constexpr uint16_t COR_RELOGIO_FUNDO =
    corRgb565(0x14, 0x11, 0x0D);
constexpr uint16_t COR_RELOGIO_HORAS_MINUTOS =
    corRgb565(0xFF, 0x58, 0x00);
constexpr uint16_t COR_RELOGIO_DATA_TEMPERATURAS =
    corRgb565(0xB8, 0x92, 0x51);
constexpr uint16_t COR_RELOGIO_INFORMACOES_SECUNDARIAS =
    corRgb565(0xB8, 0x94, 0x58);
constexpr uint16_t COR_RELOGIO_DIVISORES =
    corRgb565(0x51, 0x40, 0x27);
constexpr uint16_t COR_RELOGIO_ALARME_CHIME =
    corRgb565(0xFF, 0xA0, 0x00);

// Tintas fixas dos icones meteorologicos do Relogio.
constexpr uint16_t WEATHER_INK_AMBER = 0xED80;
constexpr uint16_t WEATHER_INK_TEXT = 0xDE76;
constexpr uint16_t WEATHER_INK_ACCENT = 0xF3A6;

constexpr uint16_t OPCOES_INTERVALO_PROTECAO_NIXIE_MIN[] = {
    0, 5, 10, 15, 30, 60
};
constexpr uint16_t OPCOES_DURACAO_PROTECAO_NIXIE_MS[] = {
    1000, 2000, 3000, 5000, 10000
};

struct ConfiguracoesUsuario {
    uint16_t repousoTftMinutos = 0;
    uint8_t brilhoTftPercentual = BRILHO_TFT_PADRAO_PERCENTUAL;
    uint8_t corBaseVerde6 = COR_TFT_BASE_VERDE_PADRAO;
    uint8_t corDestaqueVerde6 = COR_TFT_DESTAQUE_VERDE_PADRAO;
    bool coresInvertidasTft = TFT_CORES_INVERTIDAS;
    int8_t atenuacaoPcm5102aDb = ATENUACAO_DIGITAL_PCM5102A_DB;
    uint16_t intervaloProtecaoNixieMin =
        NIXIE_INTERVALO_PROTECAO_CATODOS_PADRAO_MIN;
    uint16_t duracaoProtecaoNixieMs =
        NIXIE_DURACAO_PROTECAO_CATODOS_PADRAO_MS;
    ConfiguracaoAmplificadorTpa2016d2 amplificador;
};

ConfiguracoesUsuario carregarConfiguracoesUsuario();
bool salvarConfiguracoesUsuario(const ConfiguracoesUsuario& configuracoes);

#endif
