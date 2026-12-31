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

// Cada bit seleciona uma tarefa na ordem do catálogo. -1 indica janela incompleta.
constexpr unsigned QUANTIDADE_TAREFAS_CPU = 6;
constexpr unsigned QUANTIDADE_ETAPAS_CPU = 6;
constexpr unsigned QUANTIDADE_CAMPOS_CPU = QUANTIDADE_TAREFAS_CPU + QUANTIDADE_ETAPAS_CPU;
void solicitarCpuTarefas(uint16_t mascara);
int obterCpuTarefaDecimos(unsigned indice);

bool iniciarTesteAac();
void acompanharTesteAac(bool cancelar);
bool testeSemTft();
bool testeRadioMinimo();

// ===== Status remoto =====
// Cria uma fotografia do estado atual do rádio para diagnóstico remoto.
// O resultado está pronto para ser enviado como application/json.
String criarStatusSistemaJson();

#endif
