#include "src/audio/dfplayer.h"

#include "src/audio/amplificador_tpa2016d2.h"
#include "src/nucleo/configuracao.h"

#include <DFRobotDFPlayerMini.h>
#include <cmath>
#include <cstdio>

namespace {

static_assert(
    VOLUME_MAXIMO > 0,
    "A escala geral de volume precisa ter limite positivo."
);

HardwareSerial serialDfPlayer(UART_DFPLAYER);
DFRobotDFPlayerMini driverDfPlayer;
EstadoDfPlayer estado;
CatalogoSonsDfPlayer catalogo;
bool nivelBusyConhecido = false;
bool ultimoBusyAtivo = false;
uint8_t atenuacaoDfPlayerDb = 0;
constexpr uint8_t COMANDO_CONSULTAR_VOLUME = 0x43;
constexpr uint8_t COMANDO_CONTAR_ARQUIVOS_SD = 0x48;
constexpr uint8_t TENTATIVAS_CONSULTA = 2;
constexpr uint32_t PRAZO_RESPOSTA_TARDIA_MS = 5000;

void definirUsoDfPlayer(bool ativo) {
    definirFonteAmplificadorTpa2016d2(
        FonteAmplificadorTpa2016d2::DFPLAYER,
        ativo
    );
}

void desativarSaidaDfPlayer() {
    if (estado.uso == UsoDfPlayer::NENHUM) {
        definirUsoDfPlayer(false);
        return;
    }

    if (DEBUG_CHIME) {
        Serial.printf(
            "CHIME DEBUG DFPlayer desligando: uso=%u fase=%u.\n",
            static_cast<unsigned>(estado.uso),
            static_cast<unsigned>(estado.fase)
        );
    }

    definirUsoDfPlayer(false);
}

uint8_t limitarVolumeEquipamento(uint8_t volume) {
    return volume > VOLUME_MAXIMO ? VOLUME_MAXIMO : volume;
}

uint8_t converterVolumeParaModulo(uint8_t volumeEquipamento) {
    const uint16_t volumeLimitado =
        limitarVolumeEquipamento(volumeEquipamento);
    const uint8_t volumeBase = static_cast<uint8_t>(
        (volumeLimitado * VOLUME_MAXIMO_DFPLAYER + VOLUME_MAXIMO / 2) /
        VOLUME_MAXIMO
    );
    if (volumeBase == 0 || atenuacaoDfPlayerDb == 0) {
        return volumeBase;
    }

    // O fabricante documenta apenas 30 níveis, sem equivalência em dB.
    // Aplicamos o fator linear correspondente e usamos o nível mais próximo.
    const float fator = powf(
        10.0f,
        -static_cast<float>(atenuacaoDfPlayerDb) / 20.0f
    );
    return static_cast<uint8_t>(constrain(
        static_cast<int>(lroundf(volumeBase * fator)),
        0,
        static_cast<int>(VOLUME_MAXIMO_DFPLAYER)
    ));
}

bool consultarDfPlayer(uint8_t comandoEsperado, uint16_t& valor) {
    for (uint8_t tentativa = 1; tentativa <= TENTATIVAS_CONSULTA; tentativa++) {
        const uint32_t inicioConsulta = millis();
        if (comandoEsperado == COMANDO_CONSULTAR_VOLUME) {
            driverDfPlayer.readVolume();
        } else {
            driverDfPlayer.readFileCounts();
        }

        bool respostaImediata = true;
        while (
            respostaImediata ||
            millis() - inicioConsulta < PRAZO_RESPOSTA_TARDIA_MS
        ) {
            if (!respostaImediata && !driverDfPlayer.available()) {
                delay(1);
                continue;
            }
            respostaImediata = false;

            const uint8_t evento = driverDfPlayer.readType();
            const uint16_t detalhe = driverDfPlayer.read();
            const uint8_t comando = driverDfPlayer.readCommand();
            estado.ultimoEvento = evento;
            estado.detalheUltimoEvento = detalhe;

            if (evento == TimeOut) {
                Serial.printf(
                    "DFPlayer RX: timeout; ultimo comando=0x%02X.\n",
                    static_cast<unsigned>(comando)
                );
            } else {
                Serial.printf(
                    "DFPlayer RX: evento=%u comando=0x%02X detalhe=%u.\n",
                    static_cast<unsigned>(evento),
                    static_cast<unsigned>(comando),
                    static_cast<unsigned>(detalhe)
                );
            }

            if (evento == DFPlayerError) {
                estado.avisosComunicacao++;
            }
            if (
                evento == DFPlayerFeedBack &&
                comando == comandoEsperado
            ) {
                valor = detalhe;
                return true;
            }
        }
        Serial.printf(
            "DFPlayer: consulta 0x%02X sem resposta valida, tentativa %u/%u.\n",
            static_cast<unsigned>(comandoEsperado),
            static_cast<unsigned>(tentativa),
            static_cast<unsigned>(TENTATIVAS_CONSULTA)
        );
    }
    return false;
}

bool erroInterrompeReproducao(uint16_t detalhe) {
    return
        detalhe == Busy ||
        detalhe == Sleeping ||
        detalhe == FileIndexOut ||
        detalhe == FileMismatch;
}

}

bool iniciarDfPlayer() {
    estado = EstadoDfPlayer{};
    catalogo = CatalogoSonsDfPlayer{};
    nivelBusyConhecido = false;
    ultimoBusyAtivo = false;
    estado.volumeEquipamento = limitarVolumeEquipamento(VOLUME_PADRAO);
    estado.volumeModulo =
        converterVolumeParaModulo(estado.volumeEquipamento);

    pinMode(PIN_DFPLAYER_BUSY, INPUT_PULLUP);
    serialDfPlayer.begin(
        BAUD_DFPLAYER,
        SERIAL_8N1,
        PIN_DFPLAYER_TX,  // RX do ESP recebe o TX do DFPlayer.
        PIN_DFPLAYER_RX   // TX do ESP envia ao RX do DFPlayer.
    );

    // O ACK permanece ativo enquanto as consultas de inicialização são
    // serializadas. Respostas tardias são preservadas e filtradas pelo comando.
    driverDfPlayer.setTimeOut(TIMEOUT_DFPLAYER_MS);
    const bool midiaOnline = driverDfPlayer.begin(serialDfPlayer, true, true);
    Serial.printf(
        "DFPlayer: reset concluido; midia durante begin=%u.\n",
        midiaOnline ? 1U : 0U
    );

    uint16_t volumeLido = 0;
    if (!consultarDfPlayer(COMANDO_CONSULTAR_VOLUME, volumeLido)) {
        estado.erro = ErroDfPlayer::MODULO_NAO_RESPONDE;
        estado.fase = FaseDfPlayer::ERRO;
        return false;
    }
    estado.moduloRespondendo = true;
    Serial.printf(
        "DFPlayer: comunicacao bidirecional confirmada; volume=%u/30.\n",
        static_cast<unsigned>(volumeLido)
    );

    driverDfPlayer.outputDevice(DFPLAYER_DEVICE_SD);
    driverDfPlayer.volume(estado.volumeModulo);

    uint16_t quantidadeSons = 0;
    const bool cartaoRespondeu = consultarDfPlayer(
        COMANDO_CONTAR_ARQUIVOS_SD,
        quantidadeSons
    );

    // O ACK deixa de ser necessário após as consultas confirmadas. A segunda
    // chamada a begin apenas altera esse modo; não reinicia o módulo.
    driverDfPlayer.begin(serialDfPlayer, false, false);
    if (!cartaoRespondeu) {
        estado.erro = ErroDfPlayer::PASTA_SEM_SONS;
        estado.fase = FaseDfPlayer::ERRO;
        return false;
    }

    catalogo.disponivel = quantidadeSons > 0;
    catalogo.quantidade = catalogo.disponivel
        ? static_cast<uint8_t>(quantidadeSons > 255 ? 255 : quantidadeSons)
        : 0;
    if (!catalogo.disponivel) {
        estado.erro = ErroDfPlayer::PASTA_SEM_SONS;
        estado.fase = FaseDfPlayer::ERRO;
        return false;
    }

    estado.quantidadeSons = catalogo.quantidade;
    estado.pronto = true;
    estado.erro = ErroDfPlayer::NENHUM;
    estado.fase = FaseDfPlayer::PRONTO;

    Serial.printf(
        "DFPlayer: %u som(ns) encontrado(s) em /%02u.\n",
        static_cast<unsigned>(estado.quantidadeSons),
        static_cast<unsigned>(PASTA_SONS_DFPLAYER)
    );
    return true;
}

void processarDfPlayer() {
    if (!estado.moduloRespondendo) {
        return;
    }

    const bool estavaReproduzindo = estado.reproduzindo;
    estado.reproduzindo = digitalRead(PIN_DFPLAYER_BUSY) == LOW;
    if (
        DEBUG_CHIME &&
        (
            !nivelBusyConhecido ||
            estado.reproduzindo != ultimoBusyAtivo
        )
    ) {
        nivelBusyConhecido = true;
        ultimoBusyAtivo = estado.reproduzindo;
        Serial.printf(
            "CHIME DEBUG DFPlayer BUSY=%u uso=%u fase=%u.\n",
            estado.reproduzindo ? 1U : 0U,
            static_cast<unsigned>(estado.uso),
            static_cast<unsigned>(estado.fase)
        );
    }
    if (
        estado.reproduzindo &&
        estado.fase == FaseDfPlayer::INICIANDO
    ) {
        estado.fase = FaseDfPlayer::TOCANDO;
    } else if (
        !estado.reproduzindo &&
        estavaReproduzindo &&
        estado.fase == FaseDfPlayer::TOCANDO
    ) {
        // Alguns módulos não enviam o evento PlayFinished de forma confiável.
        // A borda do pino BUSY também conclui a reprodução sem bloquear o loop.
        estado.fase = FaseDfPlayer::CONCLUIDO;
    }

    while (driverDfPlayer.available()) {
        const uint8_t tipo = driverDfPlayer.readType();
        const uint16_t detalhe = driverDfPlayer.read();
        estado.ultimoEvento = tipo;
        estado.detalheUltimoEvento = detalhe;

        if (
            tipo == DFPlayerPlayFinished &&
            detalhe == estado.somAtual
        ) {
            estado.reproduzindo = false;
            estado.fase = FaseDfPlayer::CONCLUIDO;
        } else if (tipo == DFPlayerPlayFinished) {
            estado.avisosComunicacao++;
            Serial.printf(
                "DFPlayer: fim duplicado do som %u ignorado; atual=%u.\n",
                static_cast<unsigned>(detalhe),
                static_cast<unsigned>(estado.somAtual)
            );
        } else if (tipo == DFPlayerCardRemoved) {
            estado.pronto = false;
            estado.quantidadeSons = 0;
            catalogo = CatalogoSonsDfPlayer{};
            estado.erro = ErroDfPlayer::PASTA_SEM_SONS;
            estado.fase = FaseDfPlayer::ERRO;
            desativarSaidaDfPlayer();
        } else if (tipo == DFPlayerError) {
            if (
                erroInterrompeReproducao(detalhe) &&
                (
                    estado.fase == FaseDfPlayer::INICIANDO ||
                    estado.fase == FaseDfPlayer::TOCANDO
                )
            ) {
                estado.erro = ErroDfPlayer::ERRO_REPORTADO_PELO_MODULO;
                estado.fase = FaseDfPlayer::ERRO;
                estado.reproduzindo = false;
                desativarSaidaDfPlayer();
                Serial.printf(
                    "DFPlayer: falha de reproducao %u.\n",
                    static_cast<unsigned>(detalhe)
                );
            } else {
                estado.avisosComunicacao++;
                Serial.printf(
                    "DFPlayer: aviso serial %u ignorado; audio mantido.\n",
                    static_cast<unsigned>(detalhe)
                );
            }
        }
    }
}

CatalogoSonsDfPlayer obterCatalogoSonsDfPlayer() {
    return catalogo;
}

bool obterSomDfPlayer(uint8_t numeroSom, SomDfPlayer& som) {
    if (
        !catalogo.disponivel ||
        numeroSom == 0 ||
        numeroSom > catalogo.quantidade
    ) {
        return false;
    }

    som = SomDfPlayer{};
    som.numero = numeroSom;
    snprintf(
        som.arquivo,
        sizeof(som.arquivo),
        "%03u.mp3",
        static_cast<unsigned>(numeroSom)
    );
    snprintf(
        som.nome,
        sizeof(som.nome),
        "Som %03u",
        static_cast<unsigned>(numeroSom)
    );
    return true;
}

bool reproduzirSomDfPlayer(
    uint8_t numeroSom,
    uint8_t volumeEquipamento,
    UsoDfPlayer uso
) {
    if (!estado.pronto && !iniciarDfPlayer()) {
        if (DEBUG_CHIME) {
            Serial.printf(
                "CHIME DEBUG DFPlayer rejeitou pedido apos nova sondagem: "
                "fase=%u erroAnterior=%u.\n",
                static_cast<unsigned>(estado.fase),
                static_cast<unsigned>(estado.erro)
            );
        }
        return false;
    }

    if (
        numeroSom == 0 ||
        numeroSom > estado.quantidadeSons
    ) {
        if (DEBUG_CHIME) {
            Serial.printf(
                "CHIME DEBUG DFPlayer rejeitou som %u; quantidade=%u.\n",
                static_cast<unsigned>(numeroSom),
                static_cast<unsigned>(estado.quantidadeSons)
            );
        }
        estado.erro = ErroDfPlayer::NUMERO_DE_SOM_INVALIDO;
        estado.fase = FaseDfPlayer::ERRO;
        return false;
    }

    if (uso == UsoDfPlayer::NENHUM) {
        if (DEBUG_CHIME) {
            Serial.println(
                "CHIME DEBUG DFPlayer rejeitou pedido sem finalidade."
            );
        }
        estado.erro = ErroDfPlayer::NAO_INICIADO;
        estado.fase = FaseDfPlayer::ERRO;
        return false;
    }

    definirVolumeDfPlayer(volumeEquipamento);

    definirUsoDfPlayer(true);

    if (DEBUG_CHIME) {
        Serial.printf(
            "CHIME DEBUG DFPlayer pedido: uso=%u som=%03u volume=%u/%u "
            "volumeModulo=%u pronto=%u quantidade=%u BUSY=%u.\n",
            static_cast<unsigned>(uso),
            static_cast<unsigned>(numeroSom),
            static_cast<unsigned>(estado.volumeEquipamento),
            static_cast<unsigned>(VOLUME_MAXIMO),
            static_cast<unsigned>(estado.volumeModulo),
            estado.pronto ? 1U : 0U,
            static_cast<unsigned>(estado.quantidadeSons),
            digitalRead(PIN_DFPLAYER_BUSY) == LOW ? 1U : 0U
        );
    }

    driverDfPlayer.play(numeroSom);
    estado.somAtual = numeroSom;
    estado.reproduzindo = false;
    estado.fase = FaseDfPlayer::INICIANDO;
    estado.uso = uso;
    estado.erro = ErroDfPlayer::NENHUM;
    if (DEBUG_CHIME) {
        Serial.printf(
            "CHIME DEBUG comando play enviado: indice=%03u.\n",
            static_cast<unsigned>(numeroSom)
        );
    }
    return true;
}

void pararDfPlayer() {
    if (estado.moduloRespondendo) {
        driverDfPlayer.stop();
    }

    // O TPA2016D2 silencia a saída mesmo se a UART deixou de responder.
    desativarSaidaDfPlayer();
    estado.reproduzindo = false;
    estado.fase = estado.pronto
        ? FaseDfPlayer::PRONTO
        : FaseDfPlayer::INDISPONIVEL;
    estado.uso = UsoDfPlayer::NENHUM;
}

void definirVolumeDfPlayer(uint8_t volumeEquipamento) {
    const uint8_t volumeLimitado =
        limitarVolumeEquipamento(volumeEquipamento);
    const uint8_t volumeModulo = converterVolumeParaModulo(volumeLimitado);
    const bool volumeAlterado = volumeModulo != estado.volumeModulo;
    estado.volumeEquipamento = volumeLimitado;
    estado.volumeModulo = volumeModulo;
    if (estado.moduloRespondendo && volumeAlterado) {
        driverDfPlayer.volume(volumeModulo);
    }
}

void configurarAtenuacaoDfPlayer(uint8_t atenuacaoDb) {
    atenuacaoDfPlayerDb = min(atenuacaoDb, ATENUACAO_MAXIMA_DB);
    estado.volumeModulo = converterVolumeParaModulo(
        estado.volumeEquipamento
    );
    if (estado.moduloRespondendo) {
        driverDfPlayer.volume(estado.volumeModulo);
    }
}

EstadoDfPlayer obterEstadoDfPlayer() {
    return estado;
}

const char* obterTextoFaseDfPlayer(FaseDfPlayer fase) {
    switch (fase) {
        case FaseDfPlayer::PRONTO:
            return "pronto";
        case FaseDfPlayer::INICIANDO:
            return "iniciando";
        case FaseDfPlayer::TOCANDO:
            return "tocando";
        case FaseDfPlayer::CONCLUIDO:
            return "concluido";
        case FaseDfPlayer::ERRO:
            return "erro";
        case FaseDfPlayer::INDISPONIVEL:
        default:
            return "indisponivel";
    }
}
