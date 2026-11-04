#include "src/rede/api_web.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <FFat.h>
#include <WebServer.h>

#include "src/nucleo/alarmes.h"
#include "src/audio/chime.h"
#include "src/nucleo/configuracao.h"
#include "src/audio/dfplayer.h"
#include "src/nucleo/persistencia.h"
#include "src/nucleo/radios.h"

namespace {

void responderErro(
    WebServer& servidor,
    int codigo,
    const char* mensagem
) {
    JsonDocument documento;
    documento["erro"] = mensagem;

    String resposta;
    serializeJson(documento, resposta);

    servidor.send(
        codigo,
        "application/json",
        resposta
    );
}

bool lerCorpoJson(
    WebServer& servidor,
    JsonDocument& documento
) {
    if (!servidor.hasArg("plain")) {
        responderErro(servidor, 400, "Dados não enviados");
        return false;
    }

    DeserializationError erro =
        deserializeJson(documento, servidor.arg("plain"));

    if (erro || !documento.is<JsonObject>()) {
        responderErro(servidor, 400, "JSON inválido");
        return false;
    }

    return true;
}

bool copiarDadosAlarme(
    JsonObject destino,
    JsonObjectConst origem,
    uint32_t id
) {
    JsonVariantConst arquivo = origem["arquivo"];
    JsonVariantConst radioId = origem["radioId"];
    JsonVariantConst radioFm = origem["radioFm"];
    JsonVariantConst ultimaEstacaoWeb =
        origem["usarUltimaEstacaoWeb"];
    JsonVariantConst somDfPlayer = origem["somDfPlayer"];
    JsonVariantConst duracaoMinutos = origem["duracaoMinutos"];
    bool usaRadioFm =
        radioFm.is<bool>() && radioFm.as<bool>();
    bool usaUltimaEstacaoWeb =
        ultimaEstacaoWeb.is<bool>() &&
        ultimaEstacaoWeb.as<bool>();
    bool possuiDias = origem["dias"].is<JsonArrayConst>();
    bool possuiData = origem["data"].is<const char*>();

    if (
        possuiDias == possuiData ||
        (
            !arquivo.isNull()
        ) ||
        (
            !radioId.isNull() &&
            (
                !radioId.is<uint32_t>() ||
                radioId.as<uint32_t>() == 0
            )
        ) ||
        (
            !radioFm.isNull() &&
            (!radioFm.is<bool>() || !usaRadioFm)
        ) ||
        (
            !ultimaEstacaoWeb.isNull() &&
            (
                !ultimaEstacaoWeb.is<bool>() ||
                !usaUltimaEstacaoWeb
            )
        ) ||
        (
            !somDfPlayer.isNull() &&
            (
                !somDfPlayer.is<int>() ||
                somDfPlayer.as<int>() < 1 ||
                somDfPlayer.as<int>() > 255
            )
        ) ||
        (
            !duracaoMinutos.isNull() &&
            (
                !duracaoMinutos.is<int>() ||
                duracaoMinutos.as<int>() < 1 ||
                duracaoMinutos.as<int>() >
                    DURACAO_MAXIMA_CONFIGURAVEL_ALARME_MINUTOS
            )
        ) ||
        (
            static_cast<uint8_t>(usaRadioFm) +
            static_cast<uint8_t>(radioId.is<uint32_t>()) +
            static_cast<uint8_t>(usaUltimaEstacaoWeb) +
            static_cast<uint8_t>(somDfPlayer.is<int>()) > 1
        ) ||
        (
            !origem["ativo"].isNull() &&
            !origem["ativo"].is<bool>()
        )
    ) {
        return false;
    }

    destino["id"] = id;
    destino["nome"] = origem["nome"];
    destino["ativo"] =
        origem["ativo"].is<bool>()
            ? origem["ativo"].as<bool>()
            : true;
    destino["horario"] = origem["horario"];
    destino["volume"] = origem["volume"];

    if (possuiDias) {
        JsonArray diasDestino = destino["dias"].to<JsonArray>();

        for (JsonVariantConst dia : origem["dias"].as<JsonArrayConst>()) {
            diasDestino.add(dia);
        }
    } else {
        destino["data"] = origem["data"];
    }

    if (radioId.is<uint32_t>()) {
        destino["radioId"] = radioId;
    }

    if (usaRadioFm) {
        destino["radioFm"] = true;
    }

    if (usaUltimaEstacaoWeb) {
        destino["usarUltimaEstacaoWeb"] = true;
    }

    if (somDfPlayer.is<int>()) {
        destino["somDfPlayer"] = somDfPlayer;
    }

    if (duracaoMinutos.is<int>()) {
        destino["duracaoMinutos"] = duracaoMinutos;
    }

    return true;
}

bool obterIdRequisitado(
    WebServer& servidor,
    uint32_t& id
) {
    if (!servidor.hasArg("id")) {
        responderErro(servidor, 400, "ID não informado");
        return false;
    }

    unsigned long valor = servidor.arg("id").toInt();

    if (valor == 0) {
        responderErro(servidor, 400, "ID inválido");
        return false;
    }

    id = static_cast<uint32_t>(valor);
    return true;
}

bool salvarERecarregar(
    WebServer& servidor,
    JsonDocument& documento,
    int codigoSucesso
) {
    if (!documentoAlarmesValido(documento)) {
        responderErro(servidor, 400, "Dados do alarme inválidos");
        return false;
    }

    if (!salvarDocumentoAlarmes(documento)) {
        responderErro(servidor, 500, "Falha ao salvar os alarmes");
        return false;
    }

    carregarAlarmes();
    servidor.send(
        codigoSucesso,
        "application/json",
        "{\"sucesso\":true}"
    );

    return true;
}

}

void responderListaAlarmes(WebServer& servidor) {
    JsonDocument documento;

    if (!carregarDocumentoAlarmesParaEdicao(documento)) {
        responderErro(servidor, 500, "Falha ao ler os alarmes");
        return;
    }

    String resposta;
    serializeJson(documento, resposta);

    servidor.send(
        200,
        "application/json",
        resposta
    );
}

void adicionarAlarmePelaApi(WebServer& servidor) {
    JsonDocument requisicao;

    if (!lerCorpoJson(servidor, requisicao)) {
        return;
    }

    JsonDocument documento;

    if (!carregarDocumentoAlarmesParaEdicao(documento)) {
        responderErro(servidor, 500, "Falha ao ler os alarmes");
        return;
    }

    JsonArray alarmes = documento["alarmes"].as<JsonArray>();

    if (alarmes.size() >= QUANTIDADE_MAXIMA_ALARMES) {
        responderErro(servidor, 409, "Limite de alarmes atingido");
        return;
    }

    uint32_t maiorId = 0;

    for (JsonObject alarme : alarmes) {
        maiorId = max(maiorId, alarme["id"].as<uint32_t>());
    }

    if (maiorId == UINT32_MAX) {
        responderErro(servidor, 409, "Não há ID disponível");
        return;
    }

    JsonObject novo = alarmes.add<JsonObject>();

    if (
        !copiarDadosAlarme(
            novo,
            requisicao.as<JsonObjectConst>(),
            maiorId + 1
        )
    ) {
        responderErro(servidor, 400, "Dados do alarme inválidos");
        return;
    }

    salvarERecarregar(servidor, documento, 201);
}

void atualizarAlarmePelaApi(WebServer& servidor) {
    uint32_t id;

    if (!obterIdRequisitado(servidor, id)) {
        return;
    }

    JsonDocument requisicao;

    if (!lerCorpoJson(servidor, requisicao)) {
        return;
    }

    JsonDocument documento;

    if (!carregarDocumentoAlarmesParaEdicao(documento)) {
        responderErro(servidor, 500, "Falha ao ler os alarmes");
        return;
    }

    JsonArray alarmes = documento["alarmes"].as<JsonArray>();
    int indiceEncontrado = -1;

    for (size_t indice = 0; indice < alarmes.size(); indice++) {
        if ((alarmes[indice]["id"] | 0) == id) {
            indiceEncontrado = static_cast<int>(indice);
            break;
        }
    }

    if (indiceEncontrado < 0) {
        responderErro(servidor, 404, "Alarme não encontrado");
        return;
    }

    JsonVariant destino = alarmes[indiceEncontrado];
    destino.clear();
    JsonObject alarme = destino.to<JsonObject>();

    if (
        !copiarDadosAlarme(
            alarme,
            requisicao.as<JsonObjectConst>(),
            id
        )
    ) {
        responderErro(servidor, 400, "Dados do alarme inválidos");
        return;
    }

    salvarERecarregar(servidor, documento, 200);
}

void excluirAlarmePelaApi(WebServer& servidor) {
    uint32_t id;

    if (!obterIdRequisitado(servidor, id)) {
        return;
    }

    JsonDocument documento;

    if (!carregarDocumentoAlarmesParaEdicao(documento)) {
        responderErro(servidor, 500, "Falha ao ler os alarmes");
        return;
    }

    JsonArray alarmes = documento["alarmes"].as<JsonArray>();
    bool encontrou = false;

    for (size_t indice = 0; indice < alarmes.size(); indice++) {
        if ((alarmes[indice]["id"] | 0) == id) {
            alarmes.remove(indice);
            encontrou = true;
            break;
        }
    }

    if (!encontrou) {
        responderErro(servidor, 404, "Alarme não encontrado");
        return;
    }

    salvarERecarregar(servidor, documento, 200);
}


void responderRadiosParaAlarmes(WebServer& servidor) {
    JsonDocument documento;
    JsonArray radios = documento.to<JsonArray>();
    int quantidade = obterQuantidadeRadios();

    for (int indice = 0; indice < quantidade; indice++) {
        const Radio* radio = obterRadio(indice);

        if (radio == nullptr) {
            continue;
        }

        JsonObject item = radios.add<JsonObject>();
        item["id"] = radio->id;
        item["nome"] = radio->nome;
    }

    String resposta;
    serializeJson(documento, resposta);
    servidor.send(200, "application/json", resposta);
}

namespace {

void responderErroChime(
    WebServer& servidor,
    int codigo,
    const char* mensagem
) {
    if (DEBUG_CHIME) {
        Serial.printf(
            "CHIME DEBUG API erro HTTP %d: %s.\n",
            codigo,
            mensagem
        );
    }

    JsonDocument documento;
    documento["erro"] = mensagem;
    String resposta;
    serializeJson(documento, resposta);
    servidor.send(codigo, "application/json", resposta);
}

void enviarConfiguracao(WebServer& servidor) {
    ConfiguracaoChime configuracao = obterConfiguracaoChime();
    EstadoDfPlayer estado = obterEstadoDfPlayer();
    JsonDocument documento;
    documento["ativo"] = configuracao.ativo;
    documento["som"] = configuracao.som;
    documento["volume"] = configuracao.volume;
    documento["intervaloMinutos"] = configuracao.intervaloMinutos;
    documento["silencioNoturno"] = configuracao.silencioNoturno;
    documento["inicioSilencioHora"] = configuracao.inicioSilencioHora;
    documento["fimSilencioHora"] = configuracao.fimSilencioHora;
    documento["executando"] =
        estado.uso == UsoDfPlayer::CHIME &&
        (
            estado.fase == FaseDfPlayer::INICIANDO ||
            estado.fase == FaseDfPlayer::TOCANDO
        );

    String resposta;
    serializeJson(documento, resposta);
    servidor.send(200, "application/json", resposta);
}

}

void responderConfiguracaoChime(WebServer& servidor) {
    enviarConfiguracao(servidor);
}

void atualizarConfiguracaoChime(WebServer& servidor) {
    if (!servidor.hasArg("plain")) {
        responderErroChime(servidor, 400, "Dados não enviados");
        return;
    }

    JsonDocument documento;
    DeserializationError erro =
        deserializeJson(documento, servidor.arg("plain"));
    if (erro || !documento.is<JsonObject>()) {
        responderErroChime(servidor, 400, "JSON inválido");
        return;
    }

    JsonObjectConst origem = documento.as<JsonObjectConst>();
    JsonVariantConst ativo = origem["ativo"];
    JsonVariantConst som = origem["som"];
    JsonVariantConst volume = origem["volume"];
    JsonVariantConst intervalo = origem["intervaloMinutos"];
    JsonVariantConst silencioNoturno = origem["silencioNoturno"];
    JsonVariantConst inicioSilencio = origem["inicioSilencioHora"];
    JsonVariantConst fimSilencio = origem["fimSilencioHora"];
    ConfiguracaoChime configuracaoAtual = obterConfiguracaoChime();
    int numeroSom = som | -1;
    int nivelVolume = volume | -1;
    int intervaloMinutos = intervalo.isNull()
        ? configuracaoAtual.intervaloMinutos
        : intervalo.as<int>();
    bool silencioAtivo = silencioNoturno.isNull()
        ? configuracaoAtual.silencioNoturno
        : silencioNoturno.as<bool>();
    int inicioSilencioHora = inicioSilencio.isNull()
        ? configuracaoAtual.inicioSilencioHora
        : inicioSilencio.as<int>();
    int fimSilencioHora = fimSilencio.isNull()
        ? configuracaoAtual.fimSilencioHora
        : fimSilencio.as<int>();

    if (
        !ativo.is<bool>() ||
        !som.is<int>() || numeroSom < 1 || numeroSom > 255 ||
        !volume.is<int>() ||
        nivelVolume < 1 || nivelVolume > VOLUME_MAXIMO ||
        (
            !intervalo.isNull() &&
            !intervalo.is<int>()
        ) ||
        intervaloMinutos < 1 || intervaloMinutos > 60 ||
        (
            !silencioNoturno.isNull() &&
            !silencioNoturno.is<bool>()
        ) ||
        (
            !inicioSilencio.isNull() &&
            !inicioSilencio.is<int>()
        ) ||
        inicioSilencioHora < 0 || inicioSilencioHora > 23 ||
        (
            !fimSilencio.isNull() &&
            !fimSilencio.is<int>()
        ) ||
        fimSilencioHora < 0 || fimSilencioHora > 23
    ) {
        responderErroChime(servidor, 400, "Configuração de chime inválida");
        return;
    }

    if (DEBUG_CHIME) {
        Serial.printf(
            "CHIME DEBUG API PUT: ativo=%u som=%03d volume=%d/%u "
            "intervalo=%d min.\n",
            ativo.as<bool>() ? 1U : 0U,
            numeroSom,
            nivelVolume,
            static_cast<unsigned>(VOLUME_MAXIMO),
            intervaloMinutos
        );
    }

    CatalogoSonsDfPlayer catalogo = obterCatalogoSonsDfPlayer();
    if (
        ativo.as<bool>() &&
        (!catalogo.disponivel || numeroSom > catalogo.quantidade)
    ) {
        responderErroChime(
            servidor,
            409,
            "O som selecionado não está disponível no DFPlayer"
        );
        return;
    }

    ConfiguracaoChime configuracao;
    configuracao.ativo = ativo.as<bool>();
    configuracao.som = static_cast<uint8_t>(numeroSom);
    configuracao.volume = static_cast<uint8_t>(nivelVolume);
    configuracao.intervaloMinutos =
        static_cast<uint8_t>(intervaloMinutos);
    configuracao.silencioNoturno = silencioAtivo;
    configuracao.inicioSilencioHora =
        static_cast<uint8_t>(inicioSilencioHora);
    configuracao.fimSilencioHora =
        static_cast<uint8_t>(fimSilencioHora);

    if (!salvarConfiguracaoChime(configuracao)) {
        responderErroChime(servidor, 500, "Falha ao salvar o chime");
        return;
    }

    enviarConfiguracao(servidor);
}

void reproduzirPreviaChime(WebServer& servidor) {
    if (!servidor.hasArg("plain")) {
        responderErroChime(servidor, 400, "Dados não enviados");
        return;
    }

    JsonDocument documento;
    DeserializationError erro =
        deserializeJson(documento, servidor.arg("plain"));
    JsonVariantConst som = documento["som"];
    JsonVariantConst volume = documento["volume"];
    int numeroSom = som | -1;
    int nivelVolume = volume | -1;

    if (
        erro || !documento.is<JsonObject>() ||
        !som.is<int>() || numeroSom < 1 || numeroSom > 255 ||
        !volume.is<int>() ||
        nivelVolume < 1 || nivelVolume > VOLUME_MAXIMO
    ) {
        responderErroChime(servidor, 400, "Dados da prévia inválidos");
        return;
    }

    if (DEBUG_CHIME) {
        Serial.printf(
            "CHIME DEBUG API PREVIEW: som=%03d volume=%d/%u.\n",
            numeroSom,
            nivelVolume,
            static_cast<unsigned>(VOLUME_MAXIMO)
        );
    }

    CatalogoSonsDfPlayer catalogo = obterCatalogoSonsDfPlayer();
    if (!catalogo.disponivel || numeroSom > catalogo.quantidade) {
        responderErroChime(
            servidor,
            409,
            "O som selecionado não está disponível no DFPlayer"
        );
        return;
    }

    EstadoDfPlayer estado = obterEstadoDfPlayer();
    const bool reproduzindo =
        estado.fase == FaseDfPlayer::INICIANDO ||
        estado.fase == FaseDfPlayer::TOCANDO;

    if (reproduzindo && estado.uso != UsoDfPlayer::PREVIA) {
        responderErroChime(
            servidor,
            409,
            "O DFPlayer está ocupado com outra reprodução"
        );
        return;
    }

    if (reproduzindo) {
        pararDfPlayer();
    }

    if (!reproduzirSomDfPlayer(
        static_cast<uint8_t>(numeroSom),
        static_cast<uint8_t>(nivelVolume),
        UsoDfPlayer::PREVIA
    )) {
        responderErroChime(servidor, 503, "Falha ao iniciar a prévia");
        return;
    }

    servidor.send(
        200,
        "application/json",
        "{\"sucesso\":true}"
    );
    if (DEBUG_CHIME) {
        Serial.println("CHIME DEBUG API PREVIEW: comando aceito.");
    }
}

void responderCatalogoSonsDfPlayer(WebServer& servidor) {
    CatalogoSonsDfPlayer catalogo = obterCatalogoSonsDfPlayer();

    servidor.setContentLength(CONTENT_LENGTH_UNKNOWN);
    servidor.send(200, "application/json", "");

    char cabecalho[224];
    snprintf(
        cabecalho,
        sizeof(cabecalho),
        "{\"disponivel\":%s,\"pasta\":%u,\"quantidade\":%u,"
        "\"contagemPasta\":%d,\"contagemCartao\":%d,"
        "\"contagensDivergentes\":%s,\"sons\":[",
        catalogo.disponivel ? "true" : "false",
        static_cast<unsigned>(PASTA_SONS_DFPLAYER),
        static_cast<unsigned>(catalogo.quantidade),
        catalogo.quantidadeInformadaPasta,
        catalogo.quantidadeInformadaCartao,
        catalogo.contagensDivergentes ? "true" : "false"
    );
    servidor.sendContent(cabecalho);

    for (uint16_t numero = 1; numero <= catalogo.quantidade; numero++) {
        SomDfPlayer som;
        if (!obterSomDfPlayer(static_cast<uint8_t>(numero), som)) {
            continue;
        }

        char item[96];
        snprintf(
            item,
            sizeof(item),
            "%s{\"id\":%u,\"arquivo\":\"%s\",\"nome\":\"%s\"}",
            numero == 1 ? "" : ",",
            static_cast<unsigned>(som.numero),
            som.arquivo,
            som.nome
        );
        servidor.sendContent(item);
    }

    servidor.sendContent("]}");
}

void responderListaRadios(WebServer& servidor) {
    OrigemArquivoRadios origem;

    // Libera o documento de validação antes de transmitir o arquivo.
    {
        JsonDocument documento;

        origem =
            carregarDocumentoRadiosPersistido(documento);
    }

    if (origem == OrigemArquivoRadios::NENHUM_VALIDO) {
        servidor.send(
            200,
            "application/json",
            "[]"
        );

        return;
    }

    const char* caminho =
        origem == OrigemArquivoRadios::ATIVO
            ? CAMINHO_RADIOS_ATIVO
            : CAMINHO_RADIOS_BACKUP;

    File arquivo = FFat.open(caminho, FILE_READ);

    if (!arquivo) {
        servidor.send(
            200,
            "application/json",
            "[]"
        );

        return;
    }

    servidor.streamFile(
        arquivo,
        "application/json"
    );

    arquivo.close();
}

void adicionarRadioPelaApi(WebServer& servidor) {
    if (!servidor.hasArg("plain")) {
        servidor.send(
            400,
            "application/json",
            "{\"erro\":\"Dados não enviados\"}"
        );

        return;
    }

    JsonDocument novaRadio;

    DeserializationError erro =
        deserializeJson(
            novaRadio,
            servidor.arg("plain")
        );

    if (erro) {
        servidor.send(
            400,
            "application/json",
            "{\"erro\":\"JSON inválido\"}"
        );

        return;
    }

    const char* nome = novaRadio["nome"];
    const char* url = novaRadio["url"];
    int estrelas = novaRadio["estrelas"] | 0;

    if (
        !dadosRadioValidos(nome, url) ||
        estrelas < 1 ||
        estrelas > 5
    ) {
        servidor.send(
            400,
            "application/json",
            "{\"erro\":\"Dados inválidos\"}"
        );

        return;
    }

    JsonDocument documento;

    if (!carregarDocumentoRadiosParaEdicao(documento)) {
        servidor.send(
            500,
            "application/json",
            "{\"erro\":\"Falha ao ler as rádios\"}"
        );

        return;
    }

    JsonArray radios = documento.as<JsonArray>();

    if (radios.size() >= QUANTIDADE_MAXIMA_RADIOS) {
        servidor.send(
            409,
            "application/json",
            "{\"erro\":\"Limite de rádios atingido\"}"
        );

        return;
    }

    unsigned long maiorId = 0;

    for (JsonObject radio : radios) {
        unsigned long id = radio["id"] | 0;

        if (id > maiorId) {
            maiorId = id;
        }
    }

    JsonObject radio = radios.add<JsonObject>();

    radio["id"] = maiorId + 1;
    radio["nome"] = nome;
    radio["url"] = url;
    radio["estrelas"] = estrelas;

    if (!salvarDocumentoRadios(documento)) {
        servidor.send(
            500,
            "application/json",
            "{\"erro\":\"Falha ao salvar a rádio\"}"
        );

        return;
    }

    carregarRadios();

    servidor.send(
        201,
        "application/json",
        "{\"sucesso\":true}"
    );
}

void excluirRadioPelaApi(WebServer& servidor) {
    if (!servidor.hasArg("id")) {
        servidor.send(
            400,
            "application/json",
            "{\"erro\":\"ID não informado\"}"
        );

        return;
    }

    unsigned long idProcurado =
        servidor.arg("id").toInt();

    JsonDocument documento;

    if (!carregarDocumentoRadiosParaEdicao(documento)) {
        servidor.send(
            500,
            "application/json",
            "{\"erro\":\"Falha ao ler as rádios\"}"
        );

        return;
    }

    JsonArray radios = documento.as<JsonArray>();

    bool encontrou = false;

    for (
        size_t indice = 0;
        indice < radios.size();
        indice++
    ) {
        unsigned long id = radios[indice]["id"] | 0;

        if (id == idProcurado) {
            radios.remove(indice);
            encontrou = true;

            break;
        }
    }

    if (!encontrou) {
        servidor.send(
            404,
            "application/json",
            "{\"erro\":\"Rádio não encontrada\"}"
        );

        return;
    }

    if (radios.size() == 0) {
        servidor.send(
            409,
            "application/json",
            "{\"erro\":\"O rádio precisa manter ao menos uma estação\"}"
        );

        return;
    }

    if (!salvarDocumentoRadios(documento)) {
        servidor.send(
            500,
            "application/json",
            "{\"erro\":\"Falha ao salvar as alterações\"}"
        );

        return;
    }

    carregarRadios();

    servidor.send(
        200,
        "application/json",
        "{\"sucesso\":true}"
    );
}
