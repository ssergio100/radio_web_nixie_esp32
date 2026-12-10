#ifndef PREVISAO_CLIMA_H
#define PREVISAO_CLIMA_H

#include <stdint.h>
#include <time.h>

#include "src/render/icones_clima.h"

constexpr size_t QUANTIDADE_COLUNAS_PREVISAO_CLIMA = 3;

struct ColunaPrevisaoClima {
    char rotulo[16] = {};
    bool rotuloDisponivel = false;
    bool temperaturaMinimaDisponivel = false;
    bool temperaturaMaximaDisponivel = false;
    bool condicaoDisponivel = false;
    bool obsoleta = false;
    int16_t temperaturaMinimaC = 0;
    int16_t temperaturaMaximaC = 0;
    TipoIconeClima icone = TipoIconeClima::DESCONHECIDO;
};

// Inicia uma única tarefa de aquisição. Ela nunca liga o Wi-Fi e só consulta
// quando o relógio local e a conexão já estão válidos.
void iniciarPrevisaoClima();

bool obterPrevisaoClimaRelogio(
    const struct tm& agora,
    ColunaPrevisaoClima* colunas
);

#endif
