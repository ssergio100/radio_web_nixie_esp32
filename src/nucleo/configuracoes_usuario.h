#ifndef CONFIGURACOES_USUARIO_H
#define CONFIGURACOES_USUARIO_H

#include <Arduino.h>

#include "src/audio/amplificador_tpa2016d2.h"
#include "src/nucleo/configuracao.h"

// Calibracao usada no exemplo radio_nv3007_nixie: vermelho RGB565 fixo em
// 31, azul em 0 e ajuste independente do verde de 6 bits para a interface e
// para os valores de maior destaque.
constexpr uint8_t COR_TFT_CANAL_VERDE_MINIMO = 0;
constexpr uint8_t COR_TFT_CANAL_VERDE_MAXIMO = 63;
constexpr uint8_t COR_TFT_BASE_VERDE_PADRAO = 30;
constexpr uint8_t COR_TFT_DESTAQUE_VERDE_PADRAO = 38;

struct ConfiguracoesUsuario {
    uint16_t repousoTftMinutos = 0;
    uint8_t brilhoTftPercentual = BRILHO_TFT_PADRAO_PERCENTUAL;
    uint8_t corBaseVerde6 = COR_TFT_BASE_VERDE_PADRAO;
    uint8_t corDestaqueVerde6 = COR_TFT_DESTAQUE_VERDE_PADRAO;
    bool coresInvertidasTft = TFT_CORES_INVERTIDAS;
    int8_t atenuacaoPcm5102aDb = ATENUACAO_DIGITAL_PCM5102A_DB;
    ConfiguracaoAmplificadorTpa2016d2 amplificador;
};

ConfiguracoesUsuario carregarConfiguracoesUsuario();
bool salvarConfiguracoesUsuario(const ConfiguracoesUsuario& configuracoes);

#endif
