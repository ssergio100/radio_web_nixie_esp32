#ifndef CHIME_H
#define CHIME_H

#include <Arduino.h>

struct ConfiguracaoChime {
    bool ativo = false;
    uint8_t som = 1;
    uint8_t volume = 1;
    uint8_t intervaloMinutos = 60;
    bool silencioNoturno = false;
    uint8_t inicioSilencioHora = 22;
    uint8_t fimSilencioHora = 7;
};

// Intervalos oferecidos pela interface local.
constexpr uint8_t INTERVALOS_CHIME[] = {1, 5, 15, 30, 60};
constexpr size_t QUANTIDADE_INTERVALOS_CHIME =
    sizeof(INTERVALOS_CHIME) / sizeof(INTERVALOS_CHIME[0]);

uint8_t indiceIntervaloChime(uint8_t intervalo);
void formatarArquivoChime(
    uint8_t som,
    char* destino,
    size_t tamanho
);
// Um chime ativo só pode ser salvo se houver catálogo e o som existir.
bool chimePodeSerAtivado(const ConfiguracaoChime& configuracao);

// Carrega a configuração global mantida no mesmo documento dos alarmes.
void carregarConfiguracaoChime();
ConfiguracaoChime obterConfiguracaoChime();
bool salvarConfiguracaoChime(const ConfiguracaoChime& configuracao);

// Entrega no máximo um disparo em cada janela configurada do relógio local.
bool verificarDisparoChime(ConfiguracaoChime& configuracao);

#endif
