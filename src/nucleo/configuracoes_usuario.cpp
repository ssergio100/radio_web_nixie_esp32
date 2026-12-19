#include "src/nucleo/configuracoes_usuario.h"
#include "src/nucleo/layout_relogio.h"

#include <Preferences.h>
#include <cstddef>
#include <cstring>

namespace {

constexpr const char* ESPACO_NVS = "radio_ui";
constexpr const char* CHAVE_APARENCIA_NVS = "tema_v1";
constexpr const char* CHAVE_LAYOUT_NVS = "layout_v1";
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
        if (tamanho == sizeof(aparencia)) {
            carregou = preferencias.getBytes(CHAVE_APARENCIA_NVS, &aparencia, tamanho) == tamanho;
        } else {
            // A NVS antiga tinha três tintas da Clássica antes da cor dos segundos
            // e um seletor antes das sete cores V4.
            constexpr size_t SEGUNDOS_LEGADO = SEGUNDOS_RELOGIO + 3;
            constexpr size_t MINUTOS_LEGADO = MINUTOS_RELOGIO + 3;
            struct AparenciaLegada {
                uint32_t cores[MINUTOS_LEGADO + 1] = {};
                PesosFontesRelogio fontes;
                FamiliaHorarioRelogio familiaHorario = FamiliaHorarioRelogio::NOTO_SANS;
                uint32_t tamanhoHorario = 56;
                uint32_t seletorDescartado = 0;
                AparenciaIconesClima iconesClima;
            } anterior;
            static_assert(sizeof(AparenciaLegada) == 88 && offsetof(AparenciaLegada, iconesClima) == 60);
            constexpr size_t CORES_SEM_SEGUNDOS = SEGUNDOS_LEGADO * sizeof(uint32_t);
            constexpr size_t CORES_SEM_MINUTOS = MINUTOS_LEGADO * sizeof(uint32_t);
            if (tamanho == sizeof(anterior) || tamanho == offsetof(AparenciaLegada, seletorDescartado) ||
                tamanho == offsetof(AparenciaLegada, tamanhoHorario)) {
                carregou = preferencias.getBytes(CHAVE_APARENCIA_NVS, &anterior, tamanho) == tamanho;
            } else {
                const size_t tamanhoCores = tamanho == CORES_SEM_MINUTOS + sizeof(anterior.fontes)
                    ? CORES_SEM_MINUTOS : CORES_SEM_SEGUNDOS;
                uint8_t dados[CORES_SEM_MINUTOS + sizeof(anterior.fontes)];
                if ((tamanho == tamanhoCores || tamanho == tamanhoCores + sizeof(anterior.fontes)) &&
                    preferencias.getBytes(CHAVE_APARENCIA_NVS, dados, tamanho) == tamanho) {
                    memcpy(anterior.cores, dados, tamanhoCores);
                    if (tamanhoCores == CORES_SEM_SEGUNDOS) {
                        anterior.cores[SEGUNDOS_LEGADO] = anterior.cores[INFORMACOES_SECUNDARIAS_RELOGIO];
                    }
                    anterior.cores[MINUTOS_LEGADO] = anterior.cores[HORAS_RELOGIO];
                    if (tamanho > tamanhoCores) {
                        memcpy(&anterior.fontes, dados + tamanhoCores, sizeof(anterior.fontes));
                    }
                    carregou = true;
                }
            }
            if (carregou) {
                memcpy(aparencia.cores, anterior.cores, SEGUNDOS_RELOGIO * sizeof(uint32_t));
                aparencia.cores[SEGUNDOS_RELOGIO] = anterior.cores[SEGUNDOS_LEGADO];
                aparencia.cores[MINUTOS_RELOGIO] = anterior.cores[MINUTOS_LEGADO];
                aparencia.fontes = anterior.fontes;
                aparencia.familiaHorario = anterior.familiaHorario;
                aparencia.tamanhoHorario = anterior.tamanhoHorario;
                aparencia.iconesClima = anterior.iconesClima;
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
                for (uint32_t& cor : aparencia.iconesClima.coresV4) {
                    if (cor > 0xFFFFFFU) {
                        cor = COR_ORIGINAL_V4;
                    }
                }
                return aparencia;
            }
        }
    }

    aparencia.iconesClima = {};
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

#if RADIO_UI_TFT_POC
bool layoutRelogioValido(const LayoutRelogio& layout) {
    for (uint8_t indice = 0; indice < QUANTIDADE_ELEMENTOS_LAYOUT; ++indice) {
        const auto& elemento = layout.elementos[indice];
        const auto& descritor = descritorLayoutRelogio(static_cast<ElementoLayoutRelogio>(indice));
        if (elemento.x < -1 || elemento.y < -1 || elemento.oculto < 0 || elemento.oculto > 1 ||
            elemento.x > TFT_LARGURA - descritor.largura ||
            elemento.y > TFT_ALTURA - descritor.altura) {
            return false;
        }
    }
    return true;
}

bool layoutsRelogioIguais(const LayoutRelogio& a, const LayoutRelogio& b) {
    for (uint8_t indice = 0; indice < QUANTIDADE_ELEMENTOS_LAYOUT; ++indice) {
        const auto& atual = a.elementos[indice];
        const auto& anterior = b.elementos[indice];
        if (atual.x != anterior.x || atual.y != anterior.y || atual.oculto != anterior.oculto) {
            return false;
        }
    }
    return true;
}

LayoutRelogio layoutPadraoRadio() {
    LayoutRelogio layout;
    for (auto& elemento : layout.elementos) {
        elemento.oculto = 1;
    }
    const ElementoLayoutRelogio visiveis[] = {
        LAYOUT_DATA, LAYOUT_SENSOR, LAYOUT_ICONE_SENSOR, LAYOUT_CHIME, LAYOUT_LINHA_CABECALHO,
        LAYOUT_LINHA_RODAPE, LAYOUT_WIFI, LAYOUT_DIVISOR,
        LAYOUT_DIVISOR_WIFI, LAYOUT_RADIO_ESTACAO, LAYOUT_RADIO_ESTADO,
        LAYOUT_RADIO_ESTRELAS, LAYOUT_RADIO_CODEC, LAYOUT_RADIO_BITRATE,
        LAYOUT_RADIO_BUFFER, LAYOUT_RADIO_VOLUME, LAYOUT_RADIO_BARRA,
        LAYOUT_RADIO_POSICAO, LAYOUT_RADIO_SINAL
    };
    for (auto elemento : visiveis) {
        layout.elementos[elemento].oculto = 0;
    }
    layout.elementos[LAYOUT_CHIME].x = 275;
    layout.elementos[LAYOUT_CHIME].y = 7;
    layout.elementos[LAYOUT_DIVISOR].x = 282;
    layout.elementos[LAYOUT_DIVISOR].y = 36;
    layout.elementos[LAYOUT_DIVISOR_WIFI].x = 270;
    return layout;
}

bool layoutUsaPrevisao(const LayoutRelogio& layout) {
    for (uint8_t i = 0; i < QUANTIDADE_ELEMENTOS_RELOGIO; ++i) {
        if (layout.elementos[i].oculto) continue;
        const auto grupo = descritorLayoutRelogio(static_cast<ElementoLayoutRelogio>(i)).grupo;
        if (grupo == GrupoLayoutRelogio::AGORA || grupo == GrupoLayoutRelogio::PERIODOS ||
            i == LAYOUT_CLIMA_RODAPE || i == LAYOUT_PROVEDOR) return true;
    }
    return false;
}

void migrarIconeSensorLayout(LayoutRelogio& layout) {
    auto& sensor = layout.elementos[LAYOUT_SENSOR];
    auto& icone = layout.elementos[LAYOUT_ICONE_SENSOR];
    icone = sensor;
    const auto& descritor = descritorLayoutRelogio(LAYOUT_ICONE_SENSOR);
    if (icone.x >= 0) {
        icone.x = min(static_cast<int>(icone.x), TFT_LARGURA - descritor.largura);
        sensor.x = min(static_cast<int>(sensor.x) + LAYOUT_SENSOR_OFFSET_X, TFT_LARGURA - 1);
    }
    if (icone.y >= 0) icone.y = min(static_cast<int>(icone.y), TFT_ALTURA - descritor.altura);
}

LayoutRelogio carregarLayoutRelogio(bool radio) {
    LayoutRelogio layout = radio ? layoutPadraoRadio() : LayoutRelogio{};
    const char* chave = radio ? "layout_radio" : CHAVE_LAYOUT_NVS;
    Preferences nvs;
    if (!nvs.begin(ESPACO_NVS, true)) {
        return layout;
    }
    const size_t tamanho = nvs.getBytesLength(chave);
    if (tamanho == QUANTIDADE_ELEMENTOS_MATERIAL_LEGADO * sizeof(PosicaoLayoutRelogio)) {
        PosicaoLayoutRelogio anteriores[QUANTIDADE_ELEMENTOS_MATERIAL_LEGADO];
        if (nvs.getBytes(chave, anteriores, sizeof(anteriores)) == sizeof(anteriores)) {
            memcpy(layout.elementos, anteriores, (LAYOUT_ICONE_SPEED + 1) * sizeof(PosicaoLayoutRelogio));
            layout.elementos[LAYOUT_ICONE_CODEC] = anteriores[LAYOUT_ICONE_SPEED + 4];
            layout.elementos[LAYOUT_ICONE_MEMORY] = anteriores[LAYOUT_ICONE_SPEED + 6];
            if (layoutRelogioValido(layout)) return layout;
        }
        return radio ? layoutPadraoRadio() : LayoutRelogio{};
    }
    if ((tamanho == sizeof(layout) ||
         (radio && tamanho == QUANTIDADE_ELEMENTOS_RADIO_LEGADO * sizeof(PosicaoLayoutRelogio)) ||
         (!radio && (
         tamanho == QUANTIDADE_ELEMENTOS_RELOGIO * sizeof(PosicaoLayoutRelogio) ||
         tamanho == QUANTIDADE_ELEMENTOS_LAYOUT_SEM_CORACAO * sizeof(PosicaoLayoutRelogio) ||
         tamanho == QUANTIDADE_ELEMENTOS_LAYOUT_SEM_INDICADORES_AGORA * sizeof(PosicaoLayoutRelogio) ||
         tamanho == QUANTIDADE_ELEMENTOS_LAYOUT_SEM_DIVISORES_ADICIONAIS * sizeof(PosicaoLayoutRelogio) ||
         tamanho == QUANTIDADE_ELEMENTOS_LAYOUT_LEGADO * sizeof(PosicaoLayoutRelogio) ||
         tamanho == QUANTIDADE_ELEMENTOS_LAYOUT_SEM_ROTULOS * sizeof(PosicaoLayoutRelogio)))) &&
        nvs.getBytes(chave, layout.elementos, tamanho) == tamanho) {
        if (tamanho != sizeof(layout)) migrarIconeSensorLayout(layout);
        if (layoutRelogioValido(layout)) return layout;
    }
    return radio ? layoutPadraoRadio() : LayoutRelogio{};
}

bool salvarLayoutRelogio(const LayoutRelogio& layout, bool radio) {
    Preferences nvs;
    const size_t tamanho = sizeof(layout);
    return layoutRelogioValido(layout) && nvs.begin(ESPACO_NVS, false) &&
        nvs.putBytes(radio ? "layout_radio" : CHAVE_LAYOUT_NVS, layout.elementos, tamanho) == tamanho;
}
#endif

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
