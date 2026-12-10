#include <Arduino.h>
#include <Arduino_GFX_Library.h>

#include "src/nucleo/configuracao.h"
#include "bitmaps_color_test.h"

namespace {

constexpr uint16_t COR_PRETO = 0x0000;
constexpr size_t QUANTIDADE_CORES = 5;

constexpr int16_t LINHA_X = 42;
constexpr int16_t LINHA_BITMAP_Y = 22;
constexpr int16_t LINHA_DINAMICA_Y = 90;
constexpr int16_t RETANGULO_LARGURA = 64;
constexpr int16_t RETANGULO_ALTURA = 46;
constexpr int16_t ESPACO_RETANGULOS = 6;

constexpr int16_t ROTULOS_X = 4;
constexpr int16_t ROTULOS_Y = 0;

constexpr int16_t LARGURA_LINHA_CALCULADA =
    QUANTIDADE_CORES * RETANGULO_LARGURA +
    (QUANTIDADE_CORES - 1) * ESPACO_RETANGULOS;
static_assert(
    LARGURA_LINHA_CALCULADA == BITMAP_LINHA_LARGURA,
    "Largura do bitmap diverge do layout da linha"
);
static_assert(
    RETANGULO_ALTURA == BITMAP_LINHA_ALTURA,
    "Altura do bitmap diverge do layout da linha"
);

struct CorTeste {
    const char* hexadecimal;
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

constexpr CorTeste CORES[QUANTIDADE_CORES] = {
    {"#F37736", 0xF3, 0x77, 0x36},
    {"#D9CFB7", 0xD9, 0xCF, 0xB7},
    {"#A9A18E", 0xA9, 0xA1, 0x8E},
    {"#605C51", 0x60, 0x5C, 0x51},
    {"#E8B104", 0xE8, 0xB1, 0x04},
};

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

bool displayDisponivel = false;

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
        digitalWrite(PIN_TFT_BL, TFT_BL_ATIVO_EM_HIGH ? HIGH : LOW);
    }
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

void desenharTeste() {
    tft.fillScreen(COR_PRETO);

    // Os rotulos sao um bitmap estatico para preservar o texto "Dinâmico".
    tft.draw16bitRGBBitmap(
        ROTULOS_X,
        ROTULOS_Y,
        BITMAP_ROTULOS,
        BITMAP_ROTULOS_LARGURA,
        BITMAP_ROTULOS_ALTURA
    );

    tft.draw16bitRGBBitmap(
        LINHA_X,
        LINHA_BITMAP_Y,
        BITMAP_LINHA_CORES,
        BITMAP_LINHA_LARGURA,
        BITMAP_LINHA_ALTURA
    );

    for (size_t indice = 0; indice < QUANTIDADE_CORES; ++indice) {
        const int16_t x =
            LINHA_X +
            indice * (RETANGULO_LARGURA + ESPACO_RETANGULOS);
        const uint16_t cor = tft.color565(
            CORES[indice].r,
            CORES[indice].g,
            CORES[indice].b
        );
        tft.fillRect(
            x,
            LINHA_DINAMICA_Y,
            RETANGULO_LARGURA,
            RETANGULO_ALTURA,
            cor
        );
    }
}

void registrarCoresRgb565() {
    constexpr size_t PASSO =
        RETANGULO_LARGURA + ESPACO_RETANGULOS;
    Serial.println("RGB565 (bitmap / dinamico):");
    for (size_t indice = 0; indice < QUANTIDADE_CORES; ++indice) {
        const uint16_t corBitmap = pgm_read_word(
            &BITMAP_LINHA_CORES[indice * PASSO]
        );
        const uint16_t corDinamica = tft.color565(
            CORES[indice].r,
            CORES[indice].g,
            CORES[indice].b
        );
        Serial.printf(
            "%s bitmap=0x%04X dinamico=0x%04X\n",
            CORES[indice].hexadecimal,
            static_cast<unsigned>(corBitmap),
            static_cast<unsigned>(corDinamica)
        );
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

    desenharTeste();
    registrarCoresRgb565();
}

void loop() {
    delay(1000);
}
