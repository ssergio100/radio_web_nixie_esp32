#include "src/render/estudio.h"

#if RADIO_UI_TFT_POC
#include "src/nucleo/radios.h"
#include "src/rede/diagnostico.h"
#include <ArduinoJson.h>
#include <FFat.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>
#include <new>
#include <miniz.h>

namespace {
constexpr int L = TFT_LARGURA, A = TFT_ALTURA;
constexpr size_t MAX_PACOTE = 2 * 1024 * 1024;
constexpr int MAX_CAMADAS = 64, MAX_FONTES = 24;
constexpr int ICONES = static_cast<int>(IconeGoogleV4::QUANTIDADE);
constexpr const char* ARQUIVOS[] = {"", "/studio1.bin", "/studio2.bin", "/layout1.bin", "/layout2.bin"};

// Os índices fazem parte do formato TFT1. Novos campos entram no final.
enum Campo : uint8_t {
    HORA, MINUTO, SEGUNDO, DATA, ALARME, INTERNO, SENSOR, TEMP, CLIMA, CHUVA, UMIDADE, VENTO,
    MAXIMA, MINIMA, RADIO, ESTADO, VOLUME, CODEC, BITRATE, BUFFER, WIFI, IP, RAM, DESCRICAO, WIFI_LIGADO, WIFI_CONECTADO, QUALIDADE_WIFI, ESTADO_ALARME, ESTADO_CHIME, CLIMA_PROXIMO, CLIMA_SEGUINTE, MINIMA_SEGUINTE, MAXIMA_SEGUINTE, PROVEDOR_CLIMA, POSICAO_RADIO, TOTAL_RADIOS,
    PERIODO_PROXIMO, PERIODO_SEGUINTE, ESTRELAS_RADIO, AUDIO_NIVEL, AUDIO_SATURADO, AUDIO_PICO_DB,
    CPU_CORE0, CPU_CORE1,
    CPU_AUDIO, CPU_WIFI, CPU_TCPIP, CPU_DISPLAY, CPU_LOOP, CPU_CLIMA,
    CPU_DECODE, CPU_PCM, CPU_VU, CPU_VOLUME, CPU_I2S, CPU_GESTAO, TOTAL
};
struct CampoEstudio {
    const char* id;
    const char* grupo;
    const char* nome;
    const char* tipo;
    const char* unidade = "";
    uint8_t precisao = 0;
};
constexpr CampoEstudio campos[] = {
    {"hora","Relógio","Horas","integer"}, {"min","Relógio","Minutos","integer"},
    {"seg","Relógio","Segundos","integer"}, {"data","Relógio","Data","text"},
    {"alarme","Relógio","Próximo alarme","text"},
    {"interno","Ambiente","Temp. interna","decimal","°C",1},
    {"sensor","Ambiente","Umidade interna","percentage","%"},
    {"temp","Clima","Temperatura atual","integer","°C"}, {"clima","Clima","Clima · Agora","icon"},
    {"chuva","Clima","Chuva","percentage","%"}, {"umidade","Clima","Umidade","percentage","%"},
    {"vento","Clima","Vento","integer"," km/h"}, {"max","Clima","Máxima do próximo período","integer","°C"},
    {"minima","Clima","Mínima do próximo período","integer","°C"},
    {"radio","Rádio","Emissora","text"}, {"estado","Rádio","Estado","enum"},
    {"volume","Rádio","Volume","integer"}, {"codec","Áudio","Codec","text"},
    {"bitrate","Áudio","Bitrate","integer"," kbps"}, {"buffer","Áudio","Buffer","decimal"," s",1},
    {"wifi","Rede","Sinal Wi-Fi","integer"," dBm"}, {"ip","Rede","IP","text"},
    {"ram","Sistema","RAM livre","integer"," KB"}, {"descricao","Clima","Descrição","text"},
    {"wifiLigado","Rede","Wi-Fi habilitado","boolean"},
    {"wifiConectado","Rede","Wi-Fi conectado","boolean"},
    {"wifiQualidade","Rede","Wi-Fi","enum"},
    {"estadoAlarme","Relógio","Alarme","enum"},
    {"chime","Relógio","Chime","enum"},
    {"climaProximo","Clima","Clima · Próximo período","icon"},
    {"climaSeguinte","Clima","Clima · Período seguinte","icon"},
    {"minimaSeguinte","Clima","Mínima do período seguinte","integer","°C"},
    {"maxSeguinte","Clima","Máxima do período seguinte","integer","°C"},
    {"provedorClima","Clima","Provedor do clima","enum"},
    {"posicaoRadio","Rádio","Posição da emissora","integer"},
    {"totalRadios","Rádio","Total de emissoras","integer"},
    {"periodoProximo","Clima","Nome do próximo período","text"},
    {"periodoSeguinte","Clima","Nome do período seguinte","text"},
    {"estrelasRadio","Rádio","Estrelas da emissora","integer"},
    {"audioNivel","Áudio","Nível de áudio","percentage","%"},
    {"audioSaturado","Áudio","Saturação persistente","boolean"},
    {"audioPicoDb","Áudio","Pico digital","decimal"," dBFS",1},
    {"cpuCore0","Sistema","Uso do Core 0","percentage","%"},
    {"cpuCore1","Sistema","Uso do Core 1","percentage","%"},
    {"cpuAudio","CPU por tarefa · 10 s","Áudio e VU","percentage","%",1},
    {"cpuWifi","CPU por tarefa · 10 s","Wi-Fi","percentage","%",1},
    {"cpuTcpIp","CPU por tarefa · 10 s","TCP/IP","percentage","%",1},
    {"cpuDisplay","CPU por tarefa · 10 s","Display","percentage","%",1},
    {"cpuLoop","CPU por tarefa · 10 s","Loop principal","percentage","%",1},
    {"cpuClima","CPU por tarefa · 10 s","Previsão do tempo","percentage","%",1},
    {"cpuDecode","CPU do áudio · estimativa · 10 s","Decodificação","percentage","%",1},
    {"cpuPcm","CPU do áudio · estimativa · 10 s","Conversão PCM (AAC)","percentage","%",1},
    {"cpuVu","CPU do áudio · estimativa · 10 s","Medidor VU","percentage","%",1},
    {"cpuVolume","CPU do áudio · estimativa · 10 s","Ganho de volume","percentage","%",1},
    {"cpuI2s","CPU do áudio · estimativa · 10 s","Saída I2S","percentage","%",1},
    {"cpuGestao","CPU do áudio · estimativa · 10 s","Gerenciamento interno","percentage","%",1}
};
static_assert(sizeof(campos) / sizeof(*campos) == TOTAL);
// O catálogo e as barras de temas já gravados usam os mesmos limites.
struct EscalaBarra {
    int minimo, maximo;
};
EscalaBarra escalaBarra(int campo) {
    switch (campo) {
        case VOLUME: return {VOLUME_MINIMO,VOLUME_MAXIMO};
        case HORA: return {0,23};
        case MINUTO: case SEGUNDO: return {0,59};
        case ESTRELAS_RADIO: return {0,5};
        case BUFFER: return {0,100};
        default: return {0,strcmp(campos[campo].tipo,"percentage")==0 ? 100 : 0};
    }
}

struct EstadoWifi {
    const char* valor;
    const char* nome;
};
constexpr EstadoWifi ESTADOS_WIFI[]={
    {"Desabilitado","Desabilitado"}, {"Desconectado","Habilitado, sem conexão"},
    {"Fraco","Sinal fraco"}, {"Regular","Sinal regular"},
    {"Bom","Sinal bom"}, {"Excelente","Sinal excelente"}
};
const EstadoWifi& estadoWifi(const EstadoUiTftPoc& e) {
    if (!e.wifiLigado) return ESTADOS_WIFI[0];
    if (!e.wifiConectado) return ESTADOS_WIFI[1];
    if (e.wifiRssi>=-55) return ESTADOS_WIFI[5];
    if (e.wifiRssi>=-67) return ESTADOS_WIFI[4];
    if (e.wifiRssi>=-75) return ESTADOS_WIFI[3];
    return ESTADOS_WIFI[2];
}
constexpr const char* ESTADOS_RADIO[]={"Selecionada","Conectando...","Bufferizando...","Reproduzindo","Reconectando...","Mudo"};

constexpr const char* ESTADOS_ATIVACAO[]={"Desabilitado","Habilitado"};

void incluirEstados(JsonObject variavel,int campo) {
    if (strcmp(campos[campo].tipo,"enum") && strcmp(campos[campo].tipo,"boolean")) return;
    auto opcoes=variavel["options"].to<JsonArray>();
    auto adicionar=[&](const char* valor,const char* nome) {
        auto item=opcoes.add<JsonObject>();
        item["value"]=valor;
        item["label"]=nome;
    };
    if (campo==AUDIO_SATURADO) {
        adicionar("true","Sim");
        adicionar("false","Não");
    } else if (campo==WIFI_LIGADO || campo==WIFI_CONECTADO) {
        adicionar("true",campo==WIFI_LIGADO?"Habilitado":"Conectado");
        adicionar("false",campo==WIFI_LIGADO?"Desabilitado":"Desconectado");
    } else if (campo==ESTADO_ALARME || campo==ESTADO_CHIME) {
        for (auto nome : ESTADOS_ATIVACAO) adicionar(nome,nome);
    } else if (campo==PROVEDOR_CLIMA) {
        adicionar("google","Google");
        adicionar("openMeteo","Open-Meteo");
    } else if (campo==QUALIDADE_WIFI) {
        for (const auto& estado : ESTADOS_WIFI) adicionar(estado.valor,estado.nome);
    } else {
        for (auto nome : ESTADOS_RADIO) adicionar(nome,nome);
    }
}

constexpr Campo IMAGENS_CLIMA[]={CLIMA,CLIMA_PROXIMO,CLIMA_SEGUINTE};
static_assert(sizeof(IMAGENS_CLIMA)/sizeof(*IMAGENS_CLIMA)==QUANTIDADE_COLUNAS_PREVISAO_CLIMA);

static_assert(TOTAL <= 64);
constexpr uint64_t bitCampo(unsigned campo) { return uint64_t(1) << campo; }
static_assert(CPU_DECODE - CPU_AUDIO == QUANTIDADE_TAREFAS_CPU);
static_assert(TOTAL - CPU_AUDIO == QUANTIDADE_CAMPOS_CPU && QUANTIDADE_CAMPOS_CPU <= 16);
constexpr uint64_t camposTarefas = ((uint64_t(1) << QUANTIDADE_CAMPOS_CPU) - 1) << CPU_AUDIO;
constexpr uint64_t camposCpu = bitCampo(CPU_CORE0) | bitCampo(CPU_CORE1);
constexpr uint64_t camposAudio = bitCampo(AUDIO_NIVEL) | bitCampo(AUDIO_PICO_DB) | bitCampo(AUDIO_SATURADO);

struct Valores {
    char texto[TOTAL][72];
    void ler(const EstadoUiTftPoc& e, uint64_t usados = UINT64_MAX) {
        auto usa = [usados](Campo campo) { return (usados & bitCampo(campo)) != 0; };
        auto numero = [&](Campo id, int valor) { if (usa(id)) snprintf(texto[id], 72, "%d", valor); };
        numero(AUDIO_NIVEL, e.audioNivel);
        if (usa(AUDIO_PICO_DB)) snprintf(texto[AUDIO_PICO_DB], 72, "%.1f", e.audioPicoDecimosDb / 10.0);
        if (usa(AUDIO_SATURADO)) strcpy(texto[AUDIO_SATURADO],e.audioSaturado?"true":"false");
        if (!(usados & ~camposAudio)) return;
        for (unsigned i = 0; i < AUDIO_NIVEL; ++i) texto[i][0] = 0;
        if (e.horarioDisponivel) {
            if (usa(HORA)) snprintf(texto[HORA], 72, "%02u", e.hora);
            if (usa(MINUTO)) snprintf(texto[MINUTO], 72, "%02u", e.minuto);
            if (usa(SEGUNDO)) snprintf(texto[SEGUNDO], 72, "%02u", e.segundo);
            if (usa(DATA)) strlcpy(texto[DATA], e.dataRelogio, 72);
        }
        if (usa(ESTADO_ALARME)) strlcpy(texto[ESTADO_ALARME],ESTADOS_ATIVACAO[e.alarmeHabilitado?1:0],72);
        if (usa(ESTADO_CHIME)) strlcpy(texto[ESTADO_CHIME],ESTADOS_ATIVACAO[e.chimeAtivo?1:0],72);
        if (e.proximoAlarmeDisponivel && usa(ALARME))
            snprintf(texto[ALARME], 72, "%s às %s", e.proximoAlarmeDia, e.proximoAlarmeHorario);
        if (e.climaValido) {
            if (usa(INTERNO)) snprintf(texto[INTERNO], 72, "%.1f", e.temperaturaDecimosC / 10.0);
            numero(SENSOR, e.umidadePercentual);
        }
        const auto& c = e.colunasClima[0];
        // A visibilidade da marca no layout nativo não deve apagar a variável do Estúdio.
        if (usa(PROVEDOR_CLIMA)) {
            if (e.fontePrevisao==FontePrevisaoClima::GOOGLE) strcpy(texto[PROVEDOR_CLIMA],"google");
            else if (e.fontePrevisao==FontePrevisaoClima::OPEN_METEO) strcpy(texto[PROVEDOR_CLIMA],"openMeteo");
        }
        if (c.temperaturaMinimaDisponivel) numero(TEMP, c.temperaturaMinimaC);
        for (size_t i=0;i<QUANTIDADE_COLUNAS_PREVISAO_CLIMA;++i) {
            const auto& coluna=e.colunasClima[i];
            if (usa(IMAGENS_CLIMA[i]) && coluna.condicaoDisponivel && coluna.iconeV4!=IconeGoogleV4::DESCONHECIDO)
                strlcpy(texto[IMAGENS_CLIMA[i]],nomeIconeGoogleV4(coluna.iconeV4),72);
        }
        if (usa(DESCRICAO) && c.descricao) strlcpy(texto[DESCRICAO], c.descricao, 72);
        if (c.precipitacaoPercentual >= 0) numero(CHUVA, c.precipitacaoPercentual);
        if (c.umidadePercentual >= 0) numero(UMIDADE, c.umidadePercentual);
        if (c.ventoKmh >= 0) numero(VENTO, c.ventoKmh);
        auto extremos = [&](const ColunaPrevisaoClima& periodo, Campo minima, Campo maxima) {
            if (periodo.temperaturaMinimaDisponivel) numero(minima, periodo.temperaturaMinimaC);
            if (periodo.temperaturaMaximaDisponivel) numero(maxima, periodo.temperaturaMaximaC);
        };
        if (e.colunasClima[1].rotuloDisponivel)
            if (usa(PERIODO_PROXIMO)) strlcpy(texto[PERIODO_PROXIMO], e.colunasClima[1].rotulo, sizeof(texto[PERIODO_PROXIMO]));
        if (e.colunasClima[2].rotuloDisponivel)
            if (usa(PERIODO_SEGUINTE)) strlcpy(texto[PERIODO_SEGUINTE], e.colunasClima[2].rotulo, sizeof(texto[PERIODO_SEGUINTE]));
        extremos(e.colunasClima[1], MINIMA, MAXIMA);
        extremos(e.colunasClima[2], MINIMA_SEGUINTE, MAXIMA_SEGUINTE);
        if (usa(RADIO)) strlcpy(texto[RADIO], e.estacao, 72);
        if (usa(ESTADO)) strlcpy(texto[ESTADO], e.radioWebMutada ? "Mudo" : e.estadoWeb, 72);
        if (e.posicaoRadioWeb) numero(POSICAO_RADIO, e.posicaoRadioWeb);
        if (usa(TOTAL_RADIOS)) numero(TOTAL_RADIOS, obterQuantidadeRadios());
        numero(ESTRELAS_RADIO, e.estrelasWeb);
        numero(VOLUME, e.volume);
        if (e.dadosWebValidos) {
            if (usa(CODEC)) strlcpy(texto[CODEC], e.codec, 72);
            if (e.bitrate) numero(BITRATE, e.bitrate / 1000);
            if (usa(BUFFER)) snprintf(texto[BUFFER], 72, "%.1f", e.bufferMs / 1000.0);
        }
        if (usa(WIFI_LIGADO)) strcpy(texto[WIFI_LIGADO],e.wifiLigado?"true":"false");
        if (usa(WIFI_CONECTADO)) strcpy(texto[WIFI_CONECTADO],e.wifiConectado?"true":"false");
        if (usa(QUALIDADE_WIFI)) strlcpy(texto[QUALIDADE_WIFI],estadoWifi(e).valor,72);
        if (e.wifiConectado) {
            numero(WIFI, e.wifiRssi);
            if (usa(IP)) strlcpy(texto[IP], e.wifiIp, 72);
        }
        if (usa(RAM)) numero(RAM, ESP.getFreeHeap() / 1024);
        if (usados & camposTarefas) {
            for (unsigned i = 0; i < QUANTIDADE_CAMPOS_CPU; ++i) {
                const auto campo = static_cast<Campo>(CPU_AUDIO + i);
                if (!usa(campo)) continue;
                const int decimos = obterCpuTarefaDecimos(i);
                if (decimos < 0) texto[campo][0] = 0;
                else snprintf(texto[campo], 72, "%d.%d", decimos / 10, decimos % 10);
            }
        }
        if (usados & camposCpu) {
            const auto cpu = obterUsoCpu();
            texto[CPU_CORE0][0] = texto[CPU_CORE1][0] = 0;
            if (cpu.core0 >= 0) numero(CPU_CORE0, cpu.core0);
            if (cpu.core1 >= 0) numero(CPU_CORE1, cpu.core1);
        }
    }
};

void incluirRecursos(JsonDocument& doc);
void enviarCatalogo(WebServer& web) {
    struct Leitura {
        EstadoUiTftPoc estado;
        Valores valores;
    };
    void* memoria=heap_caps_malloc(sizeof(Leitura), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!memoria) {
        web.send(503, "text/plain", "PSRAM indisponível");
        return;
    }
    auto liberar=[](Leitura* p){ p->~Leitura(); free(p); };
    std::unique_ptr<Leitura, decltype(liberar)> leitura(new(memoria) Leitura{}, liberar);
    if (!capturarEstadoEstudio(leitura->estado)) {
        web.send(503, "text/plain", "Display ocupado");
        return;
    }
    auto& valores=leitura->valores;
    valores.ler(leitura->estado);
    JsonDocument doc;
    doc["version"] = 1;
    doc["booleanIcons"] = true;
    doc["iconRules"] = 1;
    doc["dynamicImages"] = 1;
    doc["pulseIcons"] = 1;
    doc["barCondition"] = 1;
    doc["needle"] = 1;
    doc["needleCondition"] = 1;
    doc["fitText"] = 1;
    doc["weatherSettings"] = 1;
    doc["containers"] = 1;
    doc["scrollText"] = 1;
    doc["transfer"] = "TFZ1";
    incluirRecursos(doc);
    JsonArray icones = doc["icons"].to<JsonArray>();
    for (int i = 0; i < ICONES; ++i) icones.add(nomeIconeGoogleV4(static_cast<IconeGoogleV4>(i)));
    JsonArray vars = doc["variables"].to<JsonArray>();
    for (int i = 0; i < TOTAL; ++i) {
        auto v = vars.add<JsonObject>();
        const auto& c = campos[i];
        v["id"] = c.id;
        v["slot"] = i;
        v["group"] = c.grupo;
        v["label"] = c.nome;
        v["type"] = c.tipo;
        v["unit"] = c.unidade;
        v["precision"] = c.precisao;
        const auto escala=escalaBarra(i);
        if (escala.maximo>escala.minimo) {
            v["barMin"]=escala.minimo;
            v["barMax"]=escala.maximo;
        }
        if (i==BUFFER) {
            v["barMode"]="buffer";
            if (leitura->estado.bufferTotalBytes)
                v["bufferTotalBytes"]=leitura->estado.bufferTotalBytes;
            if (leitura->estado.dadosWebValidos)
                v["bufferBytes"]=leitura->estado.bufferBytes;
        }
        if (i==ALARME || i==WIFI || i==WIFI_LIGADO || i==WIFI_CONECTADO) v["iconSelectable"]=false;
        incluirEstados(v,i);
        if (valores.texto[i][0]) v["value"] = valores.texto[i];
        else v["value"] = nullptr;
    }
    String resposta;
    if (doc.overflowed() || !resposta.reserve(measureJson(doc)+1)) {
        web.send(503, "text/plain", "Memória insuficiente");
        return;
    }
    serializeJson(doc, resposta);
    web.sendHeader("Cache-Control", "no-store");
    web.send(200, "application/json", resposta);
}

// O navegador prepara máscaras A8 e imagens RGB565+A8. O arquivo é lido
// uma única vez. Nenhum JSON, SVG ou arquivo de fonte é interpretado no TFT.
struct Leitor {
    const uint8_t* p;
    size_t restante;
    bool ok = true;
    const uint8_t* ler(size_t n) {
        if (n > restante) { ok = false; return nullptr; }
        const auto* inicio = p;
        p += n;
        restante -= n;
        return inicio;
    }
    uint8_t u8() { const auto* b = ler(1); return b ? *b : 0; }
    uint16_t u16() { uint16_t a = u8(); return a | (uint16_t(u8()) << 8); }
    uint32_t u32() { uint32_t a = u16(); return a | (uint32_t(u16()) << 16); }
};
struct Glifo {
    const uint8_t* alfa;
    uint16_t largura;
    uint8_t altura, topo;
};
struct Fonte { Glifo glifos[256]; };
enum Tipo : uint8_t { FORMA, IMAGEM, TEMPO, TEXTO, BARRA, MASCARA, TEMPO_A8, CONDICIONAL, REGRAS, IMAGEM_DINAMICA, PULSO, CONTEINER, BARRA_CONDICIONAL, PONTEIRO, TEXTO_AJUSTADO, PONTEIRO_CONDICIONAL };
// Índices compartilhados com ops no Estúdio. A última regra é sempre a alternativa.
enum class Teste : uint8_t {
    Outra, Igual, Diferente, Maior, MaiorIgual, Menor, MenorIgual, Entre, Contem, Presente, Ausente
};
struct Variante {
    Teste teste;
    const char* texto;
    double inicio, fim;
    const uint8_t* imagem;
    uint16_t cor;
    uint8_t canais;
};
bool campoNumerico(uint8_t campo) {
    const auto* tipo=campos[campo].tipo;
    return !strcmp(tipo,"integer") || !strcmp(tipo,"decimal") || !strcmp(tipo,"percentage");
}
bool lerLimite(Leitor& r,const char*& texto,double& numero,bool numerico) {
    const auto n=r.u8();
    if (!n || n>71) return false;
    texto=reinterpret_cast<const char*>(r.ler(n+1));
    if (!texto || texto[n] || memchr(texto,0,n)) return false;
    if (!numerico) return true;
    char* fim=nullptr;
    numero=strtod(texto,&fim);
    return fim==texto+n && std::isfinite(numero);
}
bool lerTeste(Leitor& r,Variante& v,uint8_t campo,bool ultima) {
    v.teste=static_cast<Teste>(r.u8());
    if (!r.ok || v.teste>Teste::Ausente || (v.teste==Teste::Outra)!=ultima) return false;
    if (ultima || v.teste>=Teste::Presente) return true;
    const bool numerico=campoNumerico(campo);
    if (v.teste>=Teste::Maior && v.teste<=Teste::Entre && !numerico) return false;
    if (v.teste==Teste::Contem && strcmp(campos[campo].tipo,"text")) return false;
    if (!lerLimite(r,v.texto,v.inicio,numerico)) return false;
    if (!strcmp(campos[campo].tipo,"boolean") && strcmp(v.texto,"true") && strcmp(v.texto,"false")) return false;
    if (v.teste!=Teste::Entre) return true;
    const char* segundo=nullptr;
    return lerLimite(r,segundo,v.fim,true) && v.inicio<=v.fim;
}
bool atende(const Variante& v,const char* valor,bool numerico,double numero) {
    if (v.teste==Teste::Outra) return true;
    if (!*valor) return v.teste==Teste::Ausente;
    switch (v.teste) {
        case Teste::Presente: return true;
        case Teste::Igual: return numerico?numero==v.inicio:!strcmp(valor,v.texto);
        case Teste::Diferente: return numerico?numero!=v.inicio:strcmp(valor,v.texto)!=0;
        case Teste::Maior: return numero>v.inicio;
        case Teste::MaiorIgual: return numero>=v.inicio;
        case Teste::Menor: return numero<v.inicio;
        case Teste::MenorIgual: return numero<=v.inicio;
        case Teste::Entre: return numero>=v.inicio && numero<=v.fim;
        case Teste::Contem: return strstr(valor,v.texto)!=nullptr;
        default: return false;
    }
}
struct Camada {
    const Variante* regras;
    int x, y, w, h;
    uint16_t cor, trilha, tamanho;
    uint8_t tipo, alinhamento, campo;
    uint16_t minimoTexto, escalaTexto;
    uint8_t condicaoBarra;
    uint16_t corAlerta;
    bool alertaBarra;
    uint32_t maximo;
    const uint8_t* recurso;
    const uint8_t* alternativo;
    uint8_t canais, canaisAlternativos;
    const Fonte* fonte;
    char exibido[192];
    int largura, topo, altura, valor;
};
struct Tela {
    uint64_t camposUsados = 0;
    uint64_t camadasAudio = 0;
    uint16_t fundo, quantidade;
    bool animada;
    uint32_t ultimoQuadro;
    uint32_t inicioMovimento;
    Camada itens[MAX_CAMADAS];
};
uint32_t calcularAssinatura(const uint8_t* dados,size_t n) {
    uint32_t soma=2166136261u;
    for (size_t i=0;i<n;++i) soma=(soma^dados[i])*16777619u;
    return soma;
}
struct Recurso {
    const uint8_t* dados;
    uint32_t tamanho, soma;
};
struct Programa {
    static constexpr int MAX_VARIANTES=256;
    Variante variantes[MAX_VARIANTES];
    size_t usadas=0;
    Recurso recursos[MAX_FONTES+4*MAX_CAMADAS+2+MAX_VARIANTES];
    size_t quantidade=0;
    void registrar(const uint8_t* dados,uint32_t n) {
        if (dados && n) recursos[quantidade++]={dados,n,calcularAssinatura(dados,n)};
    }
    const uint8_t* buscar(uint32_t soma,uint32_t n) const {
        for (size_t i=0;i<quantidade;++i)
            if (recursos[i].soma==soma && recursos[i].tamanho==n) return recursos[i].dados;
        return nullptr;
    }
    size_t comprimento;
    uint32_t assinatura;
    uint8_t* bytes;
    const uint8_t* projeto;
    size_t tamanho;
    Fonte fontes[MAX_FONTES];
    Tela telas[2];
    int corMinutos = -1;
    int corSegundos = -1;
    Valores dados;
    uint16_t pixels[L*A];
    bool primeira;
    uint8_t telasComPulso = 0;
    // Bits 0/1 indicam medidores no relógio/rádio e 2/3 indicam ponteiros de áudio.
    uint8_t telasComMedidor = 0;
    int segundoAnterior = -1;
    uint32_t segundosDecorridos = 0;
    bool carregar(size_t n);
};
bool Programa::carregar(size_t n) {
    if (n < 16 || memcmp(bytes, "TFT1", 4)) return false;
    const auto soma=calcularAssinatura(bytes,n-4);
    Leitor fim{bytes+n-4, 4};
    if (soma != fim.u32()) return false;
    comprimento=n;
    assinatura = soma;
    Leitor r{bytes+4,n-8};
    tamanho = r.u32();
    projeto = r.ler(tamanho);
    if (!projeto || tamanho < 2 || projeto[0]!='{' || projeto[tamanho-1]!='}') return false;
    // Os originais importados ficam no fim do JSON para reutilização na edição.
    constexpr char marcador[]="\"icons\":{";
    const auto* fimJson=projeto+tamanho;
    const auto* originais=std::search(projeto,fimJson,marcador,marcador+sizeof(marcador)-1);
    if (fimJson-originais>64) registrar(originais,fimJson-originais);
    const int qtd = r.u8();
    if (qtd > MAX_FONTES) return false;
    for (int i=0; i<qtd; ++i) {
        const auto* inicioFonte=r.p;
        auto& f = fontes[i];
        int caracteres = r.u16();
        if (caracteres > 256) return false;
        while (caracteres--) {
            auto& g = f.glifos[r.u8()];
            g.largura = r.u16();
            g.altura = r.u8();
            g.topo = r.u8();
            if (!g.largura || g.largura > L || g.altura > A || g.topo > A) return false;
            g.alfa = r.ler(g.largura*g.altura);
            if (!g.alfa) return false;
        }
        if (!f.glifos['?'].alfa) return false;
        registrar(inicioFonte,r.p-inicioFonte);
    }
    for (auto& tela : telas) {
        const auto registrarCampo = [&](int indiceCamada, uint8_t campo) {
            if (campo >= TOTAL) return;
            tela.camposUsados |= bitCampo(campo);
            if (camposAudio & bitCampo(campo)) tela.camadasAudio |= bitCampo(indiceCamada);
            if (campo == AUDIO_NIVEL || campo == AUDIO_SATURADO || campo == AUDIO_PICO_DB)
                telasComMedidor |= (&tela == &telas[0]) ? 1 : 2;
        };
        tela.fundo = r.u16();
        tela.quantidade = r.u16();
        if (tela.quantidade > MAX_CAMADAS) return false;
        int fimGrupo=-1;
        bool rolagem=false;
        for (int i=0;i<tela.quantidade;++i) {
            auto& o = tela.itens[i];
            o.tipo = r.u8();
            o.x = r.u16(); o.y = r.u16(); o.w = r.u16(); o.h = r.u16();
            o.cor = r.u16();
            // O texto fixo chega rasterizado. Só a janela visível é composta no display.
            const bool faixa=rolagem && i<=fimGrupo && (o.tipo==MASCARA || o.tipo==IMAGEM);
            if (!o.w || !o.h || o.x>=L || o.w>(faixa?8192:L-o.x) || o.y+o.h>A) return false;
            switch (o.tipo) {
                case FORMA: break;
                case CONTEINER:
                    if (i<=fimGrupo) return false;
                    o.tamanho=r.u8(); // Filhos contíguos na ordem de composição.
                    o.canais=r.u8(); // Bit 0 transparente, bit 1 sentido para a direita.
                    o.maximo=r.u16(); // Pixels por segundo, zero para estático.
                    o.trilha=r.u16(); // Intervalo entre repetições em pixels.
                    fimGrupo=i+o.tamanho;
                    if (fimGrupo>=tela.quantidade || o.canais>3 || o.maximo>120 || o.trilha>L) return false;
                    rolagem=o.tamanho && o.maximo;
                    if (rolagem) tela.animada=true;
                    break;
                case REGRAS: {
                    o.campo=r.u8();
                    o.tamanho=r.u8();
                    if (o.campo>=TOTAL || !o.tamanho || o.tamanho>33 || usadas+o.tamanho>MAX_VARIANTES) return false;
                    o.regras=variantes+usadas;
                    o.valor=-1;
                    for (int j=0;j<o.tamanho;++j) {
                        auto& v=variantes[usadas++];
                        if (!lerTeste(r,v,o.campo,j==o.tamanho-1)) return false;
                        v.canais=r.u8();
                        if (!v.canais) continue;
                        v.cor=r.u16();
                        if (v.canais==2) {
                            const auto indice=r.u8();
                            if (indice>=j || !o.regras[indice].imagem) return false;
                            v.imagem=o.regras[indice].imagem;
                            v.canais=o.regras[indice].canais;
                        } else {
                            if (v.canais!=1 && v.canais!=3) return false;
                            const auto n=o.w*o.h*v.canais;
                            v.imagem=r.ler(n);
                            if (!v.imagem) return false;
                            registrar(v.imagem,n);
                        }
                    }
                    break;
                }
                case PULSO: {
                    o.tamanho = r.u16();
                    o.canais = r.u8();
                    if (!o.tamanho || o.tamanho > 3600 || (o.canais != 1 && o.canais != 3)) return false;
                    const size_t bytesImagem = o.w * o.h * o.canais;
                    o.recurso = r.ler(bytesImagem);
                    if (!o.recurso) return false;
                    registrar(o.recurso, bytesImagem);
                    telasComPulso |= (&tela == &telas[0]) ? 1 : 2;
                    break;
                }
                case CONDICIONAL: {
                    o.campo=r.u8();
                    if (o.campo>=TOTAL || strcmp(campos[o.campo].tipo,"boolean")) return false;
                    auto lerImagem=[&](uint8_t canais) -> const uint8_t* {
                        if (canais!=1 && canais!=3) return nullptr;
                        const auto n=o.w*o.h*canais;
                        const auto* imagem=r.ler(n);
                        registrar(imagem,n);
                        return imagem;
                    };
                    o.canais=r.u8();
                    o.recurso=lerImagem(o.canais);
                    o.trilha=r.u16();
                    o.canaisAlternativos=r.u8();
                    if (!r.ok || !o.recurso) return false;
                    if (!o.canaisAlternativos && o.canais==1) {
                        o.canaisAlternativos=1;
                        o.alternativo=o.recurso;
                    } else o.alternativo=lerImagem(o.canaisAlternativos);
                    if (!o.alternativo) return false;
                    o.valor=-1;
                    break;
                }
                case IMAGEM_DINAMICA: {
                    const auto campo=r.u8(), canais=r.u8(), anterior=r.u8();
                    if (!r.ok || (canais!=1 && canais!=3)) return false;
                    size_t coluna=0;
                    while (coluna<QUANTIDADE_COLUNAS_PREVISAO_CLIMA && IMAGENS_CLIMA[coluna]!=campo) ++coluna;
                    if (coluna==QUANTIDADE_COLUNAS_PREVISAO_CLIMA) return false;
                    o.campo=coluna;
                    o.tipo=canais==1?TEMPO_A8:TEMPO;
                    if (anterior!=255) {
                        if (anterior>=i) return false;
                        const auto& origem=tela.itens[anterior];
                        if (origem.tipo!=o.tipo || origem.w!=o.w || origem.h!=o.h) return false;
                        o.recurso=origem.recurso;
                        break;
                    }
                    // Sem referência anterior, a coleção vem logo após o cabeçalho.
                    [[fallthrough]];
                }
                case IMAGEM: case TEMPO: case MASCARA: case TEMPO_A8: {
                    const int canais=(o.tipo==MASCARA || o.tipo==TEMPO_A8)?1:3;
                    const int imagens=(o.tipo==TEMPO || o.tipo==TEMPO_A8)?ICONES:1;
                    const size_t tamanhoImagem=o.w*o.h*canais*imagens;
                    o.recurso=r.ler(tamanhoImagem);
                    registrar(o.recurso,tamanhoImagem);
                    break;
                }
                case TEXTO_AJUSTADO:
                case TEXTO: {
                    o.minimoTexto = o.tipo == TEXTO_AJUSTADO ? r.u16() : 0;
                    if (o.tipo == TEXTO_AJUSTADO && (!o.minimoTexto || o.minimoTexto > 1024)) return false;
                    o.tipo = TEXTO;
                    const auto indice = r.u8();
                    o.alinhamento = r.u8();
                    if (indice >= qtd || o.alinhamento>2) return false;
                    o.fonte = &fontes[indice];
                    o.tamanho = r.u16();
                    o.recurso = r.ler(o.tamanho);
                    if (!o.recurso || o.tamanho>500) return false;
                    for (int j=0;j<o.tamanho;++j) {
                        if (o.recurso[j]) continue;
                        if (++j>=o.tamanho || o.recurso[j]>=TOTAL) return false;
                        registrarCampo(i, o.recurso[j] == CLIMA ? DESCRICAO : o.recurso[j]);
                        if (&tela != &telas[0]) continue;
                        // O campo isolado tem prioridade sobre textos compostos.
                        if (o.recurso[j] == MINUTO && (corMinutos < 0 || o.tamanho == 2)) corMinutos = o.cor;
                        if (o.recurso[j] == SEGUNDO && (corSegundos < 0 || o.tamanho == 2)) corSegundos = o.cor;
                    }
                    // Editores antigos gravavam {radio} com largura automática até a borda direita.
                    if (!o.minimoTexto && i>fimGrupo && o.tamanho == 2 && o.recurso[0] == 0 && o.recurso[1] == RADIO) {
                        if (o.alinhamento == 0 && o.x + o.w == L) o.w = L - 2 * 11;
                        o.x = (L - o.w) / 2;
                        o.alinhamento = 1;
                    }
                    break;
                }
                case PONTEIRO_CONDICIONAL:
                case PONTEIRO:
                case BARRA_CONDICIONAL:
                case BARRA:
                    o.campo = r.u8(); o.maximo = r.u32(); o.trilha = r.u16();
                    if (o.campo>=TOTAL || !o.maximo || o.maximo>100000) return false;
                    o.condicaoBarra = TOTAL;
                    o.alertaBarra = false;
                    if (o.tipo == PONTEIRO || o.tipo == PONTEIRO_CONDICIONAL) {
                        if (o.h < 32 || o.w != 2 * o.h || !campoNumerico(o.campo)) return false;
                        const size_t tamanhoMascara = o.w * o.h;
                        o.recurso = r.ler(tamanhoMascara);
                        if (!o.recurso) return false;
                        registrar(o.recurso, tamanhoMascara);
                    }
                    if (o.tipo == BARRA_CONDICIONAL || o.tipo == PONTEIRO_CONDICIONAL) {
                        o.condicaoBarra = r.u8();
                        o.corAlerta = r.u16();
                        if (o.condicaoBarra >= TOTAL || strcmp(campos[o.condicaoBarra].tipo,"boolean")) return false;
                        o.tipo = o.tipo == PONTEIRO_CONDICIONAL ? PONTEIRO : BARRA;
                    }
                    break;
                default: return false;
            }
            if (!r.ok) return false;
            if (o.tipo == BARRA || o.tipo == PONTEIRO || o.tipo == REGRAS || o.tipo == CONDICIONAL)
                registrarCampo(i, o.campo);
            if (o.tipo == BARRA || o.tipo == PONTEIRO) registrarCampo(i, o.condicaoBarra);
            if (o.tipo == PONTEIRO && o.campo == AUDIO_NIVEL)
                telasComMedidor |= (&tela == &telas[0]) ? 4 : 8;
        }
    }
    primeira = true;
    return r.ok && !r.restante;
}

const Glifo& glifo(const Camada& o, uint8_t c) {
    const auto* tabela = o.fonte->glifos;
    return tabela[c].alfa ? tabela[c] : tabela['?'];
}

bool atualizarTexto(Camada& o, const Valores& dados) {
    char novo[sizeof(o.exibido)];
    size_t n = 0;
    for (int i=0; i<o.tamanho && n+1<sizeof(novo); ++i) {
        if (o.recurso[i]) { novo[n++] = o.recurso[i]; continue; }
        const auto campo = o.recurso[++i];
        const char* valor = dados.texto[campo==CLIMA ? DESCRICAO : campo];
        if (!*valor) continue;
        if (!strcmp(campos[campo].tipo,"boolean")) valor=valor[0]=='t'?"Sim":"Não";
        // A tabela do navegador usa Latin-1. O firmware recebe UTF-8.
        while (*valor && n+1<sizeof(novo)) {
            uint8_t c = *valor++;
            if (c>=128) {
                if ((c==194 || c==195) && (*valor & 192)==128) {
                    c = ((c&3)<<6) | (*valor++ & 63);
                } else {
                    while ((*valor & 192)==128) ++valor;
                    c = '?';
                }
            }
            novo[n++] = c=='.' && campos[campo].precisao ? ',' : c;
        }
    }
    // Reserva espaço para reticências quando nem a fonte mínima cabe.
    if (o.minimoTexto) {
        const int limite = o.w * 1024 / o.minimoTexto;
        int largura = 0;
        for (size_t i = 0; i < n; ++i) largura += glifo(o, novo[i]).largura;
        if (largura > limite) {
            const int ponto = glifo(o, '.').largura;
            const int pontos = min(3, limite / ponto);
            while (n && (largura + pontos * ponto > limite || n + pontos >= sizeof(novo)))
                largura -= glifo(o, novo[--n]).largura;
            for (int i = 0; i < pontos; ++i) novo[n++] = '.';
        }
    }
    novo[n] = 0;
    if (!strcmp(novo,o.exibido)) return false;
    memcpy(o.exibido,novo,n+1);
    o.largura = o.topo = o.altura = 0;
    int abaixo = 0;
    for (size_t i=0;i<n;++i) {
        const auto& g = glifo(o,novo[i]);
        o.largura += g.largura;
        o.topo = max(o.topo, int(g.topo));
        abaixo = max(abaixo, int(g.altura)-g.topo);
    }
    o.altura = min(o.h, o.topo + abaixo);
    if (o.minimoTexto) {
        const int natural = o.topo + abaixo;
        o.escalaTexto = min(1024, min(o.w * 1024 / max(1, o.largura), o.h * 1024 / max(1, natural)));
        o.altura = (natural * o.escalaTexto + 512) / 1024;
    }
    return true;
}

uint16_t mesclar(uint16_t fundo, uint16_t cor, int alfa) {
    if (!alfa) return fundo;
    if (alfa==255) return cor;
    const int inv = 255-alfa;
    const int r = ((cor>>11)*alfa+(fundo>>11)*inv+127)/255;
    const int g = (((cor>>5)&63)*alfa+((fundo>>5)&63)*inv+127)/255;
    const int b = ((cor&31)*alfa+(fundo&31)*inv+127)/255;
    return (r<<11)|(g<<5)|b;
}

struct Area {
    int x=L, y=A, direita=0, base=0;
    void incluir(const Camada& o, int largura, int altura) {
        if (!largura || !altura) return;
        const int w=min(o.w,largura);
        const int inicio=o.x+((o.w-w)*o.alinhamento+1)/2;
        x=min(x,inicio); y=min(y,o.y);
        direita=max(direita,inicio+w); base=max(base,o.y+altura);
    }
};

// Agrupa alterações próximas sem enviar o espaço vazio entre elementos distantes.
struct Regioes {
    Area itens[4];
    unsigned quantidade = 0;

    void incluir(Area nova) {
        if (nova.x >= nova.direita || nova.y >= nova.base) return;
        auto pixels = [](Area r) { return (r.direita-r.x)*(r.base-r.y); };
        int custo = L*A+1;
        unsigned melhor = 0;
        Area uniao;
        for (unsigned i=0; i<quantidade; ++i) {
            const Area& r = itens[i];
            Area juntas{min(r.x,nova.x), min(r.y,nova.y),
                        max(r.direita,nova.direita), max(r.base,nova.base)};
            const int extra = pixels(juntas)-pixels(r)-pixels(nova);
            if (extra < custo) { custo=extra; melhor=i; uniao=juntas; }
        }
        if (custo > 0 && quantidade < 4) itens[quantidade++] = nova;
        else itens[melhor] = uniao;
    }
};

struct Agulha {
    float cx, cy, vx, vy, raio, espessura, eixo;

    Agulha(const Camada& o, int origemX, int valor)
        : cx(origemX + o.w * 0.5f), cy(o.y + o.h * 0.93f),
          raio(o.h * 0.735f), espessura(max(0.65f, o.h * 0.011f)), eixo(max(2.f, o.h * 0.045f)) {
        const float angulo = (valor - 500) * 0.0022f;
        vx = sinf(angulo);
        vy = -cosf(angulo);
    }

    void incluirEm(Area& area, const Camada& o) const {
        // Inclui o eixo, a ponta arredondada e a cobertura do antialiasing.
        const float pontaX = cx + raio * vx, pontaY = cy + raio * vy;
        const float margem = espessura + 0.5f, base = eixo + 0.5f;
        area.x = min(area.x, max(o.x, int(floorf(min(cx - base, pontaX - margem)))));
        area.y = min(area.y, max(o.y, int(floorf(min(cy - base, pontaY - margem)))));
        area.direita = max(area.direita, min(o.x + o.w, int(ceilf(max(cx + base, pontaX + margem)))));
        area.base = max(area.base, min(o.y + o.h, int(ceilf(cy + base))));
    }
};

// O editor envia a escala como máscara alfa. Só a agulha se move no TFT.
void comporPonteiro(const Camada& o, uint16_t* pixels, int origemX,
                    int x0, int x1, int y0, int y1) {
    const Agulha agulha(o, origemX, o.valor);
    const float cx = agulha.cx, cy = agulha.cy, vx = agulha.vx, vy = agulha.vy;
    const float raio = agulha.raio, espessura = agulha.espessura, eixo = agulha.eixo;
    for (int y = y0; y < y1; ++y) {
        const auto* mascara = o.recurso + (y - o.y) * o.w;
        // Corte entre 60% e a próxima marca, sem dividir o traço de 60%.
        const float inclinacao = o.h < 52 ? 0.34252487f : 0.28214862f;
        const float limite = cx + (cy - y - 0.5f) * inclinacao;
        auto* linha = pixels + y * L;
        for (int x = x0; x < x1; ++x) {
            const uint8_t alpha = mascara[x - origemX];
            if (!alpha) continue;
            const bool alerta = o.alertaBarra && x + 0.5f >= limite;
            linha[x] = mesclar(linha[x], alerta ? o.corAlerta : o.trilha, alpha);
        }
        const float dy = y + 0.5f - cy;
        const float centro = cx + dy * vx / vy;
        const float margem = (espessura + 1) / -vy;
        const bool base = fabsf(dy) < eixo + 1;
        const int inicio = max(x0, int(base ? min(cx - eixo - 1, centro - margem) : centro - margem));
        const int fim = min(x1, int(base ? max(cx + eixo + 1, centro + margem) : centro + margem) + 2);
        for (int x = inicio; x < fim; ++x) {
            const float dx = x + 0.5f - cx;
            const float t = constrain(dx * vx + dy * vy, 0.f, raio);
            const float a = dx - t * vx, b = dy - t * vy;
            float cobertura = espessura + 0.5f - sqrtf(a*a + b*b);
            if (base) cobertura = max(cobertura, eixo + 0.5f - sqrtf(dx*dx + dy*dy));
            if (cobertura > 0)
                linha[x] = mesclar(linha[x], o.cor, uint8_t(min(1.f, cobertura) * 255));
        }
    }
}

void compor(const Camada& o, uint16_t* pixels, const Area& area, int dx=0) {
    const int origemX=o.x+dx;
    const int x0=max(origemX,area.x), x1=min(origemX+o.w,area.direita);
    const int y0=max(o.y,area.y), y1=min(o.y+o.h,area.base);
    if (x0>=x1 || y0>=y1) return;
    if (o.tipo == PONTEIRO) {
        comporPonteiro(o, pixels, origemX, x0, x1, y0, y1);
        return;
    }
    if (o.tipo==TEXTO) {
        if (!o.largura) return;
        const auto ajustar = [&](int v) { return (v * o.escalaTexto + 512) / 1024; };
        const int largura = o.minimoTexto ? ajustar(o.largura) : min(o.w,o.largura);
        const int topo = o.y + (o.minimoTexto ? (o.h - o.altura) / 2 : 0);
        const int inicio=origemX+((o.w-largura)*o.alinhamento+1)/2;
        int pos=0;
        for (const char* c=o.exibido; *c; ++c) {
            const auto& g=glifo(o,*c);
            const int x=inicio+pos*largura/o.largura;
            pos+=g.largura;
            const int fim=inicio+pos*largura/o.largura;
            const int margem = o.topo - g.topo;
            const int y = topo + (o.minimoTexto ? ajustar(margem) : margem);
            const int altura = o.minimoTexto ? ajustar(margem + g.altura) - ajustar(margem) : g.altura;
            if (fim<=x || fim<=x0 || x>=x1) continue;
            for (int j=max(y0,y); j<min(y1,y+altura); ++j) {
                // Alinha a primeira e a última linha do glifo mesmo ao reduzir o nome.
                const int origem = altura == g.altura ? j-y :
                    altura == 1 ? g.altura/2 :
                    ((j-y)*(g.altura-1) + (altura-1)/2)/(altura-1);
                const auto* alfa=g.alfa+origem*g.largura;
                for (int i=max(x0,x);i<min(x1,fim);++i) {
                    auto& p=pixels[j*L+i];
                    p=mesclar(p,o.cor,alfa[(i-x)*g.largura/(fim-x)]);
                }
            }
        }
        return;
    }
    if ((o.tipo==TEMPO || o.tipo==TEMPO_A8) && (o.valor<0 || o.valor>=ICONES)) return;
    if (o.tipo==PULSO && !o.valor) return;
    const bool condicional=o.tipo==CONDICIONAL || o.tipo==REGRAS || o.tipo==PULSO;
    if (condicional && o.valor<0) return;
    const bool alternar=o.tipo==CONDICIONAL && !o.valor;
    const auto* recurso=alternar?o.alternativo:o.recurso;
    auto cor=alternar?o.trilha:o.cor;
    const bool alerta = o.tipo == BARRA && o.alertaBarra;
    const bool faixaAudio = alerta && o.campo == AUDIO_NIVEL && o.condicaoBarra == AUDIO_SATURADO;
    const int inicioAlerta = faixaAudio ? (o.w * 60 + 50) / 100 : 0;
    auto canais=alternar?o.canaisAlternativos:o.canais;
    if (o.tipo==REGRAS) {
        const auto& variante=o.regras[o.valor];
        if (!variante.imagem) return;
        recurso=variante.imagem;
        cor=variante.cor;
        canais=variante.canais;
    }
    for (int y=y0;y<y1;++y) {
        auto* linha=pixels+y*L;
        if (o.tipo==MASCARA || o.tipo==TEMPO_A8 || (condicional && canais==1)) {
            const int imagem=o.tipo==TEMPO_A8?o.valor:0;
            const auto* alfa=recurso+imagem*o.w*o.h+(y-o.y)*o.w+(x0-origemX);
            for (int x=x0;x<x1;++x) linha[x]=mesclar(linha[x],cor,*alfa++);
        } else if (o.tipo==IMAGEM || o.tipo==TEMPO || condicional) {
            const auto* src=recurso+((o.tipo==TEMPO?o.valor:0)*o.w*o.h+(y-o.y)*o.w+x0-origemX)*3;
            for (int x=x0;x<x1;++x,src+=3)
                linha[x]=mesclar(linha[x],src[0]|(src[1]<<8),src[2]);
        } else {
            for (int x=x0;x<x1;++x) {
                const int dx = x - origemX;
                if (o.tipo == BARRA && dx >= o.valor) linha[x] = o.trilha;
                else linha[x] = alerta && dx >= inicioAlerta ? o.corAlerta : cor;
            }
        }
    }
}

// Apenas a troca de ponteiro é protegida. Leitura da FFat e SPI ficam fora do mutex.
std::mutex acesso;
std::shared_ptr<Programa> ativo;
std::atomic<bool> habilitado{false};
std::atomic<uint8_t> telasComMedidorAtivas{0};
std::atomic<uint8_t> telasComPulsoAtivas{0};
uint8_t arquivoAtual=0;
std::shared_ptr<Programa> obterPrograma() {
    std::lock_guard<std::mutex> trava(acesso);
    return ativo;
}
void incluirRecursos(JsonDocument& doc) {
    auto lista=doc["resources"].to<JsonArray>();
    auto atual=obterPrograma();
    if (!atual) return;
    doc["active"]=atual->assinatura;
    for (size_t i=0;i<atual->quantidade;++i) {
        lista.add(atual->recursos[i].soma);
        lista.add(atual->recursos[i].tamanho);
    }
}

// Índices 1/2 guardam projetos completos. 3/4 e 5/6 alternam dois layouts
// sobre a base 1 e 2 respectivamente, sem encadear atualizações.
uint8_t baseDe(uint8_t indice) { return indice<=2?indice:(indice<=4?1:2); }
uint8_t arquivoDe(uint8_t indice) { return indice<=4?indice:indice-2; }

bool reconstruir(Programa& novo,const Programa& base,const uint8_t* delta,size_t tamanho) {
    Leitor r{delta+8,tamanho-8};
    Leitor cabecalho{delta+4,4};
    const size_t total=cabecalho.u32();
    size_t pos=0;
    while (r.restante) {
        const uint32_t comando=r.u32();
        const size_t n=comando & 0x7fffffffu;
        if (!n || n>total-pos) return false;
        const auto* origem=(comando>>31)?base.buscar(r.u32(),n):r.ler(n);
        if (!r.ok || !origem) return false;
        memcpy(novo.bytes+pos,origem,n);
        pos+=n;
    }
    return pos==total && novo.carregar(total);
}

std::shared_ptr<Programa> carregarPrograma(uint8_t indice,const Programa* base=nullptr) {
    indice=arquivoDe(indice);
    File arquivo=FFat.open(ARQUIVOS[indice],FILE_READ);
    if (!arquivo || !arquivo.size() || arquivo.size()>MAX_PACOTE) return {};
    uint8_t inicio[8];
    if (arquivo.read(inicio,sizeof(inicio))!=sizeof(inicio)) return {};
    const bool delta=!memcmp(inicio,"TFD1",4);
    if (delta!=(base!=nullptr)) return {};
    const bool compactado=!memcmp(inicio,"TFZ1",4);
    Leitor cabecalho{inicio+4,4};
    const size_t n=(compactado || delta)?cabecalho.u32():arquivo.size();
    if (n<16 || n>MAX_PACOTE) return {};
    auto* memoria=static_cast<uint8_t*>(heap_caps_malloc(sizeof(Programa)+n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if (!memoria) return {};
    auto p=std::shared_ptr<Programa>(new(memoria) Programa{},[](Programa* ptr){ptr->~Programa();free(ptr);});
    p->bytes=memoria+sizeof(Programa);
    if (delta) {
        const size_t tamanho=arquivo.size();
        auto* dados=static_cast<uint8_t*>(heap_caps_malloc(tamanho,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
        if (!dados) return {};
        std::unique_ptr<uint8_t,decltype(&free)> temporario(dados,free);
        memcpy(dados,inicio,sizeof(inicio));
        if (arquivo.read(dados+8,tamanho-8)!=tamanho-8 || !reconstruir(*p,*base,dados,tamanho)) return {};
        return p;
    }
    if (compactado) {
        // O estado do miniz não cabe com segurança na pilha do servidor.
        size_t entrada=arquivo.size()-sizeof(inicio), saida=n;
        auto* bloco=static_cast<uint8_t*>(heap_caps_malloc(sizeof(tinfl_decompressor)+entrada,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
        if (!bloco) return {};
        std::unique_ptr<uint8_t,decltype(&free)> temporario(bloco,free);
        auto* descompressor=new(bloco) tinfl_decompressor;
        auto* dados=bloco+sizeof(tinfl_decompressor);
        if (arquivo.read(dados,entrada)!=entrada) return {};
        tinfl_init(descompressor);
        const auto resultado=tinfl_decompress(descompressor,dados,&entrada,p->bytes,p->bytes,&saida,
            TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
        if (resultado!=TINFL_STATUS_DONE || saida!=n || entrada!=arquivo.size()-sizeof(inicio)) return {};
    } else {
        memcpy(p->bytes,inicio,sizeof(inicio));
        if (arquivo.read(p->bytes+sizeof(inicio),n-sizeof(inicio))!=n-sizeof(inicio)) return {};
    }
    if (!p->carregar(n)) return {};
    return p;
}
bool ativar(uint8_t indice,bool persistir=true) {
    std::shared_ptr<Programa> novo;
    if (indice>2) {
        auto base=persistir?obterPrograma():carregarPrograma(baseDe(indice));
        if (!base) return false;
        novo=carregarPrograma(indice,base.get());
        if (!novo) return false;
        // Um recurso novo exige uma nova base independente para o próximo boot.
        for (size_t i=0;i<novo->quantidade;++i) {
            const auto& recurso=novo->recursos[i];
            if (base->buscar(recurso.soma,recurso.tamanho)) continue;
            if (!persistir) return false;
            indice=baseDe(arquivoAtual)==1?2:1;
            File destinoBase=FFat.open(ARQUIVOS[indice],"w");
            const size_t n=novo->comprimento;
            if (!destinoBase || destinoBase.write(novo->bytes,n)!=n) return false;
            destinoBase.close();
            novo.reset();
            novo=carregarPrograma(indice);
            break;
        }
    } else if (indice) novo=carregarPrograma(indice);
    if (indice && !novo) return false;
    if (persistir) {
        Preferences prefs;
        if (!prefs.begin("studio",false) || prefs.putUChar("ativo",indice)!=1) return false;
    }
    {
        std::lock_guard<std::mutex> trava(acesso);
        ativo.swap(novo);
        telasComMedidorAtivas.store(ativo ? ativo->telasComMedidor : 0);
        telasComPulsoAtivas.store(ativo ? ativo->telasComPulso : 0);
        habilitado.store(indice!=0);
    }
    arquivoAtual=indice;
    atualizarDisplayEstudio();
    return true;
}

File recebendo;
bool recebido=false;
size_t gravado=0;
uint8_t destino=0;
bool autorizado(WebServer& web) {
    return web.header("X-Estudio")=="TFT1";
}
void receber(WebServer& web) {
    if (!autorizado(web)) return;
    const auto& parte=web.upload();
    switch (parte.status) {
        case UPLOAD_FILE_START:
            recebendo.close();
            recebido=false;
            gravado=0;
            if (parte.filename=="delta.bin") {
                if (!arquivoAtual) return;
                destino=(baseDe(arquivoAtual)==1?3:5)+(arquivoDe(arquivoAtual)==3?1:0);
            } else destino=baseDe(arquivoAtual)==1?2:1;
            recebendo=FFat.open(ARQUIVOS[arquivoDe(destino)],"w");
            break;
        case UPLOAD_FILE_WRITE:
            if (!recebendo) return;
            if (parte.currentSize>MAX_PACOTE-gravado ||
                recebendo.write(parte.buf,parte.currentSize)!=parte.currentSize) {
                recebendo.close();
                return;
            }
            gravado+=parte.currentSize;
            break;
        case UPLOAD_FILE_END:
            recebido=recebendo && gravado>0 && gravado==parte.totalSize;
            recebendo.close();
            break;
        case UPLOAD_FILE_ABORTED:
            recebido=false;
            recebendo.close();
            break;
    }
}
} // namespace

bool estudioAtivo() { return habilitado.load(); }

void aplicarCoresAuxiliaresEstudio(AparenciaRelogio& aparencia) {
    const auto programa = obterPrograma();
    if (!programa) return;

    const int fundo = programa->telas[0].fundo;
    int minutos = programa->corMinutos;
    int segundos = programa->corSegundos;
    if (minutos == fundo) minutos = -1;
    if (segundos == fundo) segundos = -1;
    if (minutos < 0 && segundos < 0) {
        const int brilho = 30 * (fundo >> 11) + 29 * ((fundo >> 5) & 63) + 11 * (fundo & 31);
        minutos = brilho >= 1550 ? 0 : 0xffff;
    }
    if (minutos < 0) minutos = segundos;
    if (segundos < 0) segundos = minutos;

    // A aparência nativa recebe RGB888, enquanto o Studio entrega RGB565.
    const auto rgb = [](int cor) -> uint32_t {
        return ((cor & 0xf800) << 8) | ((cor & 0x07e0) << 5) | ((cor & 31) << 3);
    };
    auto& cores = aparencia.cores;
    cores[FUNDO_RELOGIO] = rgb(fundo);
    cores[DATA_TEMPERATURAS_RELOGIO] = cores[INFORMACOES_SECUNDARIAS_RELOGIO] = rgb(minutos);
    cores[HORAS_RELOGIO] = cores[ALARME_CHIME_RELOGIO] = cores[DIVISORES_RELOGIO] = rgb(segundos);
}

bool estudioUsaCpu(bool radio) {
    auto programa = obterPrograma();
    return programa && (programa->telas[radio ? 1 : 0].camposUsados & (camposCpu | camposTarefas));
}

bool estudioUsaPonteiroVu(bool radio) { return (telasComMedidorAtivas.load() & (radio ? 8 : 4)) != 0; }
bool estudioUsaMedidor(bool radio) { return (telasComMedidorAtivas.load() & (radio ? 2 : 1)) != 0; }
bool estudioUsaPulso(bool radio) { return (telasComPulsoAtivas.load() & (radio ? 2 : 1)) != 0; }

static void avancarCarrosseis(Tela& tela, Area& area) {
    const uint32_t agora=millis();
    if (agora-tela.ultimoQuadro<67) return;
    tela.ultimoQuadro=agora;
    const uint64_t tempo=agora-tela.inicioMovimento;
    for (int i=0;i<tela.quantidade;++i) {
        auto& o=tela.itens[i];
        if (o.tipo!=CONTEINER || !o.maximo || !o.tamanho) continue;
        int esquerda=o.x, direita=o.x+o.w;
        for (int j=1;j<=o.tamanho;++j) {
            const auto& filho=tela.itens[i+j];
            int largura=filho.w;
            if (filho.tipo==TEXTO && !filho.minimoTexto) {
                const int texto=min(filho.w,filho.largura);
                largura=texto+((filho.w-texto)*filho.alinhamento+1)/2;
            }
            esquerda=min(esquerda,filho.x);
            direita=max(direita,filho.x+largura);
        }
        o.largura=direita-esquerda+o.trilha;
        const int fase=(tempo*o.maximo/1000)%o.largura;
        const int dx=(o.canais&2)?fase:-fase;
        if (dx!=o.valor) {
            o.valor=dx;
            area.incluir(o,o.w,o.h);
        }
        i+=o.tamanho;
    }
}

static void pintarArea(Programa& p,const Tela& tela,const Area& area,EnviarAreaEstudio enviar) {
    if (area.x>=area.direita) return;
    for (int y=area.y;y<area.base;++y)
        std::fill(p.pixels+y*L+area.x,p.pixels+y*L+area.direita,tela.fundo);
    for (int i=0;i<tela.quantidade;++i) {
        const auto& o=tela.itens[i];
        if (o.tipo!=CONTEINER) {
            compor(o,p.pixels,area);
            continue;
        }
        const Area corte{max(area.x,o.x),max(area.y,o.y),min(area.direita,o.x+o.w),min(area.base,o.y+o.h)};
        if (corte.x<corte.direita && corte.y<corte.base) {
            if (!(o.canais&1)) compor(o,p.pixels,corte);
            for (int j=1;j<=o.tamanho;++j) {
                const auto& filho=tela.itens[i+j];
                compor(filho,p.pixels,corte,o.valor);
                if (o.valor) compor(filho,p.pixels,corte,o.valor+(o.valor>0?-o.largura:o.largura));
            }
        }
        i+=o.tamanho;
    }
    enviar(area.x,area.y,area.direita-area.x,area.base-area.y,p.pixels);
}

// O DisplayService reutiliza os valores e glifos do último desenho completo do modelo.
bool animarEstudio(bool radio,EnviarAreaEstudio enviar) {
    auto programa=obterPrograma();
    if (!programa || programa->primeira || !estudioAtivo()) return false;
    auto& tela=programa->telas[radio?1:0];
    if (!tela.animada) return false;
    Area area;
    avancarCarrosseis(tela,area);
    pintarArea(*programa,tela,area,enviar);
    return true;
}

bool desenharEstudio(const EstadoUiTftPoc& e,bool inteira,EnviarAreaEstudio enviar,bool& animada) {
    if (!estudioAtivo()) return false;
    auto programa=obterPrograma();
    if (!programa) return false;
    auto& p=*programa;
    auto& tela=p.telas[e.tela==TelaUiTftPoc::RADIO_WEB?1:0];
    animada=tela.animada;
    const bool apenasAudio = e.somenteMedidor && !inteira && !p.primeira;
    if (!apenasAudio) solicitarCpuTarefas((tela.camposUsados & camposTarefas) >> CPU_AUDIO);
    p.dados.ler(e, apenasAudio ? tela.camposUsados & camposAudio : tela.camposUsados);
    if (p.telasComPulso && e.horarioDisponivel) {
        const int segundo = e.hora * 3600 + e.minuto * 60 + e.segundo;
        // Mantém intervalos não divisores de 60 inclusive na virada do minuto.
        if (p.segundoAnterior >= 0 && segundo != p.segundoAnterior)
            p.segundosDecorridos += (segundo - p.segundoAnterior + 86400) % 86400;
        p.segundoAnterior = segundo;
    }
    Regioes regioes;
    Area area;
    const bool telaInteira = inteira || p.primeira;
    if (telaInteira) {
        area={0,0,L,A};
        tela.inicioMovimento=millis();
        tela.ultimoQuadro=tela.inicioMovimento-67;
    }
    p.primeira=false;
    Camada* grupo=nullptr;
    int fimGrupo=-1;
    for (int i=0;i<tela.quantidade;++i) {
        auto& o=tela.itens[i];
        if (o.tipo==CONTEINER) {
            grupo=&o;
            fimGrupo=i+o.tamanho;
            continue;
        }
        if (apenasAudio && !(tela.camadasAudio & bitCampo(i))) continue;
        Area alterada;
        if (o.tipo==TEXTO) {
            const int largura=o.largura, altura=o.altura;
            if (atualizarTexto(o,p.dados)) {
                if (o.minimoTexto) alterada.incluir(o,o.w,o.h);
                else {
                    alterada.incluir(o,largura,altura);
                    alterada.incluir(o,o.largura,o.altura);
                }
            }
        } else if (o.tipo==PULSO) {
            // Em meios segundos, o intervalo de N segundos tem N etapas acesas e N apagadas.
            const uint32_t fase = (p.segundosDecorridos % o.tamanho) * 2 + (e.coracaoAceso ? 0 : 1);
            const int aceso = e.horarioDisponivel && fase < o.tamanho;
            if (o.valor != aceso) {
                o.valor = aceso;
                alterada.incluir(o,o.w,o.h);
            }
        } else if (o.tipo==REGRAS) {
            const char* texto=p.dados.texto[o.campo];
            if (o.valor>=0 && !strcmp(o.exibido,texto)) continue;
            strlcpy(o.exibido,texto,sizeof(o.exibido));
            const bool numerico=campoNumerico(o.campo);
            const double numero=numerico?atof(texto):0;
            for (int j=0;j<o.tamanho;++j) {
                if (!atende(o.regras[j],texto,numerico,numero)) continue;
                if (o.valor!=j) {
                    o.valor=j;
                    alterada.incluir(o,o.w,o.h);
                }
                break;
            }
        } else if (o.tipo==TEMPO || o.tipo==TEMPO_A8 || o.tipo==BARRA || o.tipo==PONTEIRO || o.tipo==CONDICIONAL) {
            int valor;
            if (o.tipo==CONDICIONAL) {
                const char estado=p.dados.texto[o.campo][0];
                valor=estado=='t'?1:estado=='f'?0:-1;
            } else if (o.tipo==BARRA || o.tipo==PONTEIRO) {
                const bool alerta = o.condicaoBarra < TOTAL && p.dados.texto[o.condicaoBarra][0] == 't';
                if (alerta != o.alertaBarra) {
                    o.alertaBarra = alerta;
                    alterada.incluir(o,o.w,o.h);
                }
                // A duração em segundos varia com o bitrate. A ocupação é medida em bytes.
                double proporcao;
                if (o.tipo == PONTEIRO && o.campo == AUDIO_NIVEL) {
                    proporcao = e.posicaoVu / 1000.0;
                } else if (o.campo==BUFFER) {
                    proporcao=e.dadosWebValidos && e.bufferTotalBytes
                        ? double(e.bufferBytes)/e.bufferTotalBytes : 0.0;
                } else {
                    const auto escala=escalaBarra(o.campo);
                    const int limite=escala.maximo>escala.minimo ? escala.maximo : int(o.maximo);
                    const char* texto=p.dados.texto[o.campo];
                    proporcao=*texto ? (atof(texto)-escala.minimo)/(limite-escala.minimo) : 0.0;
                }
                valor=int((o.tipo==PONTEIRO ? 1000 : o.w)*constrain(proporcao,0.0,1.0)+0.5);
            } else {
                const auto& coluna=e.colunasClima[o.campo];
                valor=coluna.condicaoDisponivel?int(coluna.iconeV4):-1;
            }
            if (valor != o.valor) {
                if (o.tipo == PONTEIRO && alterada.x >= alterada.direita) {
                    Agulha(o, o.x, o.valor).incluirEm(alterada, o);
                    Agulha(o, o.x, valor).incluirEm(alterada, o);
                } else {
                    alterada.incluir(o, o.w, o.h);
                }
                o.valor = valor;
            }
        }
        if (alterada.x>=alterada.direita) continue;
        if (i<=fimGrupo && (o.tipo!=PONTEIRO || grupo->maximo)) {
            alterada = {};
            alterada.incluir(*grupo,grupo->w,grupo->h);
        }
        if (!telaInteira) regioes.incluir(alterada);
    }
    if (tela.animada) avancarCarrosseis(tela,area);
    regioes.incluir(area);
    for (unsigned i=0; i<regioes.quantidade; ++i) pintarArea(p,tela,regioes.itens[i],enviar);
    return true;
}

void iniciarEstudio(WebServer& web) {
    Preferences prefs;
    if (prefs.begin("studio",true)) {
        const auto indice=prefs.getUChar("ativo",0);
        prefs.end();
        if (indice && (indice>6 || !ativar(indice,false))) Serial.println("Estúdio indisponível. Usando telas nativas.");
    }
    static const char* cabecalhos[]={"X-Estudio","Origin"};
    web.collectHeaders(cabecalhos,2);
    web.on("/api/variaveis",HTTP_GET,[&web](){
        if (web.header("Origin")=="null") web.sendHeader("Access-Control-Allow-Origin","null");
        enviarCatalogo(web);
    });
    web.on("/api/clima/atualizar",HTTP_POST,[&web](){
        if (!autorizado(web)) return web.send(403,"text/plain","Requisição inválida.");
        if (!solicitarAtualizacaoClima()) return web.send(503,"text/plain","Serviço de clima indisponível.");
        web.send(202,"text/plain","OK");
    });
    web.on("/api/clima/original",HTTP_GET,[&web](){
        web.sendHeader("Cache-Control","no-store");
        const String parte=web.arg("parte");
        const String ciclo=web.arg("ciclo");
        const uint32_t numero=strtoul(ciclo.c_str(),nullptr,10);
        if (parte.length()!=1 || parte[0]<'0' || parte[0]>'2' || !numero || String(numero)!=ciclo)
            return web.send(400,"text/plain","Resposta inválida.");
        const auto original=obterJsonOriginalClima(numero,parte[0]-'0');
        if (!original.dados) return web.send(404,"text/plain","Resposta indisponível. Reabra o diagnóstico.");
        // A referência mantém os bytes vivos durante o envio, sem bloquear a tarefa de previsão.
        web.send_P(200,"application/json",reinterpret_cast<const char*>(original.dados.get()),original.tamanho);
    });
    web.on("/api/estudio/status",HTTP_GET,[&web](){
        auto programa=obterPrograma();
        web.sendHeader("Cache-Control","no-store");
        web.send(200,"text/plain",programa?String(programa->assinatura):String("inativo"));
    });
    web.on("/api/estudio",HTTP_GET,[&web](){
        auto programa=obterPrograma();
        if (!programa) {web.send(404,"text/plain","Nenhum projeto ativo");return;}
        web.sendHeader("Cache-Control","no-store");
        web.setContentLength(programa->tamanho);
        web.send(200,"application/json","");
        web.sendContent(reinterpret_cast<const char*>(programa->projeto),programa->tamanho);
    });
    web.on("/api/estudio",HTTP_POST,[&web](){
        if (!autorizado(web)) {web.send(403,"text/plain","Cabeçalho ausente");return;}
        const bool ok=recebido && destino!=arquivoAtual && ativar(destino);
        recebido=false;
        web.send(ok?200:422,"text/plain",ok?"Projeto aplicado":"Falha ao validar ou gravar. Confira o pacote, a FFat e a PSRAM.");
    },[&web](){receber(web);});
    web.on("/api/estudio",HTTP_DELETE,[&web](){
        if (!autorizado(web)) {web.send(403,"text/plain","Cabeçalho ausente");return;}
        const bool ok=ativar(0);
        web.send(ok?200:500,"text/plain",ok?"Telas nativas ativadas":"Falha ao restaurar");
    });
}
#endif
