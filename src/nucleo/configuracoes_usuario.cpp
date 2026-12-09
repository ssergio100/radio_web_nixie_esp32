#include "src/nucleo/configuracoes_usuario.h"

#include <Preferences.h>

namespace {

constexpr const char* ESPACO_NVS = "radio_ui";
constexpr uint16_t REPOUSOS_VALIDOS[] = {0, 1, 2, 5, 10, 15, 30};

bool repousoValido(uint16_t minutos) {
    for (uint16_t valor : REPOUSOS_VALIDOS) {
        if (valor == minutos) {
            return true;
        }
    }
    return false;
}

uint8_t limitarCanalVerdeTft(uint8_t valor) {
    return constrain(
        valor,
        COR_TFT_CANAL_VERDE_MINIMO,
        COR_TFT_CANAL_VERDE_MAXIMO
    );
}

bool opcaoValida(
    uint16_t valor,
    const uint16_t* opcoes,
    size_t quantidade
) {
    for (size_t indice = 0; indice < quantidade; ++indice) {
        if (opcoes[indice] == valor) {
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

    const uint16_t repouso = preferencias.getUShort("repouso", 0);
    configuracoes.repousoTftMinutos = repousoValido(repouso) ? repouso : 0;
    configuracoes.brilhoTftPercentual = constrain(
        preferencias.getUChar("tft_bl", BRILHO_TFT_PADRAO_PERCENTUAL),
        BRILHO_TFT_MINIMO_PERCENTUAL,
        BRILHO_TFT_MAXIMO_PERCENTUAL
    );
    configuracoes.corBaseVerde6 = limitarCanalVerdeTft(
        preferencias.getUChar("cor_base_g", COR_TFT_BASE_VERDE_PADRAO)
    );
    configuracoes.corDestaqueVerde6 = limitarCanalVerdeTft(
        preferencias.getUChar(
            "cor_dig_g",
            COR_TFT_DESTAQUE_VERDE_PADRAO
        )
    );
    configuracoes.coresInvertidasTft = preferencias.getBool(
        "tft_inv",
        TFT_CORES_INVERTIDAS
    );
    configuracoes.atenuacaoPcm5102aDb = static_cast<int8_t>(constrain(
        static_cast<int>(preferencias.getChar(
            "pcm_att",
            ATENUACAO_DIGITAL_PCM5102A_DB
        )),
        static_cast<int>(ATENUACAO_DIGITAL_PCM5102A_MINIMA_DB),
        0
    ));
    const uint16_t intervaloProtecaoNixie = preferencias.getUShort(
        "nx_int",
        NIXIE_INTERVALO_PROTECAO_CATODOS_PADRAO_MIN
    );
    configuracoes.intervaloProtecaoNixieMin = opcaoValida(
        intervaloProtecaoNixie,
        OPCOES_INTERVALO_PROTECAO_NIXIE_MIN,
        sizeof(OPCOES_INTERVALO_PROTECAO_NIXIE_MIN) /
            sizeof(OPCOES_INTERVALO_PROTECAO_NIXIE_MIN[0])
    ) ? intervaloProtecaoNixie
      : NIXIE_INTERVALO_PROTECAO_CATODOS_PADRAO_MIN;
    const uint16_t duracaoProtecaoNixie = preferencias.getUShort(
        "nx_dur",
        NIXIE_DURACAO_PROTECAO_CATODOS_PADRAO_MS
    );
    configuracoes.duracaoProtecaoNixieMs = opcaoValida(
        duracaoProtecaoNixie,
        OPCOES_DURACAO_PROTECAO_NIXIE_MS,
        sizeof(OPCOES_DURACAO_PROTECAO_NIXIE_MS) /
            sizeof(OPCOES_DURACAO_PROTECAO_NIXIE_MS[0])
    ) ? duracaoProtecaoNixie
      : NIXIE_DURACAO_PROTECAO_CATODOS_PADRAO_MS;
    if (
        preferencias.getBytesLength("amp") ==
        sizeof(configuracoes.amplificador)
    ) {
        preferencias.getBytes(
            "amp",
            &configuracoes.amplificador,
            sizeof(configuracoes.amplificador)
        );
        configuracoes.amplificador =
            normalizarConfiguracaoAmplificadorTpa2016d2(
                configuracoes.amplificador
            );
    }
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

    bool ok = preferencias.putUShort(
        "repouso",
        configuracoes.repousoTftMinutos
    ) == sizeof(uint16_t);
    ok = preferencias.putUChar(
        "tft_bl",
        constrain(
            configuracoes.brilhoTftPercentual,
            BRILHO_TFT_MINIMO_PERCENTUAL,
            BRILHO_TFT_MAXIMO_PERCENTUAL
        )
    ) == sizeof(uint8_t) && ok;
    ok = preferencias.putUChar(
        "cor_base_g",
        limitarCanalVerdeTft(configuracoes.corBaseVerde6)
    ) == sizeof(uint8_t) && ok;
    ok = preferencias.putUChar(
        "cor_dig_g",
        limitarCanalVerdeTft(configuracoes.corDestaqueVerde6)
    ) == sizeof(uint8_t) && ok;
    ok = preferencias.putBool(
        "tft_inv",
        configuracoes.coresInvertidasTft
    ) == sizeof(uint8_t) && ok;
    ok = preferencias.putChar(
        "pcm_att",
        static_cast<int8_t>(constrain(
            static_cast<int>(configuracoes.atenuacaoPcm5102aDb),
            static_cast<int>(ATENUACAO_DIGITAL_PCM5102A_MINIMA_DB),
            0
        ))
    ) == sizeof(int8_t) && ok;
    ok = preferencias.putUShort(
        "nx_int",
        configuracoes.intervaloProtecaoNixieMin
    ) == sizeof(uint16_t) && ok;
    ok = preferencias.putUShort(
        "nx_dur",
        configuracoes.duracaoProtecaoNixieMs
    ) == sizeof(uint16_t) && ok;
    const ConfiguracaoAmplificadorTpa2016d2 amplificador =
        normalizarConfiguracaoAmplificadorTpa2016d2(
            configuracoes.amplificador
        );
    ok = preferencias.putBytes(
        "amp",
        &amplificador,
        sizeof(amplificador)
    ) == sizeof(amplificador) && ok;
    preferencias.end();
    return ok;
}
