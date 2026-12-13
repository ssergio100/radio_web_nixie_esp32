#ifndef ICONES_CLIMA_H
#define ICONES_CLIMA_H

#include <Arduino.h>

class Arduino_GFX;

enum class TipoIconeClima : uint8_t {
    SOL,
    NOITE_LIMPA,
    PARCIAL,
    NOITE_NUBLADA,
    NUBLADO,
    NEVOA,
    GAROA,
    CHUVA,
    CHUVA_FORTE,
    CONGELANTE,
    NEVE,
    TEMPESTADE,
    GRANIZO,
    DESCONHECIDO,
    CHUVA_E_NEVE
};

struct ClassificacaoIconeClima {
    TipoIconeClima tipo = TipoIconeClima::DESCONHECIDO;
    int8_t prioridade = -1;
};

ClassificacaoIconeClima classificarIconeClima(
    int codigoWmo,
    int8_t dia
);

bool codigoClimaInstantaneo(int codigoWmo);

const char* descricaoIconeClima(TipoIconeClima tipo);
const char* identificadorIconeClima(TipoIconeClima tipo);

// Compõe diretamente em RGB565 as três tintas definidas pelo material aprovado.
void desenharIconeClima(
    Arduino_GFX& tela,
    TipoIconeClima tipo,
    int x,
    int y,
    uint16_t corAmbar,
    uint16_t corTexto,
    uint16_t corDestaque,
    uint16_t corFundo
);

#endif
