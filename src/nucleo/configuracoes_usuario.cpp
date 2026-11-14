#include "src/nucleo/configuracoes_usuario.h"

#include <Preferences.h>

#include "src/audio/audio_radio.h"
#include "src/nucleo/configuracao.h"
#include "src/audio/dfplayer.h"
#include "src/radio/radio_fm.h"

namespace {

constexpr const char* ESPACO_NVS = "radio_ui";
constexpr uint16_t REPOUSOS_VALIDOS[] = {0, 1, 2, 5, 10, 15, 30};

uint8_t limitarAtenuacao(uint8_t atenuacaoDb) {
    return min(atenuacaoDb, ATENUACAO_MAXIMA_DB);
}

bool repousoValido(uint16_t minutos) {
    for (uint16_t valor : REPOUSOS_VALIDOS) {
        if (valor == minutos) {
            return true;
        }
    }
    return false;
}

uint8_t limitarBrilhoTft(uint8_t percentual) {
    return constrain(
        percentual,
        BRILHO_TFT_MINIMO_PERCENTUAL,
        BRILHO_TFT_MAXIMO_PERCENTUAL
    );
}

template <size_t N>
bool opcaoValida(uint16_t valor, const uint16_t (&opcoes)[N]) {
    for (uint16_t opcao : opcoes) {
        if (opcao == valor) {
            return true;
        }
    }
    return false;
}

bool larguraFmValida(uint16_t larguraKHz) {
    size_t quantidade = 0;
    const uint16_t* larguras = largurasBandaFm(quantidade);
    for (size_t indice = 0; indice < quantidade; indice++) {
        if (larguras[indice] == larguraKHz) {
            return true;
        }
    }
    return false;
}

}

ConfiguracoesUsuario carregarConfiguracoesUsuario() {
    ConfiguracoesUsuario configuracoes;
    Preferences preferencias;
    if (!preferencias.begin(ESPACO_NVS, true)) {
        return configuracoes;
    }

    configuracoes.sincronizacaoAutomatica =
        preferencias.getBool("ntp", true);
    uint16_t repouso = preferencias.getUShort("repouso", 0);
    configuracoes.repousoTftMinutos =
        repousoValido(repouso) ? repouso : 0;
    configuracoes.brilhoTftPercentual = limitarBrilhoTft(
        preferencias.getUChar(
            "tft_bl",
            BRILHO_TFT_PADRAO_PERCENTUAL
        )
    );

    uint8_t tema = preferencias.getUChar(
        "tema",
        static_cast<uint8_t>(TemaUiTft::LARANJA)
    );
    if (tema <= static_cast<uint8_t>(TemaUiTft::APENAS_LARANJA)) {
        configuracoes.temaTft = static_cast<TemaUiTft>(tema);
    }
    configuracoes.coresInvertidasTft = preferencias.getBool(
        "tft_inv",
        TFT_CORES_INVERTIDAS
    );
    configuracoes.ordemCoresBgrTft = preferencias.getBool(
        "tft_bgr",
        TFT_ORDEM_CORES_BGR
    );

    configuracoes.atenuacaoFmDb = limitarAtenuacao(
        preferencias.getUChar("att_fm", 0)
    );
    configuracoes.atenuacaoRadioWebDb = limitarAtenuacao(
        preferencias.getUChar("att_web", 0)
    );
    configuracoes.atenuacaoDfPlayerDb = limitarAtenuacao(
        preferencias.getUChar("att_df", 0)
    );
    uint16_t intervaloProtecaoNixie = preferencias.getUShort(
        "nx_int",
        NIXIE_INTERVALO_PROTECAO_CATODOS_PADRAO_MIN
    );
    configuracoes.intervaloProtecaoNixieMin = opcaoValida(
        intervaloProtecaoNixie,
        OPCOES_INTERVALO_PROTECAO_NIXIE_MIN
    ) ? intervaloProtecaoNixie
      : NIXIE_INTERVALO_PROTECAO_CATODOS_PADRAO_MIN;
    uint16_t duracaoProtecaoNixie = preferencias.getUShort(
        "nx_dur",
        NIXIE_DURACAO_PROTECAO_CATODOS_PADRAO_MS
    );
    configuracoes.duracaoProtecaoNixieMs = opcaoValida(
        duracaoProtecaoNixie,
        OPCOES_DURACAO_PROTECAO_NIXIE_MS
    ) ? duracaoProtecaoNixie
      : NIXIE_DURACAO_PROTECAO_CATODOS_PADRAO_MS;

    configuracoes.radioFm.sintoniaPorScanner =
        preferencias.getBool("fm_scan", true);
    uint16_t larguraFm = preferencias.getUShort("fm_bw", 0);
    configuracoes.radioFm.larguraBandaKHz =
        larguraFmValida(larguraFm) ? larguraFm : 0;
    configuracoes.radioFm.stereoAutomatico =
        preferencias.getBool("fm_st", true);
    configuracoes.radioFm.multipath =
        preferencias.getBool("fm_mph", true);
    configuracoes.radioFm.noiseBlanker =
        preferencias.getBool("fm_nb", true);
    configuracoes.radioFm.softmute =
        preferencias.getBool("fm_sm", true);
    configuracoes.radioFm.highcut =
        preferencias.getBool("fm_hc", true);
    uint8_t passo = preferencias.getUChar("fm_step", 10);
    configuracoes.radioFm.passoSintonia10kHz =
        passo == 5 || passo == 10 || passo == 20 ? passo : 10;
    configuracoes.radioFm.rds = preferencias.getBool("fm_rds", true);
    configuracoes.radioFm.channelEqualizer =
        preferencias.getBool("fm_ceq", true);
    uint16_t deemphasis = preferencias.getUShort("fm_de", 50);
    configuracoes.radioFm.deemphasisUs = deemphasis == 75 ? 75 : 50;
    configuracoes.radioFm.rfAgcDecimosDbuv = constrain(
        preferencias.getUShort("fm_agc", 920),
        static_cast<uint16_t>(840),
        static_cast<uint16_t>(920)
    );
    configuracoes.radioFm.stereoBlend =
        preferencias.getBool("fm_sblend", true);
    configuracoes.radioFm.stereoHighBlend =
        preferencias.getBool("fm_hblend", true);
    configuracoes.radioFm.levelOffsetDecimosDb = constrain(
        preferencias.getShort("fm_lo", 0),
        static_cast<int16_t>(-480),
        static_cast<int16_t>(150)
    );
    uint8_t opcoesLargura = preferencias.getUChar("fm_bwopt", 1);
    configuracoes.radioFm.bandwidthOptions =
        opcoesLargura >= 1 && opcoesLargura <= 3
            ? opcoesLargura
            : 1;

    preferencias.end();
    return configuracoes;
}

bool salvarConfiguracoesUsuario(
    const ConfiguracoesUsuario& configuracoes
) {
    Preferences preferencias;
    if (!preferencias.begin(ESPACO_NVS, false)) {
        return false;
    }

    bool ok = true;
    ok = preferencias.putBool(
        "ntp",
        configuracoes.sincronizacaoAutomatica
    ) == sizeof(uint8_t) && ok;
    ok = preferencias.putUShort(
        "repouso",
        configuracoes.repousoTftMinutos
    ) == sizeof(uint16_t) && ok;
    ok = preferencias.putUChar(
        "tft_bl",
        limitarBrilhoTft(configuracoes.brilhoTftPercentual)
    ) == sizeof(uint8_t) && ok;
    ok = preferencias.putUChar(
        "tema",
        static_cast<uint8_t>(configuracoes.temaTft)
    ) == sizeof(uint8_t) && ok;
    ok = preferencias.putBool(
        "tft_inv",
        configuracoes.coresInvertidasTft
    ) == sizeof(uint8_t) && ok;
    ok = preferencias.putBool(
        "tft_bgr",
        configuracoes.ordemCoresBgrTft
    ) == sizeof(uint8_t) && ok;
    ok = preferencias.putUChar(
        "att_fm",
        limitarAtenuacao(configuracoes.atenuacaoFmDb)
    ) == sizeof(uint8_t) && ok;
    ok = preferencias.putUChar(
        "att_web",
        limitarAtenuacao(configuracoes.atenuacaoRadioWebDb)
    ) == sizeof(uint8_t) && ok;
    ok = preferencias.putUChar(
        "att_df",
        limitarAtenuacao(configuracoes.atenuacaoDfPlayerDb)
    ) == sizeof(uint8_t) && ok;
    ok = preferencias.putUShort(
        "nx_int",
        configuracoes.intervaloProtecaoNixieMin
    ) == sizeof(uint16_t) && ok;
    ok = preferencias.putUShort(
        "nx_dur",
        configuracoes.duracaoProtecaoNixieMs
    ) == sizeof(uint16_t) && ok;
    const AjustesRecepcaoRadioFm& fm = configuracoes.radioFm;
    ok = preferencias.putBool("fm_scan", fm.sintoniaPorScanner) ==
        sizeof(uint8_t) && ok;
    ok = preferencias.putUShort("fm_bw", fm.larguraBandaKHz) ==
        sizeof(uint16_t) && ok;
    ok = preferencias.putBool("fm_st", fm.stereoAutomatico) ==
        sizeof(uint8_t) && ok;
    ok = preferencias.putBool("fm_mph", fm.multipath) ==
        sizeof(uint8_t) && ok;
    ok = preferencias.putBool("fm_nb", fm.noiseBlanker) ==
        sizeof(uint8_t) && ok;
    ok = preferencias.putBool("fm_sm", fm.softmute) ==
        sizeof(uint8_t) && ok;
    ok = preferencias.putBool("fm_hc", fm.highcut) ==
        sizeof(uint8_t) && ok;
    ok = preferencias.putUChar("fm_step", fm.passoSintonia10kHz) ==
        sizeof(uint8_t) && ok;
    ok = preferencias.putBool("fm_rds", fm.rds) ==
        sizeof(uint8_t) && ok;
    ok = preferencias.putBool("fm_ceq", fm.channelEqualizer) ==
        sizeof(uint8_t) && ok;
    ok = preferencias.putUShort("fm_de", fm.deemphasisUs) ==
        sizeof(uint16_t) && ok;
    ok = preferencias.putUShort("fm_agc", fm.rfAgcDecimosDbuv) ==
        sizeof(uint16_t) && ok;
    ok = preferencias.putBool("fm_sblend", fm.stereoBlend) ==
        sizeof(uint8_t) && ok;
    ok = preferencias.putBool("fm_hblend", fm.stereoHighBlend) ==
        sizeof(uint8_t) && ok;
    ok = preferencias.putShort("fm_lo", fm.levelOffsetDecimosDb) ==
        sizeof(int16_t) && ok;
    ok = preferencias.putUChar("fm_bwopt", fm.bandwidthOptions) ==
        sizeof(uint8_t) && ok;
    preferencias.end();
    return ok;
}

const char* nomeTemaTft(TemaUiTft tema) {
    switch (tema) {
        case TemaUiTft::LARANJA:
            return "LARANJA NIXIE";
        case TemaUiTft::VERDE:
            return "VERDE FÓSFORO";
        case TemaUiTft::AZUL:
            return "AZUL GELO";
        case TemaUiTft::BRANCO:
            return "BRANCO CLÁSSICO";
        case TemaUiTft::VERMELHO:
            return "VERMELHO";
        case TemaUiTft::APENAS_LARANJA:
            return "LARANJA";
    }
    return "LARANJA NIXIE";
}

const char* nomeTemaTftCurto(TemaUiTft tema) {
    switch (tema) {
        case TemaUiTft::LARANJA:
            return "LARANJA";
        case TemaUiTft::VERDE:
            return "VERDE";
        case TemaUiTft::AZUL:
            return "AZUL";
        case TemaUiTft::BRANCO:
            return "BRANCO";
        case TemaUiTft::VERMELHO:
            return "VERMELHO";
        case TemaUiTft::APENAS_LARANJA:
            return "SÓ LARANJA";
    }
    return "LARANJA";
}

const char* nomeFonteAtenuacao(FonteAtenuacao fonte) {
    switch (fonte) {
        case FonteAtenuacao::RADIO_FM:
            return "RÁDIO FM";
        case FonteAtenuacao::RADIO_WEB:
            return "RÁDIO WEB";
        case FonteAtenuacao::DFPLAYER:
            return "DFPLAYER";
    }
    return "RÁDIO FM";
}

uint8_t obterAtenuacaoFonte(
    const ConfiguracoesUsuario& configuracoes,
    FonteAtenuacao fonte
) {
    switch (fonte) {
        case FonteAtenuacao::RADIO_FM:
            return configuracoes.atenuacaoFmDb;
        case FonteAtenuacao::RADIO_WEB:
            return configuracoes.atenuacaoRadioWebDb;
        case FonteAtenuacao::DFPLAYER:
            return configuracoes.atenuacaoDfPlayerDb;
    }
    return 0;
}

void formatarAtenuacaoFonte(
    uint8_t atenuacaoDb,
    char* destino,
    size_t tamanho
) {
    snprintf(
        destino,
        tamanho,
        atenuacaoDb == 0 ? "0 dB" : "-%u dB",
        static_cast<unsigned>(atenuacaoDb)
    );
}

void aplicarAtenuacaoFonte(
    ConfiguracoesUsuario& configuracoes,
    FonteAtenuacao fonte,
    uint8_t atenuacaoDb,
    int volumeAtual
) {
    atenuacaoDb = limitarAtenuacao(atenuacaoDb);
    switch (fonte) {
        case FonteAtenuacao::RADIO_FM:
            configuracoes.atenuacaoFmDb = atenuacaoDb;
            configurarAtenuacaoRadioFm(atenuacaoDb);
            ajustarVolumeRadioFm(volumeAtual);
            break;
        case FonteAtenuacao::RADIO_WEB:
            configuracoes.atenuacaoRadioWebDb = atenuacaoDb;
            configurarAtenuacaoRadioWeb(atenuacaoDb);
            break;
        case FonteAtenuacao::DFPLAYER:
            configuracoes.atenuacaoDfPlayerDb = atenuacaoDb;
            configurarAtenuacaoDfPlayer(atenuacaoDb);
            break;
    }
}
