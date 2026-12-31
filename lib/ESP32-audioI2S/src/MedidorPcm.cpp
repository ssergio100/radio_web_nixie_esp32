#include "MedidorPcm.h"
#include <Arduino.h>
#include <cmath>
#include <atomic>

namespace {
constexpr uint32_t RETENCAO_MS = 100;
portMUX_TYPE trava = portMUX_INITIALIZER_UNLOCKED;
uint32_t geracao = 0;
bool reproduzindo = false;
bool solicitado = false;
std::atomic<bool> habilitado{false};
uint32_t pico = 0;
uint64_t energia = 0;
uint32_t amostras = 0;
uint32_t ultimoCorte = 0;
bool alerta = false;

// Áudio e display alteram condições independentes em tarefas diferentes.
void atualizarCondicao(bool& condicao, bool valor) {
    portENTER_CRITICAL(&trava);
    condicao = valor;
    const bool ativo = reproduzindo && solicitado;
    if (habilitado.load(std::memory_order_relaxed) != ativo) {
        habilitado.store(ativo, std::memory_order_relaxed);
        ++geracao;
        energia = 0;
        pico = 0;
        amostras = 0;
        alerta = false;
    }
    portEXIT_CRITICAL(&trava);
}

}

void ativarMedidor(bool ativo) { atualizarCondicao(reproduzindo, ativo); }
void solicitarMedidorNaTela(bool necessario) { atualizarCondicao(solicitado, necessario); }
bool medidorPcmAtivo() { return habilitado.load(std::memory_order_relaxed); }

bool MedidorPcm::iniciarBloco() {
    if (!medidorPcmAtivo()) return false;
    portENTER_CRITICAL(&trava);
    const uint32_t atual = geracao;
    const bool ativo = medidorPcmAtivo();
    portEXIT_CRITICAL(&trava);
    if (!ativo) return false;

    if (fluxo != atual) {
        sequencia[0] = sequencia[1] = 0;
        patamares[0] = patamares[1] = 0;
        janela = 0;
        fluxo = atual;
    }
    maior = 0;
    soma = 0;
    corte = false;
    return true;
}

void MedidorPcm::publicarBloco(int quadros) {
    const uint32_t agora = millis();
    portENTER_CRITICAL(&trava);
    if (geracao == fluxo) {
        // Limita a janela acumulada quando o display estiver suspenso.
        if (amostras >= 24000) {
            energia = 0;
            pico = 0;
            amostras = 0;
        }
        if (maior > pico) pico = maior;
        energia += soma;
        amostras += 2 * quadros;
        if (corte) {
            ultimoCorte = agora;
            alerta = true;
        }
    }
    portEXIT_CRITICAL(&trava);
}

MedicaoAudio lerMedidor() {
    portENTER_CRITICAL(&trava);
    const uint32_t maior = pico;
    pico = 0;
    const uint64_t soma = energia;
    const uint32_t total = amostras;
    energia = 0;
    amostras = 0;
    if (alerta && uint32_t(millis() - ultimoCorte) >= RETENCAO_MS) alerta = false;
    const bool ativo = alerta;
    portEXIT_CRITICAL(&trava);
    // RMS estéreo em dBFS, com escala visual de -30 a 0.
    const float db = soma ? 10.f * log10f(float(soma) / total / 1073741824.f) : -30.f;
    const float dbPico = maior ? 20.f * log10f(maior / 2147483648.f) : -96.f;
    return {uint8_t(db <= -30 ? 0 : lroundf((db + 30) * (100.f / 30))), ativo,
            int16_t(dbPico <= -96 ? -960 : lroundf(dbPico * 10))};
}
