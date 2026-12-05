#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>

namespace {

constexpr int UART_DFPLAYER = 2;
constexpr int PIN_ESP_RX = 19;
constexpr int PIN_ESP_TX = 20;
constexpr uint32_t BAUD_DFPLAYER = 9600;
constexpr uint32_t INTERVALO_TENTATIVA_MS = 5000;
constexpr uint8_t VOLUME = 15;
constexpr uint8_t COMANDO_CONSULTAR_VOLUME = 0x43;
constexpr uint8_t COMANDO_CONTAR_ARQUIVOS_SD = 0x48;

enum class Etapa : uint8_t {
    AGUARDANDO_INICIALIZACAO,
    AGUARDANDO_VOLUME,
    AGUARDANDO_CONTAGEM,
    REPRODUZINDO,
    CONCLUIDO
};

HardwareSerial serialDfPlayer(UART_DFPLAYER);
DFRobotDFPlayerMini dfPlayer;

Etapa etapa = Etapa::AGUARDANDO_INICIALIZACAO;
uint32_t inicioInicializacao = 0;
uint32_t ultimaTentativa = 0;
int quantidadeArquivos = 0;
int arquivoAtual = 1;

const char* nomeEvento(uint8_t evento) {
    switch (evento) {
        case TimeOut: return "timeout";
        case WrongStack: return "quadro serial invalido";
        case DFPlayerCardInserted: return "cartao inserido";
        case DFPlayerCardRemoved: return "cartao removido";
        case DFPlayerCardOnline: return "cartao online";
        case DFPlayerPlayFinished: return "reproducao concluida";
        case DFPlayerError: return "erro do modulo";
        case DFPlayerUSBInserted: return "USB inserido";
        case DFPlayerUSBRemoved: return "USB removido";
        case DFPlayerUSBOnline: return "USB online";
        case DFPlayerCardUSBOnline: return "cartao e USB online";
        case DFPlayerFeedBack: return "resposta de comando";
        default: return "evento desconhecido";
    }
}

const char* nomeErro(uint16_t erro) {
    switch (erro) {
        case Busy: return "cartao ausente ou modulo ocupado";
        case Sleeping: return "modulo em repouso";
        case SerialWrongStack: return "quadro serial incorreto";
        case CheckSumNotMatch: return "checksum incorreto";
        case FileIndexOut: return "indice de arquivo inexistente";
        case FileMismatch: return "arquivo nao encontrado";
        case Advertise: return "intercalacao indisponivel";
        default: return "erro desconhecido";
    }
}

void consultarVolume();
void consultarQuantidadeCartao();

void tocarArquivoAtual() {
    Serial.printf(
        "[PLAY] Enviando reproducao do arquivo %d de %d.\n",
        arquivoAtual,
        quantidadeArquivos
    );
    dfPlayer.play(arquivoAtual);
    Serial.println("[PLAY] Comando transmitido; aguardando evento do DFPlayer.");
}

void iniciarLeituraCartao() {
    Serial.println("[OK] Leitor DFPlayer encontrado.");
    Serial.println("[OK] Comunicacao UART bidirecional confirmada.");

    etapa = Etapa::AGUARDANDO_CONTAGEM;
    Serial.println("[DFPLAYER] Selecionando o cartao SD como fonte.");
    dfPlayer.outputDevice(DFPLAYER_DEVICE_SD);
    Serial.println("[DFPLAYER] Comando de selecao do SD enviado.");

    Serial.printf("[DFPLAYER] Ajustando volume para %u de 30.\n", VOLUME);
    dfPlayer.volume(VOLUME);
    Serial.println("[DFPLAYER] Comando de volume enviado.");

    consultarQuantidadeCartao();
}

void tratarResposta(uint8_t evento, uint8_t comando, uint16_t detalhe) {
    if (evento == TimeOut) {
        Serial.printf(
            "[RX] Timeout sem novo quadro; ultimo comando decodificado=0x%02X.\n",
            static_cast<unsigned>(comando)
        );
    } else {
        Serial.printf(
            "[RX] Evento=%u (%s), comando=0x%02X, detalhe=%u.\n",
            static_cast<unsigned>(evento),
            nomeEvento(evento),
            static_cast<unsigned>(comando),
            static_cast<unsigned>(detalhe)
        );
    }

    if (evento == DFPlayerCardOnline || evento == DFPlayerCardInserted ||
        evento == DFPlayerCardUSBOnline) {
        Serial.println("[OK] O DFPlayer informou que o cartao SD esta presente.");
        if (etapa == Etapa::AGUARDANDO_INICIALIZACAO) {
            consultarVolume();
        }
        return;
    }

    if (evento == DFPlayerCardRemoved) {
        Serial.println("[ERRO] O cartao SD foi removido; aguardando reinsercao.");
        etapa = Etapa::AGUARDANDO_INICIALIZACAO;
        inicioInicializacao = millis();
        quantidadeArquivos = 0;
        arquivoAtual = 1;
        return;
    }

    if (evento == DFPlayerFeedBack &&
        comando == COMANDO_CONSULTAR_VOLUME &&
        etapa == Etapa::AGUARDANDO_VOLUME) {
        if (detalhe > 30) {
            Serial.printf("[ERRO] Volume invalido recebido: %u.\n", detalhe);
            return;
        }
        Serial.printf("[OK] Consulta de volume respondida: %u de 30.\n", detalhe);
        iniciarLeituraCartao();
        return;
    }

    if (evento == DFPlayerFeedBack &&
        comando == COMANDO_CONTAR_ARQUIVOS_SD &&
        etapa == Etapa::AGUARDANDO_CONTAGEM) {
        quantidadeArquivos = detalhe;
        Serial.printf("[OK] Cartao respondeu: %d arquivo(s).\n", quantidadeArquivos);
        if (quantidadeArquivos == 0) {
            Serial.println("[ERRO] O cartao esta acessivel, mas nao contem arquivos.");
            etapa = Etapa::CONCLUIDO;
            return;
        }

        Serial.println("[SD] Listando todos os indices reproduziveis:");
        for (int numero = 1; numero <= quantidadeArquivos; numero++) {
            Serial.printf("[SD] Arquivo %d de %d.\n", numero, quantidadeArquivos);
        }
        Serial.println("[OK] Leitura do cartao concluida.");

        Serial.println("[DFPLAYER] Desabilitando ACK sem reiniciar o modulo.");
        dfPlayer.begin(serialDfPlayer, false, false);
        Serial.println("[OK] ACK desabilitado para a reproducao.");

        arquivoAtual = 1;
        etapa = Etapa::REPRODUZINDO;
        Serial.println("[TESTE] Iniciando reproducao sequencial.");
        tocarArquivoAtual();
        return;
    }

    if (evento == DFPlayerPlayFinished) {
        if (etapa != Etapa::REPRODUZINDO) {
            Serial.println("[AVISO] Evento de fim recebido fora da etapa de reproducao.");
            return;
        }
        if (detalhe != arquivoAtual) {
            Serial.printf(
                "[AVISO] Fim do arquivo %u ignorado; o arquivo atual e %d.\n",
                static_cast<unsigned>(detalhe),
                arquivoAtual
            );
            return;
        }
        Serial.printf(
            "[OK] DFPlayer informou o fim do arquivo %u esperado.\n",
            static_cast<unsigned>(detalhe)
        );
        if (arquivoAtual >= quantidadeArquivos) {
            etapa = Etapa::CONCLUIDO;
            Serial.println("[OK] Todos os arquivos foram reproduzidos.");
            Serial.println("=== Teste concluido ===");
            return;
        }
        arquivoAtual++;
        Serial.printf("[TESTE] Avancando para o arquivo %d.\n", arquivoAtual);
        tocarArquivoAtual();
        return;
    }

    if (evento == DFPlayerError) {
        Serial.printf(
            "[ERRO] DFPlayer: codigo=%u (%s).\n",
            static_cast<unsigned>(detalhe),
            nomeErro(detalhe)
        );
        if (etapa == Etapa::REPRODUZINDO) {
            etapa = Etapa::CONCLUIDO;
            Serial.println("[ERRO] Reproducao interrompida.");
        }
        return;
    }

    if (evento == TimeOut) {
        if (etapa == Etapa::AGUARDANDO_VOLUME ||
            etapa == Etapa::AGUARDANDO_CONTAGEM) {
            Serial.println("[AVISO] Consulta pendente; uma nova tentativa sera feita.");
        } else {
            Serial.println("[AVISO] Timeout registrado sem alterar a reproducao.");
        }
        return;
    }

    Serial.println("[INFO] Evento registrado; nenhuma acao adicional necessaria.");
}

void consultarVolume() {
    etapa = Etapa::AGUARDANDO_VOLUME;
    ultimaTentativa = millis();
    Serial.println("[DFPLAYER] Consultando o volume para validar a comunicacao UART.");

    dfPlayer.readVolume();
    const uint8_t evento = dfPlayer.readType();
    const uint16_t detalhe = dfPlayer.read();
    const uint8_t comando = dfPlayer.readCommand();
    tratarResposta(evento, comando, detalhe);
}

void consultarQuantidadeCartao() {
    etapa = Etapa::AGUARDANDO_CONTAGEM;
    ultimaTentativa = millis();
    Serial.println("[SD] Consultando a quantidade total de arquivos.");

    dfPlayer.readFileCounts();
    const uint8_t evento = dfPlayer.readType();
    const uint16_t detalhe = dfPlayer.read();
    const uint8_t comando = dfPlayer.readCommand();
    tratarResposta(evento, comando, detalhe);
}

}

void setup() {
    Serial.begin(115200);
    Serial.println("\n=== Diagnostico completo do DFPlayer Mini ===");
    Serial.println("[OK] Terminal serial iniciado em 115200 baud.");

    Serial.printf(
        "[UART] Iniciando UART%d em %lu baud, RX=GPIO%d, TX=GPIO%d.\n",
        UART_DFPLAYER,
        static_cast<unsigned long>(BAUD_DFPLAYER),
        PIN_ESP_RX,
        PIN_ESP_TX
    );
    serialDfPlayer.begin(BAUD_DFPLAYER, SERIAL_8N1, PIN_ESP_RX, PIN_ESP_TX);
    Serial.println("[OK] UART do DFPlayer configurada.");

    inicioInicializacao = millis();
    Serial.println("[DFPLAYER] Enviando reset com ACK habilitado.");
    const bool midiaOnline = dfPlayer.begin(serialDfPlayer, true, true);
    if (midiaOnline) {
        Serial.println("[OK] O modulo respondeu ao reset e informou uma midia online.");
        consultarVolume();
    } else {
        Serial.println("[AVISO] Nenhuma midia foi informada durante a espera interna.");
        Serial.println("[DFPLAYER] Continuando a escuta de respostas tardias.");
    }
}

void loop() {
    while (dfPlayer.available()) {
        const uint8_t evento = dfPlayer.readType();
        const uint16_t detalhe = dfPlayer.read();
        const uint8_t comando = dfPlayer.readCommand();
        tratarResposta(evento, comando, detalhe);
    }

    const uint32_t agora = millis();
    if (
        etapa == Etapa::AGUARDANDO_INICIALIZACAO &&
        agora - inicioInicializacao >= INTERVALO_TENTATIVA_MS
    ) {
        Serial.println("[DFPLAYER] Prazo inicial concluido; testando o leitor pela UART.");
        consultarVolume();
    } else if (
        etapa == Etapa::AGUARDANDO_VOLUME &&
        agora - ultimaTentativa >= INTERVALO_TENTATIVA_MS
    ) {
        Serial.println("[DFPLAYER] Repetindo a consulta de volume sem descartar respostas tardias.");
        consultarVolume();
    } else if (
        etapa == Etapa::AGUARDANDO_CONTAGEM &&
        agora - ultimaTentativa >= INTERVALO_TENTATIVA_MS
    ) {
        Serial.println("[SD] Repetindo a consulta de arquivos sem descartar respostas tardias.");
        consultarQuantidadeCartao();
    }
}
