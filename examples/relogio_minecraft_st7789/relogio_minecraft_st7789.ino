/*
 * Protótipo independente do relógio Minecraft para ST7789 320x240.
 *
 * Não altera o firmware principal e nunca escreve no DS3231. O mesmo
 * renderizador usado pelo TFT alimenta a ferramenta de previews em tools/.
 */

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <RTClib.h>

#include "minecraft_clock_renderer.h"

#if !defined(ARDUINO_ESP32S3_DEV)
#error "Placa incorreta: selecione esp32 > ESP32S3 Dev Module."
#endif

namespace {

constexpr int PIN_I2C_SDA = 16;
constexpr int PIN_I2C_SCL = 17;
constexpr uint32_t FREQUENCIA_I2C_HZ = 100000;

constexpr int PIN_TFT_SCK = 10;
constexpr int PIN_TFT_MOSI = 9;
constexpr int PIN_TFT_CS = 8;
constexpr int PIN_TFT_DC = 18;
constexpr int PIN_TFT_RST = 15;
constexpr uint32_t FREQUENCIA_SPI_TFT_HZ = 40000000;

constexpr uint8_t ENDERECOS_SHT4X[] = {0x44, 0x45, 0x46};
constexpr uint8_t COMANDO_MEDICAO_SHT4X = 0xFD;
constexpr uint8_t COMANDO_NUMERO_SERIE_SHT4X = 0x89;
constexpr uint32_t INTERVALO_CLIMA_MS = 2000;
constexpr uint32_t INTERVALO_RENDER_TESTE_MS = 100;

enum class ModoTempo : uint8_t {
    REAL,
    SET,
    SPEED,
    SWEEP
};

Adafruit_ST7789 tft(&SPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);
RTC_DS3231 rtc;

bool tftDisponivel = false;
bool rtcDisponivel = false;
uint8_t enderecoSht4x = 0;
bool climaValido = false;
float temperaturaC = 0.0f;
float umidadeRh = 0.0f;

ModoTempo modoTempo = ModoTempo::REAL;
uint32_t segundosBase = 18UL * 3600UL;
uint32_t momentoBaseMs = 0;
double multiplicadorTempo = 1.0;
uint32_t momentoUltimoClimaMs = 0;
uint32_t momentoUltimoRenderMs = 0;
int32_t ultimoMinutoRenderizado = -1;
int16_t ultimaTemperaturaRenderizada = INT16_MIN;
int16_t ultimaUmidadeRenderizada = INT16_MIN;
MinecraftClock::Resultado ultimoResultado;
String linhaSerial;

const char* nomeModo() {
    switch (modoTempo) {
        case ModoTempo::REAL:
            return "REAL";
        case ModoTempo::SET:
            return "SET";
        case ModoTempo::SPEED:
            return "SPEED";
        case ModoTempo::SWEEP:
            return "SWEEP";
    }
    return "?";
}

uint8_t calcularCrcSht4x(const uint8_t* dados, size_t quantidade) {
    uint8_t crc = 0xFF;
    for (size_t i = 0; i < quantidade; ++i) {
        crc ^= dados[i];
        for (uint8_t bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x80) != 0
                ? static_cast<uint8_t>((crc << 1) ^ 0x31)
                : static_cast<uint8_t>(crc << 1);
        }
    }
    return crc;
}

bool enviarComandoI2c(uint8_t endereco, uint8_t comando) {
    Wire.beginTransmission(endereco);
    Wire.write(comando);
    return Wire.endTransmission() == 0;
}

bool lerRespostaSht4x(uint8_t resposta[6]) {
    const size_t recebidos = Wire.requestFrom(enderecoSht4x, uint8_t{6});
    if (recebidos != 6 || Wire.available() != 6) {
        while (Wire.available() > 0) {
            Wire.read();
        }
        return false;
    }
    for (uint8_t i = 0; i < 6; ++i) {
        resposta[i] = static_cast<uint8_t>(Wire.read());
    }
    return
        calcularCrcSht4x(&resposta[0], 2) == resposta[2] &&
        calcularCrcSht4x(&resposta[3], 2) == resposta[5];
}

bool detectarSht4x() {
    for (uint8_t endereco : ENDERECOS_SHT4X) {
        enderecoSht4x = endereco;
        if (!enviarComandoI2c(endereco, COMANDO_NUMERO_SERIE_SHT4X)) {
            continue;
        }
        delay(2);
        uint8_t resposta[6] = {};
        if (lerRespostaSht4x(resposta)) {
            Serial.printf("SHT4x detectado em 0x%02X.\n", endereco);
            return true;
        }
    }
    enderecoSht4x = 0;
    Serial.println("SHT4x indisponivel; clima sera mostrado como --.");
    return false;
}

bool atualizarClima() {
    if (enderecoSht4x == 0 && !detectarSht4x()) {
        climaValido = false;
        return false;
    }
    if (!enviarComandoI2c(enderecoSht4x, COMANDO_MEDICAO_SHT4X)) {
        enderecoSht4x = 0;
        climaValido = false;
        return false;
    }
    delay(9);
    uint8_t resposta[6] = {};
    if (!lerRespostaSht4x(resposta)) {
        enderecoSht4x = 0;
        climaValido = false;
        return false;
    }

    const uint16_t temperaturaBruta =
        (static_cast<uint16_t>(resposta[0]) << 8) | resposta[1];
    const uint16_t umidadeBruta =
        (static_cast<uint16_t>(resposta[3]) << 8) | resposta[4];
    temperaturaC =
        -45.0f + 175.0f * static_cast<float>(temperaturaBruta) / 65535.0f;
    umidadeRh =
        -6.0f + 125.0f * static_cast<float>(umidadeBruta) / 65535.0f;
    umidadeRh = constrain(umidadeRh, 0.0f, 100.0f);
    climaValido = true;
    return true;
}

uint32_t segundosSimuladosAgora() {
    if (modoTempo == ModoTempo::REAL) {
        if (rtcDisponivel) {
            const DateTime agora = rtc.now();
            return
                static_cast<uint32_t>(agora.hour()) * 3600UL +
                static_cast<uint32_t>(agora.minute()) * 60UL +
                agora.second();
        }
        return 18UL * 3600UL;
    }

    if (modoTempo == ModoTempo::SET) {
        return segundosBase % 86400UL;
    }

    const uint32_t decorridoMs = millis() - momentoBaseMs;
    const uint64_t avancado = static_cast<uint64_t>(
        static_cast<double>(decorridoMs) * multiplicadorTempo / 1000.0
    );
    return static_cast<uint32_t>((segundosBase + avancado) % 86400ULL);
}

MinecraftClock::Dados obterDadosRender() {
    MinecraftClock::Dados dados;
    const uint32_t segundos = segundosSimuladosAgora();
    dados.hora = segundos / 3600UL;
    dados.minuto = (segundos / 60UL) % 60UL;
    dados.segundo = segundos % 60UL;

    if (rtcDisponivel) {
        const DateTime agora = rtc.now();
        dados.dataValida = agora.isValid();
        dados.diaSemana = agora.dayOfTheWeek();
        dados.diaMes = agora.day();
    }

    dados.climaValido = climaValido;
    dados.temperaturaC = static_cast<int16_t>(lroundf(temperaturaC));
    dados.umidade = static_cast<uint8_t>(lroundf(umidadeRh));
    return dados;
}

void preencherRetanguloTft(
    void*,
    int16_t x,
    int16_t y,
    int16_t largura,
    int16_t altura,
    uint16_t cor
) {
    tft.writeFillRect(x, y, largura, altura, cor);
}

void renderizarAgora(bool forcar = false) {
    if (!tftDisponivel) {
        return;
    }

    const MinecraftClock::Dados dados = obterDadosRender();
    const int32_t minutoAtual = dados.hora * 60 + dados.minuto;
    const int16_t temperaturaAtual = dados.climaValido
        ? dados.temperaturaC
        : INT16_MIN;
    const int16_t umidadeAtual = dados.climaValido
        ? dados.umidade
        : INT16_MIN;
    const bool modoAnimado =
        modoTempo == ModoTempo::SPEED || modoTempo == ModoTempo::SWEEP;

    if (!forcar && !modoAnimado &&
        minutoAtual == ultimoMinutoRenderizado &&
        temperaturaAtual == ultimaTemperaturaRenderizada &&
        umidadeAtual == ultimaUmidadeRenderizada) {
        return;
    }
    if (!forcar && modoAnimado &&
        millis() - momentoUltimoRenderMs < INTERVALO_RENDER_TESTE_MS) {
        return;
    }

    tft.startWrite();
    MinecraftClock::Superficie superficie;
    superficie.preencherRetangulo = preencherRetanguloTft;
    ultimoResultado = MinecraftClock::renderizar(dados, superficie);
    tft.endWrite();

    ultimoMinutoRenderizado = minutoAtual;
    ultimaTemperaturaRenderizada = temperaturaAtual;
    ultimaUmidadeRenderizada = umidadeAtual;
    momentoUltimoRenderMs = millis();
}

void mostrarStatus() {
    const MinecraftClock::Dados dados = obterDadosRender();
    Serial.println();
    Serial.println("STATUS RELOGIO MINECRAFT");
    Serial.printf("TFT: %dx%d, disponivel=%u\n", tft.width(), tft.height(), tftDisponivel);
    Serial.printf("Modo: %s\n", nomeModo());
    Serial.printf(
        "Hora exibida: %02u:%02u:%02u | angulo=%.2f graus\n",
        dados.hora,
        dados.minuto,
        dados.segundo,
        ultimoResultado.anguloGraus
    );
    if (rtcDisponivel) {
        const DateTime agora = rtc.now();
        Serial.printf(
            "RTC: %04u-%02u-%02u %02u:%02u:%02u | OSF=%u\n",
            agora.year(), agora.month(), agora.day(),
            agora.hour(), agora.minute(), agora.second(),
            rtc.lostPower() ? 1U : 0U
        );
    } else {
        Serial.println("RTC: indisponivel");
    }
    if (climaValido) {
        Serial.printf("Clima: %.2f C | %.2f %%RH\n", temperaturaC, umidadeRh);
    } else {
        Serial.println("Clima: indisponivel");
    }
    Serial.printf(
        "Retangulos no ultimo quadro: %lu\n",
        static_cast<unsigned long>(ultimoResultado.retangulos)
    );
}

void mostrarAjuda() {
    Serial.println();
    Serial.println("Comandos do prototipo:");
    Serial.println("  REAL          hora do DS3231; nunca escreve no RTC");
    Serial.println("  SET hh:mm     visualizacao fixa simulada");
    Serial.println("  SPEED n       n segundos simulados por segundo real");
    Serial.println("  SWEEP         ciclo de 24 h em aproximadamente 120 s");
    Serial.println("  STATUS        diagnostico do display, RTC, clima e render");
    Serial.println("  HELP          mostra esta ajuda");
}

bool analisarHora(const String& texto, uint8_t& hora, uint8_t& minuto) {
    int h = -1;
    int m = -1;
    if (sscanf(texto.c_str(), "%d:%d", &h, &m) != 2 ||
        h < 0 || h > 23 || m < 0 || m > 59) {
        return false;
    }
    hora = static_cast<uint8_t>(h);
    minuto = static_cast<uint8_t>(m);
    return true;
}

void processarComando(String comando) {
    comando.trim();
    comando.toUpperCase();
    if (comando.length() == 0) {
        return;
    }

    if (comando == "REAL") {
        modoTempo = ModoTempo::REAL;
    } else if (comando.startsWith("SET ")) {
        uint8_t hora = 0;
        uint8_t minuto = 0;
        if (!analisarHora(comando.substring(4), hora, minuto)) {
            Serial.println("Uso: SET hh:mm");
            return;
        }
        modoTempo = ModoTempo::SET;
        segundosBase = hora * 3600UL + minuto * 60UL;
    } else if (comando.startsWith("SPEED ")) {
        const double valor = comando.substring(6).toDouble();
        if (valor <= 0.0) {
            Serial.println("Uso: SPEED n, com n > 0");
            return;
        }
        segundosBase = segundosSimuladosAgora();
        momentoBaseMs = millis();
        multiplicadorTempo = valor;
        modoTempo = ModoTempo::SPEED;
    } else if (comando == "SWEEP") {
        modoTempo = ModoTempo::SWEEP;
        segundosBase = 0;
        momentoBaseMs = millis();
        multiplicadorTempo = 720.0;
    } else if (comando == "STATUS") {
        mostrarStatus();
        return;
    } else if (comando == "HELP" || comando == "?") {
        mostrarAjuda();
        return;
    } else {
        Serial.println("Comando desconhecido.");
        mostrarAjuda();
        return;
    }

    ultimoMinutoRenderizado = -1;
    renderizarAgora(true);
    mostrarStatus();
}

}  // namespace

void setup() {
    Serial.begin(115200);
    const uint32_t inicioSerialMs = millis();
    while (!Serial && millis() - inicioSerialMs < 2000) {
        delay(10);
    }

    Serial.println();
    Serial.println("=== Relogio Minecraft ST7789 independente ===");

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, FREQUENCIA_I2C_HZ);
    rtcDisponivel = rtc.begin(&Wire);
    if (!rtcDisponivel) {
        Serial.println("DS3231 indisponivel; REAL usa a posicao de 18h como fallback visual.");
    } else if (rtc.lostPower()) {
        Serial.println("AVISO: DS3231 sinaliza perda de energia; o exemplo nao altera o RTC.");
    }
    detectarSht4x();
    atualizarClima();

    SPI.begin(PIN_TFT_SCK, -1, PIN_TFT_MOSI, PIN_TFT_CS);
    tft.init(240, 320);
    tft.setSPISpeed(FREQUENCIA_SPI_TFT_HZ);
    tft.setRotation(1);
    tft.setTextWrap(false);
    tftDisponivel =
        tft.width() == MinecraftClock::LARGURA &&
        tft.height() == MinecraftClock::ALTURA;

    Serial.printf(
        "ST7789: %dx%d, %s.\n",
        tft.width(),
        tft.height(),
        tftDisponivel ? "pronto" : "dimensoes inesperadas"
    );
    momentoBaseMs = millis();
    momentoUltimoClimaMs = millis();
    renderizarAgora(true);
    mostrarAjuda();
    mostrarStatus();
}

void loop() {
    while (Serial.available() > 0) {
        const char caractere = static_cast<char>(Serial.read());
        if (caractere == '\r' || caractere == '\n') {
            if (linhaSerial.length() > 0) {
                processarComando(linhaSerial);
                linhaSerial = "";
            }
        } else if (linhaSerial.length() < 63) {
            linhaSerial += caractere;
        }
    }

    if (millis() - momentoUltimoClimaMs >= INTERVALO_CLIMA_MS) {
        momentoUltimoClimaMs = millis();
        atualizarClima();
    }

    renderizarAgora();
}
