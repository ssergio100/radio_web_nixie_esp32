#ifndef REDE_H
#define REDE_H

// ===== Wi-Fi =====
void conectarWifi();
// Carrega as credenciais persistidas, deixa o rádio Wi-Fi desligado e
// informa se existe uma rede previamente cadastrada.
bool prepararWifiEmStandby();
bool iniciarReconexaoWifiSalvo();
void desligarWifi();
void supervisionarWifi();
bool wifiLigado();
bool wifiConectado();

// ===== Armazenamento e servidor HTTP =====
// Monta a FFat e, somente depois, registra e inicia as rotas HTTP.
bool iniciarArmazenamentoEServidorWeb(bool ativarServidor = true);

void desativarServidorWeb();
void reativarServidorWeb();

void processarServidorWeb();

#endif
