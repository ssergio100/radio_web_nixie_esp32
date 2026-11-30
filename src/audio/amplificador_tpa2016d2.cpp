#include "src/audio/amplificador_tpa2016d2.h"

#include <Arduino.h>
#include <Wire.h>
#include <cstring>

#include "src/nucleo/configuracao.h"

namespace {

constexpr uint8_t PRIMEIRO_REGISTRO = 0x01;
constexpr uint8_t QUANTIDADE_REGISTROS = 7;
constexpr uint8_t REGISTRO_1_ATIVO = 0xC3;
constexpr uint8_t REGISTRO_1_REPOUSO = 0x23;
constexpr uint32_t TEMPO_INICIALIZACAO_MS = 5;
constexpr uint8_t MASCARA_CONFIGURACAO_REGISTRO_1 = 0xE3;
constexpr uint8_t MASCARA_FALHAS_REGISTRO_1 = 0x1C;
bool amplificadorConfigurado = false;
bool amplificadorAtivo = false;
uint8_t fontesAtivas = 0;

uint8_t codigoCompressao(uint8_t razao) {
    return razao == 1 ? 0 : razao == 2 ? 1 : razao == 4 ? 2 : 3;
}

void montarRegistradores(
    const ConfiguracaoAmplificadorTpa2016d2& configuracao,
    uint8_t* valores
) {
    valores[0] = amplificadorAtivo ? REGISTRO_1_ATIVO : REGISTRO_1_REPOUSO;
    valores[1] = configuracao.ataque;
    valores[2] = configuracao.liberacao;
    valores[3] = configuracao.retencao;
    valores[4] = static_cast<uint8_t>(configuracao.ganhoFixoDb) & 0x3F;
    valores[5] = static_cast<uint8_t>(
        configuracao.noiseGate << 5 |
        configuracao.limitadorMeioDbv + 13
    );
    valores[6] = static_cast<uint8_t>(
        (configuracao.ganhoMaximoDb - 18) << 4 |
        codigoCompressao(configuracao.compressao)
    );
}

void imprimirRegistradores(const char* momento, const uint8_t* valores) {
    Serial.printf(
        "TPA2016D2 %s 01..07: %02X %02X %02X %02X %02X %02X %02X.\n",
        momento,
        valores[0],
        valores[1],
        valores[2],
        valores[3],
        valores[4],
        valores[5],
        valores[6]
    );
}

bool lerRegistradores(uint8_t* valores) {
    Wire.beginTransmission(ENDERECO_I2C_TPA2016D2);
    Wire.write(PRIMEIRO_REGISTRO);
    const uint8_t codigo = Wire.endTransmission(false);
    if (codigo != 0) {
        Serial.printf(
            "TPA2016D2: sem resposta ao selecionar registro (I2C %u).\n",
            static_cast<unsigned>(codigo)
        );
        return false;
    }

    const size_t recebidos = Wire.requestFrom(
        ENDERECO_I2C_TPA2016D2,
        static_cast<size_t>(QUANTIDADE_REGISTROS),
        true
    );
    if (recebidos != QUANTIDADE_REGISTROS) {
        Serial.printf(
            "TPA2016D2: leitura curta; recebidos=%u esperados=%u.\n",
            static_cast<unsigned>(recebidos),
            static_cast<unsigned>(QUANTIDADE_REGISTROS)
        );
        while (Wire.available()) {
            Wire.read();
        }
        return false;
    }

    for (uint8_t indice = 0; indice < QUANTIDADE_REGISTROS; ++indice) {
        valores[indice] = static_cast<uint8_t>(Wire.read());
    }
    return true;
}

bool escreverConfiguracao(const uint8_t* valores) {
    Wire.beginTransmission(ENDERECO_I2C_TPA2016D2);
    Wire.write(PRIMEIRO_REGISTRO);
    Wire.write(valores, QUANTIDADE_REGISTROS);
    const uint8_t codigo = Wire.endTransmission(true);
    if (codigo != 0) {
        Serial.printf(
            "TPA2016D2: falha ao aplicar configuracao (I2C %u).\n",
            static_cast<unsigned>(codigo)
        );
        return false;
    }
    return true;
}

bool aplicarEstado(bool ativo) {
    const uint8_t valor = ativo
        ? REGISTRO_1_ATIVO
        : REGISTRO_1_REPOUSO;

    Wire.beginTransmission(ENDERECO_I2C_TPA2016D2);
    Wire.write(PRIMEIRO_REGISTRO);
    Wire.write(valor);
    const uint8_t codigo = Wire.endTransmission(true);
    if (codigo != 0) {
        Serial.printf(
            "TPA2016D2: falha ao alterar estado (I2C %u).\n",
            static_cast<unsigned>(codigo)
        );
        return false;
    }

    if (ativo) {
        delay(TEMPO_INICIALIZACAO_MS);
    }

    uint8_t registradores[QUANTIDADE_REGISTROS] = {};
    if (
        !lerRegistradores(registradores) ||
        (registradores[0] & MASCARA_CONFIGURACAO_REGISTRO_1) != valor
    ) {
        Serial.println("TPA2016D2: estado solicitado nao confirmado.");
        return false;
    }

    amplificadorAtivo = ativo;
    Serial.printf(
        "TPA2016D2: %s.\n",
        ativo ? "ativo" : "shutdown por software"
    );
    return true;
}

bool configuracaoAplicada(
    const uint8_t* lidos,
    const uint8_t* esperados
) {
    return
        (lidos[0] & MASCARA_CONFIGURACAO_REGISTRO_1) == esperados[0] &&
        memcmp(lidos + 1, esperados + 1, QUANTIDADE_REGISTROS - 1) == 0;
}

}

ConfiguracaoAmplificadorTpa2016d2 configuracaoPadraoAmplificadorTpa2016d2() {
    return ConfiguracaoAmplificadorTpa2016d2{};
}

ConfiguracaoAmplificadorTpa2016d2 normalizarConfiguracaoAmplificadorTpa2016d2(
    const ConfiguracaoAmplificadorTpa2016d2& recebida
) {
    ConfiguracaoAmplificadorTpa2016d2 configuracao = recebida;
    if (
        configuracao.compressao != 1 && configuracao.compressao != 2 &&
        configuracao.compressao != 4 && configuracao.compressao != 8
    ) {
        configuracao.compressao = 4;
    }
    configuracao.ganhoFixoDb = constrain(
        configuracao.ganhoFixoDb,
        configuracao.compressao == 1 ? 0 : -28,
        30
    );
    configuracao.limitadorMeioDbv = constrain(
        configuracao.limitadorMeioDbv,
        -13,
        18
    );
    configuracao.ganhoMaximoDb = constrain(configuracao.ganhoMaximoDb, 18, 30);
    configuracao.noiseGate = min(configuracao.noiseGate, static_cast<uint8_t>(3));
    configuracao.ataque = constrain(configuracao.ataque, 1, 63);
    configuracao.liberacao = constrain(configuracao.liberacao, 1, 63);
    configuracao.retencao = min(configuracao.retencao, static_cast<uint8_t>(63));
    return configuracao;
}

bool aplicarConfiguracaoAmplificadorTpa2016d2(
    const ConfiguracaoAmplificadorTpa2016d2& recebida
) {
    const ConfiguracaoAmplificadorTpa2016d2 configuracao =
        normalizarConfiguracaoAmplificadorTpa2016d2(recebida);
    if (!amplificadorConfigurado) {
        return false;
    }

    uint8_t esperados[QUANTIDADE_REGISTROS] = {};
    uint8_t lidos[QUANTIDADE_REGISTROS] = {};
    montarRegistradores(configuracao, esperados);
    if (
        !escreverConfiguracao(esperados) || !lerRegistradores(lidos) ||
        !configuracaoAplicada(lidos, esperados)
    ) {
        Serial.println("TPA2016D2: configuracao de audio nao confirmada.");
        return false;
    }
    return true;
}

bool iniciarAmplificadorTpa2016d2(
    const ConfiguracaoAmplificadorTpa2016d2& configuracao
) {
    amplificadorConfigurado = false;
    amplificadorAtivo = false;
    fontesAtivas = 0;

    uint8_t anteriores[QUANTIDADE_REGISTROS] = {};
    if (!lerRegistradores(anteriores)) {
        return false;
    }
    imprimirRegistradores("antes", anteriores);

    const uint8_t falhas = anteriores[0] & MASCARA_FALHAS_REGISTRO_1;
    if (falhas != 0) {
        Serial.printf(
            "TPA2016D2: falha ativa no registro 0x01 (mascara 0x%02X).\n",
            falhas
        );
        return false;
    }

    amplificadorConfigurado = true;
    amplificadorAtivo = true;
    if (!aplicarConfiguracaoAmplificadorTpa2016d2(configuracao)) {
        amplificadorConfigurado = false;
        return false;
    }
    return aplicarEstado(false);
}

bool definirFonteAmplificadorTpa2016d2(
    FonteAmplificadorTpa2016d2 fonte,
    bool ativa
) {
    if (!amplificadorConfigurado) {
        return false;
    }

    const uint8_t mascara = static_cast<uint8_t>(fonte);
    if (ativa) {
        fontesAtivas |= mascara;
    } else {
        fontesAtivas &= static_cast<uint8_t>(~mascara);
    }

    const bool deveFicarAtivo = fontesAtivas != 0;
    return
        deveFicarAtivo == amplificadorAtivo ||
        aplicarEstado(deveFicarAtivo);
}
