#include "src/render/estudio.h"

#if RADIO_UI_TFT_POC
#include <ArduinoJson.h>
#include <FFat.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <algorithm>
#include <atomic>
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
    MAXIMA, MINIMA, RADIO, ESTADO, VOLUME, CODEC, BITRATE, BUFFER, WIFI, IP, RAM, DESCRICAO, TOTAL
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
    {"temp","Clima","Temperatura","integer","°C"}, {"clima","Clima","Condição","icon"},
    {"chuva","Clima","Chuva","percentage","%"}, {"umidade","Clima","Umidade","percentage","%"},
    {"vento","Clima","Vento","integer"," km/h"}, {"max","Clima","Máxima do próximo período","integer","°C"},
    {"minima","Clima","Mínima do próximo período","integer","°C"},
    {"radio","Rádio","Emissora","text"}, {"estado","Rádio","Estado","text"},
    {"volume","Rádio","Volume","integer"}, {"codec","Áudio","Codec","text"},
    {"bitrate","Áudio","Bitrate","integer"," kbps"}, {"buffer","Áudio","Buffer","decimal"," s",1},
    {"wifi","Rede","Sinal Wi-Fi","integer"," dBm"}, {"ip","Rede","IP","text"},
    {"ram","Sistema","RAM livre","integer"," KB"}, {"descricao","Clima","Descrição","text"}
};
static_assert(sizeof(campos) / sizeof(*campos) == TOTAL);
struct Valores {
    char texto[TOTAL][72];
    void ler(const EstadoUiTftPoc& e) {
        for (auto& t : texto) t[0] = 0;
        auto numero = [&](Campo id, int valor) { snprintf(texto[id], 72, "%d", valor); };
        if (e.horarioDisponivel) {
            snprintf(texto[HORA], 72, "%02u", e.hora);
            snprintf(texto[MINUTO], 72, "%02u", e.minuto);
            snprintf(texto[SEGUNDO], 72, "%02u", e.segundo);
            strlcpy(texto[DATA], e.dataRelogio, 72);
        }
        if (e.proximoAlarmeDisponivel)
            snprintf(texto[ALARME], 72, "%s às %s", e.proximoAlarmeDia, e.proximoAlarmeHorario);
        if (e.climaValido) {
            snprintf(texto[INTERNO], 72, "%.1f", e.temperaturaDecimosC / 10.0);
            numero(SENSOR, e.umidadePercentual);
        }
        const auto& c = e.colunasClima[0];
        if (c.temperaturaMinimaDisponivel) numero(TEMP, c.temperaturaMinimaC);
        if (c.condicaoDisponivel && c.iconeV4 != IconeGoogleV4::DESCONHECIDO)
            strlcpy(texto[CLIMA], nomeIconeGoogleV4(c.iconeV4), 72);
        if (c.descricao) strlcpy(texto[DESCRICAO], c.descricao, 72);
        if (c.precipitacaoPercentual >= 0) numero(CHUVA, c.precipitacaoPercentual);
        if (c.umidadePercentual >= 0) numero(UMIDADE, c.umidadePercentual);
        if (c.ventoKmh >= 0) numero(VENTO, c.ventoKmh);
        const auto& proximo = e.colunasClima[1];
        if (proximo.temperaturaMaximaDisponivel) numero(MAXIMA, proximo.temperaturaMaximaC);
        if (proximo.temperaturaMinimaDisponivel) numero(MINIMA, proximo.temperaturaMinimaC);
        strlcpy(texto[RADIO], e.estacao, 72);
        strlcpy(texto[ESTADO], e.radioWebMutada ? "Mudo" : e.estadoWeb, 72);
        numero(VOLUME, e.volume);
        if (e.dadosWebValidos) {
            strlcpy(texto[CODEC], e.codec, 72);
            if (e.bitrate) numero(BITRATE, e.bitrate / 1000);
            snprintf(texto[BUFFER], 72, "%.1f", e.bufferMs / 1000.0);
        }
        if (e.wifiConectado) {
            numero(WIFI, e.wifiRssi);
            strlcpy(texto[IP], e.wifiIp, 72);
        }
        numero(RAM, ESP.getFreeHeap() / 1024);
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
enum Tipo : uint8_t { FORMA, IMAGEM, TEMPO, TEXTO, BARRA, MASCARA, TEMPO_A8 };
struct Camada {
    int x, y, w, h;
    uint16_t cor, trilha, tamanho;
    uint8_t tipo, alinhamento, campo;
    uint32_t maximo;
    const uint8_t* recurso;
    const Fonte* fonte;
    char exibido[192];
    int largura, topo, altura, valor;
};
struct Tela {
    uint16_t fundo, quantidade;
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
    Recurso recursos[MAX_FONTES+2*MAX_CAMADAS+2];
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
    Valores dados;
    uint16_t pixels[L*A];
    bool primeira;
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
        tela.fundo = r.u16();
        tela.quantidade = r.u16();
        if (tela.quantidade > MAX_CAMADAS) return false;
        for (int i=0;i<tela.quantidade;++i) {
            auto& o = tela.itens[i];
            o.tipo = r.u8();
            o.x = r.u16(); o.y = r.u16(); o.w = r.u16(); o.h = r.u16();
            o.cor = r.u16();
            if (!o.w || !o.h || o.x+o.w>L || o.y+o.h>A) return false;
            switch (o.tipo) {
                case FORMA: break;
                case IMAGEM: case TEMPO: case MASCARA: case TEMPO_A8: {
                    const int canais=(o.tipo==MASCARA || o.tipo==TEMPO_A8)?1:3;
                    const int imagens=(o.tipo==TEMPO || o.tipo==TEMPO_A8)?ICONES:1;
                    const size_t tamanhoImagem=o.w*o.h*canais*imagens;
                    o.recurso=r.ler(tamanhoImagem);
                    registrar(o.recurso,tamanhoImagem);
                    break;
                }
                case TEXTO: {
                    const auto indice = r.u8();
                    o.alinhamento = r.u8();
                    if (indice >= qtd || o.alinhamento>2) return false;
                    o.fonte = &fontes[indice];
                    o.tamanho = r.u16();
                    o.recurso = r.ler(o.tamanho);
                    if (!o.recurso || o.tamanho>500) return false;
                    for (int j=0;j<o.tamanho;++j) {
                        if (!o.recurso[j] && (++j>=o.tamanho || o.recurso[j]>=TOTAL)) return false;
                    }
                    break;
                }
                case BARRA:
                    o.campo = r.u8(); o.maximo = r.u32(); o.trilha = r.u16();
                    if (o.campo>=TOTAL || !o.maximo || o.maximo>100000) return false;
                    break;
                default: return false;
            }
            if (!r.ok) return false;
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
        if (!*valor) valor = "-";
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

void compor(const Camada& o, uint16_t* pixels, const Area& area) {
    const int x0=max(o.x,area.x), x1=min(o.x+o.w,area.direita);
    const int y0=max(o.y,area.y), y1=min(o.y+o.h,area.base);
    if (x0>=x1 || y0>=y1) return;
    if (o.tipo==TEXTO) {
        if (!o.largura) return;
        const int largura=min(o.w,o.largura);
        const int inicio=o.x+((o.w-largura)*o.alinhamento+1)/2;
        int pos=0;
        for (const char* c=o.exibido; *c; ++c) {
            const auto& g=glifo(o,*c);
            const int x=inicio+pos*largura/o.largura;
            pos+=g.largura;
            const int fim=inicio+pos*largura/o.largura;
            const int y=o.y+o.topo-g.topo;
            if (fim<=x || fim<=x0 || x>=x1) continue;
            for (int j=max(y0,y); j<min(y1,y+g.altura); ++j) {
                const auto* alfa=g.alfa+(j-y)*g.largura;
                for (int i=max(x0,x);i<min(x1,fim);++i) {
                    auto& p=pixels[j*L+i];
                    p=mesclar(p,o.cor,alfa[(i-x)*g.largura/(fim-x)]);
                }
            }
        }
        return;
    }
    if ((o.tipo==TEMPO || o.tipo==TEMPO_A8) && (o.valor<0 || o.valor>=ICONES)) return;
    for (int y=y0;y<y1;++y) {
        auto* linha=pixels+y*L;
        if (o.tipo==MASCARA || o.tipo==TEMPO_A8) {
            const int imagem=o.tipo==TEMPO_A8?o.valor:0;
            const auto* alfa=o.recurso+imagem*o.w*o.h+(y-o.y)*o.w+x0-o.x;
            for (int x=x0;x<x1;++x) linha[x]=mesclar(linha[x],o.cor,*alfa++);
        } else if (o.tipo==IMAGEM || o.tipo==TEMPO) {
            const auto* src=o.recurso+((o.tipo==TEMPO?o.valor:0)*o.w*o.h+(y-o.y)*o.w+x0-o.x)*3;
            for (int x=x0;x<x1;++x,src+=3)
                linha[x]=mesclar(linha[x],src[0]|(src[1]<<8),src[2]);
        } else {
            for (int x=x0;x<x1;++x)
                linha[x]=o.tipo==BARRA && x-o.x>=o.valor ? o.trilha : o.cor;
        }
    }
}

// Apenas a troca de ponteiro é protegida. Leitura da FFat e SPI ficam fora do mutex.
std::mutex acesso;
std::shared_ptr<Programa> ativo;
std::atomic<bool> habilitado{false};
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

bool desenharEstudio(const EstadoUiTftPoc& e,bool inteira,EnviarAreaEstudio enviar) {
    if (!estudioAtivo()) return false;
    auto programa=obterPrograma();
    if (!programa) return false;
    auto& p=*programa;
    auto& tela=p.telas[e.tela==TelaUiTftPoc::RADIO_WEB?1:0];
    p.dados.ler(e);
    Area area;
    if (inteira || p.primeira) area={0,0,L,A};
    p.primeira=false;
    for (int i=0;i<tela.quantidade;++i) {
        auto& o=tela.itens[i];
        if (o.tipo==TEXTO) {
            const int largura=o.largura, altura=o.altura;
            if (atualizarTexto(o,p.dados)) {
                area.incluir(o,largura,altura);
                area.incluir(o,o.largura,o.altura);
            }
        } else if (o.tipo==TEMPO || o.tipo==TEMPO_A8 || o.tipo==BARRA) {
            int valor=int(e.colunasClima[0].iconeV4);
            if (o.tipo==BARRA) {
                const double proporcao=atof(p.dados.texto[o.campo])/o.maximo;
                valor=int(o.w*constrain(proporcao,0.0,1.0)+0.5);
            }
            if (valor!=o.valor) {o.valor=valor;area.incluir(o,o.w,o.h);}
        }
    }
    if (area.x>=area.direita) return true;
    for (int y=area.y;y<area.base;++y)
        std::fill(p.pixels+y*L+area.x,p.pixels+y*L+area.direita,tela.fundo);
    for (int i=0;i<tela.quantidade;++i) compor(tela.itens[i],p.pixels,area);
    enviar(area.x,area.y,area.direita-area.x,area.base-area.y,p.pixels);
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
