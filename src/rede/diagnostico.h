#ifndef DIAGNOSTICO_H
#define DIAGNOSTICO_H

#include <Arduino.h>

// ===== Telemetria serial =====
/*
 * Publica periodicamente na porta serial um resumo do estado do sistema.
 * A função é não bloqueante e deve ser chamada continuamente no loop().
 */
void registrarTelemetriaPeriodica();

// ===== Status remoto =====
// Cria uma fotografia do estado atual do rádio para diagnóstico remoto.
// O resultado está pronto para ser enviado como application/json.
String criarStatusSistemaJson();

#endif
