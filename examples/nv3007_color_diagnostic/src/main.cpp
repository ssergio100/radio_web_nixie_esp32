#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <AiEsp32RotaryEncoder.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "src/nucleo/configuracao.h"
#include "src/render/ui_tft_fontes_aa.h"
#include "bitmap_texto_rgb565.h"

namespace {

constexpr uint16_t COR_PRETO = 0x0000;
constexpr size_t QUANTIDADE_CORES = 9;
constexpr size_t MAXIMO_GLIFOS = 96;
constexpr int LARGURA_MAX_TEXTO = TFT_LARGURA;

struct CorDiagnostico {
    const char* nome;
    uint8_t r;
    uint8_t g;
    uint8_t b;
    const uint16_t* bitmap;
};

const CorDiagnostico CORES[QUANTIDADE_CORES] = {
    {"laranja", 0xF3, 0x77, 0x36, BITMAP_TEXTO_LARANJA},
    {"bege", 0xD9, 0xCF, 0xB7, BITMAP_TEXTO_BEGE},
    {"bege atenuado", 0xA9, 0xA1, 0x8E, BITMAP_TEXTO_BEGE_ATENUADO},
    {"marrom acinzentado", 0x60, 0x5C, 0x51, BITMAP_TEXTO_MARROM_ACINZENTADO},
    {"amarelo", 0xE8, 0xB1, 0x04, BITMAP_TEXTO_AMARELO},
    {"vermelho", 0xFF, 0x00, 0x00, BITMAP_TEXTO_VERMELHO},
    {"verde", 0x00, 0xFF, 0x00, BITMAP_TEXTO_VERDE},
    {"azul", 0x00, 0x00, 0xFF, BITMAP_TEXTO_AZUL},
    {"branco", 0xFF, 0xFF, 0xFF, BITMAP_TEXTO_BRANCO},
};

// Mesmas constantes de layout da referencia visual docs/referencia.svg.
constexpr int TEC_DIVISOR_X[3] = {107, 214, 321};
constexpr int TEC_CENTRO_X[4] = {53, 160, 267, 374};
constexpr int TEC_DIVISOR_Y = 26;
constexpr int TEC_DIVISOR_ALTURA = 93;
constexpr int TEC_LABEL_BASELINE = 17;
constexpr int TEC_AA_BASELINE = 80;
constexpr int TEC_TEXTO_BASELINE = 108;
constexpr int TEC_HEX_BASELINE = 132;
constexpr int TEC_SOLIDO_X = 25;
constexpr int TEC_SOLIDO_Y = 34;
constexpr int TEC_SOLIDO_LARGURA = 57;
constexpr int TEC_SOLIDO_ALTURA = 55;

constexpr int BIT_DIVISOR_X[2] = {143, 286};
constexpr int BIT_CENTRO_X[3] = {71, 214, 357};
constexpr int BIT_AMOSTRA_X[3] = {11, 154, 297};
constexpr int BIT_AMOSTRA_Y = 30;
constexpr int BIT_BASELINE_AA = 80;
constexpr int BIT_BASELINE_TEXTO = 106;
constexpr int BIT_HEX_BASELINE = 132;

Arduino_DataBus* barramentoTft = new Arduino_ESP32SPI(
    PIN_TFT_DC,
    PIN_TFT_CS,
    PIN_TFT_SCK,
    PIN_TFT_MOSI,
    GFX_NOT_DEFINED,
    FSPI,
    true
);

Arduino_NV3007 tft(
    barramentoTft,
    PIN_TFT_RST,
    1,
    false,
    142,
    428,
    12,
    0,
    14,
    0,
    nv3007_279_init_operations,
    sizeof(nv3007_279_init_operations)
);

AiEsp32RotaryEncoder encoder(
    ENCODER_NAVEGACAO.pinoDt,
    ENCODER_NAVEGACAO.pinoClk,
    ENCODER_NAVEGACAO.pinoBotao,
    ENCODER_NAVEGACAO.pinoVcc,
    ENCODER_NAVEGACAO.transicoesPorDetente,
    false
);

uint16_t linhaCampo[LARGURA_MAX_TEXTO];
size_t indiceCor = 0;
bool mostrarTelaBitmap = false;
bool displayDisponivel = false;

struct CaixaTextoVisivel {
    int esquerda = 0;
    int topo = 0;
    int direita = 0;
    int base = 0;
    bool valida = false;
};

struct GlifoPosicionado {
    GlifoFonteAa glifo;
    int x;
    int y;
};

const GlifoFonteAa* localizarGlifo(
    const FonteAa& fonte,
    uint16_t codigo,
    GlifoFonteAa& destino
) {
    for (uint16_t indice = 0; indice < fonte.quantidadeGlifos; ++indice) {
        memcpy_P(&destino, fonte.glifos + indice, sizeof(destino));
        if (destino.codigo == codigo) {
            return fonte.glifos + indice;
        }
    }
    return codigo == '?' ? nullptr : localizarGlifo(fonte, '?', destino);
}

uint16_t proximoCodigoUtf8(const char*& texto) {
    const uint8_t primeiro = static_cast<uint8_t>(*texto++);
    if (primeiro < 0x80) {
        return primeiro;
    }
    if ((primeiro & 0xE0) == 0xC0 && *texto != '\0') {
        const uint8_t segundo = static_cast<uint8_t>(*texto++);
        return static_cast<uint16_t>(
            ((primeiro & 0x1F) << 6) | (segundo & 0x3F)
        );
    }
    while ((*texto & 0xC0) == 0x80) {
        ++texto;
    }
    return '?';
}

uint16_t misturarCor(uint16_t fundo, uint16_t frente, uint8_t alfa4) {
    const uint8_t fundoR = (fundo >> 11) & 0x1F;
    const uint8_t fundoG = (fundo >> 5) & 0x3F;
    const uint8_t fundoB = fundo & 0x1F;
    const uint8_t frenteR = (frente >> 11) & 0x1F;
    const uint8_t frenteG = (frente >> 5) & 0x3F;
    const uint8_t frenteB = frente & 0x1F;
    const uint8_t r =
        (fundoR * (15 - alfa4) + frenteR * alfa4 + 7) / 15;
    const uint8_t g =
        (fundoG * (15 - alfa4) + frenteG * alfa4 + 7) / 15;
    const uint8_t b =
        (fundoB * (15 - alfa4) + frenteB * alfa4 + 7) / 15;
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

CaixaTextoVisivel medirTextoVisivel(
    const char* texto,
    const FonteAa& fonte
) {
    CaixaTextoVisivel caixa;
    int cursorX = 0;
    const char* cursor = texto;
    while (*cursor != '\0') {
        GlifoFonteAa glifo;
        const uint16_t codigo = proximoCodigoUtf8(cursor);
        if (localizarGlifo(fonte, codigo, glifo) == nullptr) {
            continue;
        }
        if (glifo.largura > 0 && glifo.altura > 0) {
            const int esquerda = cursorX + glifo.deslocamentoX;
            const int direita = esquerda + glifo.largura;
            const int topo = glifo.deslocamentoY;
            const int base = topo + glifo.altura;
            if (!caixa.valida) {
                caixa = {esquerda, topo, direita, base, true};
            } else {
                caixa.esquerda = min(caixa.esquerda, esquerda);
                caixa.topo = min(caixa.topo, topo);
                caixa.direita = max(caixa.direita, direita);
                caixa.base = max(caixa.base, base);
            }
        }
        cursorX += max(1, static_cast<int>(glifo.avanco));
    }
    return caixa;
}

uint8_t expandirCanal5(uint8_t valor) {
    return static_cast<uint8_t>((valor * 255 + 15) / 31);
}

uint8_t expandirCanal6(uint8_t valor) {
    return static_cast<uint8_t>((valor * 255 + 31) / 63);
}

void formatarCor565(
    uint16_t cor,
    char* destino,
    size_t tamanho
) {
    const uint8_t r = expandirCanal5((cor >> 11) & 0x1F);
    const uint8_t g = expandirCanal6((cor >> 5) & 0x3F);
    const uint8_t b = expandirCanal5(cor & 0x1F);
    snprintf(
        destino,
        tamanho,
        "0x%04X #%02X%02X%02X",
        cor,
        r,
        g,
        b
    );
}

double srgbParaLinear(uint8_t canal) {
    const double valor = static_cast<double>(canal) / 255.0;
    return valor <= 0.04045
        ? valor / 12.92
        : pow((valor + 0.055) / 1.055, 2.4);
}

uint8_t linearParaSrgb(double valor) {
    valor = constrain(valor, 0.0, 1.0);
    const double resultado = valor <= 0.0031308
        ? valor * 12.92
        : 1.055 * pow(valor, 1.0 / 2.4) - 0.055;
    return static_cast<uint8_t>(resultado * 255.0 + 0.5);
}

uint16_t comporLinearSrgb(
    uint8_t frenteR,
    uint8_t frenteG,
    uint8_t frenteB,
    uint8_t fundoR,
    uint8_t fundoG,
    uint8_t fundoB,
    uint8_t alfa4
) {
    if (alfa4 == 0) {
        return tft.color565(fundoR, fundoG, fundoB);
    }
    if (alfa4 == 15) {
        return tft.color565(frenteR, frenteG, frenteB);
    }
    const double alfa = static_cast<double>(alfa4) / 15.0;
    const double r =
        srgbParaLinear(fundoR) * (1.0 - alfa) +
        srgbParaLinear(frenteR) * alfa;
    const double g =
        srgbParaLinear(fundoG) * (1.0 - alfa) +
        srgbParaLinear(frenteG) * alfa;
    const double b =
        srgbParaLinear(fundoB) * (1.0 - alfa) +
        srgbParaLinear(frenteB) * alfa;
    return tft.color565(
        linearParaSrgb(r),
        linearParaSrgb(g),
        linearParaSrgb(b)
    );
}

void montarPaletaSemAA(
    uint16_t frente,
    uint16_t fundo,
    uint16_t* paleta
) {
    for (uint8_t alfa = 0; alfa < 16; ++alfa) {
        paleta[alfa] = alfa >= 8 ? frente : fundo;
    }
}

void montarPaletaAtual(
    uint16_t frente,
    uint16_t fundo,
    uint16_t* paleta
) {
    for (uint8_t alfa = 0; alfa < 16; ++alfa) {
        paleta[alfa] = misturarCor(fundo, frente, alfa);
    }
}

void montarPaletaLinear(
    const CorDiagnostico& cor,
    uint16_t* paleta
) {
    for (uint8_t alfa = 0; alfa < 16; ++alfa) {
        paleta[alfa] = comporLinearSrgb(
            cor.r,
            cor.g,
            cor.b,
            0,
            0,
            0,
            alfa
        );
    }
}

/*
 * Copia o caminho de desenho de texto do firmware principal: as posicoes dos
 * glifos sao calculadas pela caixa visivel e a composicao e feita em RGB565
 * antes de enviar cada linha ao display.
 */
void desenharTextoDinamicoBaseline(
    const char* texto,
    int centroX,
    int baseline,
    const FonteAa& fonte,
    const uint16_t* paleta,
    uint16_t fundo
) {
    const CaixaTextoVisivel caixa = medirTextoVisivel(texto, fonte);
    if (!caixa.valida) {
        return;
    }
    const int largura = caixa.direita - caixa.esquerda;
    const int altura = caixa.base - caixa.topo;
    if (largura <= 0 || altura <= 0 || largura > LARGURA_MAX_TEXTO) {
        return;
    }

    const int x = centroX - largura / 2;
    const int y = baseline + caixa.topo;
    GlifoPosicionado glifos[MAXIMO_GLIFOS];
    size_t quantidade = 0;
    int cursorX = x - caixa.esquerda;
    const int limiteDireita = x + largura;
    const char* cursor = texto;
    while (*cursor != '\0' && quantidade < MAXIMO_GLIFOS) {
        const uint16_t codigo = proximoCodigoUtf8(cursor);
        GlifoFonteAa glifo;
        if (localizarGlifo(fonte, codigo, glifo) == nullptr) {
            continue;
        }
        const int avanco = max(1, static_cast<int>(glifo.avanco));
        if (cursorX + avanco > limiteDireita) {
            break;
        }
        glifos[quantidade] = {
            glifo,
            cursorX + glifo.deslocamentoX,
            baseline + glifo.deslocamentoY
        };
        ++quantidade;
        cursorX += avanco;
    }

    tft.startWrite();
    tft.writeAddrWindow(x, y, largura, altura);
    for (int linha = 0; linha < altura; ++linha) {
        for (int coluna = 0; coluna < largura; ++coluna) {
            linhaCampo[coluna] = fundo;
        }
        const int yAbsoluto = y + linha;
        for (size_t indice = 0; indice < quantidade; ++indice) {
            const GlifoPosicionado& posicionado = glifos[indice];
            const GlifoFonteAa& glifo = posicionado.glifo;
            const int linhaGlifo = yAbsoluto - posicionado.y;
            if (linhaGlifo < 0 || linhaGlifo >= glifo.altura) {
                continue;
            }
            for (int coluna = 0; coluna < glifo.largura; ++coluna) {
                const int destino = posicionado.x - x + coluna;
                if (destino < 0 || destino >= largura) {
                    continue;
                }
                const uint32_t pixel =
                    static_cast<uint32_t>(linhaGlifo) * glifo.largura +
                    coluna;
                const uint8_t empacotado = pgm_read_byte(
                    fonte.bitmap + glifo.offset + pixel / 2
                );
                const uint8_t alfa =
                    (pixel & 1) ? (empacotado & 0x0F) : (empacotado >> 4);
                linhaCampo[destino] = paleta[alfa];
            }
        }
        tft.writePixels(linhaCampo, largura);
    }
    tft.endWrite();
}

void desenharTextoCor(
    const char* texto,
    int centroX,
    int baseline,
    const FonteAa& fonte,
    uint16_t cor,
    uint16_t fundo
) {
    uint16_t paleta[16];
    montarPaletaAtual(cor, fundo, paleta);
    desenharTextoDinamicoBaseline(
        texto,
        centroX,
        baseline,
        fonte,
        paleta,
        fundo
    );
}

void desenharBitmapCor(
    const CorDiagnostico& cor,
    int x,
    int y
) {
    tft.startWrite();
    tft.writeAddrWindow(
        x,
        y,
        BITMAP_TEXTO_LARGURA,
        BITMAP_TEXTO_ALTURA
    );
    for (int linha = 0; linha < BITMAP_TEXTO_ALTURA; ++linha) {
        const size_t inicio =
            static_cast<size_t>(linha) * BITMAP_TEXTO_LARGURA;
        for (int coluna = 0; coluna < BITMAP_TEXTO_LARGURA; ++coluna) {
            linhaCampo[coluna] = pgm_read_word(
                &cor.bitmap[inicio + coluna]
            );
        }
        tft.writePixels(linhaCampo, BITMAP_TEXTO_LARGURA);
    }
    tft.endWrite();
}

void formatarHexadecimalCor(const CorDiagnostico& cor, char* destino, size_t tamanho) {
    snprintf(
        destino,
        tamanho,
        "#%02X%02X%02X",
        cor.r,
        cor.g,
        cor.b
    );
}

void desenharTelaTecnicas() {
    const CorDiagnostico& cor = CORES[indiceCor];
    const uint16_t frente = tft.color565(cor.r, cor.g, cor.b);
    const uint16_t bege = tft.color565(0xD9, 0xCF, 0xB7);
    const uint16_t begeAtenuado = tft.color565(0xA9, 0xA1, 0x8E);
    const uint16_t divisor = tft.color565(0x60, 0x5C, 0x51);

    uint16_t paletaSemAA[16];
    uint16_t paletaAtual[16];
    uint16_t paletaLinear[16];
    montarPaletaSemAA(frente, COR_PRETO, paletaSemAA);
    montarPaletaAtual(frente, COR_PRETO, paletaAtual);
    montarPaletaLinear(cor, paletaLinear);

    tft.fillScreen(COR_PRETO);
    for (int indice = 0; indice < 3; ++indice) {
        tft.fillRect(
            TEC_DIVISOR_X[indice],
            TEC_DIVISOR_Y,
            1,
            TEC_DIVISOR_ALTURA,
            divisor
        );
    }

    desenharTextoCor(
        "Preenchimento",
        TEC_CENTRO_X[0],
        TEC_LABEL_BASELINE,
        FONTE_AA_PEQUENA,
        bege,
        COR_PRETO
    );
    desenharTextoCor(
        "Sem AA",
        TEC_CENTRO_X[1],
        TEC_LABEL_BASELINE,
        FONTE_AA_PEQUENA,
        bege,
        COR_PRETO
    );
    desenharTextoCor(
        "AA atual",
        TEC_CENTRO_X[2],
        TEC_LABEL_BASELINE,
        FONTE_AA_PEQUENA,
        bege,
        COR_PRETO
    );
    desenharTextoCor(
        "AA + gamma",
        TEC_CENTRO_X[3],
        TEC_LABEL_BASELINE,
        FONTE_AA_PEQUENA,
        bege,
        COR_PRETO
    );

    tft.fillRect(
        TEC_SOLIDO_X,
        TEC_SOLIDO_Y,
        TEC_SOLIDO_LARGURA,
        TEC_SOLIDO_ALTURA,
        frente
    );

    desenharTextoDinamicoBaseline(
        "Aa",
        TEC_CENTRO_X[1],
        TEC_AA_BASELINE,
        FONTE_AA_VALOR,
        paletaSemAA,
        COR_PRETO
    );
    desenharTextoDinamicoBaseline(
        "Texto fino",
        TEC_CENTRO_X[1],
        TEC_TEXTO_BASELINE,
        FONTE_AA_RELOGIO_13,
        paletaSemAA,
        COR_PRETO
    );
    desenharTextoDinamicoBaseline(
        "Aa",
        TEC_CENTRO_X[2],
        TEC_AA_BASELINE,
        FONTE_AA_VALOR,
        paletaAtual,
        COR_PRETO
    );
    desenharTextoDinamicoBaseline(
        "Texto fino",
        TEC_CENTRO_X[2],
        TEC_TEXTO_BASELINE,
        FONTE_AA_RELOGIO_13,
        paletaAtual,
        COR_PRETO
    );
    desenharTextoDinamicoBaseline(
        "Aa",
        TEC_CENTRO_X[3],
        TEC_AA_BASELINE,
        FONTE_AA_VALOR,
        paletaLinear,
        COR_PRETO
    );
    desenharTextoDinamicoBaseline(
        "Texto fino",
        TEC_CENTRO_X[3],
        TEC_TEXTO_BASELINE,
        FONTE_AA_RELOGIO_13,
        paletaLinear,
        COR_PRETO
    );

    char hexadecimal[8];
    formatarHexadecimalCor(cor, hexadecimal, sizeof(hexadecimal));
    for (int indice = 0; indice < 4; ++indice) {
        desenharTextoCor(
            hexadecimal,
            TEC_CENTRO_X[indice],
            TEC_HEX_BASELINE,
            FONTE_AA_PEQUENA,
            begeAtenuado,
            COR_PRETO
        );
    }
}

void desenharTelaBitmap() {
    const CorDiagnostico& cor = CORES[indiceCor];
    const uint16_t frente = tft.color565(cor.r, cor.g, cor.b);
    const uint16_t bege = tft.color565(0xD9, 0xCF, 0xB7);
    const uint16_t begeAtenuado = tft.color565(0xA9, 0xA1, 0x8E);
    const uint16_t divisor = tft.color565(0x60, 0x5C, 0x51);

    uint16_t paletaAtual[16];
    montarPaletaAtual(frente, COR_PRETO, paletaAtual);

    tft.fillScreen(COR_PRETO);
    for (int indice = 0; indice < 2; ++indice) {
        tft.fillRect(
            BIT_DIVISOR_X[indice],
            TEC_DIVISOR_Y,
            1,
            TEC_DIVISOR_ALTURA,
            divisor
        );
    }

    desenharTextoCor(
        "Bitmap",
        BIT_CENTRO_X[0],
        TEC_LABEL_BASELINE,
        FONTE_AA_PEQUENA,
        bege,
        COR_PRETO
    );
    desenharTextoCor(
        "Dinâmico",
        BIT_CENTRO_X[1],
        TEC_LABEL_BASELINE,
        FONTE_AA_PEQUENA,
        bege,
        COR_PRETO
    );
    desenharTextoCor(
        "Sólido",
        BIT_CENTRO_X[2],
        TEC_LABEL_BASELINE,
        FONTE_AA_PEQUENA,
        bege,
        COR_PRETO
    );

    desenharBitmapCor(cor, BIT_AMOSTRA_X[0], BIT_AMOSTRA_Y);

    desenharTextoDinamicoBaseline(
        "Aa",
        BIT_CENTRO_X[1],
        BIT_BASELINE_AA,
        FONTE_AA_VALOR,
        paletaAtual,
        COR_PRETO
    );
    desenharTextoDinamicoBaseline(
        "Texto fino",
        BIT_CENTRO_X[1],
        BIT_BASELINE_TEXTO,
        FONTE_AA_RELOGIO_13,
        paletaAtual,
        COR_PRETO
    );

    tft.fillRect(
        BIT_AMOSTRA_X[2],
        BIT_AMOSTRA_Y,
        BITMAP_TEXTO_LARGURA,
        BITMAP_TEXTO_ALTURA,
        frente
    );

    char hexadecimal[8];
    formatarHexadecimalCor(cor, hexadecimal, sizeof(hexadecimal));
    for (int indice = 0; indice < 3; ++indice) {
        desenharTextoCor(
            hexadecimal,
            BIT_CENTRO_X[indice],
            BIT_HEX_BASELINE,
            FONTE_AA_PEQUENA,
            begeAtenuado,
            COR_PRETO
        );
    }
}

void desenharTelaAtual() {
    if (mostrarTelaBitmap) {
        desenharTelaBitmap();
    } else {
        desenharTelaTecnicas();
    }
}

void iniciarBacklight() {
    constexpr uint32_t DUTY_MAXIMO =
        (uint32_t{1} << RESOLUCAO_PWM_TFT_BL_BITS) - 1U;
    const uint8_t brilho = BRILHO_TFT_PADRAO_PERCENTUAL;
    const uint32_t duty =
        (static_cast<uint32_t>(brilho) * DUTY_MAXIMO + 50U) / 100U;
    const uint32_t dutyAplicado =
        TFT_BL_ATIVO_EM_HIGH ? duty : DUTY_MAXIMO - duty;

    pinMode(PIN_TFT_BL, OUTPUT);
    digitalWrite(PIN_TFT_BL, TFT_BL_ATIVO_EM_HIGH ? LOW : HIGH);
    const bool pwmDisponivel = ledcAttach(
        PIN_TFT_BL,
        FREQUENCIA_PWM_TFT_BL_HZ,
        RESOLUCAO_PWM_TFT_BL_BITS
    );
    if (pwmDisponivel) {
        ledcWrite(PIN_TFT_BL, dutyAplicado);
    } else {
        digitalWrite(
            PIN_TFT_BL,
            TFT_BL_ATIVO_EM_HIGH ? HIGH : LOW
        );
    }
}

void relatarConfiguracaoDriver() {
    Serial.printf(
        "NV3007: %dx%d, rotacao=1, MADCTL=0x%02X (MX|MV|RGB, BGR desligado)\n",
        tft.width(),
        tft.height(),
        NV3007_MADCTL_MX | NV3007_MADCTL_MV | NV3007_MADCTL_RGB
    );
    Serial.printf(
        "NV3007: inversao=%s, SPI=%lu Hz, MSB-first, bytes MSB/LSB (big-endian)\n",
        TFT_CORES_INVERTIDAS ? "ligada" : "desligada",
        static_cast<unsigned long>(FREQUENCIA_SPI_TFT_HZ)
    );
    Serial.println(
        "RGB888->RGB565: ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)"
    );
}

void relatarCorSelecionada() {
    const CorDiagnostico& cor = CORES[indiceCor];
    const uint16_t frente = tft.color565(cor.r, cor.g, cor.b);
    char textoFrente[32];
    formatarCor565(frente, textoFrente, sizeof(textoFrente));

    Serial.printf(
        "\n[COR %u/%u] %s\n",
        static_cast<unsigned>(indiceCor + 1),
        static_cast<unsigned>(QUANTIDADE_CORES),
        cor.nome
    );
    Serial.printf(
        "RGB888 original: #%02X%02X%02X\n",
        cor.r,
        cor.g,
        cor.b
    );
    Serial.printf("RGB565: 0x%04X\n", frente);
    Serial.printf("RGB888 reconstruido: %s\n", textoFrente);
    Serial.printf(
        "Driver: rotacao=1 MADCTL=0x%02X RGB, inversao=%s, SPI MSB-first, bytes=0x%02X 0x%02X\n",
        NV3007_MADCTL_MX | NV3007_MADCTL_MV | NV3007_MADCTL_RGB,
        TFT_CORES_INVERTIDAS ? "on" : "off",
        static_cast<unsigned>(frente >> 8),
        static_cast<unsigned>(frente & 0xFF)
    );

    uint16_t paletaAtual[16];
    uint16_t paletaLinear[16];
    montarPaletaAtual(frente, COR_PRETO, paletaAtual);
    montarPaletaLinear(cor, paletaLinear);

    const unsigned coberturas[4] = {25, 50, 75, 100};
    const uint8_t alfas4[4] = {4, 8, 11, 15};
    Serial.println(
        "Cobertura  alfa4  real   AA atual                         AA linear sRGB"
    );
    for (int indice = 0; indice < 4; ++indice) {
        char textoAtual[32];
        char textoLinear[32];
        const unsigned percentualReal =
            (static_cast<unsigned>(alfas4[indice]) * 100U + 7U) / 15U;
        formatarCor565(
            paletaAtual[alfas4[indice]],
            textoAtual,
            sizeof(textoAtual)
        );
        formatarCor565(
            paletaLinear[alfas4[indice]],
            textoLinear,
            sizeof(textoLinear)
        );
        Serial.printf(
            "%3u%%       %2u    %3u%%   %-30s  %s\n",
            coberturas[indice],
            alfas4[indice],
            percentualReal,
            textoAtual,
            textoLinear
        );
    }

    Serial.print("RGB565 enviados (AA atual, alfa 0..15):");
    for (uint8_t alfa = 0; alfa < 16; ++alfa) {
        Serial.printf(" %04X", paletaAtual[alfa]);
    }
    Serial.println();
    Serial.print("RGB565 enviados (linear sRGB, alfa 0..15):");
    for (uint8_t alfa = 0; alfa < 16; ++alfa) {
        Serial.printf(" %04X", paletaLinear[alfa]);
    }
    Serial.println();
}

void IRAM_ATTR lerEncoder() {
    encoder.readEncoder_ISR();
}

void iniciarEncoder() {
    encoder.begin();
    encoder.setup(lerEncoder);
    encoder.setEncoderValue(0);
    encoder.disableAcceleration();
}

void iniciarDisplay() {
    Serial.println("NV3007: preparando backlight GPIO46.");
    iniciarBacklight();

    Serial.printf(
        "NV3007: iniciando painel 142x428 a %lu Hz.\n",
        static_cast<unsigned long>(FREQUENCIA_SPI_TFT_HZ)
    );
    Serial.flush();
    const bool iniciou = tft.begin(FREQUENCIA_SPI_TFT_HZ);
    Serial.printf("NV3007: tft.begin=%s.\n", iniciou ? "OK" : "FALHA");
    if (!iniciou) {
        ledcWrite(PIN_TFT_BL, 0);
        return;
    }

    tft.setRotation(1);
    tft.invertDisplay(TFT_CORES_INVERTIDAS);
    tft.setTextWrap(false);
    displayDisponivel =
        tft.width() == TFT_LARGURA && tft.height() == TFT_ALTURA;
    Serial.printf(
        "NV3007: dimensoes %dx%d (%s).\n",
        tft.width(),
        tft.height(),
        displayDisponivel ? "ok" : "inesperadas"
    );
    if (displayDisponivel) {
        tft.fillScreen(COR_PRETO);
    }
}

}  // namespace

void setup() {
    Serial.begin(115200);
    delay(200);

    iniciarDisplay();
    if (!displayDisponivel) {
        return;
    }

    iniciarEncoder();
    relatarConfiguracaoDriver();
    desenharTelaAtual();
    relatarCorSelecionada();
}

void loop() {
    if (!displayDisponivel) {
        delay(500);
        return;
    }

    const long deslocamento = encoder.encoderChanged();
    if (deslocamento != 0) {
        long novoIndice =
            static_cast<long>(indiceCor) + deslocamento;
        novoIndice %= static_cast<long>(QUANTIDADE_CORES);
        if (novoIndice < 0) {
            novoIndice += static_cast<long>(QUANTIDADE_CORES);
        }
        if (novoIndice != static_cast<long>(indiceCor)) {
            indiceCor = static_cast<size_t>(novoIndice);
            desenharTelaAtual();
            relatarCorSelecionada();
        }
    }

    if (encoder.isEncoderButtonClicked()) {
        mostrarTelaBitmap = !mostrarTelaBitmap;
        desenharTelaAtual();
        Serial.printf(
            "Tela: %s\n",
            mostrarTelaBitmap ? "bitmap RGB565" : "tecnicas de AA"
        );
    }
}
