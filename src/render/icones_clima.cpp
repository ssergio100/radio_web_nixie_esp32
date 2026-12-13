#include "src/render/icones_clima.h"

#include <Arduino_GFX_Library.h>

#include "docs/nova_interface_radio/weather_icons_complete.h"

namespace {

uint16_t linhaIcone[48];
static_assert(
    WEATHER_FORECAST_SUN.width == sizeof(linhaIcone) / sizeof(linhaIcone[0]),
    "O buffer de linha deve acompanhar a largura dos icones."
);
static_assert(
    WEATHER_FORECAST_SUN.layers <= 3,
    "A composicao meteorologica suporta no maximo tres camadas."
);

TipoIconeClima converterTipo(WeatherKind tipo) {
    switch (tipo) {
        case WeatherKind::SUN: return TipoIconeClima::SOL;
        case WeatherKind::NIGHT_CLEAR: return TipoIconeClima::NOITE_LIMPA;
        case WeatherKind::PARTLY: return TipoIconeClima::PARCIAL;
        case WeatherKind::NIGHT_CLOUD: return TipoIconeClima::NOITE_NUBLADA;
        case WeatherKind::CLOUD: return TipoIconeClima::NUBLADO;
        case WeatherKind::FOG: return TipoIconeClima::NEVOA;
        case WeatherKind::DRIZZLE: return TipoIconeClima::GAROA;
        case WeatherKind::RAIN: return TipoIconeClima::CHUVA;
        case WeatherKind::HEAVY_RAIN: return TipoIconeClima::CHUVA_FORTE;
        case WeatherKind::FREEZING: return TipoIconeClima::CONGELANTE;
        case WeatherKind::SNOW: return TipoIconeClima::NEVE;
        case WeatherKind::STORM: return TipoIconeClima::TEMPESTADE;
        case WeatherKind::HAIL: return TipoIconeClima::GRANIZO;
        case WeatherKind::UNKNOWN: return TipoIconeClima::DESCONHECIDO;
    }
    return TipoIconeClima::DESCONHECIDO;
}

const WeatherIcon& obterIcone(TipoIconeClima tipo) {
    // As três colunas usam a variante de 48 × 42, inclusive a condição atual.
    constexpr bool usarIconeDePrevisao = true;
    switch (tipo) {
        case TipoIconeClima::SOL:
            return weatherIcon(WeatherKind::SUN, usarIconeDePrevisao);
        case TipoIconeClima::NOITE_LIMPA:
            return weatherIcon(WeatherKind::NIGHT_CLEAR, usarIconeDePrevisao);
        case TipoIconeClima::PARCIAL:
            return weatherIcon(WeatherKind::PARTLY, usarIconeDePrevisao);
        case TipoIconeClima::NOITE_NUBLADA:
            return weatherIcon(WeatherKind::NIGHT_CLOUD, usarIconeDePrevisao);
        case TipoIconeClima::NUBLADO:
            return weatherIcon(WeatherKind::CLOUD, usarIconeDePrevisao);
        case TipoIconeClima::NEVOA:
            return weatherIcon(WeatherKind::FOG, usarIconeDePrevisao);
        case TipoIconeClima::GAROA:
            return weatherIcon(WeatherKind::DRIZZLE, usarIconeDePrevisao);
        case TipoIconeClima::CHUVA:
            return weatherIcon(WeatherKind::RAIN, usarIconeDePrevisao);
        case TipoIconeClima::CHUVA_FORTE:
            return weatherIcon(WeatherKind::HEAVY_RAIN, usarIconeDePrevisao);
        case TipoIconeClima::CHUVA_E_NEVE:
        case TipoIconeClima::CONGELANTE:
            return weatherIcon(WeatherKind::FREEZING, usarIconeDePrevisao);
        case TipoIconeClima::NEVE:
            return weatherIcon(WeatherKind::SNOW, usarIconeDePrevisao);
        case TipoIconeClima::TEMPESTADE:
            return weatherIcon(WeatherKind::STORM, usarIconeDePrevisao);
        case TipoIconeClima::GRANIZO:
            return weatherIcon(WeatherKind::HAIL, usarIconeDePrevisao);
        case TipoIconeClima::DESCONHECIDO:
            return weatherIcon(WeatherKind::UNKNOWN, usarIconeDePrevisao);
    }
    return weatherIcon(WeatherKind::UNKNOWN, usarIconeDePrevisao);
}

uint16_t obterCor(WeatherInk tinta, uint16_t ambar, uint16_t texto, uint16_t destaque) {
    switch (tinta) {
        case WeatherInk::AMBER: return ambar;
        case WeatherInk::TEXT: return texto;
        case WeatherInk::ACCENT: return destaque;
    }
    return texto;
}

struct ComponentesCor {
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

ComponentesCor separarCor(uint16_t cor) {
    return {
        static_cast<uint8_t>(((cor >> 11) & 0x1F) << 3),
        static_cast<uint8_t>(((cor >> 5) & 0x3F) << 2),
        static_cast<uint8_t>((cor & 0x1F) << 3)
    };
}

uint16_t comporPixel(
    const ComponentesCor& fundo,
    const ComponentesCor& c0,
    const ComponentesCor& c1,
    const ComponentesCor& c2,
    uint8_t a0,
    uint8_t a1,
    uint8_t a2
) {
    const uint32_t total = static_cast<uint32_t>(a0) + a1 + a2;
    const uint32_t transparencia = 255U - total;
    const uint8_t r = static_cast<uint8_t>(
        (fundo.r * transparencia + c0.r * a0 + c1.r * a1 + c2.r * a2 + 127U) /
        255U
    );
    const uint8_t g = static_cast<uint8_t>(
        (fundo.g * transparencia + c0.g * a0 + c1.g * a1 + c2.g * a2 + 127U) /
        255U
    );
    const uint8_t b = static_cast<uint8_t>(
        (fundo.b * transparencia + c0.b * a0 + c1.b * a1 + c2.b * a2 + 127U) /
        255U
    );
    return static_cast<uint16_t>((r >> 3) << 11) |
        static_cast<uint16_t>((g >> 2) << 5) |
        static_cast<uint16_t>(b >> 3);
}

} // namespace

ClassificacaoIconeClima classificarIconeClima(
    int codigoWmo,
    int8_t dia
) {
    const WeatherKind tipo = weatherKindFromWmo(codigoWmo, dia);
    return {
        converterTipo(tipo),
        static_cast<int8_t>(weatherWmoPriority(codigoWmo))
    };
}

bool codigoClimaInstantaneo(int codigoWmo) {
    switch (codigoWmo) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 45:
        case 48:
            return true;
        default:
            return false;
    }
}

const char* descricaoIconeClima(TipoIconeClima tipo) {
    switch (tipo) {
        case TipoIconeClima::SOL: return "Ensolarado";
        case TipoIconeClima::NOITE_LIMPA: return "Céu limpo";
        case TipoIconeClima::PARCIAL: return "Parc. nublado";
        case TipoIconeClima::NOITE_NUBLADA: return "Parc. nublado";
        case TipoIconeClima::NUBLADO: return "Nublado";
        case TipoIconeClima::NEVOA: return "Nevoeiro";
        case TipoIconeClima::GAROA: return "Garoa";
        case TipoIconeClima::CHUVA: return "Chuva";
        case TipoIconeClima::CHUVA_FORTE: return "Chuva forte";
        case TipoIconeClima::CONGELANTE: return "Chuva congelante";
        case TipoIconeClima::CHUVA_E_NEVE: return "Chuva e neve";
        case TipoIconeClima::NEVE: return "Neve";
        case TipoIconeClima::TEMPESTADE: return "Tempestade";
        case TipoIconeClima::GRANIZO: return "Granizo";
        case TipoIconeClima::DESCONHECIDO: return nullptr;
    }
    return nullptr;
}

const char* identificadorIconeClima(TipoIconeClima tipo) {
    switch (tipo) {
        case TipoIconeClima::SOL: return "FORECAST_SUN";
        case TipoIconeClima::NOITE_LIMPA: return "FORECAST_NIGHT_CLEAR";
        case TipoIconeClima::PARCIAL: return "FORECAST_PARTLY";
        case TipoIconeClima::NOITE_NUBLADA: return "FORECAST_NIGHT_CLOUD";
        case TipoIconeClima::NUBLADO: return "FORECAST_CLOUD";
        case TipoIconeClima::NEVOA: return "FORECAST_FOG";
        case TipoIconeClima::GAROA: return "FORECAST_DRIZZLE";
        case TipoIconeClima::CHUVA: return "FORECAST_RAIN";
        case TipoIconeClima::CHUVA_FORTE: return "FORECAST_HEAVY_RAIN";
        case TipoIconeClima::CHUVA_E_NEVE:
        case TipoIconeClima::CONGELANTE: return "FORECAST_FREEZING";
        case TipoIconeClima::NEVE: return "FORECAST_SNOW";
        case TipoIconeClima::TEMPESTADE: return "FORECAST_STORM";
        case TipoIconeClima::GRANIZO: return "FORECAST_HAIL";
        case TipoIconeClima::DESCONHECIDO: return "FORECAST_UNKNOWN";
    }
    return "FORECAST_UNKNOWN";
}

void desenharIconeClima(
    Arduino_GFX& tela,
    TipoIconeClima tipo,
    int x,
    int y,
    uint16_t corAmbar,
    uint16_t corTexto,
    uint16_t corDestaque,
    uint16_t corFundo
) {
    const WeatherIcon& icone = obterIcone(tipo);
    const ComponentesCor fundo = separarCor(corFundo);
    const ComponentesCor c0 = separarCor(
        obterCor(icone.inkA, corAmbar, corTexto, corDestaque)
    );
    const ComponentesCor c1 = separarCor(
        obterCor(icone.inkB, corAmbar, corTexto, corDestaque)
    );
    const ComponentesCor c2 = separarCor(
        obterCor(icone.inkC, corAmbar, corTexto, corDestaque)
    );

    for (uint8_t linha = 0; linha < icone.height; ++linha) {
        for (uint8_t coluna = 0; coluna < icone.width; ++coluna) {
            const uint32_t base =
                (static_cast<uint32_t>(linha) * icone.width + coluna) *
                icone.layers;
            const uint8_t a0 = pgm_read_byte(icone.data + base);
            const uint8_t a1 = icone.layers > 1
                ? pgm_read_byte(icone.data + base + 1)
                : 0;
            const uint8_t a2 = icone.layers > 2
                ? pgm_read_byte(icone.data + base + 2)
                : 0;
            linhaIcone[coluna] = comporPixel(
                fundo,
                c0,
                c1,
                c2,
                a0,
                a1,
                a2
            );
        }
        tela.draw16bitRGBBitmap(
            x,
            y + linha,
            linhaIcone,
            icone.width,
            1
        );
    }
}
