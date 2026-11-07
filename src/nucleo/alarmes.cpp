#include "src/nucleo/alarmes.h"

#include <ArduinoJson.h>
#include <FFat.h>
#include <cstring>

#include "src/audio/audio_radio.h"
#include "src/nucleo/persistencia.h"
#include "src/nucleo/relogio.h"

namespace {

constexpr unsigned long INTERVALO_VERIFICACAO_ALARMES_MS = 500;

struct AlarmeCarregado {
    uint32_t id = 0;
    uint32_t radioId = 0;
    bool radioFm = false;
    bool radioWebUltimaEstacao = false;
    uint8_t somDfPlayer = 0;
    bool ativo = false;
    bool execucaoUnica = false;
    uint8_t hora = 0;
    uint8_t minuto = 0;
    uint8_t diasSemana = 0;
    uint16_t ano = 0;
    uint8_t mes = 0;
    uint8_t dia = 0;
    uint8_t volume = 0;
    uint8_t duracaoMinutos = DURACAO_MAXIMA_ALARME_MINUTOS;
    String nome;
};

AlarmeCarregado alarmes[QUANTIDADE_MAXIMA_ALARMES];
size_t quantidadeAlarmes = 0;
uint64_t ultimaChaveMinuto = UINT64_MAX;
bool somPadraoDisponivel = false;
unsigned long momentoUltimaVerificacaoMs = 0;

void interpretarHorario(
    const char* horario,
    uint8_t& hora,
    uint8_t& minuto
) {
    hora = static_cast<uint8_t>(atoi(horario));
    minuto = static_cast<uint8_t>(atoi(horario + 3));
}

void interpretarData(
    const char* data,
    AlarmeCarregado& alarme
) {
    alarme.ano = static_cast<uint16_t>(atoi(data));
    alarme.mes = static_cast<uint8_t>(atoi(data + 5));
    alarme.dia = static_cast<uint8_t>(atoi(data + 8));
}

bool correspondeAoMinuto(
    const AlarmeCarregado& alarme,
    const struct tm& dataHora
) {
    if (
        !alarme.ativo ||
        alarme.hora != dataHora.tm_hour ||
        alarme.minuto != dataHora.tm_min
    ) {
        return false;
    }

    if (alarme.execucaoUnica) {
        return
            alarme.ano == dataHora.tm_year + 1900 &&
            alarme.mes == dataHora.tm_mon + 1 &&
            alarme.dia == dataHora.tm_mday;
    }

    return
        (alarme.diasSemana & (1U << dataHora.tm_wday)) != 0;
}

bool alarmeUnicoVencido(
    const AlarmeCarregado& alarme,
    const struct tm& dataHora
) {
    if (!alarme.ativo || !alarme.execucaoUnica) {
        return false;
    }

    uint64_t instanteAlarme =
        static_cast<uint64_t>(alarme.ano) * 100000000ULL +
        static_cast<uint64_t>(alarme.mes) * 1000000ULL +
        static_cast<uint64_t>(alarme.dia) * 10000ULL +
        static_cast<uint64_t>(alarme.hora) * 100ULL +
        alarme.minuto;
    uint64_t instanteAtual =
        static_cast<uint64_t>(dataHora.tm_year + 1900) * 100000000ULL +
        static_cast<uint64_t>(dataHora.tm_mon + 1) * 1000000ULL +
        static_cast<uint64_t>(dataHora.tm_mday) * 10000ULL +
        static_cast<uint64_t>(dataHora.tm_hour) * 100ULL +
        dataHora.tm_min;

    return instanteAlarme <= instanteAtual;
}

bool persistirAlarmesUnicosVencidos(
    const struct tm& dataHora
) {
    JsonDocument documento;

    if (!carregarDocumentoAlarmesParaEdicao(documento)) {
        return false;
    }

    bool alterou = false;
    JsonArray lista = documento["alarmes"].as<JsonArray>();

    for (JsonObject item : lista) {
        if (!item["data"].is<const char*>()) {
            continue;
        }

        uint32_t id = item["id"] | 0;

        for (size_t indice = 0; indice < quantidadeAlarmes; indice++) {
            if (
                alarmes[indice].id == id &&
                alarmeUnicoVencido(alarmes[indice], dataHora)
            ) {
                item["ativo"] = false;
                alterou = true;
                break;
            }
        }
    }

    if (!alterou) {
        return true;
    }

    if (!salvarDocumentoAlarmes(documento)) {
        return false;
    }

    // A fotografia em RAM só acompanha a mudança depois que a transação na
    // FFat terminou. Em caso de falha, o próximo minuto tentará novamente.
    for (size_t indice = 0; indice < quantidadeAlarmes; indice++) {
        if (alarmeUnicoVencido(alarmes[indice], dataHora)) {
            alarmes[indice].ativo = false;
        }
    }

    return true;
}

}

void iniciarAlarmes() {
    somPadraoDisponivel = garantirSomPadraoAlarme();

    Serial.println(
        somPadraoDisponivel
            ? "Alarmes: som padrao disponivel."
            : "Alarmes: falha ao preparar o som padrao."
    );

    carregarAlarmes();
}

void carregarAlarmes() {
    quantidadeAlarmes = 0;

    JsonDocument documento;
    OrigemArquivoAlarmes origem =
        carregarDocumentoAlarmesPersistido(documento);

    if (origem == OrigemArquivoAlarmes::NENHUM_VALIDO) {
        Serial.println("Alarmes: nenhum cadastro persistido valido.");
        return;
    }

    JsonArray lista = documento["alarmes"].as<JsonArray>();

    for (JsonObject item : lista) {
        AlarmeCarregado& alarme = alarmes[quantidadeAlarmes];

        alarme = AlarmeCarregado{};
        alarme.id = item["id"] | 0;
        alarme.ativo = item["ativo"] | false;
        alarme.nome = item["nome"].as<const char*>();
        alarme.volume = item["volume"] | 1;
        alarme.radioId = item["radioId"] | 0;
        alarme.radioFm = item["radioFm"] | false;
        alarme.radioWebUltimaEstacao =
            item["usarUltimaEstacaoWeb"] | false;
        alarme.somDfPlayer = item["somDfPlayer"] | 0;
        alarme.duracaoMinutos = item["duracaoMinutos"] |
            DURACAO_MAXIMA_ALARME_MINUTOS;

        interpretarHorario(
            item["horario"].as<const char*>(),
            alarme.hora,
            alarme.minuto
        );

        if (item["data"].is<const char*>()) {
            alarme.execucaoUnica = true;
            interpretarData(
                item["data"].as<const char*>(),
                alarme
            );
        } else {
            JsonArray dias = item["dias"].as<JsonArray>();

            for (JsonVariant dia : dias) {
                int indice =
                    indiceDiaSemana(dia.as<const char*>());

                alarme.diasSemana |=
                    static_cast<uint8_t>(1U << indice);
            }
        }

        quantidadeAlarmes++;
    }

    Serial.printf(
        "Alarmes: %u cadastro(s) carregado(s).\n",
        static_cast<unsigned int>(quantidadeAlarmes)
    );
}

bool verificarDisparoAlarme(DisparoAlarme& disparo) {
    unsigned long agoraMs = millis();

    if (
        agoraMs - momentoUltimaVerificacaoMs <
        INTERVALO_VERIFICACAO_ALARMES_MS
    ) {
        return false;
    }

    momentoUltimaVerificacaoMs = agoraMs;
    struct tm dataHora = {};

    if (!obterDataHoraLocal(dataHora)) {
        return false;
    }

    uint64_t chaveMinuto =
        static_cast<uint64_t>(dataHora.tm_year + 1900) * 100000000ULL +
        static_cast<uint64_t>(dataHora.tm_yday) * 10000ULL +
        static_cast<uint64_t>(dataHora.tm_hour) * 100ULL +
        static_cast<uint64_t>(dataHora.tm_min);

    if (chaveMinuto == ultimaChaveMinuto) {
        return false;
    }

    ultimaChaveMinuto = chaveMinuto;
    int indiceEscolhido = -1;
    bool possuiExecucaoUnicaVencida = false;

    for (size_t indice = 0; indice < quantidadeAlarmes; indice++) {
        possuiExecucaoUnicaVencida =
            possuiExecucaoUnicaVencida ||
            alarmeUnicoVencido(alarmes[indice], dataHora);

        if (!correspondeAoMinuto(alarmes[indice], dataHora)) {
            continue;
        }

        if (
            indiceEscolhido < 0 ||
            alarmes[indice].id > alarmes[indiceEscolhido].id
        ) {
            indiceEscolhido = static_cast<int>(indice);
        }
    }

    if (
        possuiExecucaoUnicaVencida &&
        !persistirAlarmesUnicosVencidos(dataHora)
    ) {
        Serial.println(
            "Alarmes: falha ao desativar execucao unica."
        );
    }

    if (indiceEscolhido < 0) {
        return false;
    }

    AlarmeCarregado escolhido = alarmes[indiceEscolhido];

    disparo.id = escolhido.id;
    disparo.radioId = escolhido.radioId;
    disparo.radioFm = escolhido.radioFm;
    disparo.radioWebUltimaEstacao =
        escolhido.radioWebUltimaEstacao ||
        (
            !escolhido.radioFm &&
            escolhido.radioId != 0
        );
    disparo.somDfPlayer = escolhido.somDfPlayer;
    disparo.nome = escolhido.nome;
    disparo.volume = escolhido.volume;
    disparo.duracaoMinutos = escolhido.duracaoMinutos;

    return true;
}

StatusAlarmes obterStatusAlarmes() {
    StatusAlarmes status;
    status.quantidade = quantidadeAlarmes;
    status.somPadraoDisponivel = somPadraoDisponivel;

    for (size_t indice = 0; indice < quantidadeAlarmes; indice++) {
        if (alarmes[indice].ativo) {
            status.quantidadeAtivos++;
        }
    }

    return status;
}

bool obterProximoAlarme(ProximoAlarme& proximo) {
    proximo = ProximoAlarme{};
    struct tm agoraLocal = {};
    if (!obterDataHoraLocal(agoraLocal)) {
        return false;
    }

    time_t instanteAtual = mktime(&agoraLocal);
    time_t melhorInstante = 0;
    const AlarmeCarregado* melhor = nullptr;
    struct tm melhorDataLocal = {};

    for (size_t indice = 0; indice < quantidadeAlarmes; indice++) {
        const AlarmeCarregado& alarme = alarmes[indice];
        if (!alarme.ativo) {
            continue;
        }

        time_t instanteCandidato = 0;
        struct tm candidato = agoraLocal;
        candidato.tm_sec = 0;
        candidato.tm_isdst = -1;
        candidato.tm_hour = alarme.hora;
        candidato.tm_min = alarme.minuto;

        if (alarme.execucaoUnica) {
            candidato.tm_year = alarme.ano - 1900;
            candidato.tm_mon = alarme.mes - 1;
            candidato.tm_mday = alarme.dia;
            instanteCandidato = mktime(&candidato);
            if (instanteCandidato <= instanteAtual) {
                continue;
            }
        } else {
            instanteCandidato = 0;
            for (uint8_t deslocamentoDia = 0; deslocamentoDia < 8; deslocamentoDia++) {
                struct tm ocorrencia = candidato;
                ocorrencia.tm_mday += deslocamentoDia;
                time_t instante = mktime(&ocorrencia);
                if (
                    instante > instanteAtual &&
                    (alarme.diasSemana & (1U << ocorrencia.tm_wday)) != 0
                ) {
                    instanteCandidato = instante;
                    candidato = ocorrencia;
                    break;
                }
            }
            if (instanteCandidato == 0) {
                continue;
            }
        }

        if (
            melhor == nullptr ||
            instanteCandidato < melhorInstante
        ) {
            melhor = &alarme;
            melhorInstante = instanteCandidato;
            melhorDataLocal = candidato;
        }
    }

    if (melhor == nullptr) {
        return false;
    }

    proximo.disponivel = true;
    proximo.hora = melhor->hora;
    proximo.minuto = melhor->minuto;

    if (melhor->execucaoUnica) {
        snprintf(
            proximo.recorrencia,
            sizeof(proximo.recorrencia),
            "%02u/%02u",
            melhor->dia,
            melhor->mes
        );
    } else if (melhor->diasSemana == 0b00111110) {
        strlcpy(proximo.recorrencia, "SEG-SEX", sizeof(proximo.recorrencia));
    } else if (melhor->diasSemana == 0b01000001) {
        strlcpy(proximo.recorrencia, "FIM SEM.", sizeof(proximo.recorrencia));
    } else if (melhor->diasSemana == 0b01111111) {
        strlcpy(proximo.recorrencia, "TODOS", sizeof(proximo.recorrencia));
    } else {
        static constexpr const char* DIAS[] = {
            "DOM", "SEG", "TER", "QUA", "QUI", "SEX", "SÁB"
        };
        strlcpy(
            proximo.recorrencia,
            DIAS[melhorDataLocal.tm_wday],
            sizeof(proximo.recorrencia)
        );
    }

    if (melhor->radioFm) {
        strlcpy(proximo.fonte, "RÁDIO FM", sizeof(proximo.fonte));
    } else if (
        melhor->radioWebUltimaEstacao ||
        melhor->radioId != 0
    ) {
        strlcpy(proximo.fonte, "RÁDIO WEB", sizeof(proximo.fonte));
    } else if (melhor->somDfPlayer != 0) {
        strlcpy(proximo.fonte, "DFPLAYER", sizeof(proximo.fonte));
    } else {
        strlcpy(proximo.fonte, "SOM PADRÃO", sizeof(proximo.fonte));
    }
    return true;
}

namespace {

FonteAlarmeConfiguravel obterFonteConfiguravel(
    const AlarmeCarregado& alarme
) {
    if (alarme.radioFm) {
        return FonteAlarmeConfiguravel::RADIO_FM;
    }
    if (alarme.radioWebUltimaEstacao || alarme.radioId != 0) {
        return FonteAlarmeConfiguravel::RADIO_WEB;
    }
    if (alarme.somDfPlayer != 0) {
        return FonteAlarmeConfiguravel::DFPLAYER;
    }
    return FonteAlarmeConfiguravel::SOM_PADRAO;
}

void copiarConfiguracao(
    const AlarmeCarregado& origem,
    ConfiguracaoAlarme& destino
) {
    destino = ConfiguracaoAlarme{};
    destino.id = origem.id;
    strlcpy(destino.nome, origem.nome.c_str(), sizeof(destino.nome));
    destino.ativo = origem.ativo;
    destino.execucaoUnica = origem.execucaoUnica;
    destino.hora = origem.hora;
    destino.minuto = origem.minuto;
    destino.diasSemana = origem.diasSemana;
    destino.ano = origem.ano;
    destino.mes = origem.mes;
    destino.dia = origem.dia;
    destino.fonte = obterFonteConfiguravel(origem);
    destino.radioId = origem.radioId;
    destino.usarUltimaEstacaoWeb =
        origem.radioWebUltimaEstacao;
    destino.somDfPlayer = origem.somDfPlayer == 0
        ? 1
        : origem.somDfPlayer;
    destino.volume = origem.volume;
    destino.duracaoMinutos = origem.duracaoMinutos;
}

void escreverDiasSemana(JsonArray dias, uint8_t mascara) {
    for (uint8_t indice = 0; indice < 7; indice++) {
        if ((mascara & (1U << indice)) != 0) {
            dias.add(DIAS_SEMANA_CURTOS[indice]);
        }
    }
}

bool dataExecucaoUnicaValida(
    const ConfiguracaoAlarme& configuracao
) {
    if (!configuracao.execucaoUnica) {
        return true;
    }
    if (
        configuracao.ano < 2024 ||
        configuracao.mes < 1 ||
        configuracao.mes > 12 ||
        configuracao.dia < 1
    ) {
        return false;
    }

    static constexpr uint8_t DIAS_POR_MES[] = {
        31, 28, 31, 30, 31, 30,
        31, 31, 30, 31, 30, 31
    };
    uint8_t limite = DIAS_POR_MES[configuracao.mes - 1];
    const bool bissexto =
        configuracao.ano % 400 == 0 ||
        (
            configuracao.ano % 4 == 0 &&
            configuracao.ano % 100 != 0
        );
    if (configuracao.mes == 2 && bissexto) {
        limite = 29;
    }
    return configuracao.dia <= limite;
}

void escreverConfiguracao(
    JsonObject destino,
    const ConfiguracaoAlarme& configuracao
) {
    destino["id"] = configuracao.id;
    destino["nome"] = configuracao.nome;
    destino["ativo"] = configuracao.ativo;

    char horario[6];
    snprintf(
        horario,
        sizeof(horario),
        "%02u:%02u",
        configuracao.hora,
        configuracao.minuto
    );
    destino["horario"] = horario;
    destino["volume"] = configuracao.volume;
    destino["duracaoMinutos"] = configuracao.duracaoMinutos;

    if (configuracao.execucaoUnica) {
        char data[11];
        snprintf(
            data,
            sizeof(data),
            "%04u-%02u-%02u",
            configuracao.ano,
            configuracao.mes,
            configuracao.dia
        );
        destino["data"] = data;
    } else {
        escreverDiasSemana(
            destino["dias"].to<JsonArray>(),
            configuracao.diasSemana
        );
    }

    switch (configuracao.fonte) {
        case FonteAlarmeConfiguravel::RADIO_FM:
            destino["radioFm"] = true;
            break;
        case FonteAlarmeConfiguravel::RADIO_WEB:
            if (configuracao.usarUltimaEstacaoWeb) {
                destino["usarUltimaEstacaoWeb"] = true;
            } else if (configuracao.radioId != 0) {
                destino["radioId"] = configuracao.radioId;
            }
            break;
        case FonteAlarmeConfiguravel::DFPLAYER:
            destino["somDfPlayer"] = configuracao.somDfPlayer;
            break;
        case FonteAlarmeConfiguravel::SOM_PADRAO:
            break;
    }
}

}

size_t listarConfiguracoesAlarmes(
    ConfiguracaoAlarme* destino,
    size_t capacidade
) {
    if (destino == nullptr || capacidade == 0) {
        return 0;
    }

    size_t quantidade = min(quantidadeAlarmes, capacidade);
    for (size_t indice = 0; indice < quantidade; indice++) {
        copiarConfiguracao(alarmes[indice], destino[indice]);
    }
    return quantidade;
}

bool criarConfiguracaoAlarme(ConfiguracaoAlarme& configuracao) {
    if (quantidadeAlarmes >= QUANTIDADE_MAXIMA_ALARMES) {
        return false;
    }

    uint32_t maiorId = 0;
    for (size_t indice = 0; indice < quantidadeAlarmes; indice++) {
        maiorId = max(maiorId, alarmes[indice].id);
    }
    if (maiorId == UINT32_MAX) {
        return false;
    }

    configuracao = ConfiguracaoAlarme{};
    configuracao.id = maiorId + 1;
    configuracao.volume = VOLUME_PADRAO;
    configuracao.duracaoMinutos =
        DURACAO_MAXIMA_ALARME_MINUTOS;
    strlcpy(
        configuracao.nome,
        "Alarme",
        sizeof(configuracao.nome)
    );
    return true;
}

bool salvarConfiguracaoAlarme(
    const ConfiguracaoAlarme& configuracao
) {
    if (
        configuracao.id == 0 ||
        configuracao.nome[0] == '\0' ||
        configuracao.hora > 23 ||
        configuracao.minuto > 59 ||
        configuracao.volume < 1 ||
        configuracao.volume > VOLUME_MAXIMO ||
        configuracao.duracaoMinutos < 1 ||
        configuracao.duracaoMinutos >
            DURACAO_MAXIMA_CONFIGURAVEL_ALARME_MINUTOS ||
        (!configuracao.execucaoUnica && configuracao.diasSemana == 0) ||
        !dataExecucaoUnicaValida(configuracao)
    ) {
        return false;
    }

    JsonDocument documento;
    if (!carregarDocumentoAlarmesParaEdicao(documento)) {
        return false;
    }

    JsonArray lista = documento["alarmes"].as<JsonArray>();
    JsonObject destino;
    for (JsonObject item : lista) {
        if ((item["id"] | 0U) == configuracao.id) {
            destino = item;
            break;
        }
    }

    if (destino.isNull()) {
        if (lista.size() >= QUANTIDADE_MAXIMA_ALARMES) {
            return false;
        }
        destino = lista.add<JsonObject>();
    } else {
        destino.clear();
    }

    escreverConfiguracao(destino, configuracao);
    if (!salvarDocumentoAlarmes(documento)) {
        return false;
    }

    carregarAlarmes();
    return true;
}

bool excluirConfiguracaoAlarme(uint32_t id) {
    if (id == 0) {
        return false;
    }

    JsonDocument documento;
    if (!carregarDocumentoAlarmesParaEdicao(documento)) {
        return false;
    }

    JsonArray lista = documento["alarmes"].as<JsonArray>();
    bool encontrou = false;
    for (size_t indice = 0; indice < lista.size(); indice++) {
        if ((lista[indice]["id"] | 0U) == id) {
            lista.remove(indice);
            encontrou = true;
            break;
        }
    }

    if (!encontrou || !salvarDocumentoAlarmes(documento)) {
        return false;
    }

    carregarAlarmes();
    return true;
}

void prepararEdicaoNomeAlarme(
    EditorNomeAlarme& editor,
    const char* nomeAtual
) {
    memset(editor.texto, ' ', TAMANHO_NOME_ALARME_UI);
    editor.texto[TAMANHO_NOME_ALARME_UI] = '\0';

    const size_t quantidade = min(
        strlen(nomeAtual),
        static_cast<size_t>(TAMANHO_NOME_ALARME_UI)
    );
    for (size_t indice = 0; indice < quantidade; indice++) {
        char caractere = nomeAtual[indice];
        if (caractere >= 'a' && caractere <= 'z') {
            caractere = static_cast<char>(caractere - 'a' + 'A');
        }
        editor.texto[indice] =
            strchr(CARACTERES_NOME_ALARME, caractere) != nullptr
                ? caractere
                : ' ';
    }
    editor.cursor = 0;
}

void alterarCaractereNomeAlarme(EditorNomeAlarme& editor, long passo) {
    const char* encontrado = strchr(
        CARACTERES_NOME_ALARME,
        editor.texto[editor.cursor]
    );
    int atual = encontrado == nullptr
        ? 0
        : static_cast<int>(encontrado - CARACTERES_NOME_ALARME);
    long novo =
        (atual + passo) %
        static_cast<long>(QUANTIDADE_CARACTERES_NOME_ALARME);
    if (novo < 0) {
        novo += QUANTIDADE_CARACTERES_NOME_ALARME;
    }
    editor.texto[editor.cursor] =
        CARACTERES_NOME_ALARME[novo];
}

void montarNomeAlarmeComCursor(
    const EditorNomeAlarme& editor,
    char* destino,
    size_t tamanho
) {
    size_t posicao = 0;
    for (
        uint8_t indice = 0;
        indice < TAMANHO_NOME_ALARME_UI && posicao + 1 < tamanho;
        indice++
    ) {
        if (
            indice == editor.cursor &&
            posicao + 3 < tamanho
        ) {
            destino[posicao++] = '[';
            destino[posicao++] =
                editor.texto[indice] == ' '
                    ? '_'
                    : editor.texto[indice];
            destino[posicao++] = ']';
        } else {
            destino[posicao++] =
                editor.texto[indice] == ' '
                    ? '_'
                    : editor.texto[indice];
        }
    }
    destino[posicao] = '\0';
}

bool finalizarEdicaoNomeAlarme(
    const EditorNomeAlarme& editor,
    char* destino,
    size_t tamanho
) {
    size_t quantidade = TAMANHO_NOME_ALARME_UI;
    while (quantidade > 0 && editor.texto[quantidade - 1] == ' ') {
        quantidade--;
    }

    char nomeFinal[TAMANHO_NOME_ALARME_UI + 1] = {};
    if (quantidade == 0) {
        strlcpy(nomeFinal, "Alarme", sizeof(nomeFinal));
    } else {
        memcpy(nomeFinal, editor.texto, quantidade);
        nomeFinal[quantidade] = '\0';
    }

    if (strcmp(destino, nomeFinal) == 0) {
        return false;
    }

    strlcpy(destino, nomeFinal, tamanho);
    return true;
}
