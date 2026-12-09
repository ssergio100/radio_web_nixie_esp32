#ifndef NIXIE_H
#define NIXIE_H

#include <Arduino.h>

constexpr uint16_t NIXIE_INTERVALO_PROTECAO_CATODOS_PADRAO_MIN = 15;
constexpr uint16_t NIXIE_DURACAO_PROTECAO_CATODOS_PADRAO_MS = 2000;

// Inicializa as quatro linhas BCD e os quatro chaveamentos ativos em HIGH.
// As válvulas permanecem apagadas até existir uma hora local válida.
bool iniciarNixies();

// Atualiza o quadro HH:MM a partir do relógio do sistema. A multiplexação
// continua inteiramente no temporizador e não depende da velocidade do loop.
void processarNixies();

// Configura o efeito caça-níqueis que percorre todos os cátodos. Intervalo
// zero desliga a execução automática. A rotina é cooperativa e não bloqueia
// o loop nem altera a temporização da ISR de multiplexação.
void configurarProtecaoCatodosNixie(
    uint16_t intervaloMinutos,
    uint16_t duracaoMs
);
uint16_t obterIntervaloProtecaoCatodosNixieMin();
uint16_t obterDuracaoProtecaoCatodosNixieMs();
bool protecaoCatodosNixieEmExecucao();

// Interface mínima reutilizável para futuras telas, testes e efeitos.
// A ordem acompanha a multiplexação física: GPIO14, 13, 12 e 11.
// O valor -1 apaga individualmente a posição correspondente.
void mostrarDigitosNixie(
    int8_t unidadeMinuto,
    int8_t dezenaMinuto,
    int8_t unidadeHora,
    int8_t dezenaHora
);

// Ajusta o brilho em quinze posições lógicas. O nível zero apaga as válvulas;
// os níveis 1 a 4 subdividem a faixa inferior e os níveis 5 a 15 equivalem
// aos onze níveis físicos estáveis de 227 a 2497 us.
void ajustarBrilhoNixie(long deslocamento);

// Leitura e aplicação de um nível absoluto (0..15). Usado pelo editor de
// brilho do menu contextual do relógio; o nível continua volátil.
uint8_t obterBrilhoNixie();
void definirBrilhoNixie(uint8_t nivel);

// Ajustes experimentais aplicados em tempo real e restaurados aos valores
// padrão de configuracao.h após cada reinicialização.
void ajustarTempoAcesoNixie(long deslocamento);
uint32_t obterTempoAcesoNixieUs();
void ajustarTempoApagadoNixie(long deslocamento);
uint32_t obterTempoApagadoNixieUs();
void ajustarIntervaloBcdNixie(long deslocamento);
uint32_t obterIntervaloBcdNixieUs();
void restaurarTemposNixiePadrao();

void apagarNixies();

#endif
