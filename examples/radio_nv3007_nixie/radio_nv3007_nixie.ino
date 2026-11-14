/*
 * Interface demonstrativa do radio para o TFT Estardyn 2,79" NV3007.
 *
 * Painel nativo: 142x428. Uso horizontal: 428x142.
 * O sketch mantem a pinagem do projeto original e nao acessa o TEF6686.
 */

#include <Arduino.h>
#include <Arduino_GFX_Library.h>

#if !defined(ARDUINO_ESP32S3_DEV)
#error "Placa incorreta: selecione esp32 > ESP32S3 Dev Module."
#endif

namespace {

// Mesmos GPIOs do projeto original. SCL/SDA no modulo sao SCK/MOSI de SPI.
constexpr int8_t PIN_TFT_SCK = 10;
constexpr int8_t PIN_TFT_MOSI = 9;
constexpr int8_t PIN_TFT_CS = 8;
constexpr int8_t PIN_TFT_DC = 18;
constexpr int8_t PIN_TFT_RST = 15;
constexpr int8_t PIN_TFT_BL = 46;
constexpr bool TFT_BL_ATIVO_EM_HIGH = true;
constexpr int32_t FREQUENCIA_SPI_HZ = 20000000;
constexpr uint32_t FREQUENCIA_PWM_TFT_BL_HZ = 5000;
constexpr uint8_t RESOLUCAO_PWM_TFT_BL_BITS = 12;
constexpr uint8_t BRILHO_TFT_PERCENTUAL = 100;
constexpr uint32_t DUTY_MAXIMO_TFT_BL =
    (uint32_t{1} << RESOLUCAO_PWM_TFT_BL_BITS) - 1U;

constexpr int16_t LARGURA_TELA = 428;
constexpr int16_t ALTURA_TELA = 142;

// Paleta RGB565 do tema laranja Nixie.
constexpr uint16_t COR_PRIMARIA = 0xFC80;
constexpr uint16_t COR_SECUNDARIA = 0xBB60;
constexpr uint16_t COR_ATENUADA = 0x7A40;
constexpr uint16_t COR_SUPERFICIE = 0x30E0;
constexpr uint16_t COR_FUNDO = 0x1060;
constexpr uint16_t COR_PRETO = 0x0000;

Arduino_DataBus* barramento = new Arduino_ESP32SPI(
    PIN_TFT_DC,
    PIN_TFT_CS,
    PIN_TFT_SCK,
    PIN_TFT_MOSI,
    GFX_NOT_DEFINED,
    FSPI,
    true
);

// Parametros publicados pela propria Arduino_GFX para o painel NV3007 2,79".
Arduino_NV3007 tela(
    barramento,
    PIN_TFT_RST,
    1,      // rotacao horizontal: 428x142
    false,  // IPS
    142,
    428,
    12,
    0,
    14,
    0,
    nv3007_279_init_operations,
    sizeof(nv3007_279_init_operations)
);

struct EstadoRadio {
    uint16_t frequencia10kHz = 10470;
    uint8_t volume = 14;
    uint8_t sinal = 78;
    bool stereo = true;
    bool fm = true;
    char estacao[20] = "RADIO NIXIE";
    char texto[48] = "CLASSICOS E TECNOLOGIA";
};

EstadoRadio estado;
String comandoSerial;
uint32_t momentoUltimoSegundo = 0;
uint32_t segundosDemonstracao = 18UL * 3600UL + 42UL * 60UL;
bool pwmBacklightDisponivel = false;

uint32_t converterBrilhoParaDuty(uint8_t percentual) {
    const uint32_t duty =
        (static_cast<uint32_t>(constrain(percentual, 0, 100)) *
         DUTY_MAXIMO_TFT_BL + 50U) /
        100U;
    return TFT_BL_ATIVO_EM_HIGH ? duty : DUTY_MAXIMO_TFT_BL - duty;
}

void definirBacklight(bool ligado) {
    const uint8_t brilho = ligado ? BRILHO_TFT_PERCENTUAL : 0;
    if (pwmBacklightDisponivel) {
        ledcWrite(PIN_TFT_BL, converterBrilhoParaDuty(brilho));
    } else {
        const bool nivelAtivo = brilho > 0;
        digitalWrite(PIN_TFT_BL,
                     nivelAtivo == TFT_BL_ATIVO_EM_HIGH ? HIGH : LOW);
    }

    Serial.printf("NV3007: BL=GPIO%d %s, %s.\n",
                  PIN_TFT_BL,
                  ligado ? "ligado" : "desligado",
                  pwmBacklightDisponivel ? "PWM LEDC" : "saida digital");
}

void iniciarBacklight() {
    // Replica literalmente o caminho que acende o NV3007 no firmware principal:
    // nivel inativo, conexao ao LEDC e somente depois brilho de 100%.
    pinMode(PIN_TFT_BL, OUTPUT);
    digitalWrite(PIN_TFT_BL, TFT_BL_ATIVO_EM_HIGH ? LOW : HIGH);
    pwmBacklightDisponivel = ledcAttach(
        PIN_TFT_BL,
        FREQUENCIA_PWM_TFT_BL_HZ,
        RESOLUCAO_PWM_TFT_BL_BITS
    );
    definirBacklight(true);
    Serial.printf("NV3007: backlight GPIO%d, %lu Hz/%u bits, duty=%lu/%lu.\n",
                  PIN_TFT_BL,
                  static_cast<unsigned long>(FREQUENCIA_PWM_TFT_BL_HZ),
                  static_cast<unsigned>(RESOLUCAO_PWM_TFT_BL_BITS),
                  static_cast<unsigned long>(converterBrilhoParaDuty(
                      BRILHO_TFT_PERCENTUAL)),
                  static_cast<unsigned long>(DUTY_MAXIMO_TFT_BL));
}

void escreverTexto(const char* texto, int16_t x, int16_t y, uint8_t tamanho,
                   uint16_t cor, uint16_t fundo = COR_FUNDO) {
    tela.setTextWrap(false);
    tela.setTextSize(tamanho);
    tela.setTextColor(cor, fundo);
    tela.setCursor(x, y);
    tela.print(texto);
}

void escreverDireita(const char* texto, int16_t direita, int16_t y,
                     uint8_t tamanho, uint16_t cor, uint16_t fundo) {
    int16_t x1;
    int16_t y1;
    uint16_t largura;
    uint16_t altura;
    tela.setTextSize(tamanho);
    tela.getTextBounds(texto, 0, y, &x1, &y1, &largura, &altura);
    escreverTexto(texto, direita - static_cast<int16_t>(largura), y,
                  tamanho, cor, fundo);
}

void desenharCabecalho() {
    tela.fillRect(0, 0, LARGURA_TELA, 22, COR_SUPERFICIE);
    escreverTexto(estado.fm ? "RADIO FM" : "RADIO WEB", 8, 7, 1,
                  COR_PRIMARIA, COR_SUPERFICIE);

    tela.fillRoundRect(72, 4, 44, 14, 3,
                       estado.stereo ? COR_PRIMARIA : COR_ATENUADA);
    escreverTexto(estado.stereo ? "STEREO" : " MONO ", 76, 7, 1,
                  COR_PRETO, estado.stereo ? COR_PRIMARIA : COR_ATENUADA);
    escreverTexto("NIXIE ORANGE", 130, 7, 1, COR_ATENUADA, COR_SUPERFICIE);

    char horario[6];
    const uint32_t hora = (segundosDemonstracao / 3600UL) % 24UL;
    const uint32_t minuto = (segundosDemonstracao / 60UL) % 60UL;
    snprintf(horario, sizeof(horario), "%02lu:%02lu",
             static_cast<unsigned long>(hora),
             static_cast<unsigned long>(minuto));
    escreverDireita(horario, LARGURA_TELA - 8, 7, 1,
                    COR_SECUNDARIA, COR_SUPERFICIE);
}

constexpr uint8_t SEG_A = 1U << 0;
constexpr uint8_t SEG_B = 1U << 1;
constexpr uint8_t SEG_C = 1U << 2;
constexpr uint8_t SEG_D = 1U << 3;
constexpr uint8_t SEG_E = 1U << 4;
constexpr uint8_t SEG_F = 1U << 5;
constexpr uint8_t SEG_G = 1U << 6;

constexpr uint8_t SEGMENTOS_DIGITOS[10] = {
    SEG_A | SEG_B | SEG_C | SEG_D | SEG_E | SEG_F,
    SEG_B | SEG_C,
    SEG_A | SEG_B | SEG_D | SEG_E | SEG_G,
    SEG_A | SEG_B | SEG_C | SEG_D | SEG_G,
    SEG_B | SEG_C | SEG_F | SEG_G,
    SEG_A | SEG_C | SEG_D | SEG_F | SEG_G,
    SEG_A | SEG_C | SEG_D | SEG_E | SEG_F | SEG_G,
    SEG_A | SEG_B | SEG_C,
    SEG_A | SEG_B | SEG_C | SEG_D | SEG_E | SEG_F | SEG_G,
    SEG_A | SEG_B | SEG_C | SEG_D | SEG_F | SEG_G
};

void segmentoHorizontal(int16_t x, int16_t y, bool aceso) {
    const uint16_t cor = aceso ? COR_PRIMARIA : COR_SUPERFICIE;
    tela.fillRoundRect(x, y, 24, 4, 2, cor);
}

void segmentoVertical(int16_t x, int16_t y, bool aceso) {
    const uint16_t cor = aceso ? COR_PRIMARIA : COR_SUPERFICIE;
    tela.fillRoundRect(x, y, 4, 20, 2, cor);
}

void desenharDigitoNixie(uint8_t digito, int16_t x, int16_t y) {
    const uint8_t mascara = digito < 10 ? SEGMENTOS_DIGITOS[digito] : 0;
    segmentoHorizontal(x + 4, y, mascara & SEG_A);
    segmentoVertical(x + 28, y + 4, mascara & SEG_B);
    segmentoVertical(x + 28, y + 27, mascara & SEG_C);
    segmentoHorizontal(x + 4, y + 47, mascara & SEG_D);
    segmentoVertical(x, y + 27, mascara & SEG_E);
    segmentoVertical(x, y + 4, mascara & SEG_F);
    segmentoHorizontal(x + 4, y + 23, mascara & SEG_G);
}

void desenharFrequencia() {
    tela.fillRect(0, 22, 270, 96, COR_FUNDO);
    escreverTexto(estado.estacao, 10, 28, 1, COR_SECUNDARIA);

    const uint16_t valor = estado.frequencia10kHz / 10U;
    const uint8_t digitos[] = {
        valor >= 1000U ? static_cast<uint8_t>((valor / 1000U) % 10U) : uint8_t{0xFF},
        static_cast<uint8_t>((valor / 100U) % 10U),
        static_cast<uint8_t>((valor / 10U) % 10U),
        static_cast<uint8_t>(valor % 10U)
    };

    int16_t x = 10;
    constexpr int16_t y = 45;
    for (uint8_t i = 0; i < 4; ++i) {
        if (i == 3) {
            tela.fillCircle(x - 5, y + 44, 3, COR_PRIMARIA);
        }
        desenharDigitoNixie(digitos[i], x, y);
        x += 39;
    }

    escreverTexto("MHz", 169, 73, 2, COR_SECUNDARIA);
    escreverTexto(estado.texto, 10, 103, 1, COR_ATENUADA);
}

void desenharCartaoDados() {
    constexpr int16_t x = 274;
    tela.fillRoundRect(x, 27, 146, 85, 6, COR_SUPERFICIE);
    tela.drawRoundRect(x, 27, 146, 85, 6, COR_ATENUADA);

    escreverTexto("SINAL", x + 9, 35, 1, COR_ATENUADA, COR_SUPERFICIE);
    for (uint8_t i = 0; i < 5; ++i) {
        const int16_t altura = 5 + i * 3;
        const bool acesa = estado.sinal >= static_cast<uint8_t>((i + 1) * 20);
        tela.fillRoundRect(x + 55 + i * 12, 51 - altura, 8, altura, 2,
                           acesa ? COR_PRIMARIA : COR_ATENUADA);
    }

    char nivel[16];
    snprintf(nivel, sizeof(nivel), "%u%% RF", static_cast<unsigned>(estado.sinal));
    escreverTexto(nivel, x + 9, 59, 2, COR_PRIMARIA, COR_SUPERFICIE);
    tela.drawFastHLine(x + 8, 82, 130, COR_ATENUADA);
    escreverTexto(estado.stereo ? "RDS ATIVO  STEREO" : "RDS ATIVO  MONO",
                  x + 9, 91, 1, COR_SECUNDARIA, COR_SUPERFICIE);
}

void desenharRodape() {
    tela.fillRect(0, 118, LARGURA_TELA, 24, COR_SUPERFICIE);

    char rotulo[12];
    snprintf(rotulo, sizeof(rotulo), "VOL %02u", static_cast<unsigned>(estado.volume));
    escreverTexto(rotulo, 8, 127, 1, COR_PRIMARIA, COR_SUPERFICIE);

    constexpr int16_t xBarra = 62;
    constexpr int16_t larguraBarra = 145;
    tela.drawRoundRect(xBarra, 126, larguraBarra, 8, 4, COR_ATENUADA);
    const int16_t preenchimento = map(constrain(estado.volume, 0, 21),
                                     0, 21, 0, larguraBarra - 4);
    if (preenchimento > 0) {
        tela.fillRoundRect(xBarra + 2, 128, preenchimento, 4, 2, COR_PRIMARIA);
    }
    escreverTexto("A: VOLUME", 229, 127, 1, COR_ATENUADA, COR_SUPERFICIE);
    escreverDireita("B: SINTONIA", LARGURA_TELA - 8, 127, 1,
                    COR_PRIMARIA, COR_SUPERFICIE);
}

void renderizarInterface() {
    tela.fillScreen(COR_FUNDO);
    desenharCabecalho();
    desenharFrequencia();
    desenharCartaoDados();
    desenharRodape();
}

void mostrarStatusSerial() {
    Serial.printf("Tela=%dx%d BL=GPIO%d/HIGH fonte=%s freq=%u.%uMHz "
                  "volume=%u sinal=%u%% stereo=%s nome=%s\n",
                  tela.width(), tela.height(), PIN_TFT_BL,
                  estado.fm ? "FM" : "WEB",
                  estado.frequencia10kHz / 100U,
                  (estado.frequencia10kHz / 10U) % 10U,
                  estado.volume, estado.sinal,
                  estado.stereo ? "sim" : "nao", estado.estacao);
}

void mostrarAjudaSerial() {
    Serial.println("Comandos: FM 104.7 | NOME texto | TEXTO texto | VOL 0..21");
    Serial.println("          SINAL 0..100 | STEREO 0|1 | BL ON | BL OFF | STATUS");
}

void copiarTexto(char* destino, size_t capacidade, const String& origem) {
    origem.substring(0, capacidade - 1).toCharArray(destino, capacidade);
}

void processarComando(String comando) {
    comando.trim();
    if (comando.isEmpty()) return;

    String maiusculo = comando;
    maiusculo.toUpperCase();
    bool redesenhar = false;

    if (maiusculo == "BL ON") {
        definirBacklight(true);
    } else if (maiusculo == "BL OFF") {
        definirBacklight(false);
    } else if (maiusculo.startsWith("FM ")) {
        const float mhz = comando.substring(3).toFloat();
        if (mhz >= 65.0f && mhz <= 110.0f) {
            estado.frequencia10kHz = static_cast<uint16_t>(lroundf(mhz * 100.0f));
            estado.fm = true;
            redesenhar = true;
        }
    } else if (maiusculo.startsWith("NOME ")) {
        copiarTexto(estado.estacao, sizeof(estado.estacao), comando.substring(5));
        redesenhar = true;
    } else if (maiusculo.startsWith("TEXTO ")) {
        copiarTexto(estado.texto, sizeof(estado.texto), comando.substring(6));
        redesenhar = true;
    } else if (maiusculo.startsWith("VOL ")) {
        estado.volume = static_cast<uint8_t>(constrain(comando.substring(4).toInt(), 0L, 21L));
        redesenhar = true;
    } else if (maiusculo.startsWith("SINAL ")) {
        estado.sinal = static_cast<uint8_t>(constrain(comando.substring(6).toInt(), 0L, 100L));
        redesenhar = true;
    } else if (maiusculo.startsWith("STEREO ")) {
        estado.stereo = comando.substring(7).toInt() != 0;
        redesenhar = true;
    } else if (maiusculo == "STATUS") {
        mostrarStatusSerial();
    } else if (maiusculo == "HELP" || maiusculo == "AJUDA") {
        mostrarAjudaSerial();
    } else {
        Serial.println("Comando desconhecido. Digite HELP.");
    }

    if (redesenhar) {
        renderizarInterface();
        mostrarStatusSerial();
    }
}

void lerSerial() {
    while (Serial.available() > 0) {
        const char recebido = static_cast<char>(Serial.read());
        if (recebido == '\n' || recebido == '\r') {
            if (!comandoSerial.isEmpty()) {
                processarComando(comandoSerial);
                comandoSerial = "";
            }
        } else if (comandoSerial.length() < 96) {
            comandoSerial += recebido;
        }
    }
}

}  // namespace

void setup() {
    Serial.begin(115200);
    delay(300);

    // Mesmo caminho LEDC/PWM comprovado no projeto original.
    iniciarBacklight();
    Serial.printf("NV3007: iniciando painel 142x428 a %ld Hz.\n",
                  static_cast<long>(FREQUENCIA_SPI_HZ));
    Serial.flush();

    if (!tela.begin(FREQUENCIA_SPI_HZ)) {
        Serial.println("ERRO: falha ao iniciar o barramento do NV3007.");
        return;
    }
    tela.setRotation(1);

    if (tela.width() != LARGURA_TELA || tela.height() != ALTURA_TELA) {
        Serial.printf("ERRO: tela=%dx%d; esperado 428x142.\n",
                      tela.width(), tela.height());
    }

    renderizarInterface();
    Serial.println("Interface Radio Nixie pronta no NV3007.");
    mostrarStatusSerial();
    mostrarAjudaSerial();
}

void loop() {
    lerSerial();

    const uint32_t agora = millis();
    if (agora - momentoUltimoSegundo >= 1000UL) {
        momentoUltimoSegundo += 1000UL;
        segundosDemonstracao = (segundosDemonstracao + 1UL) % 86400UL;
        if (segundosDemonstracao % 60UL == 0) {
            desenharCabecalho();
        }
    }
    delay(2);
}
