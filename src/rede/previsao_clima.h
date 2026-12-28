#ifndef PREVISAO_CLIMA_H
#define PREVISAO_CLIMA_H

#include <stdint.h>
#include <memory>
#include <time.h>

#include "src/render/google_weather_v4.h"

constexpr size_t QUANTIDADE_COLUNAS_PREVISAO_CLIMA = 3;

struct CoordenadasPrevisaoClima;
struct PreferenciasProvedorClima;

enum class FontePrevisaoClima : uint8_t {
    NENHUMA,
    OPEN_METEO,
    GOOGLE
};

struct ColunaPrevisaoClima {
    char rotulo[16] = {};
    bool rotuloDisponivel = false;
    bool temperaturaMinimaDisponivel = false;
    bool temperaturaMaximaDisponivel = false;
    bool condicaoDisponivel = false;
    bool obsoleta = false;
    int16_t temperaturaMinimaC = 0;
    int16_t temperaturaMaximaC = 0;
    int8_t umidadePercentual = -1;
    int8_t precipitacaoPercentual = -1;
    int16_t ventoKmh = -1;
    FontePrevisaoClima fonte = FontePrevisaoClima::NENHUMA;
    IconeGoogleV4 iconeV4 = IconeGoogleV4::DESCONHECIDO;
    const char* descricao = nullptr;
    int16_t codigoWmo = -1;
    const char* tipoGoogle = nullptr;
    int8_t diaAmostra = -1;
    int8_t diaIcone = -1;
    bool diaIconePadrao = false;
    time_t instanteAmostra = 0;
    int32_t deslocamentoAmostra = 0;
};

struct JsonOriginalClima {
    std::shared_ptr<const uint8_t> dados;
    size_t tamanho = 0;
};

bool solicitarAtualizacaoClima();
JsonOriginalClima obterJsonOriginalClima(uint32_t ciclo, unsigned indice);

struct OrigemPrevisaoClima {
    FontePrevisaoClima fonte = FontePrevisaoClima::NENHUMA;
    time_t instanteConsulta = 0;
    int32_t deslocamentoLocal = 0;
    bool climaAgora = false;
    uint32_t ciclo = 0;
    uint8_t respostas = 0;
    bool atualizando = false;
    bool falhou = false;
};

// Inicia uma única tarefa de aquisição. Ela nunca liga o Wi-Fi e só consulta
// quando o relógio local e a conexão já estão válidos.
void iniciarPrevisaoClima();
void configurarCoordenadasPrevisaoClima(const CoordenadasPrevisaoClima& coordenadas);
void configurarChaveApiGooglePrevisao(const char* chave);
void configurarPreferenciasProvedorClima(const PreferenciasProvedorClima& preferencias);

bool obterPrevisaoClimaRelogio(
    const struct tm* agora,
    ColunaPrevisaoClima* colunas,
    OrigemPrevisaoClima* origem = nullptr
);

#endif
