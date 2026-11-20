#ifndef CONFIGURACOES_USUARIO_H
#define CONFIGURACOES_USUARIO_H

#include <Arduino.h>

#include "src/nucleo/configuracao.h"

struct ConfiguracoesUsuario {
    uint16_t repousoTftMinutos = 0;
    bool coresInvertidasTft = TFT_CORES_INVERTIDAS;
};

ConfiguracoesUsuario carregarConfiguracoesUsuario();
bool salvarConfiguracoesUsuario(const ConfiguracoesUsuario& configuracoes);

#endif
