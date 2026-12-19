#pragma once

#include "src/nucleo/configuracoes_usuario.h"

constexpr uint8_t LARGURA_GOOGLE_WEATHER_V4 = 48;
constexpr uint8_t ALTURA_GOOGLE_WEATHER_V4 = 42;
constexpr uint8_t TAMANHO_GOOGLE_V4_AGORA = 64;

enum class IconeGoogleV4 : uint8_t {
    BLIZZARD, CLEAR_NIGHT, CLOUDY, DRIZZLE, FLURRIES, HAZE_FOG, HEAVY_RAIN,
    HEAVY_SNOW, HURRICANE, ICY, MOSTLY_CLEAR_NIGHT, MOSTLY_CLOUDY_DAY,
    MOSTLY_CLOUDY_NIGHT, MOSTLY_SUNNY, PARTLY_CLOUDY, PARTLY_CLOUDY_NIGHT,
    RAIN_SHOWERS, SLEET_HAIL, STRONG_THUNDERSTORMS, SUNNY, THUNDERSTORMS_DAY,
    THUNDERSTORMS, THUNDERSTORMS_NIGHT, TORNADO, WINDY, QUANTIDADE,
    DESCONHECIDO = QUANTIDADE
};

const char* nomeIconeGoogleV4(IconeGoogleV4 icone);

// O buffer permanece válido até a próxima solicitação. Usar sob o mutex do renderizador.
const uint8_t* carregarIconeGoogleV4Grande(IconeGoogleV4 icone);

class PintorGoogleV4 {
public:
    explicit PintorGoogleV4(IconeGoogleV4 icone, const uint8_t* grande = nullptr);

    void comporLinha(uint8_t linha, uint16_t* destino, uint16_t fundo, const AparenciaIconesClima& aparencia,
        bool atenuado = false) const;

private:
    const uint8_t* dicionario;
    const uint8_t* linhas;
    uint8_t largura;
    uint8_t altura;
};
