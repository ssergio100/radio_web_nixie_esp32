#include "src/rede/previsao_clima.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "src/nucleo/configuracao.h"
#include "src/nucleo/relogio.h"
#include "src/rede/rede.h"

namespace {

constexpr uint8_t AMOSTRA_TEMPERATURA = 0x01;
constexpr uint8_t AMOSTRA_CODIGO = 0x02;
constexpr uint8_t AMOSTRA_DIA = 0x04;
constexpr uint32_t STACK_TAREFA_PREVISAO_BYTES = 12288;

struct AmostraClima {
    time_t instante = 0;
    float temperatura = 0.0F;
    int16_t codigo = 0;
    int8_t dia = -1;
    uint8_t flags = 0;
};

struct SnapshotClima {
    bool valido = false;
    bool consultaFalhou = false;
    time_t instanteConsulta = 0;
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
bool servicoIniciado = false;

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
    int segundo
) {
    constexpr int64_t SEGUNDOS_DIA = 86400;
    return static_cast<time_t>(
        dias * SEGUNDOS_DIA + hora * 3600 + minuto * 60 + segundo -
        FUSO_HORARIO_UTC_HORAS * 3600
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

bool converterIsoLocal(const char* texto, time_t& instante) {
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
        0
    );
    return true;
}

bool temperaturaValida(float temperatura) {
    return
        std::isfinite(temperatura) &&
        temperatura >= -100.0F &&
        temperatura <= 100.0F;
}

void criarFiltroJson(JsonDocument& filtro) {
    JsonObject raiz = filtro.to<JsonObject>();
    raiz["error"] = true;
    raiz["timezone"] = true;
    raiz["utc_offset_seconds"] = true;
    raiz["current_units"]["temperature_2m"] = true;
    raiz["current"]["time"] = true;
    raiz["current"]["temperature_2m"] = true;
    raiz["current"]["weather_code"] = true;
    raiz["current"]["is_day"] = true;
    raiz["hourly_units"]["temperature_2m"] = true;
    raiz["hourly"]["time"] = true;
    raiz["hourly"]["temperature_2m"] = true;
    raiz["hourly"]["weather_code"] = true;
    raiz["hourly"]["is_day"] = true;
}

bool lerAmostraAtual(JsonVariantConst origem, AmostraClima& destino) {
    if (!converterIsoLocal(origem["time"] | "", destino.instante)) {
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
        if (!codigo.is<int>()) {
            return false;
        }
        destino.codigo = static_cast<int16_t>(codigo.as<int>());
        destino.flags |= AMOSTRA_CODIGO;
    }
    const JsonVariantConst dia = origem["is_day"];
    if (!dia.isNull()) {
        if (!dia.is<int>() || dia.as<int>() < 0 || dia.as<int>() > 1) {
            return false;
        }
        destino.dia = static_cast<int8_t>(dia.as<int>());
        destino.flags |= AMOSTRA_DIA;
    }
    return true;
}

bool interpretarResposta(
    const uint8_t* corpo,
    size_t tamanho,
    time_t instanteConsulta,
    SnapshotClima& destino
) {
    JsonDocument filtro;
    criarFiltroJson(filtro);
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
    if (
        documento["error"].as<bool>() ||
        strcmp(documento["timezone"] | "", PREVISAO_CLIMA_TIMEZONE) != 0 ||
        documento["utc_offset_seconds"].as<int>() !=
            FUSO_HORARIO_UTC_HORAS * 3600 ||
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
    if (!lerAmostraAtual(documento["current"], destino.atual)) {
        Serial.println("Previsao: condicao atual invalida.");
        return false;
    }

    JsonArrayConst tempos = documento["hourly"]["time"].as<JsonArrayConst>();
    JsonArrayConst temperaturas =
        documento["hourly"]["temperature_2m"].as<JsonArrayConst>();
    JsonArrayConst codigos =
        documento["hourly"]["weather_code"].as<JsonArrayConst>();
    JsonArrayConst dias = documento["hourly"]["is_day"].as<JsonArrayConst>();
    const size_t quantidade = tempos.size();
    if (
        quantidade == 0 ||
        quantidade > PREVISAO_CLIMA_MAXIMO_AMOSTRAS ||
        temperaturas.size() != quantidade ||
        codigos.size() != quantidade ||
        dias.size() != quantidade
    ) {
        Serial.println("Previsao: arrays horarios desalinhados.");
        return false;
    }

    time_t instanteAnterior = 0;
    for (size_t indice = 0; indice < quantidade; ++indice) {
        AmostraClima& amostra = destino.horarias[indice];
        if (!converterIsoLocal(tempos[indice] | "", amostra.instante)) {
            return false;
        }
        if (indice > 0 && amostra.instante <= instanteAnterior) {
            Serial.println("Previsao: timestamps fora de ordem.");
            return false;
        }
        instanteAnterior = amostra.instante;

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
            if (!codigo.is<int>()) {
                return false;
            }
            amostra.codigo = static_cast<int16_t>(codigo.as<int>());
            amostra.flags |= AMOSTRA_CODIGO;
        }

        const JsonVariantConst dia = dias[indice];
        if (!dia.isNull()) {
            if (!dia.is<int>() || dia.as<int>() < 0 || dia.as<int>() > 1) {
                return false;
            }
            amostra.dia = static_cast<int8_t>(dia.as<int>());
            amostra.flags |= AMOSTRA_DIA;
        }
    }
    destino.quantidadeHorarias = quantidade;
    destino.valido = true;
    return true;
}

bool consultarOpenMeteo(time_t instanteConsulta, SnapshotClima& destino) {
    char url[512];
    snprintf(
        url,
        sizeof(url),
        "https://%s/v1/forecast?latitude=%.4f&longitude=%.4f"
        "&current=temperature_2m,weather_code,is_day"
        "&hourly=temperature_2m,weather_code,is_day"
        "&forecast_days=2&timezone=%s"
        "&temperature_unit=celsius",
        PREVISAO_CLIMA_HOST,
        PREVISAO_CLIMA_LATITUDE,
        PREVISAO_CLIMA_LONGITUDE,
        PREVISAO_CLIMA_TIMEZONE_URL
    );

    NetworkClientSecure cliente;
    cliente.useBuiltinCACertBundle();
    constexpr uint32_t ETAPA_TIMEOUT_MS = PREVISAO_CLIMA_TIMEOUT_MS / 3;
    cliente.setTimeout(ETAPA_TIMEOUT_MS);
    cliente.setHandshakeTimeout(ETAPA_TIMEOUT_MS);

    HTTPClient http;
    http.setConnectTimeout(ETAPA_TIMEOUT_MS);
    http.setTimeout(ETAPA_TIMEOUT_MS);
    http.setReuse(false);
    http.setUserAgent("radio-web-tef6686/1.0");
    if (!http.begin(cliente, url)) {
        Serial.println("Previsao: falha ao iniciar HTTPS.");
        return false;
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

    CorpoHttpLimitado corpo(PREVISAO_CLIMA_MAXIMO_CORPO_BYTES);
    const int lidos = http.writeToStream(&corpo);
    http.end();
    if (lidos <= 0 || corpo.ultrapassouLimite()) {
        Serial.printf(
            "Previsao: leitura HTTP falhou (%d bytes).\n",
            lidos
        );
        return false;
    }
    return interpretarResposta(
        corpo.obterDados(),
        corpo.obterTamanho(),
        instanteConsulta,
        destino
    );
}

bool copiarSnapshot(SnapshotClima& destino) {
    if (mutexSnapshot == nullptr) {
        return false;
    }
    if (
        xSemaphoreTake(mutexSnapshot, pdMS_TO_TICKS(100)) != pdTRUE
    ) {
        return false;
    }
    destino = snapshotPublicado;
    xSemaphoreGive(mutexSnapshot);
    return destino.valido;
}

void publicarSnapshot(const SnapshotClima& origem) {
    if (mutexSnapshot == nullptr) {
        return;
    }
    if (
        xSemaphoreTake(mutexSnapshot, pdMS_TO_TICKS(500)) != pdTRUE
    ) {
        return;
    }
    snapshotPublicado = origem;
    snapshotPublicado.valido = true;
    xSemaphoreGive(mutexSnapshot);
}

void marcarFalhaConsulta() {
    if (mutexSnapshot == nullptr) {
        return;
    }
    if (
        xSemaphoreTake(mutexSnapshot, pdMS_TO_TICKS(100)) != pdTRUE
    ) {
        return;
    }
    snapshotPublicado.consultaFalhou = true;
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
    const time_t inicio = instanteLocal(
        diaPeriodo,
        periodo.inicioHora,
        0,
        0
    );
    const time_t fim = instanteLocal(
        diaPeriodo + (periodo.fimHora == 24 ? 1 : 0),
        periodo.fimHora % 24,
        0,
        0
    );

    bool possuiTemperatura = false;
    float minima = 0.0F;
    float maxima = 0.0F;
    int melhorPrioridade = -1;
    int codigoSelecionado = -1;
    int8_t diaSelecionado = -1;
    int64_t melhorDistanciaDia = INT64_MAX;
    const time_t referenciaDia = instanteLocal(
        diaPeriodo,
        periodo.horaReferenciaDia,
        0,
        0
    );

    for (size_t indice = 0; indice < snapshot.quantidadeHorarias; ++indice) {
        const AmostraClima& amostra = snapshot.horarias[indice];
        if (
            (amostra.flags & AMOSTRA_TEMPERATURA) != 0 &&
            amostra.instante >= inicio &&
            amostra.instante < fim &&
            amostra.instante >= agora
        ) {
            if (!possuiTemperatura) {
                minima = amostra.temperatura;
                maxima = amostra.temperatura;
                possuiTemperatura = true;
            } else {
                minima = fminf(minima, amostra.temperatura);
                maxima = fmaxf(maxima, amostra.temperatura);
            }
        }

        if (
            (amostra.flags & AMOSTRA_CODIGO) != 0 &&
            amostra.instante > agora
        ) {
            const bool pertenceAoPeriodo = codigoClimaInstantaneo(
                amostra.codigo
            )
                ? amostra.instante >= inicio && amostra.instante < fim
                : amostra.instante > inicio && amostra.instante <= fim;
            if (pertenceAoPeriodo) {
                const ClassificacaoIconeClima classificacao =
                    classificarIconeClima(amostra.codigo, amostra.dia);
                if (
                    classificacao.prioridade >= 0 &&
                    (
                        classificacao.prioridade > melhorPrioridade ||
                        (
                            classificacao.prioridade == melhorPrioridade &&
                            amostra.codigo > codigoSelecionado
                        )
                    )
                ) {
                    melhorPrioridade = classificacao.prioridade;
                    codigoSelecionado = amostra.codigo;
                }
            }
        }

        if (
            (amostra.flags & AMOSTRA_DIA) != 0 &&
            amostra.instante >= inicio &&
            amostra.instante < fim
        ) {
            const int64_t distancia = llabs(
                static_cast<int64_t>(amostra.instante) -
                static_cast<int64_t>(referenciaDia)
            );
            if (distancia < melhorDistanciaDia) {
                melhorDistanciaDia = distancia;
                diaSelecionado = amostra.dia;
            }
        }
    }

    if (possuiTemperatura) {
        coluna.temperaturaMinimaC = arredondarTemperatura(minima);
        coluna.temperaturaMaximaC = arredondarTemperatura(maxima);
        coluna.temperaturaMinimaDisponivel = true;
        coluna.temperaturaMaximaDisponivel = true;
    }
    if (codigoSelecionado >= 0) {
        coluna.icone = classificarIconeClima(
            codigoSelecionado,
            diaSelecionado
        ).tipo;
        coluna.condicaoDisponivel = true;
    }
    coluna.obsoleta = obsoleta;
}

void preencherColunaAtual(
    const SnapshotClima& snapshot,
    time_t agora,
    const PeriodoDia& periodo,
    ColunaPrevisaoClima& coluna
) {
    preencherRotulo(coluna, periodo, 0);
    if (!snapshot.valido) {
        coluna.icone = TipoIconeClima::DESCONHECIDO;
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
        coluna.icone = TipoIconeClima::DESCONHECIDO;
        return;
    }
    if ((snapshot.atual.flags & AMOSTRA_TEMPERATURA) != 0) {
        coluna.temperaturaMinimaC =
            arredondarTemperatura(snapshot.atual.temperatura);
        coluna.temperaturaMaximaC = coluna.temperaturaMinimaC;
        coluna.temperaturaMinimaDisponivel = true;
        coluna.temperaturaMaximaDisponivel = false;
    }
    if ((snapshot.atual.flags & AMOSTRA_CODIGO) != 0) {
        coluna.icone = classificarIconeClima(
            snapshot.atual.codigo,
            snapshot.atual.dia
        ).tipo;
        coluna.condicaoDisponivel = true;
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

    for (;;) {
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
            ultimoDiaTentativa = diaAtual;
            SnapshotClima novo;
            const time_t instanteConsulta = instanteDaAmostra(agora);
            if (consultarOpenMeteo(instanteConsulta, novo)) {
                publicarSnapshot(novo);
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
                marcarFalhaConsulta();
            }
        }
        conectadoAnterior = conectado;
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

} // namespace

void iniciarPrevisaoClima() {
    if (servicoIniciado) {
        return;
    }
    mutexSnapshot = xSemaphoreCreateMutex();
    if (mutexSnapshot == nullptr) {
        Serial.println("Previsao: falha ao criar protecao do snapshot.");
        return;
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

bool obterPrevisaoClimaRelogio(
    const struct tm& agora,
    ColunaPrevisaoClima* colunas
) {
    if (colunas == nullptr) {
        return false;
    }
    for (size_t indice = 0; indice < QUANTIDADE_COLUNAS_PREVISAO_CLIMA; ++indice) {
        colunas[indice] = ColunaPrevisaoClima{};
    }

    SnapshotClima snapshot;
    bool snapshotDisponivel = copiarSnapshot(snapshot);
    const time_t instanteAgora = instanteDaAmostra(agora);
    if (
        snapshotDisponivel &&
        instanteAgora - snapshot.instanteConsulta >
            static_cast<time_t>(PREVISAO_CLIMA_VALIDADE_MAXIMA_SEGUNDOS)
    ) {
        snapshot = SnapshotClima{};
        snapshotDisponivel = false;
    }
    const int64_t diaAtual = diasCivis(
        agora.tm_year + 1900,
        agora.tm_mon + 1,
        agora.tm_mday
    );
    const int periodoInicial = calcularPeriodoInicial(agora.tm_hour);
    const bool conectado = wifiConectado();
    const bool obsoleta =
        snapshotDisponivel &&
        (!conectado || snapshot.consultaFalhou);

    preencherColunaAtual(
        snapshot,
        instanteAgora,
        PERIODOS[periodoInicial],
        colunas[0]
    );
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
