#include "minecraft_clock_renderer.h"

#include <math.h>

namespace MinecraftClock {
namespace {

constexpr int16_t TAMANHO_QUADRADO = 240;
constexpr int16_t LARGURA_ARTE = 14;
constexpr int16_t ALTURA_ARTE = 16;
constexpr int16_t ESCALA = 15;
constexpr int16_t ORIGEM_QUADRADO_X = (LARGURA - TAMANHO_QUADRADO) / 2;
constexpr int16_t ORIGEM_ARTE_X = ORIGEM_QUADRADO_X + ESCALA;
constexpr int16_t ORIGEM_ARTE_Y = 0;
constexpr float CENTRO_ORBITA_X = 6.5f;
constexpr float CENTRO_ORBITA_Y = 7.5f;
constexpr float CENTRO_HORIZONTE_Y = 9.5f;
constexpr float RAIO_ORBITA = 3.0f;
constexpr float PI_F = 3.14159265358979323846f;

// Paleta RGB565 extraida dos tres projetos Pixelorama fornecidos.
constexpr uint16_t COR_FUNDO = 0x0000;
constexpr uint16_t COR_A = 0x70E3;  // #751C1C
constexpr uint16_t COR_B = 0x3882;  // #3D1212
constexpr uint16_t COR_C = 0x8181;  // #84320F
constexpr uint16_t COR_D = 0xAC01;  // #A9800E
constexpr uint16_t COR_E = 0x7A01;  // #7E400E
constexpr uint16_t COR_F = 0x9A82;  // #9F5314
constexpr uint16_t COR_G = 0xA326;  // #A06636
constexpr uint16_t COR_H = 0xDD4B;  // #DBAB5D
constexpr uint16_t COR_I = 0xDD6C;  // #D9AC62
constexpr uint16_t COR_J = 0x9BA1;  // #9E770C
constexpr uint16_t COR_DIA = 0x365B;  // #35C9DC
constexpr uint16_t COR_SOL = 0xF6E7;  // #F1DD38
constexpr uint16_t COR_NOITE = 0x0000;
constexpr uint16_t COR_LUA = 0xFFFF;
constexpr uint16_t COR_TRANSICAO_NOITE = 0x1127;
constexpr uint16_t COR_TRANSICAO_DIA = 0x24B6;

// Recorte 14x16 do projeto "sem fundo.pxo". Pontos transparentes podem ser
// margem externa ou janela; MASCARA_PAINEL distingue os dois casos.
constexpr const char* BASE[ALTURA_ARTE] = {
    ".....AAAA.....",
    "...AADDEEAA...",
    "..ACDF..CECA..",
    ".ACD......ECA.",
    ".AD........EB.",
    "ADF........CEB",
    "AD..........EB",
    "AE....HD....EB",
    "AEA...DG...AEB",
    "BDFIIIFCDDGCEB",
    "BCDFFFFCCCCGEB",
    ".BCJDFFCCGGEB.",
    ".BACDDDDGEAAB.",
    "..BACCCCAAAB..",
    "...BBCAAABB...",
    ".....BBBB....."
};

constexpr const char* MASCARA_PAINEL[ALTURA_ARTE] = {
    "..............",
    "..............",
    "......##......",
    "....######....",
    "...########...",
    "...########...",
    "..##########..",
    "..####..####..",
    "...###..###...",
    "..............",
    "..............",
    "..............",
    "..............",
    "..............",
    "..............",
    ".............."
};

// Formas exatas dos projetos "meia dia.pxo" e "meia noite.pxo".
// Os sprites se deslocam pela orbita, mas permanecem alinhados a grade.
constexpr const char* SOL[4] = {
    ".YY.",
    "YYYY",
    "YYYY",
    ".YY."
};

constexpr const char* LUA[4] = {
    "WW..",
    ".WW.",
    ".WW.",
    "WW.."
};

void preencher(
    const Superficie& superficie,
    Resultado& resultado,
    int16_t x,
    int16_t y,
    int16_t largura,
    int16_t altura,
    uint16_t cor
) {
    if (
        superficie.preencherRetangulo == nullptr ||
        largura <= 0 ||
        altura <= 0
    ) {
        return;
    }
    superficie.preencherRetangulo(
        superficie.contexto,
        x,
        y,
        largura,
        altura,
        cor
    );
    ++resultado.retangulos;
}

void preencherCelula(
    const Superficie& superficie,
    Resultado& resultado,
    int r,
    int c,
    uint16_t cor
) {
    preencher(
        superficie,
        resultado,
        ORIGEM_ARTE_X + c * ESCALA,
        ORIGEM_ARTE_Y + r * ESCALA,
        ESCALA,
        ESCALA,
        cor
    );
}

uint16_t corBase(char codigo) {
    switch (codigo) {
        case 'A': return COR_A;
        case 'B': return COR_B;
        case 'C': return COR_C;
        case 'D': return COR_D;
        case 'E': return COR_E;
        case 'F': return COR_F;
        case 'G': return COR_G;
        case 'H': return COR_H;
        case 'I': return COR_I;
        case 'J': return COR_J;
        default: return COR_FUNDO;
    }
}

bool celulaDoSprite(
    const char* const* sprite,
    int origemC,
    int origemR,
    int c,
    int r,
    char marcador
) {
    const int localC = c - origemC;
    const int localR = r - origemR;
    return
        localC >= 0 && localC < 4 &&
        localR >= 0 && localR < 4 &&
        sprite[localR][localC] == marcador;
}

uint16_t corPainel(
    int r,
    int c,
    float cosseno,
    float seno
) {
    const float centroSolX = CENTRO_ORBITA_X + cosseno * RAIO_ORBITA;
    const float centroSolY = CENTRO_ORBITA_Y + seno * RAIO_ORBITA;
    const float centroLuaX = CENTRO_ORBITA_X - cosseno * RAIO_ORBITA;
    const float centroLuaY = CENTRO_ORBITA_Y - seno * RAIO_ORBITA;
    const int origemSolC = static_cast<int>(lroundf(centroSolX - 1.5f));
    const int origemSolR = static_cast<int>(lroundf(centroSolY - 1.5f));
    const int origemLuaC = static_cast<int>(lroundf(centroLuaX - 1.5f));
    const int origemLuaR = static_cast<int>(lroundf(centroLuaY - 1.5f));

    if (celulaDoSprite(SOL, origemSolC, origemSolR, c, r, 'Y')) {
        return COR_SOL;
    }
    if (celulaDoSprite(LUA, origemLuaC, origemLuaR, c, r, 'W')) {
        return COR_LUA;
    }

    const float x = static_cast<float>(c) + 0.5f - CENTRO_ORBITA_X;
    const float y =
        static_cast<float>(r) + 0.5f - CENTRO_HORIZONTE_Y;
    const float distanciaAoHorizon = x * cosseno + y * seno;

    if (distanciaAoHorizon <= -0.75f) {
        return COR_NOITE;
    }
    if (distanciaAoHorizon <= -0.25f) {
        return COR_TRANSICAO_NOITE;
    }
    if (distanciaAoHorizon <= 0.25f) {
        return COR_TRANSICAO_DIA;
    }
    return COR_DIA;
}

}  // namespace

Resultado renderizar(const Dados& dados, const Superficie& superficie) {
    Resultado resultado;
    const float segundosDia =
        static_cast<float>(dados.hora) * 3600.0f +
        static_cast<float>(dados.minuto) * 60.0f +
        static_cast<float>(dados.segundo);

    resultado.anguloGraus =
        (segundosDia / 86400.0f - 18.0f / 24.0f) * 360.0f;
    resultado.anguloGraus = fmodf(resultado.anguloGraus, 360.0f);
    if (resultado.anguloGraus < 0.0f) {
        resultado.anguloGraus += 360.0f;
    }

    const float radianos = resultado.anguloGraus * PI_F / 180.0f;
    const float cosseno = cosf(radianos);
    const float seno = sinf(radianos);

    preencher(
        superficie,
        resultado,
        0,
        0,
        LARGURA,
        ALTURA,
        COR_FUNDO
    );

    for (int r = 0; r < ALTURA_ARTE; ++r) {
        for (int c = 0; c < LARGURA_ARTE; ++c) {
            const char codigoBase = BASE[r][c];
            if (codigoBase != '.') {
                preencherCelula(
                    superficie,
                    resultado,
                    r,
                    c,
                    corBase(codigoBase)
                );
                continue;
            }
            if (MASCARA_PAINEL[r][c] == '#') {
                preencherCelula(
                    superficie,
                    resultado,
                    r,
                    c,
                    corPainel(r, c, cosseno, seno)
                );
            }
        }
    }

    return resultado;
}

}  // namespace MinecraftClock
