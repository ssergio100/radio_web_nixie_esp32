#include "src/render/estudio.h"
#include "src/rede/rede.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <FFat.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <atomic>

#include "src/nucleo/alarmes.h"
#include "src/rede/api_web.h"
#include "src/audio/chime.h"
#include "src/nucleo/configuracao.h"
#include "src/rede/diagnostico.h"
#include "src/render/display_radio.h"
#include "src/perifericos/indicador_led.h"
#include "src/nucleo/persistencia.h"
#include "src/nucleo/radios.h"

namespace {

constexpr unsigned long INTERVALO_RECONEXAO_WIFI_MS =
    10000;
constexpr char NOME_PORTAL_CONFIGURACAO_WIFI[] = "RADIO-WEB";
constexpr char IP_PADRAO_PORTAL_CONFIGURACAO_WIFI[] = "192.168.4.1";

String ssidSalvo;
String senhaSalva;
bool selecaoPontoPermitidoNecessaria = false;
bool varreduraWifiEmAndamento = false;
bool conexaoDiretaEmAndamento = false;
unsigned long momentoUltimaVarreduraMs = 0;
unsigned long momentoInicioConexaoDiretaMs = 0;

bool bssidEstaBloqueado(const String& bssid) {
    for (const char* bssidBloqueado : BSSIDS_WIFI_BLOQUEADOS) {
        if (bssid.equalsIgnoreCase(bssidBloqueado)) {
            return true;
        }
    }

    return false;
}

void guardarCredenciaisAtuais() {
    String ssidAtual = WiFi.SSID();

    if (ssidAtual.isEmpty()) {
        return;
    }

    ssidSalvo = ssidAtual;
    senhaSalva = WiFi.psk();
}

bool rejeitarAssociacaoBloqueada() {
    if (
        WiFi.status() != WL_CONNECTED ||
        !bssidEstaBloqueado(WiFi.BSSIDstr())
    ) {
        return false;
    }

    guardarCredenciaisAtuais();

    Serial.println();
    Serial.print("BSSID bloqueado rejeitado: ");
    Serial.println(WiFi.BSSIDstr());

    WiFi.disconnect(false, false);
    conexaoDiretaEmAndamento = false;
    selecaoPontoPermitidoNecessaria = true;
    momentoUltimaVarreduraMs =
        millis() - INTERVALO_RECONEXAO_WIFI_MS;

    return true;
}

void conectarAoMelhorPontoPermitido(int quantidadeRedes) {
    int melhorIndice = -1;
    int32_t melhorRssi = INT32_MIN;

    for (int indice = 0; indice < quantidadeRedes; indice++) {
        if (
            WiFi.SSID(indice) != ssidSalvo ||
            bssidEstaBloqueado(WiFi.BSSIDstr(indice)) ||
            WiFi.RSSI(indice) <= melhorRssi
        ) {
            continue;
        }

        melhorIndice = indice;
        melhorRssi = WiFi.RSSI(indice);
    }

    if (melhorIndice < 0) {
        Serial.println(
            "Nenhum ponto de acesso permitido encontrado."
        );
        WiFi.scanDelete();
        return;
    }

    uint8_t bssidEscolhido[6];
    WiFi.BSSID(melhorIndice, bssidEscolhido);
    int32_t canalEscolhido = WiFi.channel(melhorIndice);
    String textoBssidEscolhido = WiFi.BSSIDstr(melhorIndice);

    WiFi.scanDelete();

    Serial.print("Conectando ao BSSID permitido: ");
    Serial.println(textoBssidEscolhido);

    // O BSSID escolhido vale somente para esta tentativa. As credenciais
    // persistidas pelo WiFiManager continuam livres para uso em outro local.
    WiFi.persistent(false);
    WiFi.begin(
        ssidSalvo.c_str(),
        senhaSalva.c_str(),
        canalEscolhido,
        bssidEscolhido
    );
}

void processarSelecaoPontoPermitido() {
    if (
        !selecaoPontoPermitidoNecessaria ||
        ssidSalvo.isEmpty() ||
        WiFi.status() == WL_CONNECTED
    ) {
        return;
    }

    if (varreduraWifiEmAndamento) {
        int resultado = WiFi.scanComplete();

        if (resultado == WIFI_SCAN_RUNNING) {
            return;
        }

        varreduraWifiEmAndamento = false;
        momentoUltimaVarreduraMs = millis();

        if (resultado >= 0) {
            conectarAoMelhorPontoPermitido(resultado);
        } else {
            Serial.println("Falha ao procurar pontos de acesso.");
            WiFi.scanDelete();
        }

        return;
    }

    unsigned long agoraMs = millis();

    if (
        agoraMs - momentoUltimaVarreduraMs <
        INTERVALO_RECONEXAO_WIFI_MS
    ) {
        return;
    }

    momentoUltimaVarreduraMs = agoraMs;
    Serial.println("Procurando ponto de acesso permitido...");

    int resultado = WiFi.scanNetworks(
        true,
        false,
        false,
        300,
        0,
        ssidSalvo.c_str()
    );

    if (resultado == WIFI_SCAN_RUNNING) {
        varreduraWifiEmAndamento = true;
    } else if (resultado >= 0) {
        conectarAoMelhorPontoPermitido(resultado);
    } else {
        Serial.println("Não foi possível iniciar a varredura Wi-Fi.");
    }
}

}

void supervisionarWifi() {
    static wl_status_t estadoAnterior =
        WL_CONNECTED;

    // Uma troca de AP pode ocorrer sem o loop observar uma desconexão.
    static std::atomic<bool> novaAssociacao{true};
    static const auto evento = WiFi.onEvent([](arduino_event_id_t) {
        novaAssociacao.store(true);
    }, ARDUINO_EVENT_WIFI_STA_CONNECTED);

    // Revalida também se o driver ainda não tinha o BSSID no primeiro evento.
    static uint32_t ultimaValidacaoMs = 0;
    const uint32_t agoraMs = millis();
    wl_status_t estadoAtual = WiFi.status();
    if (estadoAtual == WL_CONNECTED &&
        (novaAssociacao.load() || estadoAnterior != WL_CONNECTED || !evento ||
         agoraMs - ultimaValidacaoMs >= 1000)) {
        novaAssociacao.store(false);
        ultimaValidacaoMs = agoraMs;
        if (rejeitarAssociacaoBloqueada()) estadoAtual = WiFi.status();
    }

    if (estadoAtual == WL_CONNECTED) {
        conexaoDiretaEmAndamento = false;
        selecaoPontoPermitidoNecessaria = false;

        if (estadoAnterior != WL_CONNECTED) {
            guardarCredenciaisAtuais();

            Serial.println();
            Serial.println("Wi-Fi reconectado.");
            Serial.print("BSSID: ");
            Serial.println(WiFi.BSSIDstr());
            Serial.print("IP: ");
            Serial.println(WiFi.localIP());
        }

        estadoAnterior = estadoAtual;
        return;
    }

    if (conexaoDiretaEmAndamento) {
        if (
            millis() - momentoInicioConexaoDiretaMs <
                INTERVALO_RECONEXAO_WIFI_MS
        ) {
            estadoAnterior = estadoAtual;
            return;
        }

        conexaoDiretaEmAndamento = false;
        selecaoPontoPermitidoNecessaria = true;
        momentoUltimaVarreduraMs =
            millis() - INTERVALO_RECONEXAO_WIFI_MS;
        Serial.println(
            "Conexao direta expirou; iniciando busca de ponto permitido."
        );
    }

    if (estadoAnterior == WL_CONNECTED) {
        Serial.println();
        Serial.println("Wi-Fi desconectado.");
        selecaoPontoPermitidoNecessaria = true;
        momentoUltimaVarreduraMs =
            millis() - INTERVALO_RECONEXAO_WIFI_MS;
    }

    estadoAnterior = estadoAtual;
    processarSelecaoPontoPermitido();
}

namespace {

WiFiManager gerenciadorWifi;
bool portalConfiguracaoWifiAtivo = false;
bool apresentacaoPortalPendente = false;

void apresentarPortalWifi(WiFiManager* gerenciador) {
    const String nomeRede = gerenciador->getConfigPortalSSID();
    String endereco = WiFi.softAPIP().toString();
    if (endereco.isEmpty() || endereco == "0.0.0.0") {
        endereco = IP_PADRAO_PORTAL_CONFIGURACAO_WIFI;
    }

    Serial.printf(
        "\nPortal de configuração iniciado.\nRede: %s\nEndereço: http://%s\n",
        nomeRede.c_str(),
        endereco.c_str()
    );
    mostrarConfiguracaoWifi(nomeRede, endereco);
}

void concluirConexaoWifi() {
    guardarCredenciaisAtuais();
    selecaoPontoPermitidoNecessaria = false;
    portalConfiguracaoWifiAtivo = false;
    apresentacaoPortalPendente = false;
    apagarIndicadorLed();
    WiFi.setSleep(false);

    const String ip = WiFi.localIP().toString();
    Serial.printf(
        "\nWi-Fi conectado.\nRede: %s\nSinal: %d dBm\n"
        "BSSID: %s\nCanal: %d\nIP: %s\n",
        WiFi.SSID().c_str(),
        WiFi.RSSI(),
        WiFi.BSSIDstr().c_str(),
        WiFi.channel(),
        ip.c_str()
    );
    mostrarMensagem("Wi-Fi conectado");
}

}

void conectarWifi() {
    WiFi.mode(WIFI_STA);
    mostrarMensagem("Conectando Wi-Fi");
    Serial.println("\nConectando ao Wi-Fi...");

    gerenciadorWifi.setConnectTimeout(20);
    gerenciadorWifi.setAPCallback(apresentarPortalWifi);
    gerenciadorWifi.setCustomHeadElement(
        "<script>"
        "document.addEventListener('DOMContentLoaded',function(){"
        "document.querySelectorAll('.msg').forEach(function(el){"
        "if(el.textContent.trim()==='No AP set'){el.remove();}"
        "});});"
        "</script>"
    );
    gerenciadorWifi.setConfigPortalBlocking(false);

    bool conectado = gerenciadorWifi.autoConnect(
        NOME_PORTAL_CONFIGURACAO_WIFI
    );
    WiFi.setAutoReconnect(false);

    if (conectado && !rejeitarAssociacaoBloqueada()) {
        concluirConexaoWifi();
        return;
    }
    if (conectado) {
        gerenciadorWifi.startConfigPortal(NOME_PORTAL_CONFIGURACAO_WIFI);
    }

    portalConfiguracaoWifiAtivo = true;
    apresentacaoPortalPendente = true;
}

bool processarPortalConfiguracaoWifi() {
    if (!portalConfiguracaoWifiAtivo) {
        return false;
    }

    gerenciadorWifi.process();
    atualizarIndicadorConexaoWifi();

    if (apresentacaoPortalPendente) {
        apresentarPortalWifi(&gerenciadorWifi);
        apresentacaoPortalPendente = false;
    }

    if (WiFi.status() != WL_CONNECTED) {
        processarSelecaoPontoPermitido();
        return false;
    }

    if (rejeitarAssociacaoBloqueada()) {
        gerenciadorWifi.startConfigPortal(NOME_PORTAL_CONFIGURACAO_WIFI);
        apresentacaoPortalPendente = true;
        return false;
    }

    gerenciadorWifi.stopConfigPortal();
    concluirConexaoWifi();
    return true;
}
bool prepararWifiEmStandby() {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);

    ssidSalvo = "";
    senhaSalva = "";
    WiFiManager leitorCredenciais;
    if (leitorCredenciais.getWiFiIsSaved()) {
        ssidSalvo = leitorCredenciais.getWiFiSSID(true);
        senhaSalva = leitorCredenciais.getWiFiPass(true);
    }

    WiFi.disconnect(true, false);
    WiFi.mode(WIFI_OFF);
    conexaoDiretaEmAndamento = false;
    varreduraWifiEmAndamento = false;
    selecaoPontoPermitidoNecessaria = false;

    Serial.printf(
        "Wi-Fi preparado em standby; credenciais salvas: %s.\n",
        ssidSalvo.isEmpty() ? "nao" : "sim"
    );

    return !ssidSalvo.isEmpty();
}

bool iniciarReconexaoWifiSalvo() {
    if (ssidSalvo.isEmpty()) {
        return false;
    }

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);
    WiFi.setSleep(false);

    selecaoPontoPermitidoNecessaria = false;
    varreduraWifiEmAndamento = false;
    conexaoDiretaEmAndamento = true;
    momentoInicioConexaoDiretaMs = millis();

    WiFi.begin(
        ssidSalvo.c_str(),
        senhaSalva.c_str()
    );

    Serial.println("Conexao Wi-Fi direta iniciada.");
    return true;
}

void desligarWifi() {
    guardarCredenciaisAtuais();

    if (portalConfiguracaoWifiAtivo) {
        gerenciadorWifi.stopConfigPortal();
        portalConfiguracaoWifiAtivo = false;
    }

    WiFi.scanDelete();
    conexaoDiretaEmAndamento = false;
    varreduraWifiEmAndamento = false;
    selecaoPontoPermitidoNecessaria = false;

    WiFi.disconnect(true, false);
    WiFi.mode(WIFI_OFF);

    Serial.println("Wi-Fi desligado.");
}

bool wifiLigado() {
    return WiFi.getMode() != WIFI_OFF;
}

bool wifiConectado() {
    return WiFi.status() == WL_CONNECTED;
}

bool obterInformacoesRedeWifi(InformacoesRedeWifi& informacoes) {
    informacoes = InformacoesRedeWifi{};
    informacoes.ligado = wifiLigado();
    informacoes.conectado = wifiConectado();

    if (!informacoes.conectado) {
        return false;
    }

    strlcpy(
        informacoes.ssid,
        WiFi.SSID().c_str(),
        sizeof(informacoes.ssid)
    );
    strlcpy(
        informacoes.bssid,
        WiFi.BSSIDstr().c_str(),
        sizeof(informacoes.bssid)
    );
    strlcpy(
        informacoes.ip,
        WiFi.localIP().toString().c_str(),
        sizeof(informacoes.ip)
    );
    informacoes.canal = WiFi.channel();
    informacoes.rssi = WiFi.RSSI();
    return true;
}

namespace {

WebServer servidor(80);
bool servidorAtivo = false;

const char* ARQUIVO_PAGINA_PRINCIPAL = "/index.html";
const char* ARQUIVO_ESTILO_COMUM = "/comum.css";
const char* ARQUIVO_SCRIPT_COMUM = "/comum.js";

const char PAGINA_RECUPERACAO_UPLOAD[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="pt-BR">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>Recuperação de arquivos</title>
</head>
<body>
    <h1>Recuperação de arquivos</h1>

    <p>
        Envie comum.css, comum.js e index.html, um por vez. Depois abra o <a href="/upload">painel</a>.
    </p>

    <form
        method="post"
        action="/upload"
        enctype="multipart/form-data"
    >
        <input
            type="file"
            name="arquivo"
            required
        >

        <button type="submit">Enviar arquivo</button>
    </form>
</body>
</html>
)HTML";

// Serve qualquer arquivo da FFat com o tipo de conteúdo informado. As páginas
// HTML e os assets compartilhados usam o mesmo caminho para que o upload de um
// arquivo novo não exija reiniciar o servidor.
bool enviarArquivoDaFfat(const char* caminho, const char* tipoConteudo) {
    File arquivo =
        FFat.open(
            caminho,
            FILE_READ
        );

    if (!arquivo) {
        return false;
    }

    servidor.streamFile(
        arquivo,
        tipoConteudo
    );

    arquivo.close();

    return true;
}

bool enviarPaginaHtmlDaFfat(const char* caminho) {
    return enviarArquivoDaFfat(
        caminho,
        "text/html; charset=utf-8"
    );
}

void abrirEstiloComum() {
    if (
        enviarArquivoDaFfat(
            ARQUIVO_ESTILO_COMUM,
            "text/css; charset=utf-8"
        )
    ) {
        return;
    }

    servidor.send(
        404,
        "text/plain",
        "Arquivo comum.css não encontrado"
    );
}

void abrirScriptComum() {
    if (
        enviarArquivoDaFfat(
            ARQUIVO_SCRIPT_COMUM,
            "application/javascript; charset=utf-8"
        )
    ) {
        return;
    }

    servidor.send(
        404,
        "text/plain",
        "Arquivo comum.js não encontrado"
    );
}

void abrirRecuperacao() {
    servidor.send_P(200, "text/html; charset=utf-8", PAGINA_RECUPERACAO_UPLOAD);
}

void abrirPagina() {
    servidor.sendHeader("Cache-Control", "no-cache");
    if (!FFat.exists(ARQUIVO_ESTILO_COMUM) || !FFat.exists(ARQUIVO_SCRIPT_COMUM) ||
        !enviarPaginaHtmlDaFfat(ARQUIVO_PAGINA_PRINCIPAL)) {
        abrirRecuperacao();
    }
}

bool arquivoExcluivel(const String& nome) {
    static const char* const protegidos[] = {
        "index.html", "comum.css", "comum.js",
        "editor_tft_autonomo.html", "alarme_padrao.wav",
        "radios.json", "alarmes.json", "radios.tmp", "alarmes.tmp", "radios.bak", "alarmes.bak",
        "studio1.bin", "studio2.bin", "layout1.bin", "layout2.bin"
    };
    if (nome.isEmpty() || nome.startsWith(".") || nome.indexOf('/') >= 0 ||
        nome.indexOf('\\') >= 0 || nome.indexOf(':') >= 0) return false;
    for (const char* protegido : protegidos) {
        if (nome.equalsIgnoreCase(protegido)) return false;
    }
    return true;
}

void excluirArquivo() {
    const String nome = servidor.arg("nome");
    if (!arquivoExcluivel(nome)) {
        servidor.send(403, "text/plain", "Arquivo protegido ou nome inválido.");
        return;
    }

    // Exige o nome real listado na raiz, evitando aliases curtos da FAT.
    File raiz = FFat.open("/");
    if (!raiz) {
        servidor.send(500, "text/plain", "Falha ao abrir a FFat.");
        return;
    }
    bool encontrado = false;
    while (File arquivo = raiz.openNextFile()) {
        if (!arquivo.isDirectory() && nome == arquivo.name()) {
            encontrado = true;
            break;
        }
    }
    raiz.close();
    if (!encontrado) {
        servidor.send(404, "text/plain", "Arquivo não encontrado.");
        return;
    }
    const String caminho = "/" + nome;
    if (!FFat.remove(caminho.c_str())) {
        servidor.send(500, "text/plain", "Não foi possível excluir o arquivo.");
        return;
    }
    servidor.send(204);
}

void listarArquivos() {
    servidor.sendHeader("Cache-Control", "no-store");
    JsonDocument documento;

    JsonArray lista =
        documento.to<JsonArray>();

    File raiz =
        FFat.open("/");

    if (!raiz) {
        servidor.send(500, "text/plain", "Falha ao abrir a FFat.");
        return;
    }
    while (File arquivo = raiz.openNextFile()) {
        if (arquivo.isDirectory()) continue;
        JsonObject item = lista.add<JsonObject>();
        item["nome"] = arquivo.name();
        item["excluivel"] = arquivoExcluivel(arquivo.name());
        item["tamanho"] = arquivo.size();
    }
    raiz.close();

    String resposta;

    serializeJson(
        documento,
        resposta
    );

    servidor.send(
        200,
        "application/json",
        resposta
    );
}

void responderStatusSistema() {
    servidor.send(
        200,
        "application/json",
        criarStatusSistemaJson()
    );
}


// ===== Upload de arquivos =====

const char* const CAMINHO_UPLOAD_TEMPORARIO =
    "/.upload.tmp";

const char* const CAMINHO_UPLOAD_BACKUP =
    "/.upload.bak";

File arquivoRecebido;

String caminhoDestino;
String mensagemErro;

bool uploadConcluido = false;

bool caracterePermitidoNoNome(char caractere) {
    return
        (
            caractere >= 'a' &&
            caractere <= 'z'
        ) ||
        (
            caractere >= 'A' &&
            caractere <= 'Z'
        ) ||
        (
            caractere >= '0' &&
            caractere <= '9'
        ) ||
        caractere == '.' ||
        caractere == '-' ||
        caractere == '_';
}

String obterNomeArquivoSeguro(
    const String& nomeOriginal
) {
    int ultimaBarraNormal =
        nomeOriginal.lastIndexOf('/');

    int ultimaBarraInvertida =
        nomeOriginal.lastIndexOf('\\');

    int ultimaBarra =
        ultimaBarraNormal > ultimaBarraInvertida
            ? ultimaBarraNormal
            : ultimaBarraInvertida;

    String nome =
        nomeOriginal.substring(ultimaBarra + 1);

    nome.trim();

    if (
        nome.length() == 0 ||
        nome == "." ||
        nome == ".." ||
        nome.startsWith(".") ||
        nome.equalsIgnoreCase("studio1.bin") || nome.equalsIgnoreCase("studio2.bin") ||
        nome == "alarme_padrao.wav" ||
        nome == "alarmes.tmp" ||
        nome == "alarmes.bak" ||
        nome == "radios.tmp" ||
        nome == "radios.bak"
    ) {
        return "";
    }

    for (
        size_t indice = 0;
        indice < nome.length();
        indice++
    ) {
        if (!caracterePermitidoNoNome(nome[indice])) {
            return "";
        }
    }

    return nome;
}

void iniciarRecebimento(const HTTPUpload& upload) {
    uploadConcluido = false;
    mensagemErro = "";
    caminhoDestino = "";

    if (arquivoRecebido) {
        arquivoRecebido.close();
    }

    String nome =
        obterNomeArquivoSeguro(upload.filename);

    if (nome.length() == 0) {
        mensagemErro = "Nome de arquivo inválido";

        return;
    }

    caminhoDestino = "/" + nome;

    FFat.remove(CAMINHO_UPLOAD_TEMPORARIO);

    arquivoRecebido =
        FFat.open(
            CAMINHO_UPLOAD_TEMPORARIO,
            FILE_WRITE
        );

    if (!arquivoRecebido) {
        mensagemErro =
            "Não foi possível criar o arquivo temporário";
    }
}

void gravarParteRecebida(const HTTPUpload& upload) {
    if (
        mensagemErro.length() > 0 ||
        !arquivoRecebido
    ) {
        return;
    }

    size_t quantidadeGravada =
        arquivoRecebido.write(
            upload.buf,
            upload.currentSize
        );

    if (quantidadeGravada != upload.currentSize) {
        mensagemErro = "Falha ao gravar os dados";
    }
}

bool salvarListaRadiosRecebida() {
    JsonDocument documento;

    if (
        !carregarDocumentoRadiosDoArquivo(
            documento,
            CAMINHO_UPLOAD_TEMPORARIO
        )
    ) {
        mensagemErro =
            "O arquivo radios.json é inválido";

        return false;
    }

    if (!salvarDocumentoRadios(documento)) {
        mensagemErro =
            "Não foi possível salvar radios.json";

        return false;
    }

    carregarRadios();

    Serial.println(
        "radios.json validado e atualizado."
    );

    return true;
}

bool salvarListaAlarmesRecebida() {
    JsonDocument documento;

    if (
        !carregarDocumentoAlarmesDoArquivo(
            documento,
            CAMINHO_UPLOAD_TEMPORARIO
        )
    ) {
        mensagemErro =
            "O arquivo alarmes.json é inválido";

        return false;
    }

    if (!salvarDocumentoAlarmes(documento)) {
        mensagemErro =
            "Não foi possível salvar alarmes.json";

        return false;
    }

    carregarAlarmes();
    carregarConfiguracaoChime();
    Serial.println(
        "alarmes.json validado e atualizado."
    );

    return true;
}

bool substituirArquivoComum() {
    FFat.remove(CAMINHO_UPLOAD_BACKUP);

    bool arquivoAnteriorExiste =
        FFat.exists(caminhoDestino.c_str());

    if (
        arquivoAnteriorExiste &&
        !FFat.rename(
            caminhoDestino.c_str(),
            CAMINHO_UPLOAD_BACKUP
        )
    ) {
        mensagemErro =
            "Não foi possível preservar o arquivo anterior";

        return false;
    }

    if (
        !FFat.rename(
            CAMINHO_UPLOAD_TEMPORARIO,
            caminhoDestino.c_str()
        )
    ) {
        mensagemErro =
            "Não foi possível concluir a substituição";

        if (arquivoAnteriorExiste) {
            FFat.rename(
                CAMINHO_UPLOAD_BACKUP,
                caminhoDestino.c_str()
            );
        }

        return false;
    }

    FFat.remove(CAMINHO_UPLOAD_BACKUP);

    Serial.print("Arquivo enviado: ");
    Serial.println(caminhoDestino);

    return true;
}

void concluirRecebimento() {
    if (arquivoRecebido) {
        arquivoRecebido.close();
    }

    if (mensagemErro.length() > 0) {
        FFat.remove(CAMINHO_UPLOAD_TEMPORARIO);

        return;
    }

    bool salvo;

    if (caminhoDestino == CAMINHO_RADIOS_ATIVO) {
        salvo = salvarListaRadiosRecebida();
    } else if (caminhoDestino == CAMINHO_ALARMES_ATIVO) {
        salvo = salvarListaAlarmesRecebida();
    } else {
        salvo = substituirArquivoComum();
    }

    FFat.remove(CAMINHO_UPLOAD_TEMPORARIO);

    uploadConcluido = salvo;
}

void cancelarRecebimento() {
    if (arquivoRecebido) {
        arquivoRecebido.close();
    }

    FFat.remove(CAMINHO_UPLOAD_TEMPORARIO);

    mensagemErro = "Upload interrompido";
}

}

void processarDadosUpload(WebServer& servidor) {
    HTTPUpload& upload = servidor.upload();

    if (upload.status == UPLOAD_FILE_START) {
        iniciarRecebimento(upload);

        return;
    }

    if (upload.status == UPLOAD_FILE_WRITE) {
        gravarParteRecebida(upload);

        return;
    }

    if (upload.status == UPLOAD_FILE_END) {
        concluirRecebimento();

        return;
    }

    if (upload.status == UPLOAD_FILE_ABORTED) {
        cancelarRecebimento();
    }
}

void responderResultadoUpload(WebServer& servidor) {
    if (
        uploadConcluido &&
        mensagemErro.length() == 0
    ) {
        servidor.send(
            200,
            "application/json",
            "{\"sucesso\":true}"
        );

        return;
    }

    String erro =
        mensagemErro.length() > 0
            ? mensagemErro
            : "Upload não concluído";

    JsonDocument documento;

    documento["erro"] = erro;

    String resposta;

    serializeJson(documento, resposta);

    servidor.send(
        500,
        "application/json",
        resposta
    );
}

bool iniciarArmazenamentoEServidorWeb(bool ativarServidor) {
    // Um ESP32 novo ainda não possui um sistema de arquivos na partição.
    // A formatação na falha torna o formulário incorporado de /upload
    // acessível para restaurar os arquivos do painel.
    if (!FFat.begin(true)) {
        Serial.println(
            "Falha ao iniciar o FFat."
        );

        return false;
    }

    servidor.on("/", HTTP_GET, abrirPagina);
    servidor.on("/alarmes", HTTP_GET, abrirPagina);
    servidor.on("/upload", HTTP_GET, abrirPagina);
    servidor.on("/recuperacao", HTTP_GET, abrirRecuperacao);

    servidor.on(
        "/api/radios",
        HTTP_GET,
        []() {
            responderListaRadios(servidor);
        }
    );

#if RADIO_UI_TFT_POC
    iniciarEstudio(servidor);
    servidor.on("/aparencia", HTTP_GET, []() {
        servidor.sendHeader("Location", "/estudio");
        servidor.send(302);
    });
    servidor.on("/estudio", HTTP_GET, []() {
        servidor.sendHeader("Cache-Control", "no-store");
        if (!enviarPaginaHtmlDaFfat("/editor_tft_autonomo.html")) {
            servidor.send(404, "text/plain", "Envie editor_tft_autonomo.html pelo menu Arquivos.");
        }
    });
#endif

    servidor.on("/api/clima/coordenadas", HTTP_GET, []() {
        responderCoordenadasPrevisaoClima(servidor);
    });

    servidor.on("/api/clima/coordenadas", HTTP_PUT, []() {
        atualizarCoordenadasPrevisaoClimaPelaApi(servidor);
    });

    servidor.on("/api/clima/google", HTTP_GET, []() {
        responderConfiguracaoProvedorClima(servidor);
    });

    servidor.on("/api/clima/google", HTTP_PUT, []() {
        atualizarConfiguracaoProvedorClimaPelaApi(servidor);
    });

    servidor.on("/api/clima/previsao", HTTP_GET, []() {
        responderPrevisaoRelogio(servidor);
    });

    // Assets compartilhados pelas páginas HTML. Ficam na FFat junto com elas
    // para que possam ser atualizados pelo próprio formulário de upload.
    servidor.on(
        "/comum.css",
        HTTP_GET,
        abrirEstiloComum
    );

    servidor.on(
        "/comum.js",
        HTTP_GET,
        abrirScriptComum
    );

    servidor.on(
        "/api/alarmes",
        HTTP_GET,
        []() {
            responderListaAlarmes(servidor);
        }
    );

    servidor.on(
        "/api/alarmes",
        HTTP_POST,
        []() {
            adicionarAlarmePelaApi(servidor);
        }
    );

    servidor.on(
        "/api/alarmes",
        HTTP_PUT,
        []() {
            atualizarAlarmePelaApi(servidor);
        }
    );

    servidor.on(
        "/api/alarmes",
        HTTP_DELETE,
        []() {
            excluirAlarmePelaApi(servidor);
        }
    );

    servidor.on(
        "/api/radios-alarmes",
        HTTP_GET,
        []() {
            responderRadiosParaAlarmes(servidor);
        }
    );

    servidor.on(
        "/api/sons-dfplayer",
        HTTP_GET,
        []() {
            responderCatalogoSonsDfPlayer(servidor);
        }
    );

    servidor.on(
        "/api/chime",
        HTTP_GET,
        []() {
            responderConfiguracaoChime(servidor);
        }
    );

    servidor.on(
        "/api/chime",
        HTTP_PUT,
        []() {
            atualizarConfiguracaoChime(servidor);
        }
    );

    servidor.on(
        "/api/chime/preview",
        HTTP_POST,
        []() {
            reproduzirPreviaChime(servidor);
        }
    );

    servidor.on("/api/radios", HTTP_POST, []() { salvarRadioPelaApi(servidor); });
    servidor.on("/api/radios", HTTP_PUT, []() { salvarRadioPelaApi(servidor); });

    servidor.on(
        "/api/radios",
        HTTP_DELETE,
        []() {
            excluirRadioPelaApi(servidor);
        }
    );

    servidor.on(
        "/api/v1/status",
        HTTP_GET,
        responderStatusSistema
    );

    servidor.on("/api/v1/diagnostico/aac", HTTP_POST, []() {
        if (!iniciarTesteAac()) {
            servidor.send(409, "text/plain", "Requer radio AAC tocando sem outro teste ativo.");
            return;
        }
        servidor.send(202, "text/plain", "Teste iniciado. Consulte /api/v1/status em 70 segundos.");
    });

    servidor.on("/api/arquivos", HTTP_DELETE, excluirArquivo);
    servidor.on(
        "/api/arquivos",
        HTTP_GET,
        listarArquivos
    );

    servidor.on(
        "/upload",
        HTTP_POST,
        []() {
            responderResultadoUpload(servidor);
        },
        []() {
            processarDadosUpload(servidor);
        }
    );

    servidor.onNotFound([]() {
        servidor.send(
            404,
            "application/json",
            "{\"erro\":\"Endereço não encontrado\"}"
        );
    });

    if (!ativarServidor) {
        servidorAtivo = false;
        Serial.println(
            "Armazenamento e rotas preparados; servidor web em standby."
        );
        return true;
    }

    servidor.begin();
    servidorAtivo = true;

    Serial.println(
        "Servidor web iniciado."
    );

    Serial.print(
        "Acesse: http://"
    );

    Serial.println(
        WiFi.localIP()
    );

    Serial.print(
        "Upload: http://"
    );

    Serial.print(
        WiFi.localIP()
    );

    Serial.println(
        "/upload"
    );

    return true;
}

void desativarServidorWeb() {
    if (!servidorAtivo) {
        return;
    }

    servidor.stop();
    servidorAtivo = false;

    Serial.println("Servidor web desativado.");
}

void reativarServidorWeb() {
    if (servidorAtivo) {
        return;
    }

    servidor.begin();
    servidorAtivo = true;

    Serial.println("Servidor web reativado.");
}

void processarServidorWeb(bool reproduzindoRadio) {
    if (!servidorAtivo) {
        return;
    }

    // Espaça apenas a espera por novas conexões. Transferências seguem sem pausa.
    if (reproduzindoRadio && servidor.client().fd() < 0) {
        static uint32_t ultimaConsultaMs = 0;
        constexpr uint32_t intervaloMs = 10;
        const uint32_t agora = millis();
        if (agora - ultimaConsultaMs < intervaloMs) return;
        ultimaConsultaMs = agora;
    }
    servidor.handleClient();
}
