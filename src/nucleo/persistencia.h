#ifndef PERSISTENCIA_H
#define PERSISTENCIA_H

#include <ArduinoJson.h>

extern const char* const CAMINHO_ALARMES_ATIVO;
extern const char* const CAMINHO_ALARMES_BACKUP;

enum class OrigemArquivoAlarmes {
    ATIVO,
    BACKUP,
    NENHUM_VALIDO
};

bool documentoAlarmesValido(JsonDocument& documento);

bool carregarDocumentoAlarmesDoArquivo(
    JsonDocument& documento,
    const char* caminho
);

OrigemArquivoAlarmes carregarDocumentoAlarmesPersistido(
    JsonDocument& documento
);

// Se os dois arquivos ainda não existirem, cria um documento vazio válido.
bool carregarDocumentoAlarmesParaEdicao(
    JsonDocument& documento
);

bool salvarDocumentoAlarmes(JsonDocument& documento);

#include <ArduinoJson.h>

// Nomes únicos dos arquivos persistentes usados por todos os módulos.
extern const char* const CAMINHO_RADIOS_ATIVO;
extern const char* const CAMINHO_RADIOS_BACKUP;

enum class OrigemArquivoRadios {
    ATIVO,
    BACKUP,
    NENHUM_VALIDO
};

// Carrega e valida um documento de rádios a partir do caminho informado.
bool carregarDocumentoRadiosDoArquivo(
    JsonDocument& documento,
    const char* caminho
);

// Aplica a ordem única de recuperação: arquivo ativo e depois backup.
OrigemArquivoRadios carregarDocumentoRadiosPersistido(
    JsonDocument& documento
);

// Carrega a lista ativa, depois o backup. Se ambos não existirem, cria um
// array vazio para permitir o primeiro cadastro pela API.
bool carregarDocumentoRadiosParaEdicao(
    JsonDocument& documento
);

// Valida e promove o documento usando temporário e backup.
bool salvarDocumentoRadios(
    JsonDocument& documento
);

#endif
