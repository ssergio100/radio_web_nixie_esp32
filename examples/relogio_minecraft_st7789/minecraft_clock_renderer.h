#ifndef MINECRAFT_CLOCK_RENDERER_H
#define MINECRAFT_CLOCK_RENDERER_H

#include <stddef.h>
#include <stdint.h>

namespace MinecraftClock {

constexpr int16_t LARGURA = 320;
constexpr int16_t ALTURA = 240;

struct Dados {
    uint8_t hora = 18;
    uint8_t minuto = 0;
    uint8_t segundo = 0;
    bool dataValida = false;
    uint8_t diaSemana = 0;  // 0=domingo ... 6=sábado
    uint8_t diaMes = 0;
    bool climaValido = false;
    int16_t temperaturaC = 0;
    uint8_t umidade = 0;
};

using PreencherRetangulo = void (*)(
    void* contexto,
    int16_t x,
    int16_t y,
    int16_t largura,
    int16_t altura,
    uint16_t cor
);

struct Superficie {
    void* contexto = nullptr;
    PreencherRetangulo preencherRetangulo = nullptr;
};

struct Resultado {
    float anguloGraus = 0.0f;
    uint32_t retangulos = 0;
};

Resultado renderizar(const Dados& dados, const Superficie& superficie);

}  // namespace MinecraftClock

#endif
