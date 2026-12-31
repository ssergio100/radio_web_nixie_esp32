#include "src/rede/diagnostico.h"
#include "src/rede/previsao_clima.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <esp_heap_caps.h>
#include <array>
#include <NetworkClientSecure.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "src/nucleo/configuracao.h"
#include "src/nucleo/configuracoes_usuario.h"
#include "src/nucleo/relogio.h"
#include "src/rede/rede.h"

namespace {

constexpr uint8_t AMOSTRA_TEMPERATURA = 0x01;
constexpr uint8_t AMOSTRA_CONDICAO = 0x02;
constexpr uint32_t STACK_TAREFA_PREVISAO_BYTES = 12288;
constexpr int32_t SEGUNDOS_DIA = 86400;
constexpr int32_t DESLOCAMENTO_RELOGIO = FUSO_HORARIO_UTC_HORAS * 3600;
constexpr uint32_t VALIDADE_GOOGLE_MS = 60U * 60U * 1000U;

struct CondicaoClima {
    int8_t prioridade = -1;
    int16_t desempate = -1;
    bool usaInicioDaHora = false;
    const char* tipoGoogle = nullptr;
    const char* descricao = nullptr;
    IconeGoogleV4 v4Dia = IconeGoogleV4::DESCONHECIDO;
    IconeGoogleV4 v4Noite = IconeGoogleV4::DESCONHECIDO;
};

struct AmostraClima {
    time_t instante = 0;
    int32_t deslocamentoLocal = DESLOCAMENTO_RELOGIO;
    float temperatura = 0.0F;
    CondicaoClima condicao;
    int8_t dia = -1;
    int8_t diaSolar = -1;
    int8_t precipitacaoPercentual = -1;
    uint8_t flags = 0;
};

struct SnapshotClima {
    bool valido = false;
    bool consultaFalhou = false;
    bool fonteGoogle = false;
    uint32_t consultaGoogleMs = 0;
    time_t instanteConsulta = 0;
    int8_t umidadeAtualPercentual = -1;
    int16_t ventoAtualKmh = -1;
    AmostraClima atual;
    AmostraClima horarias[PREVISAO_CLIMA_MAXIMO_AMOSTRAS];
    size_t quantidadeHorarias = 0;
};

struct PeriodoDia {
    const char* nome;
    uint8_t inicioHora;
    uint8_t fimHora;
    uint8_t horaReferenciaDia;
};

constexpr PeriodoDia PERIODOS[] = {
    {"Manhã", 6, 12, 9},
    {"Tarde", 12, 18, 15},
    {"Noite", 18, 24, 21}
};

SemaphoreHandle_t mutexSnapshot = nullptr;
SnapshotClima snapshotPublicado;
CoordenadasPrevisaoClima coordenadasAtuais;
PreferenciasProvedorClima preferenciasProvedorAtuais;
char chaveApiGoogleAtual[TAMANHO_MAXIMO_CHAVE_API_GOOGLE + 1] = {};
uint32_t revisaoConfiguracao = 0;
bool servicoIniciado = false;
bool atualizandoClima = true;
uint32_t cicloPublicado = 0;
// O índice 0 contém Open-Meteo ou condições atuais Google. 1 e 2 são horas e dias Google.
using RespostasClima = std::array<JsonOriginalClima, 3>;
RespostasClima respostasPublicadas;

void invalidarClima() {
    ++revisaoConfiguracao;
    atualizandoClima = true;
    snapshotPublicado = {};
    respostasPublicadas = {};
}

class CorpoHttpLimitado : public Stream {
public:
    explicit CorpoHttpLimitado(size_t limite)
        : limiteBytes(limite),
          dados(static_cast<uint8_t*>(malloc(limite))) {
    }

    ~CorpoHttpLimitado() override {
        free(dados);
    }

    size_t write(uint8_t valor) override {
        return write(&valor, 1);
    }

    size_t write(const uint8_t* origem, size_t quantidade) override {
        if (origem == nullptr || dados == nullptr) {
            excedeuLimite = true;
            return 0;
        }
        if (quantidade > limiteBytes - tamanho) {
            excedeuLimite = true;
            return 0;
        }
        memcpy(dados + tamanho, origem, quantidade);
        tamanho += quantidade;
        return quantidade;
    }

    int available() override {
        return 0;
    }

    int read() override {
        return -1;
    }

    int peek() override {
        return -1;
    }

    void flush() override {
    }

    const uint8_t* obterDados() const {
        return dados;
    }

    size_t obterTamanho() const {
        return tamanho;
    }

    JsonOriginalClima copiarOriginal() const {
        auto* copia = static_cast<uint8_t*>(heap_caps_malloc(tamanho, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (!copia) return {};
        memcpy(copia, dados, tamanho);
        return {std::shared_ptr<const uint8_t>(copia, free), tamanho};
    }

    bool ultrapassouLimite() const {
        return excedeuLimite || dados == nullptr;
    }

private:
    size_t limiteBytes;
    uint8_t* dados;
    size_t tamanho = 0;
    bool excedeuLimite = false;
};

int64_t diasCivis(int ano, int mes, int dia) {
    const int64_t anoAjustado = ano - (mes <= 2 ? 1 : 0);
    const int64_t era = anoAjustado >= 0
        ? anoAjustado / 400
        : (anoAjustado - 399) / 400;
    const unsigned anoNaEra = static_cast<unsigned>(
        anoAjustado - era * 400
    );
    const unsigned diaDoAno = static_cast<unsigned>(
        (153 * (mes + (mes > 2 ? -3 : 9)) + 2) / 5 + dia - 1
    );
    const unsigned diaNaEra =
        anoNaEra * 365 + anoNaEra / 4 - anoNaEra / 100 + diaDoAno;
    return era * 146097 + static_cast<int64_t>(diaNaEra) - 719468;
}

bool dataCivilValida(int ano, int mes, int dia) {
    static constexpr uint8_t DIAS_POR_MES[] = {
        31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
    };
    if (mes < 1 || mes > 12 || dia < 1) {
        return false;
    }
    const bool bissexto =
        (ano % 4 == 0 && ano % 100 != 0) || ano % 400 == 0;
    const uint8_t limite = mes == 2 && bissexto
        ? 29
        : DIAS_POR_MES[mes - 1];
    return dia <= limite;
}

time_t instanteLocal(
    int64_t dias,
    int hora,
    int minuto,
    int segundo,
    int32_t deslocamento = DESLOCAMENTO_RELOGIO
) {
    return static_cast<time_t>(
        dias * SEGUNDOS_DIA + hora * 3600 + minuto * 60 + segundo - deslocamento
    );
}

time_t instanteDaAmostra(const struct tm& dataHora) {
    return instanteLocal(
        diasCivis(
            dataHora.tm_year + 1900,
            dataHora.tm_mon + 1,
            dataHora.tm_mday
        ),
        dataHora.tm_hour,
        dataHora.tm_min,
        dataHora.tm_sec
    );
}

bool converterIsoLocal(const char* texto, int32_t deslocamento, time_t& instante) {
    if (
        texto == nullptr ||
        strlen(texto) != 16 ||
        texto[4] != '-' ||
        texto[7] != '-' ||
        texto[10] != 'T' ||
        texto[13] != ':'
    ) {
        return false;
    }
    int ano = 0;
    int mes = 0;
    int dia = 0;
    int hora = 0;
    int minuto = 0;
    if (
        sscanf(
            texto,
            "%4d-%2d-%2dT%2d:%2d",
            &ano,
            &mes,
            &dia,
            &hora,
            &minuto
        ) != 5 ||
        ano < 2000 ||
        !dataCivilValida(ano, mes, dia) ||
        hora < 0 ||
        hora > 23 ||
        minuto < 0 ||
        minuto > 59
    ) {
        return false;
    }
    instante = instanteLocal(
        diasCivis(ano, mes, dia),
        hora,
        minuto,
        0,
        deslocamento
    );
    return true;
}

bool deslocamentoLocalValido(int32_t deslocamento) {
    return deslocamento >= -14 * 3600 && deslocamento <= 14 * 3600;
}

void aplicarDiaSolar(SnapshotClima& snapshot, int64_t dataCivil, time_t nascer, time_t por) {
    if (nascer == por) {
        return;
    }
    const auto aplicar = [=](AmostraClima& amostra) {
        const auto dataLocal = [&amostra](time_t instante) {
            return (static_cast<int64_t>(instante) + amostra.deslocamentoLocal) / SEGUNDOS_DIA;
        };
        if (amostra.dia >= 0 || dataLocal(amostra.instante) != dataCivil ||
            dataLocal(nascer) != dataCivil || dataLocal(por) != dataCivil) {
            return;
        }
        // Em latitudes elevadas, o intervalo iluminado pode abranger a meia-noite.
        const bool dia = nascer < por ? amostra.instante >= nascer && amostra.instante < por :
            amostra.instante >= nascer || amostra.instante < por;
        amostra.diaSolar = dia ? 1 : 0;
    };
    aplicar(snapshot.atual);
    for (size_t indice = 0; indice < snapshot.quantidadeHorarias; ++indice) {
        aplicar(snapshot.horarias[indice]);
    }
}

bool temperaturaValida(float temperatura) {
    return
        std::isfinite(temperatura) &&
        temperatura >= -100.0F &&
        temperatura <= 100.0F;
}

int8_t lerPercentualClima(JsonVariantConst valor) {
    if (!valor.is<float>()) {
        return -1;
    }
    const float percentual = valor.as<float>();
    return percentual >= 0.0F && percentual <= 100.0F
        ? static_cast<int8_t>(floorf(percentual + 0.5F))
        : -1;
}

int16_t lerVentoKmh(JsonVariantConst valor) {
    if (!valor.is<float>()) {
        return -1;
    }
    const float kmh = valor.as<float>();
    return kmh >= 0.0F && kmh <= 999.0F
        ? static_cast<int16_t>(floorf(kmh + 0.5F)) : -1;
}

void criarFiltroOpenMeteo(JsonDocument& filtro) {
    JsonObject raiz = filtro.to<JsonObject>();
    raiz["error"] = true;
    raiz["timezone"] = true;
    raiz["utc_offset_seconds"] = true;
    raiz["current_units"]["temperature_2m"] = true;
    raiz["current"]["time"] = true;
    raiz["current"]["temperature_2m"] = true;
    raiz["current"]["relative_humidity_2m"] = true;
    raiz["current_units"]["wind_speed_10m"] = true;
    raiz["current"]["wind_speed_10m"] = true;
    raiz["current"]["weather_code"] = true;
    raiz["current"]["is_day"] = true;
    raiz["hourly_units"]["temperature_2m"] = true;
    raiz["hourly"]["time"] = true;
    raiz["hourly"]["temperature_2m"] = true;
    raiz["hourly"]["weather_code"] = true;
    raiz["hourly"]["is_day"] = true;
    raiz["hourly"]["precipitation_probability"] = true;
    raiz["daily"]["sunrise"] = true;
    raiz["daily"]["sunset"] = true;
}

CondicaoClima condicaoOpenMeteo(int codigo) {
    using V = IconeGoogleV4;
    switch (codigo) {
#define WMO(numero, prioridade, instantaneo, v4Dia, v4Noite, texto) \
        case numero: return {prioridade, numero, instantaneo, nullptr, texto, \
            V::v4Dia, V::v4Noite};
#include "mapeamento_clima.inc"
#undef WMO
        default: {
            CondicaoClima condicao;
            condicao.desempate = static_cast<int16_t>(codigo);
            return condicao;
        }
    }
}

bool lerAmostraAtual(JsonVariantConst origem, int32_t deslocamento, AmostraClima& destino) {
    destino.deslocamentoLocal = deslocamento;
    if (!converterIsoLocal(origem["time"] | "", deslocamento, destino.instante)) {
        return false;
    }
    const JsonVariantConst temperatura = origem["temperature_2m"];
    if (!temperatura.isNull()) {
        if (
            !(temperatura.is<float>() || temperatura.is<int>()) ||
            !temperaturaValida(temperatura.as<float>())
        ) {
            return false;
        }
        destino.temperatura = temperatura.as<float>();
        destino.flags |= AMOSTRA_TEMPERATURA;
    }
    const JsonVariantConst codigo = origem["weather_code"];
    if (!codigo.isNull()) {
        if (!codigo.is<int16_t>()) {
            return false;
        }
        destino.condicao = condicaoOpenMeteo(codigo.as<int16_t>());
        destino.flags |= AMOSTRA_CONDICAO;
    }
    const JsonVariantConst dia = origem["is_day"];
    if (!dia.isNull()) {
        if (!dia.is<int>() || dia.as<int>() < 0 || dia.as<int>() > 1) {
            return false;
        }
        destino.dia = static_cast<int8_t>(dia.as<int>());
    }
    return true;
}

bool interpretarRespostaOpenMeteo(
    const uint8_t* corpo,
    size_t tamanho,
    time_t instanteConsulta,
    SnapshotClima& destino
) {
    JsonDocument filtro;
    criarFiltroOpenMeteo(filtro);
    JsonDocument documento;
    const DeserializationError erro = deserializeJson(
        documento,
        corpo,
        tamanho,
        DeserializationOption::Filter(filtro)
    );
    if (erro) {
        Serial.printf("Previsao: JSON invalido (%s).\n", erro.c_str());
        return false;
    }
    const JsonVariantConst fuso = documento["utc_offset_seconds"];
    const int32_t deslocamento = fuso.as<int32_t>();
    if (
        documento["error"].as<bool>() ||
        !fuso.is<int32_t>() || !deslocamentoLocalValido(deslocamento) ||
        strcmp(
            documento["current_units"]["temperature_2m"] | "",
            "°C"
        ) != 0 ||
        strcmp(
            documento["hourly_units"]["temperature_2m"] | "",
            "°C"
        ) != 0
    ) {
        Serial.println("Previsao: metadados meteorologicos incoerentes.");
        return false;
    }

    destino = SnapshotClima{};
    destino.instanteConsulta = instanteConsulta;
    destino.umidadeAtualPercentual =
        lerPercentualClima(documento["current"]["relative_humidity_2m"]);
    if (strcmp(documento["current_units"]["wind_speed_10m"] | "", "km/h") == 0) {
        destino.ventoAtualKmh = lerVentoKmh(documento["current"]["wind_speed_10m"]);
    }
    if (!lerAmostraAtual(documento["current"], deslocamento, destino.atual)) {
        Serial.println("Previsao: condicao atual invalida.");
        return false;
    }

    JsonArrayConst tempos = documento["hourly"]["time"].as<JsonArrayConst>();
    JsonArrayConst temperaturas =
        documento["hourly"]["temperature_2m"].as<JsonArrayConst>();
    JsonArrayConst codigos =
        documento["hourly"]["weather_code"].as<JsonArrayConst>();
    JsonArrayConst dias = documento["hourly"]["is_day"].as<JsonArrayConst>();
    const JsonArrayConst probabilidades =
        documento["hourly"]["precipitation_probability"].as<JsonArrayConst>();
    const size_t quantidade = tempos.size();
    if (
        quantidade == 0 ||
        quantidade > PREVISAO_CLIMA_MAXIMO_AMOSTRAS ||
        temperaturas.size() != quantidade ||
        codigos.size() != quantidade ||
        (!dias.isNull() && dias.size() != quantidade)
    ) {
        Serial.println("Previsao: arrays horarios desalinhados.");
        return false;
    }

    const bool possuiProbabilidades = probabilidades.size() == quantidade;
    time_t instanteAnterior = 0;
    for (size_t indice = 0; indice < quantidade; ++indice) {
        AmostraClima& amostra = destino.horarias[indice];
        amostra.deslocamentoLocal = deslocamento;
        if (!converterIsoLocal(tempos[indice] | "", deslocamento, amostra.instante)) {
            return false;
        }
        if (indice > 0 && amostra.instante <= instanteAnterior) {
            Serial.println("Previsao: timestamps fora de ordem.");
            return false;
        }
        instanteAnterior = amostra.instante;
        if (possuiProbabilidades) {
            amostra.precipitacaoPercentual = lerPercentualClima(probabilidades[indice]);
        }

        const JsonVariantConst temperatura = temperaturas[indice];
        if (!temperatura.isNull()) {
            if (
                !(temperatura.is<float>() || temperatura.is<int>()) ||
                !temperaturaValida(temperatura.as<float>())
            ) {
                return false;
            }
            amostra.temperatura = temperatura.as<float>();
            amostra.flags |= AMOSTRA_TEMPERATURA;
        }

        const JsonVariantConst codigo = codigos[indice];
        if (!codigo.isNull()) {
            if (!codigo.is<int16_t>()) {
                return false;
            }
            amostra.condicao = condicaoOpenMeteo(codigo.as<int16_t>());
            amostra.flags |= AMOSTRA_CONDICAO;
        }

        const JsonVariantConst dia = dias[indice];
        if (!dia.isNull()) {
            if (!dia.is<int>() || dia.as<int>() < 0 || dia.as<int>() > 1) {
                return false;
            }
            amostra.dia = static_cast<int8_t>(dia.as<int>());
        }
    }
    destino.quantidadeHorarias = quantidade;
    const auto nascentes = documento["daily"]["sunrise"].as<JsonArrayConst>();
    const auto poentes = documento["daily"]["sunset"].as<JsonArrayConst>();
    for (size_t indice = 0; indice < nascentes.size(); ++indice) {
        time_t nascer = 0;
        time_t por = 0;
        if (converterIsoLocal(nascentes[indice].as<const char*>(), deslocamento, nascer) &&
            converterIsoLocal(poentes[indice].as<const char*>(), deslocamento, por)) {
            aplicarDiaSolar(destino, (static_cast<int64_t>(nascer) + deslocamento) / SEGUNDOS_DIA, nascer, por);
        }
    }
    destino.valido = true;
    return true;
}

bool baixarPrevisaoHttp(
    const char* url,
    CorpoHttpLimitado& corpo,
    const char* chaveGoogle = nullptr,
    const char* camposGoogle = nullptr
) {
    NetworkClientSecure cliente;
    cliente.useBuiltinCACertBundle();
    constexpr uint32_t ETAPA_TIMEOUT_MS = PREVISAO_CLIMA_TIMEOUT_MS / 3;
    cliente.setTimeout(ETAPA_TIMEOUT_MS);
    // NetworkClientSecure recebe segundos, ao contrário dos timeouts do HTTPClient.
    cliente.setHandshakeTimeout((ETAPA_TIMEOUT_MS + 999U) / 1000U);

    HTTPClient http;
    http.setConnectTimeout(ETAPA_TIMEOUT_MS);
    http.setTimeout(ETAPA_TIMEOUT_MS);
    http.setReuse(false);
    http.setUserAgent("radio_web_nixie_esp32/1.0");
    if (!http.begin(cliente, url)) {
        Serial.println("Previsao: falha ao iniciar HTTPS.");
        return false;
    }

    if (chaveGoogle != nullptr) {
        http.addHeader("X-Goog-Api-Key", chaveGoogle);
        http.addHeader("X-Goog-FieldMask", camposGoogle);
    }
    const int status = http.GET();
    if (status != HTTP_CODE_OK) {
        Serial.printf("Previsao: HTTP %d.\n", status);
        http.end();
        return false;
    }
    const int tamanhoInformado = http.getSize();
    if (
        tamanhoInformado == 0 ||
        tamanhoInformado > static_cast<int>(PREVISAO_CLIMA_MAXIMO_CORPO_BYTES)
    ) {
        Serial.printf(
            "Previsao: tamanho HTTP rejeitado (%d bytes).\n",
            tamanhoInformado
        );
        http.end();
        return false;
    }

    const int lidos = http.writeToStream(&corpo);
    http.end();
    if (lidos <= 0 || corpo.ultrapassouLimite()) {
        Serial.printf(
            "Previsao: leitura HTTP falhou (%d bytes).\n",
            lidos
        );
        return false;
    }
    return true;
}

bool consultarOpenMeteo(
    time_t instanteConsulta,
    const CoordenadasPrevisaoClima& coordenadas,
    SnapshotClima& destino, RespostasClima& respostas
) {
    char url[512];
    snprintf(
        url,
        sizeof(url),
        "https://%s/v1/forecast?latitude=%.6f&longitude=%.6f"
        "&current=temperature_2m,relative_humidity_2m,weather_code,is_day,wind_speed_10m"
        "&hourly=temperature_2m,weather_code,is_day,precipitation_probability"
        "&daily=sunrise,sunset&forecast_days=2&timezone=auto"
        "&temperature_unit=celsius&wind_speed_unit=kmh",
        PREVISAO_CLIMA_HOST,
        coordenadas.latitude,
        coordenadas.longitude
    );

    CorpoHttpLimitado corpo(PREVISAO_CLIMA_MAXIMO_CORPO_BYTES);
    if (!baixarPrevisaoHttp(url, corpo)) {
        return false;
    }
    respostas[0] = corpo.copiarOriginal();
    return interpretarRespostaOpenMeteo(
        corpo.obterDados(),
        corpo.obterTamanho(),
        instanteConsulta,
        destino
    );
}

bool converterIsoUtcGoogle(const char* texto, time_t& instante) {
    const size_t tamanho = texto != nullptr ? strlen(texto) : 0;
    if (tamanho < 20 || tamanho == 21 || tamanho > 30 || texto[16] != ':' ||
        texto[tamanho - 1] != 'Z' || (tamanho != 20 && texto[19] != '.')) {
        return false;
    }
    if (texto[17] < '0' || texto[17] > '5' ||
        texto[18] < '0' || texto[18] > '9') {
        return false;
    }
    for (size_t indice = 20; indice + 1 < tamanho; ++indice) {
        if (texto[indice] < '0' || texto[indice] > '9') {
            return false;
        }
    }
    char minutoLocal[17] = {};
    memcpy(minutoLocal, texto, sizeof(minutoLocal) - 1);
    if (!converterIsoLocal(minutoLocal, 0, instante)) {
        return false;
    }
    instante += (texto[17] - '0') * 10 + (texto[18] - '0');
    return true;
}

CondicaoClima condicaoGoogle(const char* codigo) {
    using V = IconeGoogleV4;
    struct Mapeamento {
        const char* codigo;
        int8_t prioridade;
        V v4Dia;
        V v4Noite;
        const char* descricao;
    };
    static constexpr Mapeamento TIPOS[] = {
#define GOOGLE(tipo, prioridade, dia, noite, texto) \
        {tipo, prioridade, V::dia, V::noite, texto},
#include "mapeamento_clima.inc"
#undef GOOGLE
    };
    for (const auto& tipo : TIPOS) {
        if (strcmp(codigo, tipo.codigo) == 0) {
            return {tipo.prioridade, -1, true, tipo.codigo,
                tipo.descricao, tipo.v4Dia, tipo.v4Noite};
        }
    }
    return {};
}

bool lerAmostraGoogle(JsonObjectConst origem, const char* instante, AmostraClima& destino) {
    const JsonVariantConst temperatura = origem["temperature"]["degrees"];
    const JsonVariantConst dia = origem["isDaytime"];
    const char* codigo = origem["weatherCondition"]["type"].as<const char*>();
    if (!converterIsoUtcGoogle(instante, destino.instante) ||
        strcmp(origem["temperature"]["unit"] | "", "CELSIUS") != 0 ||
        !temperatura.is<float>() || !temperaturaValida(temperatura.as<float>()) ||
        (!dia.isNull() && !dia.is<bool>()) || codigo == nullptr || codigo[0] == '\0') {
        return false;
    }
    destino.temperatura = temperatura.as<float>();
    destino.dia = dia.is<bool>() ? (dia.as<bool>() ? 1 : 0) : -1;
    destino.condicao = condicaoGoogle(codigo);
    destino.flags = AMOSTRA_TEMPERATURA | AMOSTRA_CONDICAO;
    return true;
}

bool lerDeslocamentoGoogle(const char* texto, int32_t& deslocamento) {
    if (texto == nullptr || texto[0] == '\0') {
        return false;
    }
    char* fim = nullptr;
    const long segundos = strtol(texto, &fim, 10);
    if (fim == texto || strcmp(fim, "s") != 0 || !deslocamentoLocalValido(segundos)) {
        return false;
    }
    deslocamento = static_cast<int32_t>(segundos);
    return true;
}

bool consultarJsonGoogle(
    const char* recurso,
    const char* parametros,
    const char* campos,
    const CoordenadasPrevisaoClima& coordenadas,
    const char* chave,
    JsonDocument& documento, JsonOriginalClima& original
) {
    char url[256];
    snprintf(url, sizeof(url),
        "https://weather.googleapis.com/v1/%s?location.latitude=%.6f"
        "&location.longitude=%.6f&unitsSystem=METRIC%s",
        recurso, coordenadas.latitude, coordenadas.longitude, parametros
    );
    CorpoHttpLimitado corpo(PREVISAO_CLIMA_MAXIMO_CORPO_BYTES);
    if (!baixarPrevisaoHttp(url, corpo, chave, campos)) return false;
    original = corpo.copiarOriginal();
    return !deserializeJson(documento, corpo.obterDados(), corpo.obterTamanho()) &&
        documento.is<JsonObject>();
}

void completarDiaSolarGoogle(
    const CoordenadasPrevisaoClima& coordenadas, const char* chave, SnapshotClima& destino, RespostasClima& respostas
) {
    const auto faltaDia = [](const AmostraClima& amostra) {
        return amostra.dia < 0 && (amostra.flags & AMOSTRA_CONDICAO) != 0;
    };
    bool precisaEventosSolares = faltaDia(destino.atual);
    for (size_t indice = 0; !precisaEventosSolares && indice < destino.quantidadeHorarias; ++indice) {
        precisaEventosSolares = faltaDia(destino.horarias[indice]);
    }
    if (!precisaEventosSolares) {
        return;
    }
    JsonDocument documento;
    if (!consultarJsonGoogle("forecast/days:lookup", "&days=2&pageSize=2",
            "forecastDays.displayDate,forecastDays.sunEvents", coordenadas, chave, documento, respostas[2])) {
        respostas[2] = {};
        return;
    }
    for (JsonObjectConst dia : documento["forecastDays"].as<JsonArrayConst>()) {
        const auto data = dia["displayDate"];
        const int ano = data["year"] | 0;
        const int mes = data["month"] | 0;
        const int diaDoMes = data["day"] | 0;
        const auto sol = dia["sunEvents"];
        time_t nascer = 0;
        time_t por = 0;
        if (ano >= 2000 && dataCivilValida(ano, mes, diaDoMes) &&
            converterIsoUtcGoogle(sol["sunriseTime"].as<const char*>(), nascer) &&
            converterIsoUtcGoogle(sol["sunsetTime"].as<const char*>(), por)) {
            aplicarDiaSolar(destino, diasCivis(ano, mes, diaDoMes), nascer, por);
        }
    }
}

bool consultarGoogleWeather(
    time_t instanteConsulta,
    const CoordenadasPrevisaoClima& coordenadas,
    const char* chave,
    SnapshotClima& destino, RespostasClima& respostas
) {
    constexpr size_t HORAS_GOOGLE = 24;
    const uint32_t consultaGoogleMs = millis();
    JsonDocument documento;
    destino = SnapshotClima{};
    if (!consultarJsonGoogle(
            "currentConditions:lookup", "",
            "currentTime,temperature,relativeHumidity,isDaytime,weatherCondition.type,wind.speed",
            coordenadas, chave, documento, respostas[0]
        ) ||
        !lerAmostraGoogle(documento.as<JsonObjectConst>(),
            documento["currentTime"].as<const char*>(), destino.atual)) {
        return false;
    }
    if (instanteConsulta - destino.atual.instante >
            PREVISAO_CLIMA_ATRASO_ATUAL_MAXIMO_SEGUNDOS ||
        destino.atual.instante - instanteConsulta >
            PREVISAO_CLIMA_ADIANTAMENTO_ATUAL_MAXIMO_SEGUNDOS) {
        return false;
    }

    destino.umidadeAtualPercentual = lerPercentualClima(documento["relativeHumidity"]);
    const JsonVariantConst vento = documento["wind"]["speed"];
    if (strcmp(vento["unit"] | "KILOMETERS_PER_HOUR", "KILOMETERS_PER_HOUR") == 0) {
        destino.ventoAtualKmh = lerVentoKmh(vento["value"]);
    }
    if (!consultarJsonGoogle(
            "forecast/hours:lookup", "&hours=24&pageSize=24",
            "forecastHours.interval.startTime,forecastHours.temperature,"
            "forecastHours.isDaytime,forecastHours.weatherCondition.type,"
            "forecastHours.displayDateTime.utcOffset,forecastHours.precipitation.probability.percent",
            coordenadas, chave, documento, respostas[1]
        )) {
        return false;
    }
    const JsonArrayConst horas = documento["forecastHours"].as<JsonArrayConst>();
    if (horas.size() != HORAS_GOOGLE || horas.size() > PREVISAO_CLIMA_MAXIMO_AMOSTRAS) {
        return false;
    }
    for (JsonVariantConst item : horas) {
        const JsonObjectConst hora = item.as<JsonObjectConst>();
        const size_t indice = destino.quantidadeHorarias;
        AmostraClima& amostra = destino.horarias[indice];
        if (!lerAmostraGoogle(hora, hora["interval"]["startTime"].as<const char*>(), amostra) ||
            !lerDeslocamentoGoogle(
                hora["displayDateTime"]["utcOffset"].as<const char*>(), amostra.deslocamentoLocal
            ) ||
            (indice == 0 && llabs(amostra.instante - instanteConsulta) >= 3600) ||
            (indice > 0 && amostra.instante - destino.horarias[indice - 1].instante != 3600)) {
            return false;
        }
        amostra.precipitacaoPercentual =
            lerPercentualClima(hora["precipitation"]["probability"]["percent"]);
        ++destino.quantidadeHorarias;
    }
    // currentConditions traz UTC. Usa o deslocamento da hora disponível
    // mais recente até a amostra atual ou o da primeira hora da previsão.
    destino.atual.deslocamentoLocal = destino.horarias[0].deslocamentoLocal;
    for (size_t indice = 1; indice < destino.quantidadeHorarias; ++indice) {
        const AmostraClima& hora = destino.horarias[indice];
        if (hora.instante > destino.atual.instante) {
            break;
        }
        destino.atual.deslocamentoLocal = hora.deslocamentoLocal;
    }
    // Libera a previsão horária antes de consultar a previsão solar opcional.
    documento.clear();
    completarDiaSolarGoogle(coordenadas, chave, destino, respostas);
    destino.instanteConsulta = instanteConsulta;
    destino.consultaGoogleMs = consultaGoogleMs;
    destino.fonteGoogle = true;
    destino.valido = true;
    return true;
}

bool consultarPrevisao(
    time_t instanteConsulta,
    const CoordenadasPrevisaoClima& coordenadas,
    const char* chaveGoogle,
    SnapshotClima& destino, RespostasClima& respostas
) {
    if (chaveGoogle[0] != '\0') {
        if (consultarGoogleWeather(instanteConsulta, coordenadas, chaveGoogle, destino, respostas)) {
            return true;
        }
        Serial.println("Previsao: Google indisponivel; consultando Open-Meteo.");
    }
    respostas = {};
    return consultarOpenMeteo(instanteConsulta, coordenadas, destino, respostas);
}

void descartarPrevisaoGoogleExpirada() {
    if (snapshotPublicado.fonteGoogle &&
        millis() - snapshotPublicado.consultaGoogleMs >= VALIDADE_GOOGLE_MS) {
        snapshotPublicado = {};
        respostasPublicadas = {};
    }
}

bool copiarSnapshot(SnapshotClima* destino, PreferenciasProvedorClima& preferencias, OrigemPrevisaoClima* origem) {
    if (mutexSnapshot == nullptr) {
        return false;
    }
    if (
        xSemaphoreTake(mutexSnapshot, pdMS_TO_TICKS(100)) != pdTRUE
    ) {
        return false;
    }
    descartarPrevisaoGoogleExpirada();
    preferencias = preferenciasProvedorAtuais;
    if (origem) {
        origem->atualizando = atualizandoClima;
        origem->falhou = snapshotPublicado.consultaFalhou;
        origem->ciclo = cicloPublicado;
        for (size_t i = 0; i < respostasPublicadas.size(); ++i)
            if (respostasPublicadas[i].dados) origem->respostas |= 1U << i;
    }
    if (destino != nullptr && snapshotPublicado.valido) {
        *destino = snapshotPublicado;
    }
    xSemaphoreGive(mutexSnapshot);
    return destino != nullptr && destino->valido;
}

void publicarResultadoConsulta(
    const SnapshotClima& origem,
    bool sucesso,
    uint32_t revisaoConsulta, RespostasClima& respostas
) {
    if (xSemaphoreTake(mutexSnapshot, portMAX_DELAY) != pdTRUE) {
        return;
    }
    // Uma consulta em andamento pode terminar depois de mudar as configurações.
    if (revisaoConsulta == revisaoConfiguracao) {
        atualizandoClima = false;
        if (sucesso) {
            ++cicloPublicado;
            respostasPublicadas.swap(respostas);
            snapshotPublicado = origem;
        } else {
            snapshotPublicado.consultaFalhou = true;
        }
    }
    xSemaphoreGive(mutexSnapshot);
}

int calcularPeriodoInicial(int hora) {
    if (hora < 12) {
        return 0;
    }
    return hora < 18 ? 1 : 2;
}

void preencherRotulo(
    ColunaPrevisaoClima& coluna,
    const PeriodoDia& periodo,
    int offsetDias
) {
    snprintf(
        coluna.rotulo,
        sizeof(coluna.rotulo),
        "%s%s",
        periodo.nome,
        offsetDias == 0 ? "" : " +1"
    );
    coluna.rotuloDisponivel = true;
}

int16_t arredondarTemperatura(float valor) {
    return static_cast<int16_t>(floorf(valor + 0.5F));
}

void preencherCondicaoColuna(const AmostraClima& amostra, ColunaPrevisaoClima& coluna) {
    const int8_t dia = amostra.dia >= 0 ? amostra.dia : amostra.diaSolar;
    const bool noite = dia == 0;
    coluna.iconeV4 = noite ? amostra.condicao.v4Noite : amostra.condicao.v4Dia;
    coluna.condicaoDisponivel = coluna.iconeV4 != IconeGoogleV4::DESCONHECIDO;
    coluna.descricao = amostra.condicao.descricao;
    coluna.codigoWmo = amostra.condicao.desempate;
    coluna.tipoGoogle = amostra.condicao.tipoGoogle;
    coluna.diaAmostra = amostra.dia;
    coluna.diaIconePadrao = dia < 0 && coluna.condicaoDisponivel;
    coluna.diaIcone = coluna.diaIconePadrao ? 1 : dia;
    coluna.instanteAmostra = amostra.instante;
    coluna.deslocamentoAmostra = amostra.deslocamentoLocal;
}

void preencherColunaFutura(
    const SnapshotClima& snapshot,
    time_t agora,
    int64_t diaAtual,
    int periodoIndice,
    int offsetDias,
    bool obsoleta,
    ColunaPrevisaoClima& coluna
) {
    const PeriodoDia& periodo = PERIODOS[periodoIndice];
    preencherRotulo(coluna, periodo, offsetDias);
    const int64_t diaPeriodo = diaAtual + offsetDias;
    const time_t inicio = instanteLocal(diaPeriodo, periodo.inicioHora, 0, 0, 0);
    const time_t fim = instanteLocal(diaPeriodo, periodo.fimHora, 0, 0, 0);
    const time_t referencia = instanteLocal(diaPeriodo, periodo.horaReferenciaDia, 0, 0, 0);

    bool possuiTemperatura = false;
    float minima = 0.0F;
    float maxima = 0.0F;
    const AmostraClima* selecionada = nullptr;
    int64_t melhorDistancia = INT64_MAX;

    for (size_t indice = 0; indice < snapshot.quantidadeHorarias; ++indice) {
        const AmostraClima& amostra = snapshot.horarias[indice];
        const time_t horaCivil = amostra.instante + amostra.deslocamentoLocal;
        if ((amostra.flags & AMOSTRA_TEMPERATURA) != 0 &&
            horaCivil >= inicio && horaCivil < fim && amostra.instante >= agora) {
            if (!possuiTemperatura) {
                minima = maxima = amostra.temperatura;
                possuiTemperatura = true;
            } else {
                minima = fminf(minima, amostra.temperatura);
                maxima = fmaxf(maxima, amostra.temperatura);
            }
        }

        const CondicaoClima& condicao = amostra.condicao;
        const bool pertenceAoPeriodo = condicao.usaInicioDaHora
            ? horaCivil >= inicio && horaCivil < fim
            : horaCivil > inicio && horaCivil <= fim;
        if ((amostra.flags & AMOSTRA_CONDICAO) == 0 || amostra.instante <= agora ||
            condicao.prioridade < 0 || !pertenceAoPeriodo) {
            continue;
        }

        const int64_t distancia = llabs(static_cast<int64_t>(horaCivil) - referencia);
        if (selecionada == nullptr ||
            condicao.prioridade > selecionada->condicao.prioridade ||
            (condicao.prioridade == selecionada->condicao.prioridade &&
             (condicao.desempate > selecionada->condicao.desempate ||
              (condicao.desempate == selecionada->condicao.desempate &&
               distancia < melhorDistancia)))) {
            selecionada = &amostra;
            melhorDistancia = distancia;
        }
    }

    if (possuiTemperatura) {
        coluna.temperaturaMinimaC = arredondarTemperatura(minima);
        coluna.temperaturaMaximaC = arredondarTemperatura(maxima);
        coluna.temperaturaMinimaDisponivel = true;
        coluna.temperaturaMaximaDisponivel = true;
    }
    if (selecionada != nullptr) {
        // A condição e o indicador de luz devem vir da mesma amostra.
        preencherCondicaoColuna(*selecionada, coluna);
    }
    coluna.obsoleta = obsoleta;
}

void preencherColunaAtual(
    const SnapshotClima& snapshot,
    time_t agora,
    ColunaPrevisaoClima& coluna
) {
    snprintf(coluna.rotulo, sizeof(coluna.rotulo), "Agora");
    coluna.rotuloDisponivel = true;
    if (!snapshot.valido) {
        return;
    }
    const time_t diferenca = snapshot.atual.instante - agora;
    const bool condicaoAtualValida =
        diferenca >= -static_cast<int64_t>(
            PREVISAO_CLIMA_ATRASO_ATUAL_MAXIMO_SEGUNDOS
        ) &&
        diferenca <= static_cast<int64_t>(
            PREVISAO_CLIMA_ADIANTAMENTO_ATUAL_MAXIMO_SEGUNDOS
        );
    if (!condicaoAtualValida) {
        return;
    }
    coluna.umidadePercentual = snapshot.umidadeAtualPercentual;
    coluna.ventoKmh = snapshot.ventoAtualKmh;
    for (size_t indice = 0; indice < snapshot.quantidadeHorarias; ++indice) {
        const AmostraClima& amostra = snapshot.horarias[indice];
        // O Google marca o início da janela. O Open-Meteo marca o fim.
        const time_t inicio = amostra.instante - (snapshot.fonteGoogle ? 0 : 3600);
        if (inicio <= agora && agora < inicio + 3600) {
            coluna.precipitacaoPercentual = amostra.precipitacaoPercentual;
            break;
        }
    }
    if ((snapshot.atual.flags & AMOSTRA_TEMPERATURA) != 0) {
        coluna.temperaturaMinimaC =
            arredondarTemperatura(snapshot.atual.temperatura);
        coluna.temperaturaMaximaC = coluna.temperaturaMinimaC;
        coluna.temperaturaMinimaDisponivel = true;
        coluna.temperaturaMaximaDisponivel = false;
    }
    if ((snapshot.atual.flags & AMOSTRA_CONDICAO) != 0) {
        preencherCondicaoColuna(snapshot.atual, coluna);
    }
}

void tarefaPrevisaoClima(void*) {
    bool conectadoAnterior = false;
    bool possuiConsulta = false;
    bool falhouUltimaConsulta = false;
    uint32_t instanteUltimaConsultaMs = 0;
    uint32_t instanteUltimaFalhaMs = 0;
    int ultimoDiaConsultado = -1;
    int ultimoDiaTentativa = -1;
    uint32_t revisaoConsulta = 0;

    for (;;) {
        if (testeRadioMinimo()) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
        CoordenadasPrevisaoClima coordenadas;
        char chaveGoogle[sizeof(chaveApiGoogleAtual)] = {};
        if (xSemaphoreTake(mutexSnapshot, portMAX_DELAY) != pdTRUE) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
        descartarPrevisaoGoogleExpirada();
        coordenadas = coordenadasAtuais;
        if (preferenciasProvedorAtuais.preferirGoogle) {
            memcpy(chaveGoogle, chaveApiGoogleAtual, sizeof(chaveGoogle));
        }
        const uint32_t revisaoAtual = revisaoConfiguracao;
        xSemaphoreGive(mutexSnapshot);
        if (revisaoConsulta != revisaoAtual) {
            revisaoConsulta = revisaoAtual;
            possuiConsulta = false;
            falhouUltimaConsulta = false;
        }

        struct tm agora = {};
        const bool relogioDisponivel = obterDataHoraLocal(agora);
        const bool conectado = wifiConectado();
        const uint32_t agoraMs = millis();
        const int diaAtual = agora.tm_year * 512 + agora.tm_yday;
        const bool viradaDia =
            relogioDisponivel &&
            possuiConsulta &&
            diaAtual != ultimoDiaConsultado &&
            diaAtual != ultimoDiaTentativa;

        bool deveConsultar = false;
        if (conectado && relogioDisponivel) {
            deveConsultar =
                !possuiConsulta ||
                (!conectadoAnterior && conectado) ||
                agoraMs - instanteUltimaConsultaMs >=
                    PREVISAO_CLIMA_INTERVALO_MS ||
                viradaDia;
            if (
                deveConsultar &&
                falhouUltimaConsulta &&
                !viradaDia &&
                agoraMs - instanteUltimaFalhaMs < PREVISAO_CLIMA_RETRY_MS
            ) {
                deveConsultar = false;
            }
        }

        if (deveConsultar) {
            // Uma atualização manual durante uma consulta em curso aproveita o mesmo ciclo.
            if (xSemaphoreTake(mutexSnapshot, portMAX_DELAY) != pdTRUE) continue;
            const bool vigente = revisaoConsulta == revisaoConfiguracao;
            if (vigente) atualizandoClima = true;
            xSemaphoreGive(mutexSnapshot);
            if (!vigente) continue;
            ultimoDiaTentativa = diaAtual;
            SnapshotClima novo;
            const time_t instanteConsulta = instanteDaAmostra(agora);
            RespostasClima respostas;
            const bool sucesso = consultarPrevisao(instanteConsulta, coordenadas, chaveGoogle, novo, respostas);
            publicarResultadoConsulta(novo, sucesso, revisaoConsulta, respostas);
            if (sucesso) {
                possuiConsulta = true;
                falhouUltimaConsulta = false;
                instanteUltimaConsultaMs = agoraMs;
                ultimoDiaConsultado = diaAtual;
                Serial.printf(
                    "Previsao: %u amostras horarias atualizadas.\n",
                    static_cast<unsigned>(novo.quantidadeHorarias)
                );
            } else {
                falhouUltimaConsulta = true;
                instanteUltimaFalhaMs = agoraMs;
            }
        }
        conectadoAnterior = conectado;
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

} // namespace

bool solicitarAtualizacaoClima() {
    if (!servicoIniciado || xSemaphoreTake(mutexSnapshot, pdMS_TO_TICKS(100)) != pdTRUE) return false;
    if (!atualizandoClima) {
        ++revisaoConfiguracao;
        atualizandoClima = true;
    }
    xSemaphoreGive(mutexSnapshot);
    return true;
}

JsonOriginalClima obterJsonOriginalClima(uint32_t ciclo, unsigned indice) {
    if (!mutexSnapshot || indice >= respostasPublicadas.size() ||
        xSemaphoreTake(mutexSnapshot, pdMS_TO_TICKS(100)) != pdTRUE) return {};
    descartarPrevisaoGoogleExpirada();
    JsonOriginalClima resposta;
    if (ciclo == cicloPublicado && snapshotPublicado.valido)
        resposta = respostasPublicadas[indice];
    xSemaphoreGive(mutexSnapshot);
    return resposta;
}

void iniciarPrevisaoClima() {
    if (servicoIniciado) {
        return;
    }
    mutexSnapshot = xSemaphoreCreateMutex();
    if (mutexSnapshot == nullptr) {
        Serial.println("Previsao: falha ao criar protecao do snapshot.");
        return;
    }
    coordenadasAtuais = carregarCoordenadasPrevisaoClima();
    preferenciasProvedorAtuais = carregarPreferenciasProvedorClima();
    const String chave = carregarChaveApiGoogle();
    if (chaveApiGoogleValida(chave.c_str(), chave.length())) {
        strlcpy(chaveApiGoogleAtual, chave.c_str(), sizeof(chaveApiGoogleAtual));
    }
    const BaseType_t criada = xTaskCreatePinnedToCore(
        tarefaPrevisaoClima,
        "PrevisaoClima",
        STACK_TAREFA_PREVISAO_BYTES,
        nullptr,
        tskIDLE_PRIORITY + 1,
        nullptr,
        ARDUINO_RUNNING_CORE
    );
    if (criada != pdPASS) {
        vSemaphoreDelete(mutexSnapshot);
        mutexSnapshot = nullptr;
        Serial.println("Previsao: falha ao criar tarefa de rede.");
        return;
    }
    servicoIniciado = true;
}

void configurarCoordenadasPrevisaoClima(const CoordenadasPrevisaoClima& coordenadas) {
    if (mutexSnapshot == nullptr ||
        xSemaphoreTake(mutexSnapshot, portMAX_DELAY) != pdTRUE) {
        return;
    }
    if (coordenadas.latitude != coordenadasAtuais.latitude ||
        coordenadas.longitude != coordenadasAtuais.longitude) {
        coordenadasAtuais = coordenadas;
        invalidarClima();
    }
    xSemaphoreGive(mutexSnapshot);
}

void configurarChaveApiGooglePrevisao(const char* chave) {
    if (mutexSnapshot == nullptr ||
        xSemaphoreTake(mutexSnapshot, portMAX_DELAY) != pdTRUE) {
        return;
    }
    if (strcmp(chaveApiGoogleAtual, chave) != 0) {
        strlcpy(chaveApiGoogleAtual, chave, sizeof(chaveApiGoogleAtual));
        if (preferenciasProvedorAtuais.preferirGoogle) {
            invalidarClima();
        }
    }
    xSemaphoreGive(mutexSnapshot);
}

void configurarPreferenciasProvedorClima(const PreferenciasProvedorClima& preferencias) {
    if (mutexSnapshot == nullptr ||
        xSemaphoreTake(mutexSnapshot, portMAX_DELAY) != pdTRUE) {
        return;
    }
    if (preferencias.preferirGoogle != preferenciasProvedorAtuais.preferirGoogle) {
        invalidarClima();
    }
    preferenciasProvedorAtuais = preferencias;
    xSemaphoreGive(mutexSnapshot);
}

bool obterPrevisaoClimaRelogio(
    const struct tm* agora,
    ColunaPrevisaoClima* colunas,
    OrigemPrevisaoClima* origem
) {
    if (colunas == nullptr) {
        return false;
    }
    for (size_t indice = 0; indice < QUANTIDADE_COLUNAS_PREVISAO_CLIMA; ++indice) {
        colunas[indice] = ColunaPrevisaoClima{};
    }

    SnapshotClima snapshot;
    PreferenciasProvedorClima preferencias;
    if (origem) *origem = {};
    bool snapshotDisponivel = copiarSnapshot(agora != nullptr ? &snapshot : nullptr, preferencias, origem);
    if (origem != nullptr) {
        origem->climaAgora = preferencias.climaAgora;
    }
    if (agora == nullptr) {
        return false;
    }
    const time_t instanteAgora = instanteDaAmostra(*agora);
    if (
        snapshotDisponivel &&
        instanteAgora - snapshot.instanteConsulta >
            static_cast<time_t>(PREVISAO_CLIMA_VALIDADE_MAXIMA_SEGUNDOS)
    ) {
        snapshot = SnapshotClima{};
        snapshotDisponivel = false;
    }
    int32_t deslocamentoLocal = DESLOCAMENTO_RELOGIO;
    if (snapshotDisponivel && snapshot.quantidadeHorarias != 0) {
        deslocamentoLocal = snapshot.horarias[0].deslocamentoLocal;
        for (size_t indice = 0; indice < snapshot.quantidadeHorarias; ++indice) {
            const AmostraClima& amostra = snapshot.horarias[indice];
            if (amostra.instante > instanteAgora) {
                break;
            }
            deslocamentoLocal = amostra.deslocamentoLocal;
        }
    }
    const int64_t agoraCivil = static_cast<int64_t>(instanteAgora) + deslocamentoLocal;
    const int64_t diaAtual = agoraCivil / SEGUNDOS_DIA;
    const int periodoInicial = calcularPeriodoInicial(agoraCivil % SEGUNDOS_DIA / 3600);
    const bool conectado = wifiConectado();
    const bool obsoleta =
        snapshotDisponivel &&
        (!conectado || snapshot.consultaFalhou);

    preencherColunaAtual(
        snapshot,
        instanteAgora,
        colunas[0]
    );
    const FontePrevisaoClima fonte = !snapshotDisponivel ? FontePrevisaoClima::NENHUMA :
        snapshot.fonteGoogle ? FontePrevisaoClima::GOOGLE : FontePrevisaoClima::OPEN_METEO;
    if (preferencias.mostrarProvedor) {
        colunas[0].fonte = fonte;
    }
    if (origem != nullptr) {
        origem->fonte = fonte;
        origem->instanteConsulta = snapshot.instanteConsulta;
        origem->deslocamentoLocal = deslocamentoLocal;
    }
    for (size_t indice = 1; indice < QUANTIDADE_COLUNAS_PREVISAO_CLIMA; ++indice) {
        const int sequencia = periodoInicial + indice;
        preencherColunaFutura(
            snapshot,
            instanteAgora,
            diaAtual,
            sequencia % 3,
            sequencia / 3,
            obsoleta,
            colunas[indice]
        );
    }
    return snapshotDisponivel;
}
