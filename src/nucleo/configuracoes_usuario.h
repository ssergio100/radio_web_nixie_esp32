#ifndef CONFIGURACOES_USUARIO_H
#define CONFIGURACOES_USUARIO_H

#include <Arduino.h>

#include "src/radio/radio_fm.h"

// Tema visual persistido. As paletas concretas vivem em display_radio.h,
// que depende deste cabeçalho (e não o contrário).
enum class TemaUiTft : uint8_t {
    LARANJA,
    VERDE,
    AZUL,
    BRANCO,
    VERMELHO,
    APENAS_LARANJA
};

const char* nomeTemaTft(TemaUiTft tema);
const char* nomeTemaTftCurto(TemaUiTft tema);

struct ConfiguracoesUsuario {
    bool sincronizacaoAutomatica = true;
    uint16_t repousoTftMinutos = 0;
    TemaUiTft temaTft = TemaUiTft::LARANJA;
    uint8_t atenuacaoFmDb = 0;
    uint8_t atenuacaoRadioWebDb = 0;
    uint8_t atenuacaoDfPlayerDb = 0;
    AjustesRecepcaoRadioFm radioFm;
};

// Preferências pequenas e independentes do catálogo e dos alarmes. São
// gravadas em NVS somente quando o usuário confirma uma alteração.
ConfiguracoesUsuario carregarConfiguracoesUsuario();
bool salvarConfiguracoesUsuario(const ConfiguracoesUsuario& configuracoes);

// Atenuação por fonte: a interface escolhe a fonte pelo índice 0..2.
enum class FonteAtenuacao : uint8_t {
    RADIO_FM,
    RADIO_WEB,
    DFPLAYER
};

const char* nomeFonteAtenuacao(FonteAtenuacao fonte);
uint8_t obterAtenuacaoFonte(
    const ConfiguracoesUsuario& configuracoes,
    FonteAtenuacao fonte
);
void formatarAtenuacaoFonte(
    uint8_t atenuacaoDb,
    char* destino,
    size_t tamanho
);
// Atualiza a preferência e aplica o novo valor no módulo de áudio dono da
// fonte. volumeAtual só é usado pela FM, cujo volume depende do equipamento.
void aplicarAtenuacaoFonte(
    ConfiguracoesUsuario& configuracoes,
    FonteAtenuacao fonte,
    uint8_t atenuacaoDb,
    int volumeAtual
);

#endif
