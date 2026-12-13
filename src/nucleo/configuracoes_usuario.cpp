#include "src/nucleo/configuracoes_usuario.h"

#include <Preferences.h>
#include <cstddef>
#include <cstring>

namespace {

constexpr const char* ESPACO_NVS = "radio_ui";
constexpr const char* CHAVE_APARENCIA_NVS = "tema_v1";
constexpr const char* CHAVE_COORDENADAS_NVS = "clima_coord_v1";
constexpr const char* CHAVE_GOOGLE_NVS = "clima_google";
constexpr const char* CHAVE_PROVEDOR_CLIMA_NVS = "clima_provedor";
constexpr uint8_t CLIMA_PREFERIR_GOOGLE = 0x01;
constexpr uint8_t CLIMA_MOSTRAR_PROVEDOR = 0x02;
constexpr uint8_t CLIMA_EXIBIR_AGORA = 0x04;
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

bool tamanhoHorarioValido(FamiliaHorarioRelogio familia, uint32_t tamanho) {
    if (familia == FamiliaHorarioRelogio::ORBITRON) {
        for (uint32_t disponivel : TAMANHOS_HORARIO_ORBITRON) {
            if (tamanho == disponivel) {
                return true;
            }
        }
    } else {
        for (uint32_t disponivel : TAMANHOS_HORARIO_NOTO_SANS) {
            if (tamanho == disponivel) {
                return true;
            }
        }
    }
    return false;
}

AparenciaRelogio carregarAparenciaRelogio() {
    Preferences preferencias;
    AparenciaRelogio aparencia{};
    if (preferencias.begin(ESPACO_NVS, true)) {
        const size_t tamanho = preferencias.getBytesLength(CHAVE_APARENCIA_NVS);
        bool carregou = false;
        if (tamanho == sizeof(aparencia) || tamanho == offsetof(AparenciaRelogio, tamanhoHorario)) {
            carregou = preferencias.getBytes(
                CHAVE_APARENCIA_NVS, &aparencia, tamanho
            ) == tamanho;
        } else {
            // Temas anteriores salvavam nove ou dez cores e pesos opcionais.
            constexpr size_t CORES_SEM_SEGUNDOS = SEGUNDOS_RELOGIO * sizeof(uint32_t);
            constexpr size_t CORES_SEM_MINUTOS = MINUTOS_RELOGIO * sizeof(uint32_t);
            const size_t tamanhoCores = tamanho == CORES_SEM_MINUTOS + sizeof(aparencia.fontes)
                ? CORES_SEM_MINUTOS : CORES_SEM_SEGUNDOS;
            uint8_t anterior[CORES_SEM_MINUTOS + sizeof(aparencia.fontes)];
            if ((tamanho == tamanhoCores || tamanho == tamanhoCores + sizeof(aparencia.fontes)) &&
                preferencias.getBytes(CHAVE_APARENCIA_NVS, anterior, tamanho) == tamanho) {
                memcpy(aparencia.cores, anterior, tamanhoCores);
                if (tamanhoCores == CORES_SEM_SEGUNDOS) {
                    aparencia.cores[SEGUNDOS_RELOGIO] =
                        aparencia.cores[INFORMACOES_SECUNDARIAS_RELOGIO];
                }
                if (tamanho > tamanhoCores) {
                    memcpy(&aparencia.fontes, anterior + tamanhoCores, sizeof(aparencia.fontes));
                }
                aparencia.cores[MINUTOS_RELOGIO] = aparencia.cores[HORAS_RELOGIO];
                carregou = true;
            }
        }
        if (carregou) {
            bool coresValidas = true;
            for (uint32_t rgb : aparencia.cores) {
                coresValidas = coresValidas && rgb <= 0xFFFFFF;
            }
            if (coresValidas) {
                if (aparencia.familiaHorario != FamiliaHorarioRelogio::ORBITRON) {
                    aparencia.familiaHorario = FamiliaHorarioRelogio::NOTO_SANS;
                }
                if (!tamanhoHorarioValido(aparencia.familiaHorario, aparencia.tamanhoHorario)) {
                    aparencia.tamanhoHorario = tamanhoHorarioPadrao(aparencia.familiaHorario);
                }
                if (!pesoFonteRelogioValido(aparencia.fontes.textosPequenos)) {
                    aparencia.fontes.textosPequenos = PESO_FONTE_RELOGIO_PADRAO;
                }
                if (!pesoFonteRelogioValido(aparencia.fontes.horasMinutos)) {
                    aparencia.fontes.horasMinutos = PESO_FONTE_RELOGIO_PADRAO;
                }
                return aparencia;
            }
        }
    }

    aparencia.fontes = {};
    aparencia.familiaHorario = FamiliaHorarioRelogio::NOTO_SANS;
    aparencia.tamanhoHorario = tamanhoHorarioPadrao(aparencia.familiaHorario);
    for (size_t indice = 0; indice < QUANTIDADE_CORES_APARENCIA; ++indice) {
        aparencia.cores[indice] = CAMPOS_APARENCIA_RELOGIO[indice].rgbPadrao;
    }
    return aparencia;
}

bool salvarAparenciaRelogio(const AparenciaRelogio& aparencia) {
    Preferences preferencias;
    return preferencias.begin(ESPACO_NVS, false) &&
        preferencias.putBytes(
            CHAVE_APARENCIA_NVS, &aparencia, sizeof(aparencia)
        ) == sizeof(aparencia);
}

bool coordenadasPrevisaoClimaValidas(const CoordenadasPrevisaoClima& coordenadas) {
    return coordenadas.latitude >= -90.0 && coordenadas.latitude <= 90.0 &&
        coordenadas.longitude >= -180.0 && coordenadas.longitude <= 180.0;
}

CoordenadasPrevisaoClima carregarCoordenadasPrevisaoClima() {
    Preferences preferencias;
    CoordenadasPrevisaoClima coordenadas;
    if (preferencias.begin(ESPACO_NVS, true) &&
        preferencias.getBytesLength(CHAVE_COORDENADAS_NVS) == sizeof(coordenadas) &&
        preferencias.getBytes(
            CHAVE_COORDENADAS_NVS, &coordenadas, sizeof(coordenadas)
        ) == sizeof(coordenadas) &&
        coordenadasPrevisaoClimaValidas(coordenadas)) {
        return coordenadas;
    }
    return {};
}

bool salvarCoordenadasPrevisaoClima(const CoordenadasPrevisaoClima& coordenadas) {
    Preferences preferencias;
    return coordenadasPrevisaoClimaValidas(coordenadas) &&
        preferencias.begin(ESPACO_NVS, false) &&
        preferencias.putBytes(
            CHAVE_COORDENADAS_NVS, &coordenadas, sizeof(coordenadas)
        ) == sizeof(coordenadas);
}

bool chaveApiGoogleValida(const char* chave, size_t tamanho) {
    if (chave == nullptr || tamanho > TAMANHO_MAXIMO_CHAVE_API_GOOGLE) {
        return false;
    }
    for (size_t indice = 0; indice < tamanho; ++indice) {
        const char caractere = chave[indice];
        if (!((caractere >= 'A' && caractere <= 'Z') ||
            (caractere >= 'a' && caractere <= 'z') ||
            (caractere >= '0' && caractere <= '9') ||
            caractere == '-' || caractere == '_')) {
            return false;
        }
    }
    return true;
}

String carregarChaveApiGoogle() {
    Preferences preferencias;
    if (preferencias.begin(ESPACO_NVS, true)) {
        const size_t tamanho = preferencias.getBytesLength(CHAVE_GOOGLE_NVS);
        char chave[TAMANHO_MAXIMO_CHAVE_API_GOOGLE + 1];
        if (tamanho > 0 && tamanho <= sizeof(chave) &&
            preferencias.getBytes(CHAVE_GOOGLE_NVS, chave, tamanho) == tamanho &&
            chave[tamanho - 1] == '\0' && chaveApiGoogleValida(chave, tamanho - 1)) {
            return String(chave);
        }
    }
    return CHAVE_API_GOOGLE;
}

bool salvarChaveApiGoogle(const char* chave, size_t tamanho) {
    Preferences preferencias;
    // Armazena inclusive o terminador para que uma chave vazia desative o Google.
    return chaveApiGoogleValida(chave, tamanho) &&
        preferencias.begin(ESPACO_NVS, false) &&
        preferencias.putBytes(CHAVE_GOOGLE_NVS, chave, tamanho + 1) == tamanho + 1;
}

PreferenciasProvedorClima carregarPreferenciasProvedorClima() {
    Preferences nvs;
    constexpr uint8_t PADRAO = CLIMA_PREFERIR_GOOGLE | CLIMA_MOSTRAR_PROVEDOR;
    const uint8_t flags = nvs.begin(ESPACO_NVS, true)
        ? nvs.getUChar(CHAVE_PROVEDOR_CLIMA_NVS, PADRAO) : PADRAO;
    return {
        (flags & CLIMA_PREFERIR_GOOGLE) != 0,
        (flags & CLIMA_MOSTRAR_PROVEDOR) != 0,
        (flags & CLIMA_EXIBIR_AGORA) != 0
    };
}

bool salvarPreferenciasProvedorClima(const PreferenciasProvedorClima& preferencias) {
    const uint8_t flags = (preferencias.preferirGoogle ? CLIMA_PREFERIR_GOOGLE : 0) |
        (preferencias.mostrarProvedor ? CLIMA_MOSTRAR_PROVEDOR : 0) |
        (preferencias.climaAgora ? CLIMA_EXIBIR_AGORA : 0);
    Preferences nvs;
    return nvs.begin(ESPACO_NVS, false) &&
        nvs.putUChar(CHAVE_PROVEDOR_CLIMA_NVS, flags) == sizeof(flags);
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
