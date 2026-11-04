
#ifndef RADIOS_H
#define RADIOS_H

#include <Arduino.h>

#include "src/nucleo/configuracao.h"

struct Radio {
    const char* nome;
    const char* url;
    uint32_t id = 0;
    uint8_t estrelas = 0;
};

void carregarRadios();

int obterQuantidadeRadios();

const Radio* obterRadio(int indice);
const Radio* obterRadioPorId(uint32_t id);
int obterIndiceRadioPorId(uint32_t id);

#endif
