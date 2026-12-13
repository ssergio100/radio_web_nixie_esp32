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

constexpr uint16_t corRgb565(uint32_t rgb) {
    return corRgb565(
        static_cast<uint8_t>(rgb >> 16),
        static_cast<uint8_t>(rgb >> 8),
        static_cast<uint8_t>(rgb)
    );
}

enum CorAparenciaRelogio : size_t {
    FUNDO_RELOGIO,
    HORAS_RELOGIO,
    DATA_TEMPERATURAS_RELOGIO,
    INFORMACOES_SECUNDARIAS_RELOGIO,
    DIVISORES_RELOGIO,
    ALARME_CHIME_RELOGIO,
    TINTA_CLIMA_TEXTO,
    TINTA_CLIMA_AMBAR,
    TINTA_CLIMA_DESTAQUE,
    SEGUNDOS_RELOGIO,
    MINUTOS_RELOGIO,
    QUANTIDADE_CORES_APARENCIA
};

struct CampoAparenciaRelogio {
    const char* nome;
    uint32_t rgbPadrao;
};

// A ordem dos campos é compartilhada pelo JSON, pelo armazenamento e pelo TFT.
constexpr CampoAparenciaRelogio CAMPOS_APARENCIA_RELOGIO[] = {
    {"COR_RELOGIO_FUNDO", 0x14110D},
    {"COR_RELOGIO_HORAS", 0xFF5800},
    {"COR_RELOGIO_DATA_TEMPERATURAS", 0xB89251},
    {"COR_RELOGIO_INFORMACOES_SECUNDARIAS", 0xB89458},
    {"COR_RELOGIO_DIVISORES", 0x514027},
    {"COR_RELOGIO_ALARME_CHIME", 0xFFA000},
    {"WEATHER_INK_TEXT", 0xD9CFB7},
    {"WEATHER_INK_AMBER", 0xE8B104},
    {"WEATHER_INK_ACCENT", 0xF37736},
    {"COR_RELOGIO_SEGUNDOS", 0xB89458},
    {"COR_RELOGIO_MINUTOS", 0xFF5800}
};
static_assert(
    sizeof(CAMPOS_APARENCIA_RELOGIO) / sizeof(CAMPOS_APARENCIA_RELOGIO[0]) ==
        QUANTIDADE_CORES_APARENCIA,
    "A paleta deve definir todas as cores do Relogio."
);

constexpr uint16_t PESO_FONTE_RELOGIO_PADRAO = 500;

constexpr bool pesoFonteRelogioValido(int peso) {
    return peso == 400 || peso == 500 || peso == 600 || peso == 700;
}

struct PesosFontesRelogio {
    uint16_t textosPequenos = PESO_FONTE_RELOGIO_PADRAO;
    uint16_t horasMinutos = PESO_FONTE_RELOGIO_PADRAO;
};

enum class FamiliaHorarioRelogio : uint32_t {
    NOTO_SANS,
    ORBITRON
};

constexpr uint32_t TAMANHOS_HORARIO_NOTO_SANS[] = {44, 50, 56};
constexpr uint32_t TAMANHOS_HORARIO_ORBITRON[] = {32, 36, 38, 40, 53};

constexpr uint32_t tamanhoHorarioPadrao(FamiliaHorarioRelogio familia) {
    return familia == FamiliaHorarioRelogio::ORBITRON ? 40 : 56;
}

bool tamanhoHorarioValido(FamiliaHorarioRelogio familia, uint32_t tamanho);

struct AparenciaRelogio {
    uint32_t cores[QUANTIDADE_CORES_APARENCIA];
    PesosFontesRelogio fontes;
    FamiliaHorarioRelogio familiaHorario = FamiliaHorarioRelogio::NOTO_SANS;
    uint32_t tamanhoHorario = 56;
};

AparenciaRelogio carregarAparenciaRelogio();
bool salvarAparenciaRelogio(const AparenciaRelogio& aparencia);

struct CoordenadasPrevisaoClima {
    double latitude = PREVISAO_CLIMA_LATITUDE;
    double longitude = PREVISAO_CLIMA_LONGITUDE;
};

bool coordenadasPrevisaoClimaValidas(const CoordenadasPrevisaoClima& coordenadas);
CoordenadasPrevisaoClima carregarCoordenadasPrevisaoClima();
bool salvarCoordenadasPrevisaoClima(const CoordenadasPrevisaoClima& coordenadas);

constexpr size_t TAMANHO_MAXIMO_CHAVE_API_GOOGLE = 128;
bool chaveApiGoogleValida(const char* chave, size_t tamanho);
String carregarChaveApiGoogle();
bool salvarChaveApiGoogle(const char* chave, size_t tamanho);

struct PreferenciasProvedorClima {
    bool preferirGoogle = true;
    bool mostrarProvedor = true;
    bool climaAgora = false;
};

PreferenciasProvedorClima carregarPreferenciasProvedorClima();
bool salvarPreferenciasProvedorClima(const PreferenciasProvedorClima& preferencias);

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
