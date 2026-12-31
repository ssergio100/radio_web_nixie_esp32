#pragma once
#include <stdint.h>

struct MedicaoAudio {
    uint8_t nivel;
    bool saturado;
    int16_t picoDecimosDb = -960;
};

void ativarMedidor(bool ativo);
void solicitarMedidorNaTela(bool necessario);
bool medidorPcmAtivo();
MedicaoAudio lerMedidor();

// Estado exclusivo da tarefa de áudio. A sequência de saturação atravessa blocos.
class MedidorPcm {
public:
    bool iniciarBloco();
    void publicarBloco(int quadros);

    inline void acumularQuadro(const int32_t* pcm) {
        acumularCanal(pcm[0], 0);
        acumularCanal(pcm[1], 1);
        if (++janela == JANELA_QUADROS) {
            janela = 0;
            patamares[0] = patamares[1] = 0;
        }
    }

private:
    // Critério conservador por canal. Só contabiliza patamares de 3+ amostras.
    static constexpr int CORTE_CONTINUO = 10;
    static constexpr int JANELA_QUADROS = 4096;
    static constexpr int MINIMO_RECURRENTE = (JANELA_QUADROS + 99) / 100;
    static constexpr int32_t MAXIMO_PCM16 = 32767 * 65536;

    uint32_t fluxo = 0;
    int sequencia[2]{};
    int patamares[2]{};
    int janela = 0;
    uint32_t maior = 0;
    uint64_t soma = 0;
    bool corte = false;

    inline void acumularCanal(int32_t x, unsigned canal) {
        const int32_t pcm16 = x >> 16;
        soma += uint32_t(pcm16 * pcm16);
        const uint32_t amplitude = x < 0 ? 0u - uint32_t(x) : uint32_t(x);
        if (amplitude > maior) maior = amplitude;
        int& n = sequencia[canal];
        if (x == MAXIMO_PCM16 || x == 8388607 * 256 || x == INT32_MAX) n = n > 0 ? n + 1 : 1;
        else if (x == INT32_MIN) n = n < 0 ? n - 1 : -1;
        else n = 0;
        const int comprimento = n < 0 ? -n : n;
        if (comprimento >= 3) {
            int& contagem = patamares[canal];
            contagem += comprimento == 3 ? 3 : 1;
            if (contagem >= MINIMO_RECURRENTE || comprimento >= CORTE_CONTINUO)
                corte = true;
            if (comprimento >= CORTE_CONTINUO)
                n = n > 0 ? CORTE_CONTINUO : -CORTE_CONTINUO;
        }
    }
};
