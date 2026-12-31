#ifndef DIAGNOSTICO_H
#define DIAGNOSTICO_H

#include <Arduino.h>

// ===== Telemetria serial =====
/*
 * Publica periodicamente na porta serial um resumo do estado do sistema.
 * A função é não bloqueante e deve ser chamada continuamente no loop().
 */
void registrarTelemetriaPeriodica();

// Percentuais inteiros da mesma janela. -1 indica que ainda não há medição.
struct UsoCpu {
    int16_t core0, core1;
};
UsoCpu obterUsoCpu();
bool iniciarTesteAac();
void acompanharTesteAac(bool cancelar);
bool testeSemTft();
bool testeRadioMinimo();

// ===== Status remoto =====
// Cria uma fotografia do estado atual do rádio para diagnóstico remoto.
// O resultado está pronto para ser enviado como application/json.
String criarStatusSistemaJson();

#endif
