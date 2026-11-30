#ifndef AMPLIFICADOR_TPA2016D2_H
#define AMPLIFICADOR_TPA2016D2_H

#include <stdint.h>

enum class FonteAmplificadorTpa2016d2 : uint8_t {
    PCM5102A = 0x01,
    DFPLAYER = 0x02
};

struct ConfiguracaoAmplificadorTpa2016d2 {
    int8_t ganhoFixoDb = 12;
    int8_t limitadorMeioDbv = 18;
    uint8_t compressao = 4;
    uint8_t ganhoMaximoDb = 30;
    uint8_t noiseGate = 1;
    uint8_t ataque = 5;
    uint8_t liberacao = 11;
    uint8_t retencao = 0;
};

ConfiguracaoAmplificadorTpa2016d2 configuracaoPadraoAmplificadorTpa2016d2();
ConfiguracaoAmplificadorTpa2016d2 normalizarConfiguracaoAmplificadorTpa2016d2(
    const ConfiguracaoAmplificadorTpa2016d2& configuracao
);

// Aplica na RAM os parâmetros persistidos e confirma a releitura. O Wire deve
// ter sido iniciado antes da chamada. Ao concluir, deixa o amplificador em
// shutdown por software.
bool iniciarAmplificadorTpa2016d2(
    const ConfiguracaoAmplificadorTpa2016d2& configuracao
);
bool aplicarConfiguracaoAmplificadorTpa2016d2(
    const ConfiguracaoAmplificadorTpa2016d2& configuracao
);

// Mantém o amplificador ativo enquanto ao menos uma fonte estiver em uso. Sem
// fontes, desabilita os dois canais e ativa o shutdown por software.
bool definirFonteAmplificadorTpa2016d2(
    FonteAmplificadorTpa2016d2 fonte,
    bool ativa
);

#endif
