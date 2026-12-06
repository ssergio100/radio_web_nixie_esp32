#include <Arduino.h>
#include <soc/gpio_reg.h>
#include <soc/soc.h>

// ---------------------------------------------------------------------------
// ENVELHECIMENTO DE NIXIES SEM MULTIPLEXACAO
// ---------------------------------------------------------------------------
//
// Uma unica valvula (optoacoplador) fica ligada por vez. O programa percorre
// as quatro valvulas e, em cada uma, mostra os digitos 0 a 9 em sequencia.
// Cada digito permanece aceso por 100 ms.
//
// A troca de digito sempre desliga a valvula antes de alterar o BCD e aguarda
// a estabilizacao do decodificador K155ID1 antes de religar a valvula. Isso
// evita que um catodo errado acenda durante a transicao.

// Decoder BCD K155ID1. Pesos 1, 2, 4 e 8.
constexpr int PIN_BCD_A = 4;  // peso 1
constexpr int PIN_BCD_B = 6;  // peso 2
constexpr int PIN_BCD_C = 7;  // peso 4
constexpr int PIN_BCD_D = 5;  // peso 8

// Optoacopladores das valvulas, da esquerda para a direita. Ativos em HIGH.
// Ordem fisica: unidade de minuto, dezena de minuto, unidade de hora e
// dezena de hora (GPIO14, 13, 12 e 11).
constexpr int PIN_NIXIE_1 = 14;
constexpr int PIN_NIXIE_2 = 13;
constexpr int PIN_NIXIE_3 = 12;
constexpr int PIN_NIXIE_4 = 11;

constexpr uint8_t QUANTIDADE_NIXIES = 4;
constexpr int PINOS_NIXIE[QUANTIDADE_NIXIES] = {
    PIN_NIXIE_1,
    PIN_NIXIE_2,
    PIN_NIXIE_3,
    PIN_NIXIE_4
};

// Tempo que cada digito fica aceso.
constexpr uint32_t INTERVALO_DIGITO_MS = 100;

// Pausa com a valvula desligada entre dois digitos.
constexpr uint32_t TEMPO_APAGADO_US = 100;

// Tempo para o BCD estabilizar antes de habilitar a valvula.
constexpr uint32_t TEMPO_ESTABILIZACAO_BCD_US = 15;

// Para envelhecer apenas uma valvula, mude para true e escolha o indice 0..3.
constexpr bool USAR_SOMENTE_NIXIE_FIXA = false;
constexpr uint8_t NIXIE_FIXA = 0;

// Os codigos 10 a 15 apagam todas as saidas do K155ID1.
constexpr uint8_t DIGITO_APAGADO_BCD = 15;

constexpr uint32_t mascaraPino(int pino) {
    return uint32_t{1} << pino;
}

constexpr uint32_t MASCARA_BCD_A = mascaraPino(PIN_BCD_A);
constexpr uint32_t MASCARA_BCD_B = mascaraPino(PIN_BCD_B);
constexpr uint32_t MASCARA_BCD_C = mascaraPino(PIN_BCD_C);
constexpr uint32_t MASCARA_BCD_D = mascaraPino(PIN_BCD_D);
constexpr uint32_t MASCARA_BCD =
    MASCARA_BCD_A |
    MASCARA_BCD_B |
    MASCARA_BCD_C |
    MASCARA_BCD_D;

constexpr uint32_t MASCARA_NIXIE_1 = mascaraPino(PIN_NIXIE_1);
constexpr uint32_t MASCARA_NIXIE_2 = mascaraPino(PIN_NIXIE_2);
constexpr uint32_t MASCARA_NIXIE_3 = mascaraPino(PIN_NIXIE_3);
constexpr uint32_t MASCARA_NIXIE_4 = mascaraPino(PIN_NIXIE_4);
constexpr uint32_t MASCARA_NIXIES =
    MASCARA_NIXIE_1 |
    MASCARA_NIXIE_2 |
    MASCARA_NIXIE_3 |
    MASCARA_NIXIE_4;

static_assert(
    (MASCARA_BCD & MASCARA_NIXIES) == 0,
    "Os GPIOs BCD e de chaveamento devem ser distintos."
);

static_assert(
    INTERVALO_DIGITO_MS > 0,
    "O intervalo entre digitos deve ser maior que zero."
);

enum class Estado : uint8_t {
    Apagado,
    BcdEstabilizando,
    Aceso
};

Estado estado = Estado::Apagado;
uint32_t marcoUs = 0;
uint8_t nixieAtual = 0;
uint8_t digitoAtual = 0;

// Prepara o latch em LOW antes de transformar o GPIO em saida, evitando um
// pulso de ativacao no optoacoplador durante a inicializacao.
void configurarSaidaDesligada(int pino) {
    REG_WRITE(GPIO_OUT_W1TC_REG, mascaraPino(pino));
    pinMode(pino, OUTPUT);
}

void desligarValvulas() {
    REG_WRITE(GPIO_OUT_W1TC_REG, MASCARA_NIXIES);
}

uint32_t mascaraNixie(uint8_t indice) {
    switch (indice) {
        case 0:
            return MASCARA_NIXIE_1;
        case 1:
            return MASCARA_NIXIE_2;
        case 2:
            return MASCARA_NIXIE_3;
        default:
            return MASCARA_NIXIE_4;
    }
}

void ligarNixie(uint8_t indice) {
    REG_WRITE(GPIO_OUT_W1TC_REG, MASCARA_NIXIES);
    REG_WRITE(GPIO_OUT_W1TS_REG, mascaraNixie(indice));
}

void aplicarBcd(uint8_t valor) {
    REG_WRITE(GPIO_OUT_W1TC_REG, MASCARA_BCD);

    uint32_t niveisAltos = 0;
    if ((valor & 0x01) != 0) {
        niveisAltos |= MASCARA_BCD_A;
    }
    if ((valor & 0x02) != 0) {
        niveisAltos |= MASCARA_BCD_B;
    }
    if ((valor & 0x04) != 0) {
        niveisAltos |= MASCARA_BCD_C;
    }
    if ((valor & 0x08) != 0) {
        niveisAltos |= MASCARA_BCD_D;
    }
    if (niveisAltos != 0) {
        REG_WRITE(GPIO_OUT_W1TS_REG, niveisAltos);
    }
}

void avancarDigito() {
    if (USAR_SOMENTE_NIXIE_FIXA) {
        digitoAtual = static_cast<uint8_t>((digitoAtual + 1) % 10);
        return;
    }

    digitoAtual++;
    if (digitoAtual >= 10) {
        digitoAtual = 0;
        nixieAtual = static_cast<uint8_t>(
            (nixieAtual + 1) % QUANTIDADE_NIXIES
        );
    }
}

void setup() {
    Serial.begin(115200);

    configurarSaidaDesligada(PIN_NIXIE_1);
    configurarSaidaDesligada(PIN_NIXIE_2);
    configurarSaidaDesligada(PIN_NIXIE_3);
    configurarSaidaDesligada(PIN_NIXIE_4);

    configurarSaidaDesligada(PIN_BCD_A);
    configurarSaidaDesligada(PIN_BCD_B);
    configurarSaidaDesligada(PIN_BCD_C);
    configurarSaidaDesligada(PIN_BCD_D);

    desligarValvulas();
    aplicarBcd(DIGITO_APAGADO_BCD);

    if (USAR_SOMENTE_NIXIE_FIXA) {
        nixieAtual = NIXIE_FIXA;
    }

    marcoUs = micros();
    estado = Estado::Apagado;

    Serial.println();
    Serial.println("Envelhecimento de Nixies sem multiplexacao.");
    Serial.println("BCD: GPIO 4/6/7/5. Valvulas: GPIO 14/13/12/11 (HIGH).");
    Serial.printf(
        "Cadencia: %lu ms por digito.\n",
        static_cast<unsigned long>(INTERVALO_DIGITO_MS)
    );
    if (USAR_SOMENTE_NIXIE_FIXA) {
        Serial.printf(
            "Modo: somente a Nixie %u (GPIO %d).\n",
            static_cast<unsigned>(NIXIE_FIXA + 1),
            PINOS_NIXIE[NIXIE_FIXA]
        );
    } else {
        Serial.println("Modo: percorre as quatro Nixies, 0 a 9 em cada.");
    }
}

void loop() {
    const uint32_t agoraUs = micros();

    switch (estado) {
        case Estado::Apagado: {
            if (agoraUs - marcoUs < TEMPO_APAGADO_US) {
                break;
            }

            aplicarBcd(digitoAtual);
            marcoUs = micros();
            estado = Estado::BcdEstabilizando;
            break;
        }

        case Estado::BcdEstabilizando: {
            if (agoraUs - marcoUs < TEMPO_ESTABILIZACAO_BCD_US) {
                break;
            }

            ligarNixie(nixieAtual);
            marcoUs = micros();
            estado = Estado::Aceso;

            Serial.printf(
                "Nixie %u (GPIO %d): digito %u\n",
                static_cast<unsigned>(nixieAtual + 1),
                PINOS_NIXIE[nixieAtual],
                static_cast<unsigned>(digitoAtual)
            );
            break;
        }

        case Estado::Aceso: {
            constexpr uint32_t INTERVALO_DIGITO_US =
                INTERVALO_DIGITO_MS * 1000UL;
            if (agoraUs - marcoUs < INTERVALO_DIGITO_US) {
                break;
            }

            desligarValvulas();
            aplicarBcd(DIGITO_APAGADO_BCD);
            avancarDigito();
            marcoUs = micros();
            estado = Estado::Apagado;
            break;
        }
    }
}
