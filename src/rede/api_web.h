#ifndef API_WEB_H
#define API_WEB_H

class WebServer;

void responderAparenciaRelogio(WebServer& servidor);
void atualizarAparenciaRelogioPelaApi(WebServer& servidor);
void responderGaleriaGoogleV4(WebServer& servidor);
void responderLayoutRelogio(WebServer& servidor);
void atualizarLayoutRelogioPelaApi(WebServer& servidor);
void responderPreviaLayoutRelogio(WebServer& servidor);
void responderCoordenadasPrevisaoClima(WebServer& servidor);
void atualizarCoordenadasPrevisaoClimaPelaApi(WebServer& servidor);
void responderConfiguracaoProvedorClima(WebServer& servidor);
void atualizarConfiguracaoProvedorClimaPelaApi(WebServer& servidor);
void responderPrevisaoRelogio(WebServer& servidor);

// ===== Alarmes =====
void responderListaAlarmes(WebServer& servidor);
void adicionarAlarmePelaApi(WebServer& servidor);
void atualizarAlarmePelaApi(WebServer& servidor);
void excluirAlarmePelaApi(WebServer& servidor);
void responderRadiosParaAlarmes(WebServer& servidor);

// ===== Chime =====
void responderConfiguracaoChime(WebServer& servidor);
void atualizarConfiguracaoChime(WebServer& servidor);
void reproduzirPreviaChime(WebServer& servidor);

// ===== Catálogo DFPlayer =====
// Publica o catálogo numérico de /01 sem montar o cartão no ESP32.
void responderCatalogoSonsDfPlayer(WebServer& servidor);

// ===== Rádios =====
// Responde com a lista persistida de estações.
void responderListaRadios(WebServer& servidor);

// Valida a requisição e adiciona uma estação à lista persistida.
void adicionarRadioPelaApi(WebServer& servidor);

// Valida a requisição e exclui uma estação da lista persistida.
void excluirRadioPelaApi(WebServer& servidor);

#endif
