#include "src/rede/api_web.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <FFat.h>
#include <WebServer.h>
#include <esp_heap_caps.h>
#include <cstdlib>
#include <memory>

#include "src/nucleo/alarmes.h"
#include "src/audio/chime.h"
#include "src/nucleo/configuracao.h"
#include "src/nucleo/configuracoes_usuario.h"
#include "src/audio/dfplayer.h"
#include "src/nucleo/persistencia.h"
#include "src/nucleo/radios.h"
#include "src/rede/previsao_clima.h"
#include "src/nucleo/relogio.h"
#include "src/render/display_radio.h"
#include "src/render/google_weather_v4.h"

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

bool lerCorHexadecimal(JsonVariantConst valor, uint32_t& rgb) {
    const JsonString cor = valor.as<JsonString>();
    if (cor.size() != 7 || cor.c_str()[0] != '#') {
        return false;
    }

    rgb = 0;
    for (size_t indice = 1; indice < cor.size(); ++indice) {
        const char caractere = cor.c_str()[indice];
        uint8_t digito;
        if (caractere >= '0' && caractere <= '9') {
            digito = caractere - '0';
        } else if (caractere >= 'a' && caractere <= 'f') {
            digito = caractere - 'a' + 10;
        } else if (caractere >= 'A' && caractere <= 'F') {
            digito = caractere - 'A' + 10;
        } else {
            return false;
        }
        rgb = (rgb << 4) | digito;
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
    JsonVariantConst ultimaEstacaoWeb =
        origem["usarUltimaEstacaoWeb"];
    JsonVariantConst somDfPlayer = origem["somDfPlayer"];
    JsonVariantConst duracaoMinutos = origem["duracaoMinutos"];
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

void responderAparenciaRelogio(WebServer& servidor) {
    const AparenciaRelogio aparencia = carregarAparenciaRelogio();
    JsonDocument documento;
    documento["schemaVersion"] = 1;
    JsonObject cores = documento["colors"].to<JsonObject>();
    for (size_t indice = 0; indice < QUANTIDADE_CORES_APARENCIA; ++indice) {
        char cor[8];
        snprintf(cor, sizeof(cor), "#%06lX",
            static_cast<unsigned long>(aparencia.cores[indice]));
        cores[CAMPOS_APARENCIA_RELOGIO[indice].nome] = String(cor);
    }
    JsonObject fontes = documento["fonts"].to<JsonObject>();
    fontes["smallWeight"] = aparencia.fontes.textosPequenos;
    fontes["clockWeight"] = aparencia.fontes.horasMinutos;
    fontes["clockFamily"] = aparencia.familiaHorario == FamiliaHorarioRelogio::ORBITRON
        ? "orbitron" : "notoSans";
    fontes["clockSize"] = aparencia.tamanhoHorario;

    JsonObject iconesClima = documento["weatherIcons"].to<JsonObject>();
    JsonObject googleV4 = iconesClima["googleV4"].to<JsonObject>();
    for (size_t i = 0; i < QUANTIDADE_COMPONENTES_V4; ++i) {
        const char* chave = COMPONENTES_CLIMA_V4[i];
        const uint32_t rgb = aparencia.iconesClima.coresV4[i];
        if (rgb == COR_ORIGINAL_V4) {
            googleV4[chave] = nullptr;
        } else {
            char cor[8];
            snprintf(cor, sizeof(cor), "#%06lX", static_cast<unsigned long>(rgb));
            googleV4[chave] = String(cor);
        }
    }

    String resposta;
    serializeJson(documento, resposta);
    servidor.sendHeader("Cache-Control", "no-store");
    servidor.send(200, "application/json", resposta);
}

namespace {

bool lerAparenciaIconesClima(JsonObjectConst dados, AparenciaIconesClima& tema) {
    const bool possuiBibliotecaLegada = dados.containsKey("library");
    if (dados.size() != 1U + possuiBibliotecaLegada) {
        return false;
    }
    const JsonObjectConst cores = dados["googleV4"].as<JsonObjectConst>();
    if (cores.size() != QUANTIDADE_COMPONENTES_V4) {
        return false;
    }
    for (size_t i = 0; i < QUANTIDADE_COMPONENTES_V4; ++i) {
        const char* chave = COMPONENTES_CLIMA_V4[i];
        if (!cores.containsKey(chave)) {
            return false;
        }
        if (cores[chave].isNull()) {
            tema.coresV4[i] = COR_ORIGINAL_V4;
        } else if (!lerCorHexadecimal(cores[chave], tema.coresV4[i])) {
            return false;
        }
    }
    return true;
}

bool lerAparenciaRelogio(WebServer& servidor, JsonObjectConst tema, AparenciaRelogio& aparencia) {
    const JsonVariantConst versao = tema["schemaVersion"];
    const JsonObjectConst cores = tema["colors"].as<JsonObjectConst>();
    const bool possuiFontes = tema.containsKey("fonts");
    const bool possuiIcones = tema.containsKey("weatherIcons");
    const bool possuiCorSegundos =
        cores.containsKey(CAMPOS_APARENCIA_RELOGIO[SEGUNDOS_RELOGIO].nome);
    constexpr char COR_HORAS_MINUTOS_LEGADA[] = "COR_RELOGIO_HORAS_MINUTOS";
    const bool corHorarioLegada = cores.containsKey(COR_HORAS_MINUTOS_LEGADA);
    size_t tintasLegadas = 0;
    for (const char* nome : {"WEATHER_INK_TEXT", "WEATHER_INK_AMBER", "WEATHER_INK_ACCENT"}) {
        tintasLegadas += cores.containsKey(nome);
    }
    if (tema.size() != 2U + possuiFontes + possuiIcones ||
        !versao.is<int>() || versao.as<int>() != 1 ||
        cores.size() != QUANTIDADE_CORES_APARENCIA + tintasLegadas - !possuiCorSegundos - corHorarioLegada ||
        (corHorarioLegada &&
         (cores.containsKey(CAMPOS_APARENCIA_RELOGIO[HORAS_RELOGIO].nome) ||
          cores.containsKey(CAMPOS_APARENCIA_RELOGIO[MINUTOS_RELOGIO].nome)))) {
        responderErro(servidor, 400, "Formato ou versão de tema inválido");
        return false;
    }

    if (possuiFontes) {
        const JsonObjectConst fontes = tema["fonts"].as<JsonObjectConst>();
        const bool possuiPesoPequena = fontes.containsKey("smallWeight");
        const bool possuiPesoHorario = fontes.containsKey("clockWeight");
        const bool possuiFamilia = fontes.containsKey("clockFamily");
        const bool possuiTamanho = fontes.containsKey("clockSize");
        const char* familia = possuiFamilia
            ? fontes["clockFamily"].as<const char*>() : "notoSans";
        const int pesoPequena = possuiPesoPequena
            ? fontes["smallWeight"].as<int>() : PESO_FONTE_RELOGIO_PADRAO;
        const int pesoHorario = possuiPesoHorario
            ? fontes["clockWeight"].as<int>() : PESO_FONTE_RELOGIO_PADRAO;
        if (fontes.isNull() ||
            fontes.size() != static_cast<size_t>(possuiPesoPequena + possuiPesoHorario +
                possuiFamilia + possuiTamanho) ||
            (possuiPesoPequena && !fontes["smallWeight"].is<int>()) ||
            (possuiPesoHorario && !fontes["clockWeight"].is<int>()) ||
            !pesoFonteRelogioValido(pesoPequena) ||
            !pesoFonteRelogioValido(pesoHorario)) {
            responderErro(servidor, 400, "Pesos das fontes inválidos");
            return false;
        }
        aparencia.fontes.textosPequenos = static_cast<uint16_t>(pesoPequena);
        aparencia.fontes.horasMinutos = static_cast<uint16_t>(pesoHorario);
        if (familia != nullptr && strcmp(familia, "orbitron") == 0) {
            aparencia.familiaHorario = FamiliaHorarioRelogio::ORBITRON;
        } else if (familia == nullptr || strcmp(familia, "notoSans") != 0) {
            responderErro(servidor, 400, "Família tipográfica do horário inválida");
            return false;
        }
        const JsonVariantConst tamanho = fontes["clockSize"];
        if (possuiTamanho && (!tamanho.is<uint32_t>() ||
            !tamanhoHorarioValido(aparencia.familiaHorario, tamanho.as<uint32_t>()))) {
            responderErro(servidor, 400, "Tamanho inválido para a fonte do horário");
            return false;
        }
        aparencia.tamanhoHorario = possuiTamanho
            ? tamanho.as<uint32_t>() : tamanhoHorarioPadrao(aparencia.familiaHorario);
    }
    for (size_t indice = 0; indice < QUANTIDADE_CORES_APARENCIA; ++indice) {
        if (indice == SEGUNDOS_RELOGIO && !possuiCorSegundos) {
            aparencia.cores[indice] = aparencia.cores[INFORMACOES_SECUNDARIAS_RELOGIO];
            continue;
        }
        if (indice == MINUTOS_RELOGIO && corHorarioLegada) {
            aparencia.cores[indice] = aparencia.cores[HORAS_RELOGIO];
            continue;
        }
        const char* nome = indice == HORAS_RELOGIO && corHorarioLegada
            ? COR_HORAS_MINUTOS_LEGADA : CAMPOS_APARENCIA_RELOGIO[indice].nome;
        if (!lerCorHexadecimal(cores[nome], aparencia.cores[indice])) {
            responderErro(servidor, 400, "Informe as cores do tema no formato #RRGGBB");
            return false;
        }
    }

    if (possuiIcones && !lerAparenciaIconesClima(
            tema["weatherIcons"].as<JsonObjectConst>(), aparencia.iconesClima)) {
        responderErro(servidor, 400, "Configuração da biblioteca meteorológica inválida");
        return false;
    }
    return true;
}

} // namespace

void atualizarAparenciaRelogioPelaApi(WebServer& servidor) {
    constexpr size_t TAMANHO_MAXIMO_JSON_APARENCIA = 1536;
    if (servidor.arg("plain").length() > TAMANHO_MAXIMO_JSON_APARENCIA) {
        responderErro(servidor, 413, "JSON de aparência muito grande");
        return;
    }

    JsonDocument documento;
    if (!lerCorpoJson(servidor, documento)) {
        return;
    }

    AparenciaRelogio aparencia{};
    if (!lerAparenciaRelogio(servidor, documento.as<JsonObjectConst>(), aparencia)) {
        return;
    }

    if (!documento.containsKey("weatherIcons")) {
        aparencia.iconesClima = carregarAparenciaRelogio().iconesClima;
    }
    if (!salvarAparenciaRelogio(aparencia)) {
        responderErro(servidor, 500, "Falha ao salvar a aparência");
        return;
    }

    configurarAparenciaRelogioTft(aparencia);
    // O editor original exige applyOnRestart=true. A paleta é persistente
    // e também já foi encaminhada ao TFT para aplicação imediata.
    servidor.send(
        200,
        "application/json",
        "{\"saved\":true,\"applyOnRestart\":true,\"appliedImmediately\":true}"
    );
}

void responderGaleriaGoogleV4(WebServer& servidor) {
    if (servidor.arg("plain").length() > 1536) {
        responderErro(servidor, 413, "JSON de aparência muito grande");
        return;
    }
    JsonDocument documento;
    AparenciaRelogio tema{};
    if (!lerCorpoJson(servidor, documento) ||
        !lerAparenciaRelogio(servidor, documento.as<JsonObjectConst>(), tema)) {
        return;
    }
    constexpr size_t PIXELS = LARGURA_GOOGLE_WEATHER_V4 * ALTURA_GOOGLE_WEATHER_V4;
    constexpr size_t QUANTIDADE = static_cast<size_t>(IconeGoogleV4::QUANTIDADE);
    std::unique_ptr<uint16_t, decltype(&free)> imagem(
        static_cast<uint16_t*>(heap_caps_malloc(PIXELS * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)), free);
    if (!imagem) {
        responderErro(servidor, 503, "Prévia dos ícones indisponível");
        return;
    }
    String nomes;
    for (size_t indice = 0; indice < QUANTIDADE; ++indice) {
        if (indice != 0) nomes += ',';
        nomes += nomeIconeGoogleV4(static_cast<IconeGoogleV4>(indice));
    }
    servidor.sendHeader("X-Weather-Icons", nomes);
    servidor.sendHeader("Cache-Control", "no-store");
    servidor.setContentLength(QUANTIDADE * PIXELS * sizeof(uint16_t));
    servidor.send(200, "application/octet-stream", "");
    const uint16_t fundo = corRgb565(tema.cores[FUNDO_RELOGIO]);
    for (size_t indice = 0; indice < QUANTIDADE && servidor.client().connected(); ++indice) {
        PintorGoogleV4 pintor(static_cast<IconeGoogleV4>(indice));
        for (size_t linha = 0; linha < ALTURA_GOOGLE_WEATHER_V4; ++linha) {
            pintor.comporLinha(linha, imagem.get() + linha * LARGURA_GOOGLE_WEATHER_V4, fundo, tema.iconesClima);
        }
        servidor.sendContent(reinterpret_cast<const char*>(imagem.get()), PIXELS * sizeof(uint16_t));
    }
}

#if RADIO_UI_TFT_POC
namespace {

constexpr const char* ICONES_LAYOUT_OBSOLETOS[] = {
    "monitoring", "equalizer", "audio_file", "code", "storage", "data_usage"
};

void escreverLayoutRelogio(JsonObject destino, const LayoutRelogio& layout, bool radio) {
    destino["schemaVersion"] = 1;
    JsonObject tela = destino["display"].to<JsonObject>();
    tela["width"] = TFT_LARGURA;
    tela["height"] = TFT_ALTURA;
    JsonObject elementos = destino["elements"].to<JsonObject>();
    for (uint8_t indice = 0; indice < quantidadeElementosLayout(radio); ++indice) {
        const auto id = elementoLayoutPorIndice(indice, radio);
        const auto& posicao = layout.elementos[id];
        const auto& descritor = descritorLayoutRelogio(id);
        JsonObject elemento = elementos[descritor.id].to<JsonObject>();
        elemento["x"] = nullptr;
        elemento["y"] = nullptr;
        if (posicao.x >= 0) {
            elemento["x"] = posicao.x;
        }
        if (posicao.y >= 0) {
            elemento["y"] = posicao.y;
        }
        elemento["visible"] = !posicao.oculto;
    }
}

bool lerCoordenadaLayout(JsonObjectConst origem, const char* chave, int16_t& destino) {
    const JsonVariantConst valor = origem[chave];
    if (!origem.containsKey(chave)) {
        return false;
    }
    if (valor.isNull()) {
        destino = -1;
        return true;
    }
    if (!valor.is<int16_t>() || valor.as<int16_t>() < 0) {
        return false;
    }
    destino = valor.as<int16_t>();
    return true;
}

bool lerLayoutRelogio(JsonObjectConst origem, LayoutRelogio& layout, bool radio) {
    const JsonObjectConst tela = origem["display"].as<JsonObjectConst>();
    const JsonObjectConst elementos = origem["elements"].as<JsonObjectConst>();
    bool colecaoAnterior = elementos.size() == quantidadeElementosLayout(radio) +
        sizeof(ICONES_LAYOUT_OBSOLETOS) / sizeof(ICONES_LAYOUT_OBSOLETOS[0]);
    for (const char* id : ICONES_LAYOUT_OBSOLETOS) {
        colecaoAnterior = colecaoAnterior && elementos.containsKey(id);
    }
    if (origem.size() != 3 || !origem["schemaVersion"].is<uint8_t>() ||
        origem["schemaVersion"].as<uint8_t>() != 1 ||
        tela.size() != 2 || !tela["width"].is<int>() || !tela["height"].is<int>() ||
        tela["width"].as<int>() != TFT_LARGURA || tela["height"].as<int>() != TFT_ALTURA ||
        (!colecaoAnterior && elementos.size() != quantidadeElementosLayout(radio) &&
         (radio ? elementos.size() != QUANTIDADE_ELEMENTOS_RADIO_LEGADO :
         (elementos.size() != QUANTIDADE_ELEMENTOS_RELOGIO &&
         elementos.size() != QUANTIDADE_ELEMENTOS_LAYOUT_SEM_CORACAO &&
         elementos.size() != QUANTIDADE_ELEMENTOS_LAYOUT_SEM_INDICADORES_AGORA &&
         elementos.size() != QUANTIDADE_ELEMENTOS_LAYOUT_SEM_DIVISORES_ADICIONAIS &&
         elementos.size() != QUANTIDADE_ELEMENTOS_LAYOUT_LEGADO &&
         elementos.size() != QUANTIDADE_ELEMENTOS_LAYOUT_SEM_ROTULOS)))) {
        return false;
    }
    const size_t quantidade = colecaoAnterior ? quantidadeElementosLayout(radio) : elementos.size();
    for (size_t indice = 0; indice < quantidade; ++indice) {
        const auto id = elementoLayoutPorIndice(indice, radio);
        auto& posicao = layout.elementos[id];
        const auto& descritor = descritorLayoutRelogio(id);
        const char* chave = id == LAYOUT_ICONE_CODEC && !elementos.containsKey(descritor.id)
            ? "graphic_eq" : descritor.id;
        const JsonObjectConst elemento = elementos[chave].as<JsonObjectConst>();
        if (elemento.size() != 3 || !elemento["visible"].is<bool>() ||
            !lerCoordenadaLayout(elemento, "x", posicao.x) ||
            !lerCoordenadaLayout(elemento, "y", posicao.y)) {
            return false;
        }
        posicao.oculto = !elemento["visible"].as<bool>();
    }
    if (!layoutRelogioValido(layout)) return false;
    if (!colecaoAnterior && elementos.size() != quantidadeElementosLayout(radio)) migrarIconeSensorLayout(layout);
    return layoutRelogioValido(layout);
}

bool lerRequisicaoLayout(WebServer& servidor, JsonDocument& documento) {
    constexpr size_t LIMITE_JSON_LAYOUT = 8192;
    if (servidor.arg("plain").length() > LIMITE_JSON_LAYOUT) {
        responderErro(servidor, 413, "Configuração de layout muito grande");
        return false;
    }
    return lerCorpoJson(servidor, documento);
}

} // namespace

void responderLayoutRelogio(WebServer& servidor) {
    const bool radio = servidor.arg("tela") == "radio";
    JsonDocument resposta;
    escreverLayoutRelogio(resposta["layout"].to<JsonObject>(), carregarLayoutRelogio(radio), radio);
    escreverLayoutRelogio(resposta["padrao"].to<JsonObject>(),
        radio ? layoutPadraoRadio() : LayoutRelogio{}, radio);
    resposta["modo"] = carregarPreferenciasProvedorClima().climaAgora ? "agora" : "periodos";
    resposta["sensorOffsetX"] = LAYOUT_SENSOR_OFFSET_X;
    JsonArray obsoletos = resposta["elementosObsoletos"].to<JsonArray>();
    for (const char* id : ICONES_LAYOUT_OBSOLETOS) obsoletos.add(id);
    JsonArray tamanhosLegados = resposta["tamanhosLegados"].to<JsonArray>();
    if (radio) {
        tamanhosLegados.add(QUANTIDADE_ELEMENTOS_RADIO_LEGADO);
    } else {
        tamanhosLegados.add(QUANTIDADE_ELEMENTOS_RELOGIO);
        resposta["elementosLegados"] = QUANTIDADE_ELEMENTOS_LAYOUT_LEGADO;
        tamanhosLegados.add(QUANTIDADE_ELEMENTOS_LAYOUT_LEGADO);
        tamanhosLegados.add(QUANTIDADE_ELEMENTOS_LAYOUT_SEM_ROTULOS);
        tamanhosLegados.add(QUANTIDADE_ELEMENTOS_LAYOUT_SEM_DIVISORES_ADICIONAIS);
        tamanhosLegados.add(QUANTIDADE_ELEMENTOS_LAYOUT_SEM_INDICADORES_AGORA);
        tamanhosLegados.add(QUANTIDADE_ELEMENTOS_LAYOUT_SEM_CORACAO);
    }
    resposta["contornosVisiveis"] = true;
    JsonArray capacidades = resposta["elementos"].to<JsonArray>();
    for (uint8_t ordem = 0; ordem < quantidadeElementosLayout(radio); ++ordem) {
        const auto indice = elementoLayoutPorIndice(ordem, radio);
        const auto& descritor = descritorLayoutRelogio(indice);
        JsonObject elemento = capacidades.add<JsonObject>();
        elemento["id"] = descritor.id;
        elemento["nome"] = descritor.nome;
        elemento["icone"] = elementoLayoutIcone(indice);
        elemento["grupo"] = descritor.grupo == GrupoLayoutRelogio::COMUM ? "comum" :
            (descritor.grupo == GrupoLayoutRelogio::AGORA ? "agora" :
            (descritor.grupo == GrupoLayoutRelogio::RADIO ? "radio" : "periodos"));
        elemento["larguraMaxima"] = descritor.largura;
        const bool ampliado = indice == LAYOUT_ICONE_AGORA || indice == LAYOUT_TEMPERATURA_AGORA;
        const bool textoCabecalho = indice == LAYOUT_DATA || indice == LAYOUT_SENSOR;
        const bool textoRadio = campoRadioTextoVariavel(static_cast<ElementoLayoutRelogio>(indice)) ||
            indice == LAYOUT_RADIO_ESTACAO || indice == LAYOUT_RADIO_SINAL;
        const bool limitesVisiveis = ampliado || textoCabecalho || textoRadio || indice == LAYOUT_CORACAO;
        if (limitesVisiveis || indice == LAYOUT_CLIMA_RODAPE ||
            (indice >= LAYOUT_ROTULO_PERIODO_0 && indice <= LAYOUT_ROTULO_PERIODO_2)) {
            elemento["limiteXVisivel"] = true;
        }
        elemento["alturaMaxima"] = descritor.altura;
        if (limitesVisiveis || (indice >= LAYOUT_PROXIMO_ALARME && indice <= LAYOUT_PROVEDOR)) {
            elemento["limiteYVisivel"] = true;
        }
    }
    String corpo;
    serializeJson(resposta, corpo);
    servidor.sendHeader("Cache-Control", "no-store");
    servidor.send(200, "application/json", corpo);
}

void atualizarLayoutRelogioPelaApi(WebServer& servidor) {
    JsonDocument documento;
    const bool radio = servidor.arg("tela") == "radio";
    LayoutRelogio layout = radio ? layoutPadraoRadio() : LayoutRelogio{};
    if (!lerRequisicaoLayout(servidor, documento)) {
        return;
    }
    if (!lerLayoutRelogio(documento.as<JsonObjectConst>(), layout, radio)) {
        responderErro(servidor, 400, "Layout ou coordenadas inválidas");
        return;
    }
    if (!publicarLayoutRelogio(layout, radio)) {
        responderErro(servidor, 500, "Falha ao persistir o layout");
        return;
    }
    responderLayoutRelogio(servidor);
}

void responderPreviaLayoutRelogio(WebServer& servidor) {
    JsonDocument documento;
    const bool radio = servidor.arg("tela") == "radio";
    LayoutRelogio layout = radio ? layoutPadraoRadio() : LayoutRelogio{};
    if (!lerRequisicaoLayout(servidor, documento)) {
        return;
    }
    const JsonString modo = documento["modo"].as<JsonString>();
    const bool possuiTema = documento.containsKey("tema");
    const bool possuiMarca = documento.containsKey("mostrarProvedor");
    const bool possuiContornos = documento.containsKey("contornosVisiveis");
    if (documento.size() != 2U + possuiTema + possuiMarca + possuiContornos ||
        (possuiContornos && !documento["contornosVisiveis"].is<bool>()) ||
        (possuiMarca && !documento["mostrarProvedor"].is<bool>()) ||
        !(modo == "agora" || modo == "periodos") ||
        !lerLayoutRelogio(documento["layout"].as<JsonObjectConst>(), layout, radio)) {
        responderErro(servidor, 400, "Layout ou modo inválido");
        return;
    }

    AparenciaRelogio tema{};
    if (possuiTema && !lerAparenciaRelogio(servidor, documento["tema"].as<JsonObjectConst>(), tema)) {
        return;
    }

    const bool mostrarProvedor = documento["mostrarProvedor"].as<bool>();
    constexpr size_t BYTES_PREVIA = TFT_LARGURA * TFT_ALTURA * sizeof(uint16_t);
    std::unique_ptr<uint16_t, decltype(&free)> pixels(
        static_cast<uint16_t*>(heap_caps_malloc(BYTES_PREVIA, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)), free);
    CaixaLayoutRelogio caixas[QUANTIDADE_ELEMENTOS_LAYOUT];
    CaixaLayoutRelogio contornos[QUANTIDADE_ELEMENTOS_LAYOUT]{};
    const bool incluirContornos = documento["contornosVisiveis"].as<bool>();
    if (!pixels || !obterPreviaLayoutRelogio(layout, modo == "agora", caixas,
            incluirContornos ? contornos : nullptr, pixels.get(),
            possuiTema ? &tema : nullptr, possuiMarca ? &mostrarProvedor : nullptr, radio)) {
        responderErro(servidor, 503, "Prévia do display temporariamente indisponível");
        return;
    }

    // Caixas padrão, contornos opcionais (int16 LE) e pixels RGB565 LE.
    static_assert(sizeof(CaixaLayoutRelogio) == 4 * sizeof(int16_t), "Formato binário das caixas");
    servidor.sendHeader("Cache-Control", "no-store");
    // Compacta para a mesma ordem da lista de elementos entregue no GET.
    if (!radio) {
        for (uint8_t i = QUANTIDADE_ELEMENTOS_RELOGIO; i < quantidadeElementosLayout(false); ++i) {
            const auto id = elementoLayoutPorIndice(i, false);
            caixas[i] = caixas[id];
            contornos[i] = contornos[id];
        }
    }
    const size_t bytesCaixas = quantidadeElementosLayout(radio) * sizeof(CaixaLayoutRelogio);
    servidor.setContentLength(bytesCaixas * (incluirContornos ? 2 : 1) + BYTES_PREVIA);
    servidor.send(200, "application/octet-stream", "");
    servidor.sendContent(reinterpret_cast<const char*>(caixas), bytesCaixas);
    if (incluirContornos) {
        servidor.sendContent(reinterpret_cast<const char*>(contornos), bytesCaixas);
    }
    servidor.sendContent(reinterpret_cast<const char*>(pixels.get()), BYTES_PREVIA);
}
#endif

void responderCoordenadasPrevisaoClima(WebServer& servidor) {
    const CoordenadasPrevisaoClima coordenadas = carregarCoordenadasPrevisaoClima();
    JsonDocument documento;
    documento["latitude"] = coordenadas.latitude;
    documento["longitude"] = coordenadas.longitude;

    String resposta;
    serializeJson(documento, resposta);
    servidor.sendHeader("Cache-Control", "no-store");
    servidor.send(200, "application/json", resposta);
}

void atualizarCoordenadasPrevisaoClimaPelaApi(WebServer& servidor) {
    constexpr size_t TAMANHO_MAXIMO_JSON_COORDENADAS = 512;
    if (servidor.arg("plain").length() > TAMANHO_MAXIMO_JSON_COORDENADAS) {
        responderErro(servidor, 413, "JSON de coordenadas muito grande");
        return;
    }

    JsonDocument documento;
    if (!lerCorpoJson(servidor, documento)) {
        return;
    }

    const JsonObjectConst dados = documento.as<JsonObjectConst>();
    if (dados.size() != 2 ||
        !dados["latitude"].is<double>() || !dados["longitude"].is<double>()) {
        responderErro(servidor, 400, "Informe latitude e longitude numéricas");
        return;
    }

    const CoordenadasPrevisaoClima coordenadas{
        dados["latitude"].as<double>(), dados["longitude"].as<double>()
    };
    if (!coordenadasPrevisaoClimaValidas(coordenadas)) {
        responderErro(servidor, 400, "Latitude ou longitude fora do intervalo válido");
        return;
    }
    if (!salvarCoordenadasPrevisaoClima(coordenadas)) {
        responderErro(servidor, 500, "Falha ao salvar as coordenadas");
        return;
    }

    configurarCoordenadasPrevisaoClima(coordenadas);
    servidor.send(200, "application/json", "{\"saved\":true}");
}

void responderConfiguracaoProvedorClima(WebServer& servidor) {
    const auto preferencias = carregarPreferenciasProvedorClima();
    JsonDocument documento;
    documento["googleConfigurado"] = !carregarChaveApiGoogle().isEmpty();
    documento["provedor"] = preferencias.preferirGoogle ? "google" : "openMeteo";
    documento["mostrarProvedor"] = preferencias.mostrarProvedor;
    documento["modoExibicao"] = preferencias.climaAgora ? "agora" : "periodos";

    String resposta;
    serializeJson(documento, resposta);
    servidor.sendHeader("Cache-Control", "no-store");
    servidor.send(200, "application/json", resposta);
}

void atualizarConfiguracaoProvedorClimaPelaApi(WebServer& servidor) {
    constexpr size_t TAMANHO_MAXIMO_JSON_PROVEDOR = 256;
    if (servidor.arg("plain").length() > TAMANHO_MAXIMO_JSON_PROVEDOR) {
        responderErro(servidor, 413, "Configuração do provedor muito grande");
        return;
    }
    JsonDocument documento;
    if (!lerCorpoJson(servidor, documento)) {
        return;
    }
    const JsonObjectConst dados = documento.as<JsonObjectConst>();
    if (dados.size() == 1 && dados.containsKey("chave")) {
        const JsonString chave = dados["chave"].as<JsonString>();
        if (!chaveApiGoogleValida(chave.c_str(), chave.size())) {
            responderErro(servidor, 400, "Formato da chave do Google inválido");
            return;
        }
        if (!salvarChaveApiGoogle(chave.c_str(), chave.size())) {
            responderErro(servidor, 500, "Falha ao gravar a configuração do Google");
            return;
        }
        configurarChaveApiGooglePrevisao(chave.c_str());
        responderConfiguracaoProvedorClima(servidor);
        return;
    }

    const JsonString provedor = dados["provedor"].as<JsonString>();
    const bool google = provedor == "google";
    const bool openMeteo = provedor == "openMeteo";
    const bool incluiModo = dados.containsKey("modoExibicao");
    const JsonString modo = dados["modoExibicao"].as<JsonString>();
    if (dados.size() != (incluiModo ? 3U : 2U) ||
        (!google && !openMeteo) || !dados["mostrarProvedor"].is<bool>() ||
        (incluiModo && !(modo == "agora" || modo == "periodos"))) {
        responderErro(servidor, 400, "Preferências meteorológicas inválidas");
        return;
    }
    auto preferencias = carregarPreferenciasProvedorClima();
    preferencias.preferirGoogle = google;
    preferencias.mostrarProvedor = dados["mostrarProvedor"].as<bool>();
    if (incluiModo) {
        preferencias.climaAgora = modo == "agora";
    }
    if (!salvarPreferenciasProvedorClima(preferencias)) {
        responderErro(servidor, 500, "Falha ao gravar as preferências da previsão");
        return;
    }
    configurarPreferenciasProvedorClima(preferencias);
    responderConfiguracaoProvedorClima(servidor);
}

void responderPrevisaoRelogio(WebServer& servidor) {
    struct tm agora = {};
    ColunaPrevisaoClima colunas[QUANTIDADE_COLUNAS_PREVISAO_CLIMA];
    OrigemPrevisaoClima origem;
    const bool horarioDisponivel = obterDataHoraLocal(agora);
    const bool disponivel = obterPrevisaoClimaRelogio(
        horarioDisponivel ? &agora : nullptr, colunas, &origem
    );

    JsonDocument documento;
    documento["disponivel"] = disponivel;
    documento["fonte"] = origem.fonte == FontePrevisaoClima::GOOGLE ? "google" :
        origem.fonte == FontePrevisaoClima::OPEN_METEO ? "openMeteo" : nullptr;
    documento["consultadoEmUtc"] = origem.instanteConsulta;
    documento["deslocamentoLocalSegundos"] = origem.deslocamentoLocal;
    documento["modoExibicao"] = origem.climaAgora ? "agora" : "periodos";
    const auto layout = carregarLayoutRelogio();
    JsonArray periodos = documento["periodos"].to<JsonArray>();
    for (size_t indice = 0; indice < QUANTIDADE_COLUNAS_PREVISAO_CLIMA; ++indice) {
        const ColunaPrevisaoClima& coluna = colunas[indice];
        JsonObject periodo = periodos.add<JsonObject>();
        periodo["periodo"] = coluna.rotuloDisponivel ? coluna.rotulo : "";
        const char* iconeSelecionado = nomeIconeGoogleV4(coluna.iconeV4);
        periodo["icone"] = iconeSelecionado;
        periodo["iconeV4"] = iconeSelecionado;
        periodo["descricao"] = coluna.descricao;
        const auto elemento = origem.climaAgora ? LAYOUT_ICONE_AGORA :
            static_cast<ElementoLayoutRelogio>(LAYOUT_ICONE_PERIODO_0 + indice);
        const bool iconeVisivel = (!origem.climaAgora || indice == 0) && !layout.elementos[elemento].oculto;
        periodo["iconeRenderizado"] = iconeVisivel ? iconeSelecionado : nullptr;
        periodo["bibliotecaRenderizada"] = iconeVisivel ? "googleV4" : nullptr;
        periodo["atenuado"] = !coluna.condicaoDisponivel || coluna.obsoleta;
        if (indice == 0) {
            periodo["temperatura_c"] = nullptr;
            if (coluna.temperaturaMinimaDisponivel) {
                periodo["temperatura_c"] = coluna.temperaturaMinimaC;
            }
            if (coluna.umidadePercentual >= 0) {
                periodo["umidade_percentual"] = coluna.umidadePercentual;
            }
            if (coluna.precipitacaoPercentual >= 0) {
                periodo["precipitacao_percentual"] = coluna.precipitacaoPercentual;
            }
            if (coluna.ventoKmh >= 0) {
                periodo["vento_kmh"] = coluna.ventoKmh;
            }
        } else {
            periodo["temperatura_min_c"] = nullptr;
            periodo["temperatura_max_c"] = nullptr;
            if (coluna.temperaturaMinimaDisponivel) {
                periodo["temperatura_min_c"] = coluna.temperaturaMinimaC;
            }
            if (coluna.temperaturaMaximaDisponivel) {
                periodo["temperatura_max_c"] = coluna.temperaturaMaximaC;
            }
        }
        if (coluna.instanteAmostra != 0) {
            JsonObject amostra = periodo["amostra"].to<JsonObject>();
            amostra["tipo"] = indice == 0 ? "atual" : "horaria";
            amostra["instanteUtc"] = coluna.instanteAmostra;
            amostra["deslocamentoLocalSegundos"] = coluna.deslocamentoAmostra;
            const time_t horarioCivil = coluna.instanteAmostra + coluna.deslocamentoAmostra;
            struct tm civil = {};
            char horarioLocal[20];
            if (gmtime_r(&horarioCivil, &civil) != nullptr &&
                strftime(horarioLocal, sizeof(horarioLocal), "%Y-%m-%dT%H:%M:%S", &civil) != 0) {
                amostra["horarioLocal"] = String(horarioLocal);
            }
            amostra["isDay"] = coluna.diaAmostra;
            amostra["diaIcone"] = coluna.diaIcone;
            amostra["origemDiaIcone"] = coluna.diaAmostra >= 0 ? "api" :
                coluna.diaIconePadrao ? "padrao" : coluna.diaIcone >= 0 ? "sol" : nullptr;
            amostra["iconeSelecionado"] = iconeSelecionado;
            if (coluna.codigoWmo >= 0) {
                amostra["codigoWmo"] = coluna.codigoWmo;
            }
            if (coluna.tipoGoogle != nullptr) {
                amostra["tipoGoogle"] = coluna.tipoGoogle;
            }
        }
    }

    String resposta;
    serializeJson(documento, resposta);
    servidor.sendHeader("Cache-Control", "no-store");
    servidor.send(200, "application/json", resposta);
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
        "{\"disponivel\":%s,\"pasta\":%u,\"quantidade\":%u,\"sons\":[",
        catalogo.disponivel ? "true" : "false",
        static_cast<unsigned>(PASTA_SONS_DFPLAYER),
        static_cast<unsigned>(catalogo.quantidade)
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
