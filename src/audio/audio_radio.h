#ifndef AUDIO_RADIO_H
#define AUDIO_RADIO_H

#include <Arduino.h>

enum class EstadoAudio : uint8_t {
    DESLIGADO,
    PARADO,
    CONECTANDO,
    BUFFERIZANDO,
    TOCANDO,
    RECONECTANDO,
    ERRO
};

struct StatusAudio {
    EstadoAudio estado = EstadoAudio::DESLIGADO;

    uint32_t bitrate = 0;
    uint32_t bufferBytes = 0;
    uint32_t bufferTotalBytes = 0;
    uint32_t bufferMilissegundos = 0;

    uint32_t eventosFluxoLento = 0;
    uint32_t tentativasReconexao = 0;
    uint32_t stackMinimoBytes = 0;

    bool alarmeAtivo = false;
    bool arquivoAlarmeSolicitado = false;
    bool arquivoAlarmeDisponivel = false;
    bool somPadraoAlarme = false;
    bool radioAlarme = false;

    char radio[64] = "";
    char titulo[128] = "";
    char codec[16] = "";
    char ultimoErro[192] = "";
};

// Prepara o estado do audio. Quando iniciarDesligado e true, decoder e I2S
// permanecem ausentes ate a primeira chamada de retomarAudio().
bool iniciarAudio(int volume, bool iniciarDesligado = false);

// Alimenta cooperativamente a recepcao HTTP e processa supervisao e eventos.
// Deve ser chamada em todas as iteracoes do loop principal.
void processarAudio();

bool tocarRadio(
    const String& nome,
    const String& url
);

bool tocarRadioAlarme(
    const String& nome,
    const String& url,
    int volume
);

// Interrompe a fonte atual e reproduz o WAV padrão armazenado na FFat.
bool tocarArquivoAlarme(
    const String& caminho,
    int volume
);

// Garante na FFat o WAV padrão de 1 s usado como fallback dos alarmes.
// Gera o arquivo se ele estiver ausente ou inválido.
bool garantirSomPadraoAlarme();

bool pararAudio();

// Destroi o decoder, remove o canal I2S e deixa as linhas em nivel baixo.
bool suspenderAudio();

// Recria decoder e I2S e restaura o volume.
bool retomarAudio(int volume);

void alterarVolumeAudio(int volume);
bool definirMuteAudio(bool mutado);
void configurarAtenuacaoRadioWeb(uint8_t atenuacaoDb);
void configurarAtenuacaoPcm5102a(int8_t atenuacaoDb);

bool pcm5102aEstaAtivo();

EstadoAudio obterEstadoAudio();
StatusAudio obterStatusAudio();

const char* obterTextoEstadoAudio(
    EstadoAudio estado
);

#endif
