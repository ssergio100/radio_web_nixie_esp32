#ifndef ALARMES_H
#define ALARMES_H

#include <Arduino.h>

#include <cstring>

#include "src/nucleo/configuracao.h"

enum class FonteAlarmeConfiguravel : uint8_t {
    RADIO_WEB,
    DFPLAYER,
    SOM_PADRAO
};

struct ConfiguracaoAlarme {
    uint32_t id = 0;
    char nome[TAMANHO_MAXIMO_NOME_ALARME + 1] = {};
    bool ativo = true;
    bool execucaoUnica = false;
    uint8_t hora = 7;
    uint8_t minuto = 0;
    uint8_t diasSemana = 0b00111110;
    uint16_t ano = 0;
    uint8_t mes = 0;
    uint8_t dia = 0;
    FonteAlarmeConfiguravel fonte = FonteAlarmeConfiguravel::DFPLAYER;
    uint32_t radioId = 0;
    bool usarUltimaEstacaoWeb = false;
    uint8_t somDfPlayer = 1;
    uint8_t volume = 1;
    uint8_t duracaoMinutos = DURACAO_MAXIMA_ALARME_MINUTOS;
};

// Editor local de nome. O limite visual é menor que o do domínio
// (TAMANHO_MAXIMO_NOME_ALARME) porque o nome precisa caber no cartão do TFT.
constexpr size_t TAMANHO_NOME_ALARME_UI = 12;
constexpr const char* CARACTERES_NOME_ALARME =
    " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
constexpr size_t QUANTIDADE_CARACTERES_NOME_ALARME = 38;

struct EditorNomeAlarme {
    char texto[TAMANHO_NOME_ALARME_UI + 1] = {};
    uint8_t cursor = 0;
};

void prepararEdicaoNomeAlarme(
    EditorNomeAlarme& editor,
    const char* nomeAtual
);
void alterarCaractereNomeAlarme(EditorNomeAlarme& editor, long passo);
void montarNomeAlarmeComCursor(
    const EditorNomeAlarme& editor,
    char* destino,
    size_t tamanho
);
// Grava o nome final em destino e informa se ele difere do original.
bool finalizarEdicaoNomeAlarme(
    const EditorNomeAlarme& editor,
    char* destino,
    size_t tamanho
);

struct DisparoAlarme {
    uint32_t id = 0;
    uint32_t radioId = 0;
    bool usarUltimaEstacaoWeb = false;
    uint8_t somDfPlayer = 0;
    uint8_t volume = 0;
    uint8_t duracaoMinutos = DURACAO_MAXIMA_ALARME_MINUTOS;
    String nome;
};

struct StatusAlarmes {
    size_t quantidade = 0;
    size_t quantidadeAtivos = 0;
    bool somPadraoDisponivel = false;
};

struct ProximoAlarme {
    bool disponivel = false;
    uint8_t hora = 0;
    uint8_t minuto = 0;
    char recorrencia[16] = {};
    char fonte[16] = {};
    uint8_t diaSemana = 0;
    bool hoje = false;
};

// Garante o som padrão na FFat e carrega as regras persistidas para a RAM.
void iniciarAlarmes();

// Recarrega a fotografia em RAM depois de uma alteração feita pela API.
void carregarAlarmes();
uint32_t revisaoAlarmes();

// Verifica somente uma vez cada minuto local. Se vários alarmes coincidirem,
// devolve o de maior ID e considera os demais substituídos por ele.
bool verificarDisparoAlarme(DisparoAlarme& disparo);

StatusAlarmes obterStatusAlarmes();

// Calcula a próxima ocorrência usando somente a fotografia já carregada em
// RAM. Não lê a FFat e não modifica o agendador.
bool obterProximoAlarme(ProximoAlarme& proximo);

// A interface local trabalha sobre uma fotografia em RAM. Somente salvar e
// excluir escrevem na FFat; girar os encoders nunca acessa o armazenamento.
size_t listarConfiguracoesAlarmes(
    ConfiguracaoAlarme* destino,
    size_t capacidade
);
bool criarConfiguracaoAlarme(ConfiguracaoAlarme& configuracao);
bool salvarConfiguracaoAlarme(const ConfiguracaoAlarme& configuracao);
bool excluirConfiguracaoAlarme(uint32_t id);

#endif
