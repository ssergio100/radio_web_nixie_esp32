#ifndef REDE_H
#define REDE_H

#include <stdint.h>

// ===== Wi-Fi =====
void conectarWifi();
bool processarPortalConfiguracaoWifi();
// Carrega as credenciais persistidas, deixa o rádio Wi-Fi desligado e
// informa se existe uma rede previamente cadastrada.
bool prepararWifiEmStandby();
bool iniciarReconexaoWifiSalvo();
void desligarWifi();
void supervisionarWifi();
bool wifiLigado();
bool wifiConectado();

// Dados reais da interface de rede para as telas locais. Nunca preenche IP ou
// BSSID quando a conexão não existe: nesse caso apenas `ligado`/`conectado`
// refletem o estado e os campos de texto ficam vazios.
struct InformacoesRedeWifi {
    bool ligado = false;
    bool conectado = false;
    char ssid[33] = {};
    char bssid[18] = {};
    char ip[16] = {};
    int32_t canal = 0;
    int32_t rssi = 0;
};

bool obterInformacoesRedeWifi(InformacoesRedeWifi& informacoes);

// ===== Armazenamento e servidor HTTP =====
// Monta a FFat e, somente depois, registra e inicia as rotas HTTP.
bool iniciarArmazenamentoEServidorWeb(bool ativarServidor = true);

void desativarServidorWeb();
void reativarServidorWeb();

void processarServidorWeb(bool reproduzindoRadio = false);

#endif
