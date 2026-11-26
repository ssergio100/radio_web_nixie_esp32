#include "src/render/display_radio.h"

#if RADIO_UI_TFT_POC

#include <Arduino_GFX_Library.h>
#include <cstring>

#include "src/render/icones_bitmap.h"
#include "src/render/ui_tft_fontes_aa.h"

namespace {

constexpr int ALTURA_CABECALHO = 22;
constexpr int TOPO_RODAPE = 122;
constexpr int ALTURA_RODAPE = TFT_ALTURA - TOPO_RODAPE;
constexpr int ALTURA_CONTEUDO = TOPO_RODAPE - ALTURA_CABECALHO;
constexpr size_t MAXIMO_GLIFOS = 96;

// Regioes exclusivas da tela FM. A fonte de frequencia declara 77 px de
// linha, mas os glifos numericos visiveis cabem em 64 px. Essa altura preserva
// a base arredondada dos digitos e deixa uma faixa independente para MHz.
constexpr int FM_FREQUENCIA_X = 8;
constexpr int FM_FREQUENCIA_Y = 27;
constexpr int FM_FREQUENCIA_LARGURA = 213;
constexpr int FM_FREQUENCIA_ALTURA = 64;
constexpr int FM_MODO_Y = 94;
constexpr int FM_MODO_ALTURA = 17;
constexpr int FM_COLUNA_DIREITA_X = 240;
constexpr int FM_COLUNA_DIREITA_LARGURA = 176;
constexpr int FM_SINAL_Y = 88;
constexpr int FM_SINAL_ALTURA = 17;
constexpr int VOLUME_X = 105;
constexpr int VOLUME_Y = 29;
constexpr int VOLUME_LARGURA = 218;
constexpr int VOLUME_ALTURA = 86;
constexpr size_t QUANTIDADE_AMOSTRAS_LATENCIA = 64;
uint8_t escalarCanalCor(uint8_t valor, uint8_t percentual) {
    return static_cast<uint8_t>(
        (static_cast<uint16_t>(valor) * percentual + 50U) / 100U
    );
}

uint16_t corLaranjaRgb565(uint8_t verde6, uint8_t intensidade = 100) {
    const uint8_t vermelho5 = escalarCanalCor(31, intensidade);
    verde6 = escalarCanalCor(
        constrain(
            verde6,
            COR_TFT_CANAL_VERDE_MINIMO,
            COR_TFT_CANAL_VERDE_MAXIMO
        ),
        intensidade
    );
    return static_cast<uint16_t>(vermelho5 << 11) |
        static_cast<uint16_t>(verde6 << 5);
}

PaletaUiTft criarPaletaUiTft(uint8_t verdeBase6, uint8_t verdeDestaque6) {
    return {
        corLaranjaRgb565(verdeBase6),
        corLaranjaRgb565(verdeDestaque6),
        corLaranjaRgb565(verdeBase6, 76),
        corLaranjaRgb565(verdeBase6, 45),
        corLaranjaRgb565(verdeBase6, 20),
        0
    };
}

PaletaUiTft paletaUiTftPadrao() {
    return criarPaletaUiTft(
        COR_TFT_BASE_VERDE_PADRAO,
        COR_TFT_DESTAQUE_VERDE_PADRAO
    );
}

Arduino_DataBus* barramentoTft = new Arduino_ESP32SPI(
    PIN_TFT_DC,
    PIN_TFT_CS,
    PIN_TFT_SCK,
    PIN_TFT_MOSI,
    GFX_NOT_DEFINED,
    FSPI,
    true
);

Arduino_NV3007 tft(
    barramentoTft,
    PIN_TFT_RST,
    1,
    false,
    142,
    428,
    12,
    0,
    14,
    0,
    nv3007_279_init_operations,
    sizeof(nv3007_279_init_operations)
);

bool disponivel = false;
bool possuiEstadoAnterior = false;
bool tftLigadoAplicado = true;
bool coresInvertidasAplicadas = TFT_CORES_INVERTIDAS;
bool pwmBacklightDisponivel = false;
uint8_t brilhoTftAplicado = BRILHO_TFT_PADRAO_PERCENTUAL;
uint8_t corBaseVerde6Aplicada = COR_TFT_BASE_VERDE_PADRAO;
uint8_t corDestaqueVerde6Aplicada = COR_TFT_DESTAQUE_VERDE_PADRAO;
PaletaUiTft paletaAtual = paletaUiTftPadrao();
EstadoUiTftPoc estadoAnterior;
MetricasUiTftPoc metricas;
uint64_t somaDuracoesUs = 0;
uint16_t linhaCampo[TFT_LARGURA];
uint16_t faixaComposta[TFT_LARGURA * ALTURA_CABECALHO];
uint32_t ultimaSequenciaBuscandoMedida = 0;
uint32_t ultimaSequenciaResultadoMedida = 0;
uint32_t ultimaSequenciaAlarmesMedida = 0;

struct HistoricoLatencia {
    uint32_t valores[QUANTIDADE_AMOSTRAS_LATENCIA] = {};
    size_t quantidade = 0;
    size_t proxima = 0;
};

HistoricoLatencia historicoBuscando;
HistoricoLatencia historicoResultado;
HistoricoLatencia historicoAlarmes;

struct GlifoPosicionado {
    GlifoFonteAa glifo;
    int16_t x;
    int16_t y;
};

GlifoPosicionado glifosCampo[MAXIMO_GLIFOS];

uint32_t converterBrilhoParaDuty(uint8_t percentual) {
    constexpr uint32_t DUTY_MAXIMO =
        (uint32_t{1} << RESOLUCAO_PWM_TFT_BL_BITS) - 1U;
    const uint32_t duty =
        (static_cast<uint32_t>(percentual) * DUTY_MAXIMO + 50U) / 100U;
    return TFT_BL_ATIVO_EM_HIGH ? duty : DUTY_MAXIMO - duty;
}

void aplicarBacklight(uint8_t percentual, bool ligado) {
    const uint8_t brilho = ligado
        ? constrain(
            percentual,
            BRILHO_TFT_MINIMO_PERCENTUAL,
            BRILHO_TFT_MAXIMO_PERCENTUAL
        )
        : 0;
    if (pwmBacklightDisponivel) {
        ledcWrite(PIN_TFT_BL, converterBrilhoParaDuty(brilho));
    } else {
        const bool ativo = brilho > 0;
        digitalWrite(
            PIN_TFT_BL,
            ativo == TFT_BL_ATIVO_EM_HIGH ? HIGH : LOW
        );
    }
}

void iniciarBacklight() {
    pinMode(PIN_TFT_BL, OUTPUT);
    digitalWrite(PIN_TFT_BL, TFT_BL_ATIVO_EM_HIGH ? LOW : HIGH);
    pwmBacklightDisponivel = ledcAttach(
        PIN_TFT_BL,
        FREQUENCIA_PWM_TFT_BL_HZ,
        RESOLUCAO_PWM_TFT_BL_BITS
    );
    aplicarBacklight(BRILHO_TFT_PADRAO_PERCENTUAL, true);
}

uint32_t calcularPercentil95(const HistoricoLatencia& historico) {
    if (historico.quantidade == 0) {
        return 0;
    }
    uint32_t ordenadas[QUANTIDADE_AMOSTRAS_LATENCIA];
    for (size_t indice = 0; indice < historico.quantidade; ++indice) {
        ordenadas[indice] = historico.valores[indice];
    }
    for (size_t indice = 1; indice < historico.quantidade; ++indice) {
        const uint32_t valor = ordenadas[indice];
        size_t posicao = indice;
        while (posicao > 0 && ordenadas[posicao - 1] > valor) {
            ordenadas[posicao] = ordenadas[posicao - 1];
            --posicao;
        }
        ordenadas[posicao] = valor;
    }
    const size_t ordem = (historico.quantidade * 95 + 99) / 100;
    return ordenadas[ordem - 1];
}

void registrarAmostraLatencia(
    HistoricoLatencia& historico,
    uint32_t valorUs,
    uint32_t& ultimaUs,
    uint32_t& maximaUs,
    uint32_t& percentil95Us,
    uint32_t& quantidadeTotal
) {
    historico.valores[historico.proxima] = valorUs;
    historico.proxima =
        (historico.proxima + 1) % QUANTIDADE_AMOSTRAS_LATENCIA;
    if (historico.quantidade < QUANTIDADE_AMOSTRAS_LATENCIA) {
        ++historico.quantidade;
    }
    ultimaUs = valorUs;
    maximaUs = max(maximaUs, valorUs);
    ++quantidadeTotal;
    percentil95Us = calcularPercentil95(historico);
}

const GlifoFonteAa* localizarGlifo(
    const FonteAa& fonte,
    uint16_t codigo,
    GlifoFonteAa& destino
) {
    for (uint16_t indice = 0; indice < fonte.quantidadeGlifos; ++indice) {
        memcpy_P(&destino, fonte.glifos + indice, sizeof(destino));
        if (destino.codigo == codigo) {
            return fonte.glifos + indice;
        }
    }
    return codigo == '?' ? nullptr : localizarGlifo(fonte, '?', destino);
}

uint16_t proximoCodigoUtf8(const char*& texto) {
    const uint8_t primeiro = static_cast<uint8_t>(*texto++);
    if (primeiro < 0x80) {
        return primeiro;
    }
    if ((primeiro & 0xE0) == 0xC0 && *texto != '\0') {
        const uint8_t segundo = static_cast<uint8_t>(*texto++);
        return static_cast<uint16_t>(
            ((primeiro & 0x1F) << 6) | (segundo & 0x3F)
        );
    }
    while ((*texto & 0xC0) == 0x80) {
        ++texto;
    }
    return '?';
}

uint16_t misturarCor(uint16_t fundo, uint16_t frente, uint8_t alfa4) {
    const uint8_t fundoR = (fundo >> 11) & 0x1F;
    const uint8_t fundoG = (fundo >> 5) & 0x3F;
    const uint8_t fundoB = fundo & 0x1F;
    const uint8_t frenteR = (frente >> 11) & 0x1F;
    const uint8_t frenteG = (frente >> 5) & 0x3F;
    const uint8_t frenteB = frente & 0x1F;
    const uint8_t r =
        (fundoR * (15 - alfa4) + frenteR * alfa4 + 7) / 15;
    const uint8_t g =
        (fundoG * (15 - alfa4) + frenteG * alfa4 + 7) / 15;
    const uint8_t b =
        (fundoB * (15 - alfa4) + frenteB * alfa4 + 7) / 15;
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

uint16_t larguraTexto(
    const char* texto,
    const FonteAa& fonte,
    int ajusteAvanco = 0
) {
    uint16_t largura = 0;
    const char* cursor = texto;
    while (*cursor != '\0') {
        GlifoFonteAa glifo;
        const uint16_t codigo = proximoCodigoUtf8(cursor);
        if (localizarGlifo(fonte, codigo, glifo) != nullptr) {
            largura += max(1, glifo.avanco + ajusteAvanco);
        }
    }
    return largura;
}

struct CaixaTextoVisivel {
    int esquerda = 0;
    int topo = 0;
    int direita = 0;
    int base = 0;
    bool valida = false;
};

CaixaTextoVisivel medirTextoVisivel(
    const char* texto,
    const FonteAa& fonte,
    int ajusteAvanco = 0
) {
    CaixaTextoVisivel caixa;
    int cursorX = 0;
    const char* cursor = texto;
    while (*cursor != '\0') {
        GlifoFonteAa glifo;
        const uint16_t codigo = proximoCodigoUtf8(cursor);
        if (localizarGlifo(fonte, codigo, glifo) == nullptr) {
            continue;
        }
        if (glifo.largura > 0 && glifo.altura > 0) {
            const int esquerda = cursorX + glifo.deslocamentoX;
            const int direita = esquerda + glifo.largura;
            const int topo = glifo.deslocamentoY;
            const int base = topo + glifo.altura;
            if (!caixa.valida) {
                caixa = {esquerda, topo, direita, base, true};
            } else {
                caixa.esquerda = min(caixa.esquerda, esquerda);
                caixa.topo = min(caixa.topo, topo);
                caixa.direita = max(caixa.direita, direita);
                caixa.base = max(caixa.base, base);
            }
        }
        cursorX += max(1, glifo.avanco + ajusteAvanco);
    }
    return caixa;
}

bool textoVisivelCabe(
    const char* texto,
    const FonteAa& fonte,
    int largura,
    int altura,
    int ajusteAvanco = 0
) {
    const CaixaTextoVisivel caixa = medirTextoVisivel(
        texto,
        fonte,
        ajusteAvanco
    );
    return
        caixa.valida &&
        caixa.direita - caixa.esquerda <= largura &&
        caixa.base - caixa.topo <= altura;
}

int ajusteAvancoParaCaber(
    const char* texto,
    const FonteAa& fonte,
    int largura,
    int altura,
    int ajusteMinimo
) {
    for (int ajuste = 0; ajuste >= ajusteMinimo; --ajuste) {
        if (textoVisivelCabe(texto, fonte, largura, altura, ajuste)) {
            return ajuste;
        }
    }
    return ajusteMinimo;
}

const FonteAa& maiorFonteVisivel(
    const char* texto,
    int largura,
    int altura,
    bool numerica = false
) {
    if (numerica && textoVisivelCabe(texto, FONTE_AA_RELOGIO, largura, altura)) {
        return FONTE_AA_RELOGIO;
    }
    if (numerica && textoVisivelCabe(texto, FONTE_AA_FREQUENCIA, largura, altura)) {
        return FONTE_AA_FREQUENCIA;
    }
    if (textoVisivelCabe(texto, FONTE_AA_VALOR, largura, altura)) {
        return FONTE_AA_VALOR;
    }
    if (textoVisivelCabe(texto, FONTE_AA_DESTAQUE, largura, altura)) {
        return FONTE_AA_DESTAQUE;
    }
    if (textoVisivelCabe(texto, FONTE_AA_NORMAL, largura, altura)) {
        return FONTE_AA_NORMAL;
    }
    return FONTE_AA_PEQUENA;
}

const FonteAa& fonteQueCabe(
    const char* texto,
    int largura,
    int altura,
    bool permitirValor = false
) {
    if (
        permitirValor &&
        FONTE_AA_VALOR.ascendente + FONTE_AA_VALOR.descendente <= altura &&
        larguraTexto(texto, FONTE_AA_VALOR) <= largura
    ) {
        return FONTE_AA_VALOR;
    }
    if (
        FONTE_AA_DESTAQUE.ascendente + FONTE_AA_DESTAQUE.descendente <= altura &&
        larguraTexto(texto, FONTE_AA_DESTAQUE) <= largura
    ) {
        return FONTE_AA_DESTAQUE;
    }
    if (
        FONTE_AA_NORMAL.ascendente + FONTE_AA_NORMAL.descendente <= altura &&
        larguraTexto(texto, FONTE_AA_NORMAL) <= largura
    ) {
        return FONTE_AA_NORMAL;
    }
    return FONTE_AA_PEQUENA;
}

void desenharTexto(
    const char* texto,
    int x,
    int y,
    int largura,
    int altura,
    const FonteAa& fonte,
    uint16_t cor,
    uint16_t fundo,
    bool centralizar = false,
    bool alinharDireita = false,
    int ajusteAvanco = 0,
    int deslocamentoVertical = 0,
    int deslocamentoHorizontal = 0,
    uint16_t* destino = nullptr,
    int larguraDestino = 0
) {
    if (largura <= 0 || altura <= 0 || largura > TFT_LARGURA) {
        return;
    }

    int cursorX = x + deslocamentoHorizontal;
    const int medida = larguraTexto(texto, fonte, ajusteAvanco);
    if (centralizar) {
        cursorX += max(0, (largura - medida) / 2);
    } else if (alinharDireita) {
        cursorX += max(0, largura - medida);
    }

    const int alturaLinha = fonte.ascendente + fonte.descendente;
    const int linhaBase =
        y + max(0, (altura - alturaLinha) / 2) + fonte.ascendente +
        deslocamentoVertical;
    const char* cursor = texto;
    size_t quantidade = 0;
    uint16_t paletaAlfa[16];
    for (uint8_t alfa = 0; alfa < 16; ++alfa) {
        paletaAlfa[alfa] = misturarCor(fundo, cor, alfa);
    }

    while (*cursor != '\0' && quantidade < MAXIMO_GLIFOS) {
        GlifoFonteAa glifo;
        const uint16_t codigo = proximoCodigoUtf8(cursor);
        if (localizarGlifo(fonte, codigo, glifo) == nullptr) {
            continue;
        }
        const int avanco = max(1, glifo.avanco + ajusteAvanco);
        if (cursorX + avanco > x + largura) {
            break;
        }
        glifosCampo[quantidade++] = {
            glifo,
            static_cast<int16_t>(cursorX + glifo.deslocamentoX),
            static_cast<int16_t>(linhaBase + glifo.deslocamentoY)
        };
        cursorX += avanco;
    }

    if (destino == nullptr) {
        tft.startWrite();
        // writeAddrWindow() preserva a transacao ate o ultimo writePixels().
        tft.writeAddrWindow(x, y, largura, altura);
    }
    for (int linha = 0; linha < altura; ++linha) {
        for (int coluna = 0; coluna < largura; ++coluna) {
            linhaCampo[coluna] = fundo;
        }
        const int yAbsoluto = y + linha;
        for (size_t indice = 0; indice < quantidade; ++indice) {
            const GlifoPosicionado& posicionado = glifosCampo[indice];
            const GlifoFonteAa& glifo = posicionado.glifo;
            const int linhaGlifo = yAbsoluto - posicionado.y;
            if (linhaGlifo < 0 || linhaGlifo >= glifo.altura) {
                continue;
            }
            for (int coluna = 0; coluna < glifo.largura; ++coluna) {
                const int destino = posicionado.x - x + coluna;
                if (destino < 0 || destino >= largura) {
                    continue;
                }
                const uint32_t pixel =
                    static_cast<uint32_t>(linhaGlifo) * glifo.largura + coluna;
                const uint8_t empacotado = pgm_read_byte(
                    fonte.bitmap + glifo.offset + pixel / 2
                );
                const uint8_t alfa =
                    (pixel & 1) ? (empacotado & 0x0F) : (empacotado >> 4);
                linhaCampo[destino] = paletaAlfa[alfa];
            }
        }
        if (destino == nullptr) {
            tft.writePixels(linhaCampo, largura);
        } else {
            memcpy(
                destino + (y + linha) * larguraDestino + x,
                linhaCampo,
                largura * sizeof(uint16_t)
            );
        }
    }
    if (destino == nullptr) {
        tft.endWrite();
    }
}

void comporTextoFaixa(
    const char* texto,
    int x,
    int largura,
    int altura,
    const FonteAa& fonte,
    uint16_t cor,
    uint16_t fundo,
    bool alinharDireita = false
) {
    desenharTexto(
        texto, x, 0, largura, altura, fonte, cor, fundo,
        false, alinharDireita, 0, 0, 0,
        faixaComposta, TFT_LARGURA
    );
}

void prepararFaixaComposta(int altura, uint16_t fundo) {
    const size_t quantidadePixels = TFT_LARGURA * altura;
    for (size_t indice = 0; indice < quantidadePixels; ++indice) {
        faixaComposta[indice] = fundo;
    }
}

void enviarFaixaComposta(int y, int altura) {
    tft.startWrite();
    tft.writeAddrWindow(0, y, TFT_LARGURA, altura);
    tft.writePixels(faixaComposta, TFT_LARGURA * altura);
    tft.endWrite();
}

void desenharTextoVisivel(
    const char* texto,
    int x,
    int y,
    int largura,
    int altura,
    const FonteAa& fonte,
    uint16_t cor,
    uint16_t fundo,
    bool centralizar = false,
    bool alinharDireita = false,
    int ajusteAvanco = 0
) {
    const CaixaTextoVisivel caixa = medirTextoVisivel(
        texto,
        fonte,
        ajusteAvanco
    );
    if (!caixa.valida) {
        tft.fillRect(x, y, largura, altura, fundo);
        return;
    }

    const int larguraVisivel = caixa.direita - caixa.esquerda;
    const int alturaVisivel = caixa.base - caixa.topo;
    int esquerdaVisivel = x;
    if (centralizar) {
        esquerdaVisivel = x + max(0, (largura - larguraVisivel) / 2);
    } else if (alinharDireita) {
        esquerdaVisivel = x + max(0, largura - larguraVisivel);
    }
    const int topoVisivel = y + max(0, (altura - alturaVisivel) / 2);
    const int alturaLinha = fonte.ascendente + fonte.descendente;
    const int basePadrao =
        max(0, (altura - alturaLinha) / 2) + fonte.ascendente;

    desenharTexto(
        texto,
        x,
        y,
        largura,
        altura,
        fonte,
        cor,
        fundo,
        false,
        false,
        ajusteAvanco,
        topoVisivel - y - caixa.topo - basePadrao,
        esquerdaVisivel - x - caixa.esquerda
    );
}

void desenharIconeAlpha4(
    const uint8_t* bitmap,
    int largura,
    int altura,
    int x,
    int y,
    uint16_t cor,
    uint16_t fundo
) {
    const int bytesPorLinha = (largura + 1) / 2;
    uint16_t paletaAlfa[16];
    for (uint8_t alfa = 0; alfa < 16; ++alfa) {
        paletaAlfa[alfa] = misturarCor(fundo, cor, alfa);
    }

    tft.startWrite();
    tft.writeAddrWindow(x, y, largura, altura);
    for (int linha = 0; linha < altura; ++linha) {
        for (int coluna = 0; coluna < largura; ++coluna) {
            const int indice = linha * bytesPorLinha + coluna / 2;
            const uint8_t empacotado = pgm_read_byte(bitmap + indice);
            const uint8_t alfa = (coluna & 1)
                ? empacotado & 0x0F
                : empacotado >> 4;
            linhaCampo[coluna] = paletaAlfa[alfa];
        }
        tft.writePixels(linhaCampo, largura);
    }
    tft.endWrite();
}

void desenharAvaliacaoEstrelas(const EstadoUiTftPoc& estado) {
    constexpr int INICIO_X = 99;
    constexpr int Y = 82;
    for (uint8_t indice = 0; indice < 5; ++indice) {
        const bool preenchida = indice < min(
            estado.estrelasWeb,
            static_cast<uint8_t>(5)
        );
        desenharIconeAlpha4(
            preenchida ? ICON_STAR_FILLED_A4 : ICON_STAR_OUTLINE_A4,
            ICON_STAR_W,
            ICON_STAR_H,
            INICIO_X + indice * (ICON_STAR_W + ICON_STAR_GAP),
            Y,
            preenchida ? paletaAtual.primaria : paletaAtual.atenuada,
            paletaAtual.fundo
        );
    }
}

void textoAuto(
    const char* texto,
    int x,
    int y,
    int largura,
    int altura,
    uint16_t cor,
    uint16_t fundo,
    bool centralizar = false,
    bool alinharDireita = false,
    bool permitirValor = false
) {
    const FonteAa& fonte = fonteQueCabe(
        texto[0] == '\0' ? "-" : texto,
        largura,
        altura,
        permitirValor
    );
    desenharTexto(
        texto[0] == '\0' ? "-" : texto,
        x,
        y,
        largura,
        altura,
        fonte,
        cor,
        fundo,
        centralizar,
        alinharDireita
    );
}

void desenharCabecalho(const char* titulo, const char* indicador = "") {
    const char* tituloVisivel = titulo[0] == '\0' ? "-" : titulo;
    const char* indicadorVisivel = indicador[0] == '\0' ? "-" : indicador;
    const FonteAa& fonteTitulo = fonteQueCabe(
        tituloVisivel,
        200,
        ALTURA_CABECALHO
    );
    const FonteAa& fonteIndicador = fonteQueCabe(
        indicadorVisivel,
        TFT_LARGURA - 220,
        ALTURA_CABECALHO
    );
    prepararFaixaComposta(ALTURA_CABECALHO, paletaAtual.superficie);
    comporTextoFaixa(
        tituloVisivel,
        8, 200, ALTURA_CABECALHO,
        fonteTitulo,
        paletaAtual.primaria,
        paletaAtual.superficie
    );
    comporTextoFaixa(
        indicadorVisivel,
        212, TFT_LARGURA - 220, ALTURA_CABECALHO,
        fonteIndicador,
        paletaAtual.atenuada,
        paletaAtual.superficie,
        true
    );
    enviarFaixaComposta(0, ALTURA_CABECALHO);
}

void desenharRodape(const char* esquerda, const char* direita = "") {
    prepararFaixaComposta(ALTURA_RODAPE, paletaAtual.superficie);
    comporTextoFaixa(
        esquerda,
        8, 205, ALTURA_RODAPE,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.superficie
    );
    comporTextoFaixa(
        direita,
        215, TFT_LARGURA - 223, ALTURA_RODAPE,
        FONTE_AA_PEQUENA,
        paletaAtual.primaria,
        paletaAtual.superficie,
        true
    );
    enviarFaixaComposta(TOPO_RODAPE, ALTURA_RODAPE);
}

void limparConteudoTela() {
    tft.fillRect(
        0,
        ALTURA_CABECALHO,
        TFT_LARGURA,
        TOPO_RODAPE - ALTURA_CABECALHO,
        paletaAtual.fundo
    );
}

void desenharCartao(
    int x,
    int y,
    int largura,
    int altura,
    bool selecionado = false
) {
    tft.fillRoundRect(
        x,
        y,
        largura,
        altura,
        5,
        selecionado ? paletaAtual.superficie : paletaAtual.fundo
    );
    tft.drawRoundRect(
        x,
        y,
        largura,
        altura,
        5,
        selecionado ? paletaAtual.primaria : paletaAtual.atenuada
    );
}

constexpr uint8_t MAXIMO_LINHAS_LISTA = 2;
constexpr int TOPO_LISTA = ALTURA_CABECALHO + 2;
constexpr int ALTURA_ITEM_LISTA = 47;

void desenharLinhaLista(
    const ItemAlarmesUiTft& item,
    uint8_t indice,
    bool foco
) {
    const int y = TOPO_LISTA + indice * ALTURA_ITEM_LISTA;
    const uint16_t fundo = foco
        ? paletaAtual.superficie
        : paletaAtual.fundo;
    tft.fillRect(0, y, TFT_LARGURA, ALTURA_ITEM_LISTA - 3, fundo);
    if (foco) {
        tft.fillRect(0, y, 4, ALTURA_ITEM_LISTA - 3, paletaAtual.primaria);
    }
    desenharTextoVisivel(
        item.titulo,
        12, y + 2, 250, 21,
        FONTE_AA_NORMAL,
        foco ? paletaAtual.primaria : paletaAtual.secundaria,
        fundo
    );
    desenharTextoVisivel(
        item.subtitulo,
        12, y + 25, 404, 16,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        fundo
    );
    desenharTextoVisivel(
        item.valor,
        282, y + 2, 134, 21,
        foco ? FONTE_AA_NORMAL : FONTE_AA_PEQUENA,
        foco ? paletaAtual.destaque : paletaAtual.secundaria,
        fundo,
        false,
        true
    );
}

void desenharLista(
    const ItemAlarmesUiTft* itens,
    uint8_t quantidade,
    uint8_t selecionado
) {
    const uint8_t linhas = min(quantidade, MAXIMO_LINHAS_LISTA);
    limparConteudoTela();
    for (uint8_t indice = 0; indice < linhas; ++indice) {
        desenharLinhaLista(itens[indice], indice, indice == selecionado);
    }
}

bool itensListaIguais(
    const ItemAlarmesUiTft* atual,
    const ItemAlarmesUiTft* anterior,
    uint8_t quantidade
) {
    for (uint8_t indice = 0; indice < quantidade; ++indice) {
        if (
            strcmp(atual[indice].titulo, anterior[indice].titulo) != 0 ||
            strcmp(atual[indice].subtitulo, anterior[indice].subtitulo) != 0 ||
            strcmp(atual[indice].valor, anterior[indice].valor) != 0
        ) {
            return false;
        }
    }
    return true;
}

uint32_t atualizarListaParcial(
    const ItemAlarmesUiTft* itens,
    uint8_t quantidade,
    uint8_t selecionado,
    const ItemAlarmesUiTft* itensAnteriores,
    uint8_t quantidadeAnterior,
    uint8_t selecionadoAnterior
) {
    if (
        quantidade != quantidadeAnterior ||
        !itensListaIguais(itens, itensAnteriores, quantidade)
    ) {
        desenharLista(itens, quantidade, selecionado);
        return 1;
    }
    if (selecionado == selecionadoAnterior) {
        return 0;
    }
    if (selecionadoAnterior < quantidade) {
        desenharLinhaLista(
            itens[selecionadoAnterior],
            selecionadoAnterior,
            false
        );
    }
    if (selecionado < quantidade) {
        desenharLinhaLista(itens[selecionado], selecionado, true);
    }
    return 2;
}

void desenharMensagem(const EstadoUiTftPoc& estado) {
    desenharCabecalho(estado.titulo, "");
    desenharCartao(34, 43, TFT_LARGURA - 68, 52, false);
    const bool falha =
        strstr(estado.mensagem, "FALHA") != nullptr ||
        strstr(estado.mensagem, "Falha") != nullptr ||
        strstr(estado.mensagem, "ERRO") != nullptr ||
        strstr(estado.mensagem, "Erro") != nullptr;
    if (falha) {
        tft.drawTriangle(50, 80, 64, 52, 78, 80, paletaAtual.primaria);
        desenharTexto("!", 56, 58, 16, 18, FONTE_AA_NORMAL, paletaAtual.primaria, paletaAtual.fundo, true);
    } else {
        for (uint8_t indice = 0; indice < 8; ++indice) {
            const int x = 64 + (indice % 2 == 0 ? (indice < 4 ? -10 : 10) : 0);
            const int y = 68 + (indice % 2 != 0 ? (indice < 4 ? -10 : 10) : 0);
            tft.fillCircle(x, y, indice == 0 ? 3 : 2, paletaAtual.primaria);
        }
    }
    textoAuto(
        estado.mensagem,
        84,
        49,
        TFT_LARGURA - 130,
        40,
        paletaAtual.primaria,
        paletaAtual.fundo,
        true,
        false,
        true
    );
    desenharRodape("Tela não interativa", "");
}

void desenharWifi(const EstadoUiTftPoc& estado) {
    desenharCabecalho("Conecte-se à rede", "Wi-Fi");
    tft.drawFastVLine(132, 30, 80, paletaAtual.primaria);
    tft.drawLine(45, 53, 74, 35, paletaAtual.primaria);
    tft.drawLine(74, 35, 103, 53, paletaAtual.primaria);
    tft.drawLine(54, 68, 74, 56, paletaAtual.primaria);
    tft.drawLine(74, 56, 94, 68, paletaAtual.primaria);
    tft.drawLine(64, 82, 74, 76, paletaAtual.primaria);
    tft.drawLine(74, 76, 84, 82, paletaAtual.primaria);
    tft.fillCircle(74, 94, 4, paletaAtual.primaria);
    desenharCartao(146, 31, 264, 35, false);
    desenharTexto("Rede", 157, 33, 64, 13, FONTE_AA_PEQUENA, paletaAtual.atenuada, paletaAtual.fundo);
    textoAuto(estado.wifiSsid, 157, 44, 242, 18, paletaAtual.destaque, paletaAtual.fundo);
    desenharCartao(146, 72, 264, 36, false);
    desenharTexto("Abra no navegador", 157, 74, 160, 13, FONTE_AA_PEQUENA, paletaAtual.atenuada, paletaAtual.fundo);
    textoAuto(estado.wifiIp, 157, 86, 242, 18, paletaAtual.primaria, paletaAtual.fundo);
    desenharRodape("Aguardando configuração", "");
}

void desenharValorVolume(const EstadoUiTftPoc& estado) {
    char valor[8];
    snprintf(valor, sizeof(valor), "%d", constrain(estado.volume, 0, 21));
    desenharTextoVisivel(
        valor,
        VOLUME_X + 8,
        VOLUME_Y + 17,
        VOLUME_LARGURA - 16,
        35,
        FONTE_AA_VALOR,
        paletaAtual.destaque,
        paletaAtual.fundo,
        true
    );
    const int volume = constrain(estado.volume, 0, 21);
    for (int segmento = 0; segmento < 11; ++segmento) {
        const int segmentoX = VOLUME_X + 13 + segmento * 18;
        const bool ativo = volume * 11 >= (segmento + 1) * 21;
        tft.fillRoundRect(
            segmentoX,
            VOLUME_Y + 69,
            13,
            8,
            2,
            ativo ? paletaAtual.primaria : paletaAtual.superficie
        );
    }
}

void desenharVolume(const EstadoUiTftPoc& estado) {
    tft.fillRoundRect(
        VOLUME_X,
        VOLUME_Y,
        VOLUME_LARGURA,
        VOLUME_ALTURA,
        8,
        paletaAtual.fundo
    );
    tft.drawRoundRect(
        VOLUME_X,
        VOLUME_Y,
        VOLUME_LARGURA,
        VOLUME_ALTURA,
        8,
        paletaAtual.primaria
    );
    desenharTexto(
        "Volume",
        VOLUME_X + 8,
        VOLUME_Y + 3,
        VOLUME_LARGURA - 16,
        14,
        FONTE_AA_PEQUENA,
        paletaAtual.primaria,
        paletaAtual.fundo,
        true
    );
    desenharTexto(
        "Mudo 0",
        VOLUME_X + 13,
        VOLUME_Y + 52,
        75,
        12,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.fundo
    );
    desenharTexto(
        "Máx. 21",
        VOLUME_X + VOLUME_LARGURA - 88,
        VOLUME_Y + 52,
        75,
        12,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.fundo,
        false,
        true
    );
    desenharValorVolume(estado);
}

void desenharFrequenciaFm(const EstadoUiTftPoc& estado) {
    char frequencia[16];
    snprintf(
        frequencia,
        sizeof(frequencia),
        "%u.%02u",
        estado.frequenciaFm10kHz / 100,
        estado.frequenciaFm10kHz % 100
    );
    desenharTexto(
        frequencia,
        FM_FREQUENCIA_X,
        FM_FREQUENCIA_Y,
        FM_FREQUENCIA_LARGURA,
        FM_FREQUENCIA_ALTURA,
        FONTE_AA_FREQUENCIA,
        paletaAtual.destaque,
        paletaAtual.fundo,
        true
    );
}

void desenharModoFm(const EstadoUiTftPoc& estado) {
    char modo[32];
    snprintf(
        modo,
        sizeof(modo),
        "MHz · %s",
        estado.fmBuscando
            ? "Buscando"
            : (estado.pilotoEstereoFmValido && estado.pilotoEstereoFm
                ? "Estéreo"
                : "Mono")
    );
    desenharTexto(
        modo,
        FM_FREQUENCIA_X,
        FM_MODO_Y,
        FM_FREQUENCIA_LARGURA,
        FM_MODO_ALTURA,
        FONTE_AA_PEQUENA,
        paletaAtual.secundaria,
        paletaAtual.fundo,
        true
    );
}

void desenharNomeEstacaoFm(const EstadoUiTftPoc& estado) {
    textoAuto(
        estado.psFmValido ? estado.psFm : "Sem RDS",
        FM_COLUNA_DIREITA_X,
        29,
        FM_COLUNA_DIREITA_LARGURA,
        27,
        paletaAtual.primaria,
        paletaAtual.fundo,
        true
    );
}

void desenharRadioTextoFm(const EstadoUiTftPoc& estado) {
    desenharTexto(
        estado.radioTextoFmValido ? estado.radioTextoFm : estado.estadoFm,
        FM_COLUNA_DIREITA_X,
        59,
        FM_COLUNA_DIREITA_LARGURA,
        18,
        FONTE_AA_PEQUENA,
        paletaAtual.secundaria,
        paletaAtual.fundo
    );
}

void desenharSinalFm(const EstadoUiTftPoc& estado) {
    char sinal[40];
    if (estado.sinalFmValido) {
        snprintf(
            sinal,
            sizeof(sinal),
            "Sinal %d.%d dBµV",
            estado.sinalFmDecimosDbuv / 10,
            abs(estado.sinalFmDecimosDbuv % 10)
        );
    } else {
        strlcpy(sinal, "Sinal -", sizeof(sinal));
    }
    desenharTexto(
        sinal,
        FM_COLUNA_DIREITA_X,
        FM_SINAL_Y,
        FM_COLUNA_DIREITA_LARGURA,
        FM_SINAL_ALTURA,
        FONTE_AA_PEQUENA,
        paletaAtual.primaria,
        paletaAtual.fundo
    );
}

void desenharConteudoRadioFm(const EstadoUiTftPoc& estado) {
    desenharFrequenciaFm(estado);
    desenharModoFm(estado);
    tft.drawFastVLine(228, 30, 80, paletaAtual.atenuada);
    desenharNomeEstacaoFm(estado);
    desenharRadioTextoFm(estado);
    desenharSinalFm(estado);
}

void desenharRadioFm(const EstadoUiTftPoc& estado) {
    desenharCabecalho(
        estado.titulo,
        estado.pilotoEstereoFmValido && estado.pilotoEstereoFm
            ? "Estéreo"
            : "Mono"
    );
    desenharConteudoRadioFm(estado);
    desenharRodape("A: vol · clique menu", "B: girar · buscar");
    if (estado.volumeSobreposto) {
        desenharVolume(estado);
    }
}

uint32_t atualizarRadioFmParcial(
    const EstadoUiTftPoc& estado,
    const EstadoUiTftPoc& anterior
) {
    if (estado.volumeSobreposto != anterior.volumeSobreposto) {
        if (estado.volumeSobreposto) {
            desenharVolume(estado);
            return 1;
        }
        tft.fillRect(
            VOLUME_X,
            VOLUME_Y,
            VOLUME_LARGURA,
            VOLUME_ALTURA,
            paletaAtual.fundo
        );
        desenharConteudoRadioFm(estado);
        return 6;
    }
    if (estado.volumeSobreposto) {
        if (estado.volume != anterior.volume) {
            desenharValorVolume(estado);
            return 1;
        }
        return 0;
    }

    uint32_t campos = 0;
    if (
        strcmp(estado.titulo, anterior.titulo) != 0 ||
        estado.pilotoEstereoFm != anterior.pilotoEstereoFm ||
        estado.pilotoEstereoFmValido != anterior.pilotoEstereoFmValido
    ) {
        desenharCabecalho(
            estado.titulo,
            estado.pilotoEstereoFmValido && estado.pilotoEstereoFm
                ? "Estéreo"
                : "Mono"
        );
        ++campos;
    }
    if (estado.frequenciaFm10kHz != anterior.frequenciaFm10kHz) {
        desenharFrequenciaFm(estado);
        ++campos;
    }
    if (
        estado.fmBuscando != anterior.fmBuscando ||
        estado.pilotoEstereoFm != anterior.pilotoEstereoFm ||
        estado.pilotoEstereoFmValido != anterior.pilotoEstereoFmValido
    ) {
        desenharModoFm(estado);
        ++campos;
    }
    if (
        estado.psFmValido != anterior.psFmValido ||
        strcmp(estado.psFm, anterior.psFm) != 0
    ) {
        desenharNomeEstacaoFm(estado);
        ++campos;
    }
    if (
        estado.radioTextoFmValido != anterior.radioTextoFmValido ||
        strcmp(estado.radioTextoFm, anterior.radioTextoFm) != 0 ||
        strcmp(estado.estadoFm, anterior.estadoFm) != 0
    ) {
        desenharRadioTextoFm(estado);
        ++campos;
    }
    if (
        estado.sinalFmValido != anterior.sinalFmValido ||
        estado.sinalFmDecimosDbuv != anterior.sinalFmDecimosDbuv
    ) {
        desenharSinalFm(estado);
        ++campos;
    }
    return campos;
}

void desenharCabecalhoRadioWeb(const EstadoUiTftPoc& estado) {
    char indicador[32];
    if (estado.wifiConectado) {
        snprintf(
            indicador,
            sizeof(indicador),
            "Wi-Fi  %d dBm",
            estado.wifiRssi
        );
    } else {
        strlcpy(indicador, "Wi-Fi  --", sizeof(indicador));
    }
    desenharCabecalho(estado.titulo, indicador);
}

void desenharEstacaoRadioWeb(const EstadoUiTftPoc& estado) {
    const char* estacao = estado.estacao[0] ? estado.estacao : "-";
    const FonteAa& fonte = textoVisivelCabe(
        estacao,
        FONTE_AA_DESTAQUE,
        266,
        29
    )
        ? FONTE_AA_DESTAQUE
        : textoVisivelCabe(estacao, FONTE_AA_NORMAL, 266, 29)
            ? FONTE_AA_NORMAL
            : FONTE_AA_PEQUENA;
    desenharTextoVisivel(
        estacao,
        10, 27, 266, 29,
        fonte,
        paletaAtual.destaque,
        paletaAtual.fundo,
        true
    );
}

void desenharFaixaRadioWeb(const EstadoUiTftPoc& estado) {
    const char* faixa = estado.selecaoWeb
        ? "Selecionar estação"
        : (estado.faixa[0] ? estado.faixa : estado.estadoWeb);
    desenharTextoVisivel(
        faixa[0] ? faixa : "-",
        10, 58, 266, 19,
        FONTE_AA_PEQUENA,
        paletaAtual.secundaria,
        paletaAtual.fundo,
        true
    );
}

void desenharEstrelasRadioWeb(const EstadoUiTftPoc& estado) {
    tft.fillRect(10, 80, 266, 20, paletaAtual.fundo);
    desenharAvaliacaoEstrelas(estado);
}

void desenharCodecRadioWeb(const EstadoUiTftPoc& estado) {
    desenharTexto(
        "Codec",
        298, 33, 48, 15,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.superficie
    );
    desenharTextoVisivel(
        estado.dadosWebValidos && estado.codec[0] ? estado.codec : "-",
        350, 31, 58, 19,
        FONTE_AA_NORMAL,
        paletaAtual.primaria,
        paletaAtual.superficie,
        false,
        true
    );
}

void desenharBitrateRadioWeb(const EstadoUiTftPoc& estado) {
    char valor[20];
    if (estado.dadosWebValidos && estado.bitrate > 0) {
        const uint32_t kbps = estado.bitrate > 1000
            ? (estado.bitrate + 500) / 1000
            : estado.bitrate;
        snprintf(
            valor,
            sizeof(valor),
            "%lu kbps",
            static_cast<unsigned long>(kbps)
        );
    } else {
        strlcpy(valor, "-", sizeof(valor));
    }
    desenharTexto(
        "Bitrate",
        298, 55, 48, 15,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.superficie
    );
    desenharTextoVisivel(
        valor,
        348, 53, 60, 19,
        FONTE_AA_PEQUENA,
        paletaAtual.primaria,
        paletaAtual.superficie,
        false,
        true
    );
}

void desenharBufferRadioWeb(const EstadoUiTftPoc& estado) {
    char valor[16];
    if (estado.dadosWebValidos) {
        snprintf(
            valor,
            sizeof(valor),
            "%lu.%lu s",
            static_cast<unsigned long>(estado.bufferMs / 1000),
            static_cast<unsigned long>((estado.bufferMs % 1000) / 100)
        );
    } else {
        strlcpy(valor, "-", sizeof(valor));
    }
    desenharTexto(
        "Buffer",
        298, 77, 48, 15,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.superficie
    );
    desenharTextoVisivel(
        valor,
        348, 75, 60, 19,
        FONTE_AA_NORMAL,
        paletaAtual.primaria,
        paletaAtual.superficie,
        false,
        true
    );

    tft.fillRoundRect(298, 99, 110, 6, 3, paletaAtual.fundo);
    tft.drawRoundRect(298, 99, 110, 6, 3, paletaAtual.atenuada);
    if (estado.dadosWebValidos && estado.bufferTotalBytes > 0) {
        const uint32_t largura = min(
            static_cast<uint32_t>(108),
            static_cast<uint32_t>(
                static_cast<uint64_t>(estado.bufferBytes) * 108 /
                estado.bufferTotalBytes
            )
        );
        if (largura > 0) {
            tft.fillRoundRect(
                299,
                100,
                max(2, static_cast<int>(largura)),
                4,
                2,
                paletaAtual.primaria
            );
        }
    }
}

void desenharConteudoRadioWeb(const EstadoUiTftPoc& estado) {
    desenharEstacaoRadioWeb(estado);
    desenharFaixaRadioWeb(estado);
    desenharEstrelasRadioWeb(estado);
    tft.fillRoundRect(288, 28, 130, 83, 6, paletaAtual.superficie);
    tft.drawRoundRect(288, 28, 130, 83, 6, paletaAtual.atenuada);
    desenharCodecRadioWeb(estado);
    desenharBitrateRadioWeb(estado);
    desenharBufferRadioWeb(estado);
}

void desenharRodapeRadioWeb(const EstadoUiTftPoc& estado) {
    desenharRodape(
        estado.selecaoWeb
            ? "A: clique confirma"
            : "A: vol · clique menu",
        estado.selecaoWeb
            ? "B: clique volta"
            : "B: girar · lista"
    );
}

void desenharRadioWeb(const EstadoUiTftPoc& estado) {
    desenharCabecalhoRadioWeb(estado);
    desenharConteudoRadioWeb(estado);
    desenharRodapeRadioWeb(estado);
    if (estado.volumeSobreposto) {
        desenharVolume(estado);
    }
}

uint32_t atualizarRadioWebParcial(
    const EstadoUiTftPoc& estado,
    const EstadoUiTftPoc& anterior
) {
    if (estado.volumeSobreposto != anterior.volumeSobreposto) {
        if (estado.volumeSobreposto) {
            desenharVolume(estado);
            return 1;
        }
        tft.fillRect(
            VOLUME_X,
            VOLUME_Y,
            VOLUME_LARGURA,
            VOLUME_ALTURA,
            paletaAtual.fundo
        );
        desenharConteudoRadioWeb(estado);
        return 7;
    }
    if (estado.volumeSobreposto) {
        if (estado.volume != anterior.volume) {
            desenharValorVolume(estado);
            return 1;
        }
        return 0;
    }

    uint32_t campos = 0;
    if (
        strcmp(estado.titulo, anterior.titulo) != 0 ||
        estado.wifiRssi != anterior.wifiRssi ||
        estado.wifiConectado != anterior.wifiConectado
    ) {
        desenharCabecalhoRadioWeb(estado);
        ++campos;
    }
    if (strcmp(estado.estacao, anterior.estacao) != 0) {
        desenharEstacaoRadioWeb(estado);
        ++campos;
    }
    if (
        strcmp(estado.faixa, anterior.faixa) != 0 ||
        strcmp(estado.estadoWeb, anterior.estadoWeb) != 0 ||
        estado.selecaoWeb != anterior.selecaoWeb
    ) {
        desenharFaixaRadioWeb(estado);
        ++campos;
    }
    if (estado.estrelasWeb != anterior.estrelasWeb) {
        desenharEstrelasRadioWeb(estado);
        ++campos;
    }
    if (estado.selecaoWeb != anterior.selecaoWeb) {
        desenharRodapeRadioWeb(estado);
        ++campos;
    }
    if (
        estado.dadosWebValidos != anterior.dadosWebValidos ||
        strcmp(estado.codec, anterior.codec) != 0
    ) {
        desenharCodecRadioWeb(estado);
        ++campos;
    }
    if (
        estado.dadosWebValidos != anterior.dadosWebValidos ||
        estado.bitrate != anterior.bitrate
    ) {
        desenharBitrateRadioWeb(estado);
        ++campos;
    }
    if (
        estado.dadosWebValidos != anterior.dadosWebValidos ||
        estado.bufferMs != anterior.bufferMs ||
        estado.bufferBytes != anterior.bufferBytes ||
        estado.bufferTotalBytes != anterior.bufferTotalBytes
    ) {
        desenharBufferRadioWeb(estado);
        ++campos;
    }
    return campos;
}

void desenharDataRelogio(const EstadoUiTftPoc& estado) {
    char data[64];
    if (estado.horarioDisponivel) {
        snprintf(
            data,
            sizeof(data),
            "%s · %s",
            estado.titulo,
            estado.data
        );
    } else {
        strlcpy(data, estado.titulo, sizeof(data));
    }
    tft.fillRect(10, 3, 190, 25, paletaAtual.fundo);
    const FonteAa& fonte = maiorFonteVisivel(data, 190, 20);
    desenharTextoVisivel(
        data,
        10, 4, 190, 20,
        fonte,
        paletaAtual.secundaria,
        paletaAtual.fundo
    );
}

void desenharClimaRelogio(const EstadoUiTftPoc& estado) {
    tft.fillRect(238, 2, 190, 27, paletaAtual.fundo);
    desenharIconeAlpha4(
        ICON_TEMPERATURA_24_A4,
        ICON_CLIMA_W,
        ICON_CLIMA_H,
        240, 3,
        paletaAtual.primaria,
        paletaAtual.fundo
    );
    desenharIconeAlpha4(
        ICON_UMIDADE_24_A4,
        ICON_CLIMA_W,
        ICON_CLIMA_H,
        343, 3,
        paletaAtual.secundaria,
        paletaAtual.fundo
    );

    char temperatura[12];
    char umidade[8];
    if (estado.climaValido) {
        const int32_t temperaturaDecimos = estado.temperaturaDecimosC;
        const uint32_t absoluto = static_cast<uint32_t>(
            temperaturaDecimos < 0
                ? -temperaturaDecimos
                : temperaturaDecimos
        );
        snprintf(
            temperatura,
            sizeof(temperatura),
            "%s%lu.%lu°C",
            temperaturaDecimos < 0 ? "-" : "",
            static_cast<unsigned long>(absoluto / 10),
            static_cast<unsigned long>(absoluto % 10)
        );
        snprintf(
            umidade,
            sizeof(umidade),
            "%u%%",
            static_cast<unsigned>(estado.umidadePercentual)
        );
    } else {
        strlcpy(temperatura, "--°C", sizeof(temperatura));
        strlcpy(umidade, "--%", sizeof(umidade));
    }

    textoAuto(
        temperatura,
        267, 3, 61, 24,
        paletaAtual.secundaria,
        paletaAtual.fundo
    );
    tft.drawFastVLine(335, 5, 20, paletaAtual.atenuada);
    textoAuto(
        umidade,
        370, 3, 36, 24,
        paletaAtual.secundaria,
        paletaAtual.fundo
    );
    if (estado.chimeAtivo) {
        desenharIconeAlpha4(
            ICON_BELL_A4,
            ICON_BELL_W,
            ICON_BELL_H,
            410, 6,
            paletaAtual.primaria,
            paletaAtual.fundo
        );
    }
}

void desenharHorarioRelogio(const EstadoUiTftPoc& estado) {
    char horario[12];
    if (estado.horarioDisponivel) {
        snprintf(
            horario,
            sizeof(horario),
            "%02u:%02u",
            estado.hora,
            estado.minuto
        );
    } else {
        strlcpy(horario, "--:--", sizeof(horario));
    }
    desenharTextoVisivel(
        horario,
        10, 35, 246, 59,
        FONTE_AA_FREQUENCIA,
        paletaAtual.destaque,
        paletaAtual.fundo,
        true
    );
}

void desenharValorSegundosRelogio(const EstadoUiTftPoc& estado) {
    char segundos[4];
    if (estado.horarioDisponivel) {
        snprintf(
            segundos,
            sizeof(segundos),
            "%02u",
            static_cast<unsigned>(estado.segundo)
        );
    } else {
        strlcpy(segundos, "--", sizeof(segundos));
    }
    desenharTextoVisivel(
        segundos,
        275, 44, 48, 30,
        FONTE_AA_DESTAQUE,
        paletaAtual.secundaria,
        paletaAtual.fundo,
        true
    );
}

void desenharSegundosRelogio(const EstadoUiTftPoc& estado) {
    tft.fillRect(266, 38, 62, 53, paletaAtual.fundo);
    tft.drawFastVLine(264, 41, 47, paletaAtual.atenuada);
    desenharValorSegundosRelogio(estado);
    desenharTextoVisivel(
        "seg",
        275, 75, 48, 13,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.fundo,
        true
    );
}

void desenharStatusRelogio(const EstadoUiTftPoc& estado) {
    tft.fillRect(332, 38, 86, 49, paletaAtual.fundo);
    char linha[20];
    snprintf(
        linha,
        sizeof(linha),
        "RTC  %s",
        estado.rtcRespondendo ? "OK" : "--"
    );
    desenharTextoVisivel(
        linha,
        332, 38, 86, 14,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.fundo,
        false,
        true
    );
    snprintf(
        linha,
        sizeof(linha),
        "NTP  %s",
        estado.sincronizacaoNtpValida ? "OK" : "--"
    );
    desenharTextoVisivel(
        linha,
        332, 55, 86, 14,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.fundo,
        false,
        true
    );
    snprintf(
        linha,
        sizeof(linha),
        "%u ALARMES",
        static_cast<unsigned>(estado.quantidadeAlarmes)
    );
    desenharTextoVisivel(
        linha,
        332, 72, 86, 14,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.fundo,
        false,
        true
    );
}

void desenharProximoAlarmeRelogio(const EstadoUiTftPoc& estado) {
    tft.fillRoundRect(9, 100, 410, 37, 5, paletaAtual.superficie);
    tft.drawRoundRect(9, 100, 410, 37, 5, paletaAtual.atenuada);
    desenharIconeAlpha4(
        ICON_ALARM_CLOCK_A4,
        ICON_ALARM_CLOCK_W,
        ICON_ALARM_CLOCK_H,
        18, 110,
        paletaAtual.primaria,
        paletaAtual.superficie
    );
    desenharTextoVisivel(
        estado.proximoAlarmeDisponivel
            ? estado.proximoAlarmeHorario
            : "--:--",
        45, 104, 80, 31,
        FONTE_AA_DESTAQUE,
        estado.proximoAlarmeDisponivel
            ? paletaAtual.destaque
            : paletaAtual.atenuada,
        paletaAtual.superficie
    );

    char detalhes[64];
    if (estado.proximoAlarmeDisponivel) {
        snprintf(
            detalhes,
            sizeof(detalhes),
            "%s · %s",
            estado.proximoAlarmeRecorrencia,
            estado.proximoAlarmeFonte
        );
    } else {
        strlcpy(detalhes, "Nenhum alarme", sizeof(detalhes));
    }
    const FonteAa& fonte = maiorFonteVisivel(detalhes, 266, 21);
    desenharTextoVisivel(
        detalhes,
        139, 108, 266, 21,
        fonte,
        estado.proximoAlarmeDisponivel
            ? paletaAtual.secundaria
            : paletaAtual.atenuada,
        paletaAtual.superficie,
        false,
        true
    );
}

void desenharRelogio(const EstadoUiTftPoc& estado) {
    desenharDataRelogio(estado);
    desenharClimaRelogio(estado);
    tft.drawFastHLine(10, 30, 408, paletaAtual.atenuada);
    desenharHorarioRelogio(estado);
    desenharSegundosRelogio(estado);
    desenharStatusRelogio(estado);
    desenharProximoAlarmeRelogio(estado);
}

uint32_t atualizarRelogioParcial(
    const EstadoUiTftPoc& estado,
    const EstadoUiTftPoc& anterior
) {
    uint32_t campos = 0;
    if (
        estado.horarioDisponivel != anterior.horarioDisponivel ||
        estado.hora != anterior.hora ||
        estado.minuto != anterior.minuto
    ) {
        desenharHorarioRelogio(estado);
        ++campos;
    }
    if (
        estado.horarioDisponivel != anterior.horarioDisponivel ||
        estado.segundo != anterior.segundo
    ) {
        desenharValorSegundosRelogio(estado);
        ++campos;
    }
    if (
        strcmp(estado.titulo, anterior.titulo) != 0 ||
        strcmp(estado.data, anterior.data) != 0
    ) {
        desenharDataRelogio(estado);
        ++campos;
    }
    if (
        estado.climaValido != anterior.climaValido ||
        estado.temperaturaDecimosC != anterior.temperaturaDecimosC ||
        estado.umidadePercentual != anterior.umidadePercentual ||
        estado.chimeAtivo != anterior.chimeAtivo
    ) {
        desenharClimaRelogio(estado);
        ++campos;
    }
    if (
        estado.proximoAlarmeDisponivel != anterior.proximoAlarmeDisponivel ||
        strcmp(
            estado.proximoAlarmeHorario,
            anterior.proximoAlarmeHorario
        ) != 0 ||
        strcmp(
            estado.proximoAlarmeRecorrencia,
            anterior.proximoAlarmeRecorrencia
        ) != 0 ||
        strcmp(
            estado.proximoAlarmeFonte,
            anterior.proximoAlarmeFonte
        ) != 0
    ) {
        desenharProximoAlarmeRelogio(estado);
        ++campos;
    }
    if (
        estado.rtcRespondendo != anterior.rtcRespondendo ||
        estado.sincronizacaoNtpValida !=
            anterior.sincronizacaoNtpValida ||
        estado.quantidadeAlarmes != anterior.quantidadeAlarmes
    ) {
        desenharStatusRelogio(estado);
        ++campos;
    }
    return campos;
}

void desenharAlarmeAtivo(const EstadoUiTftPoc& estado) {
    desenharCabecalho("Alarme", estado.horarioDisponivel ? estado.indicadorTopoDireito : "");
    desenharIconeAlpha4(
        ICON_ALARM_CLOCK_A4,
        ICON_ALARM_CLOCK_W,
        ICON_ALARM_CLOCK_H,
        66, 58,
        paletaAtual.primaria,
        paletaAtual.fundo
    );
    tft.drawFastVLine(138, 31, 79, paletaAtual.primaria);
    textoAuto(estado.mensagem, 154, 35, 254, 42, paletaAtual.destaque, paletaAtual.fundo, true, false, true);
    char resumo[64];
    snprintf(
        resumo,
        sizeof(resumo),
        "Vol. %d · adiado %u min",
        estado.volume,
        estado.minutosSonecaAlarme
    );
    desenharTexto(resumo, 154, 80, 254, 25, FONTE_AA_NORMAL, paletaAtual.primaria, paletaAtual.fundo, true);
    desenharRodape("A: adiar / silenciar", "B: cancelar");
}

void desenharDiaAlarme(const EstadoUiTftPoc& estado, uint8_t dia) {
    static constexpr const char* DIAS[] = {
        "Dom", "Seg", "Ter", "Qua", "Qui", "Sex", "Sáb"
    };
    const int x = 9 + dia * 60;
    const bool marcado = (estado.mascaraDiasAlarme & (1U << dia)) != 0;
    const bool foco = dia == estado.diaSelecionadoAlarme;
    desenharCartao(x, 58, 52, 32, foco);
    desenharTexto(
        DIAS[dia],
        x + 2, 62, 48, 24,
        FONTE_AA_PEQUENA,
        marcado ? paletaAtual.primaria : paletaAtual.atenuada,
        foco ? paletaAtual.superficie : paletaAtual.fundo,
        true
    );
}

void desenharAjudaDiasAlarme(const EstadoUiTftPoc& estado) {
    desenharTexto(
        estado.ajudaCampoAlarme,
        10, 97, 408, 18,
        FONTE_AA_PEQUENA,
        paletaAtual.secundaria,
        paletaAtual.fundo,
        true
    );
}

void desenharDiasAlarme(const EstadoUiTftPoc& estado) {
    desenharTexto(
        "Dias personalizados",
        10, 28, 408, 20,
        FONTE_AA_NORMAL,
        paletaAtual.primaria,
        paletaAtual.fundo,
        true
    );
    for (uint8_t dia = 0; dia < 7; ++dia) {
        desenharDiaAlarme(estado, dia);
    }
    desenharAjudaDiasAlarme(estado);
}

void desenharListaAlarmes(const EstadoUiTftPoc& estado) {
    const uint8_t quantidade = min(
        estado.quantidadeItensAlarmes,
        static_cast<uint8_t>(2)
    );
    desenharLista(
        estado.itensAlarmes,
        quantidade,
        min(
            estado.itemAlarmeSelecionado,
            quantidade > 0
                ? static_cast<uint8_t>(quantidade - 1)
                : static_cast<uint8_t>(0)
        )
    );
}

void desenharRotuloCampoAlarme(const EstadoUiTftPoc& estado) {
    desenharTexto(
        estado.rotuloCampoAlarme,
        56, 40, 316, 18,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.fundo,
        true
    );
}

void desenharValorCampoAlarme(const EstadoUiTftPoc& estado) {
    textoAuto(
        estado.valorCampoAlarme,
        56, 58, 316, 34,
        paletaAtual.destaque,
        paletaAtual.fundo,
        true,
        false,
        true
    );
}

void desenharAjudaCampoAlarme(const EstadoUiTftPoc& estado) {
    desenharTexto(
        estado.ajudaCampoAlarme,
        20, 102, 388, 17,
        FONTE_AA_PEQUENA,
        paletaAtual.secundaria,
        paletaAtual.fundo,
        true
    );
}

void desenharCampoAlarme(const EstadoUiTftPoc& estado) {
    desenharCartao(42, 35, 344, 66, false);
    desenharRotuloCampoAlarme(estado);
    desenharValorCampoAlarme(estado);
    desenharAjudaCampoAlarme(estado);
}

void desenharErroPersistenciaAlarme(const EstadoUiTftPoc& estado) {
    desenharTexto(
        estado.erroPersistenciaAlarme ? "Falha ao salvar" : "",
        100, 103, 228, 16,
        FONTE_AA_PEQUENA,
        paletaAtual.primaria,
        paletaAtual.fundo,
        true
    );
}

void desenharConfiguracaoAlarmes(const EstadoUiTftPoc& estado) {
    desenharCabecalho(estado.titulo, estado.indicadorTopoDireito);
    switch (estado.vistaAlarmes) {
        case VistaAlarmesUiTft::LISTA:
            desenharListaAlarmes(estado);
            break;
        case VistaAlarmesUiTft::EDITOR:
            desenharCampoAlarme(estado);
            break;
        case VistaAlarmesUiTft::DIAS_PERSONALIZADOS:
            desenharDiasAlarme(estado);
            break;
        case VistaAlarmesUiTft::CONFIRMAR_EXCLUSAO:
            desenharCampoAlarme(estado);
            desenharCartao(87, 45, 254, 58, true);
            desenharTexto("Excluir alarme?", 98, 49, 232, 20, FONTE_AA_NORMAL, paletaAtual.primaria, paletaAtual.superficie, true);
            desenharTexto("A: não          B: sim", 98, 74, 232, 18, FONTE_AA_PEQUENA, paletaAtual.primaria, paletaAtual.superficie, true);
            break;
        case VistaAlarmesUiTft::CONFIRMAR_SAIDA:
        case VistaAlarmesUiTft::AVISO_SALVO:
        case VistaAlarmesUiTft::EDITOR_CAMPO:
        case VistaAlarmesUiTft::DATA_UNICA:
        case VistaAlarmesUiTft::EDITAR_NOME:
        default:
            desenharCampoAlarme(estado);
            break;
    }
    if (estado.erroPersistenciaAlarme) {
        desenharErroPersistenciaAlarme(estado);
    }
    switch (estado.vistaAlarmes) {
        case VistaAlarmesUiTft::LISTA:
            desenharRodape("A: gira · entra", "B: volta");
            break;
        case VistaAlarmesUiTft::DIAS_PERSONALIZADOS:
            desenharRodape("A: gira · marca", "B: volta");
            break;
        case VistaAlarmesUiTft::EDITOR:
            desenharRodape("A: gira · entra", "B: ajusta · volta");
            break;
        default:
            desenharRodape("A: confirma", "B: cancela / volta");
            break;
    }
}

bool ehMenuHorizontal(const EstadoUiTftPoc& estado) {
    if (!estado.configuracoesEmLista) {
        return false;
    }
    return
        strcmp(estado.titulo, "Menu principal") == 0 ||
        strcmp(estado.titulo, "Configurações") == 0 ||
        strcmp(estado.titulo, "Relógio") == 0;
}

constexpr int MENU_MARGEM_HORIZONTAL = 6;
constexpr int MENU_LATERAL_LARGURA = 104;
constexpr int MENU_CENTRAL_X = 112;
constexpr int MENU_CENTRAL_LARGURA = 204;

void desenharItemLateralMenu(
    const char* texto,
    int x
) {
    if (texto == nullptr || texto[0] == '\0') {
        return;
    }
    const int ajusteAvanco = ajusteAvancoParaCaber(
        texto,
        FONTE_AA_PEQUENA,
        MENU_LATERAL_LARGURA,
        34,
        -2
    );
    desenharTextoVisivel(
        texto,
        x, 42, MENU_LATERAL_LARGURA, 34,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.fundo,
        true,
        false,
        ajusteAvanco
    );
}

void desenharConteudoMenuHorizontal(
    const EstadoUiTftPoc& estado,
    bool limparTudo = false
) {
    if (limparTudo) {
        limparConteudoTela();
    } else {
        tft.fillRect(
            0,
            ALTURA_CABECALHO,
            MENU_CENTRAL_X,
            TOPO_RODAPE - ALTURA_CABECALHO,
            paletaAtual.fundo
        );
        tft.fillRect(
            MENU_CENTRAL_X + MENU_CENTRAL_LARGURA,
            ALTURA_CABECALHO,
            TFT_LARGURA - MENU_CENTRAL_X - MENU_CENTRAL_LARGURA,
            TOPO_RODAPE - ALTURA_CABECALHO,
            paletaAtual.fundo
        );
    }

    const uint8_t quantidade = estado.quantidadeItensConfiguracoes;
    if (quantidade == 0) {
        return;
    }
    const uint8_t selecionado = min(
        estado.itemConfiguracaoSelecionado,
        static_cast<uint8_t>(quantidade - 1)
    );
    if (selecionado > 0) {
        desenharItemLateralMenu(
            estado.itensConfiguracoes[selecionado - 1].titulo,
            MENU_MARGEM_HORIZONTAL
        );
    }
    if (selecionado + 1 < quantidade) {
        desenharItemLateralMenu(
            estado.itensConfiguracoes[selecionado + 1].titulo,
            TFT_LARGURA - MENU_MARGEM_HORIZONTAL - MENU_LATERAL_LARGURA
        );
    }

    tft.fillRoundRect(
        MENU_CENTRAL_X, 31, MENU_CENTRAL_LARGURA, 75, 7,
        paletaAtual.superficie
    );
    tft.drawRoundRect(
        MENU_CENTRAL_X, 31, MENU_CENTRAL_LARGURA, 75, 7,
        paletaAtual.primaria
    );
    const char* titulo = estado.itensConfiguracoes[selecionado].titulo;
    constexpr int CONTEUDO_CENTRAL_X = MENU_CENTRAL_X + 8;
    constexpr int CONTEUDO_CENTRAL_LARGURA = MENU_CENTRAL_LARGURA - 16;
    const int ajusteAvanco = ajusteAvancoParaCaber(
        titulo,
        FONTE_AA_DESTAQUE,
        CONTEUDO_CENTRAL_LARGURA,
        34,
        -4
    );
    desenharTextoVisivel(
        titulo,
        CONTEUDO_CENTRAL_X, 43, CONTEUDO_CENTRAL_LARGURA, 34,
        FONTE_AA_DESTAQUE,
        paletaAtual.primaria,
        paletaAtual.superficie,
        true,
        false,
        ajusteAvanco
    );

    const char* complemento =
        estado.itensConfiguracoes[selecionado].valor[0] != '\0'
            ? estado.itensConfiguracoes[selecionado].valor
            : estado.itensConfiguracoes[selecionado].subtitulo;
    desenharTextoVisivel(
        complemento,
        CONTEUDO_CENTRAL_X, 78, CONTEUDO_CENTRAL_LARGURA, 16,
        FONTE_AA_PEQUENA,
        paletaAtual.secundaria,
        paletaAtual.superficie,
        true
    );
}

void desenharMenuHorizontal(const EstadoUiTftPoc& estado) {
    desenharCabecalho(estado.titulo, estado.indicadorTopoDireito);
    desenharConteudoMenuHorizontal(estado, true);
    desenharRodape(
        "A: girar · navegar",
        "A: entrar · B: voltar"
    );
}

void desenharRotuloConfiguracao(const EstadoUiTftPoc& estado) {
    desenharTexto(
        estado.rotuloConfiguracao,
        48, 39, 332, 18,
        FONTE_AA_PEQUENA,
        paletaAtual.atenuada,
        paletaAtual.fundo,
        true
    );
}

void desenharValorConfiguracao(const EstadoUiTftPoc& estado) {
    textoAuto(
        estado.valorConfiguracao,
        48, 57, 332, 36,
        paletaAtual.destaque,
        paletaAtual.fundo,
        true,
        false,
        true
    );
}

void desenharAjudaConfiguracao(const EstadoUiTftPoc& estado) {
    desenharTexto(
        estado.ajudaConfiguracao,
        20, 103, 388, 16,
        FONTE_AA_PEQUENA,
        paletaAtual.secundaria,
        paletaAtual.fundo,
        true
    );
}

void desenharCampoConfiguracao(const EstadoUiTftPoc& estado) {
    desenharCartao(34, 34, 360, 68, false);
    desenharRotuloConfiguracao(estado);
    desenharValorConfiguracao(estado);
    desenharAjudaConfiguracao(estado);
}

void desenharConfiguracoes(const EstadoUiTftPoc& estado) {
    if (ehMenuHorizontal(estado)) {
        desenharMenuHorizontal(estado);
        return;
    }
    desenharCabecalho(estado.titulo, estado.indicadorTopoDireito);
    if (estado.configuracoesEmLista) {
        desenharLista(
            estado.itensConfiguracoes,
            estado.quantidadeItensConfiguracoes,
            min(
                estado.itemConfiguracaoSelecionado,
                estado.quantidadeItensConfiguracoes > 0
                    ? static_cast<uint8_t>(
                        estado.quantidadeItensConfiguracoes - 1
                    )
                    : static_cast<uint8_t>(0)
            )
        );
        desenharRodape("A: gira · entra", "B: volta");
        return;
    }
    desenharCampoConfiguracao(estado);
    desenharRodape("A: confirma", "B: cancela");
}

uint32_t atualizarConfiguracoesParcial(
    const EstadoUiTftPoc& estado,
    const EstadoUiTftPoc& anterior
) {
    uint32_t campos = 0;
    if (
        strcmp(estado.titulo, anterior.titulo) != 0 ||
        strcmp(
            estado.indicadorTopoDireito,
            anterior.indicadorTopoDireito
        ) != 0
    ) {
        desenharCabecalho(estado.titulo, estado.indicadorTopoDireito);
        ++campos;
    }

    if (ehMenuHorizontal(estado)) {
        if (
            estado.itemConfiguracaoSelecionado !=
                anterior.itemConfiguracaoSelecionado ||
            estado.quantidadeItensConfiguracoes !=
                anterior.quantidadeItensConfiguracoes ||
            !itensListaIguais(
                estado.itensConfiguracoes,
                anterior.itensConfiguracoes,
                estado.quantidadeItensConfiguracoes
            )
        ) {
            desenharConteudoMenuHorizontal(estado);
            ++campos;
        }
        return campos;
    }

    if (estado.configuracoesEmLista) {
        campos += atualizarListaParcial(
            estado.itensConfiguracoes,
            estado.quantidadeItensConfiguracoes,
            estado.itemConfiguracaoSelecionado,
            anterior.itensConfiguracoes,
            anterior.quantidadeItensConfiguracoes,
            anterior.itemConfiguracaoSelecionado
        );
        return campos;
    }

    if (
        strcmp(
            estado.rotuloConfiguracao,
            anterior.rotuloConfiguracao
        ) != 0
    ) {
        desenharRotuloConfiguracao(estado);
        ++campos;
    }
    if (
        strcmp(estado.valorConfiguracao, anterior.valorConfiguracao) != 0
    ) {
        desenharValorConfiguracao(estado);
        ++campos;
    }
    if (
        strcmp(estado.ajudaConfiguracao, anterior.ajudaConfiguracao) != 0
    ) {
        desenharAjudaConfiguracao(estado);
        ++campos;
    }
    return campos;
}

uint32_t atualizarCoresConfiguracao(
    const EstadoUiTftPoc& estado,
    const EstadoUiTftPoc& anterior,
    bool corBaseMudou,
    bool corDestaqueMudou
) {
    uint32_t campos = 0;
    if (corBaseMudou) {
        desenharCabecalho(estado.titulo, estado.indicadorTopoDireito);
        tft.drawRoundRect(34, 34, 360, 68, 5, paletaAtual.atenuada);
        desenharRotuloConfiguracao(estado);
        desenharAjudaConfiguracao(estado);
        desenharRodape("A: confirma", "B: cancela");
        campos += 5;
    }
    if (
        corDestaqueMudou ||
        strcmp(estado.valorConfiguracao, anterior.valorConfiguracao) != 0
    ) {
        desenharValorConfiguracao(estado);
        ++campos;
    }
    return campos;
}

uint32_t atualizarConfiguracaoAlarmesParcial(
    const EstadoUiTftPoc& estado,
    const EstadoUiTftPoc& anterior
) {
    uint32_t campos = 0;
    if (
        strcmp(estado.titulo, anterior.titulo) != 0 ||
        strcmp(
            estado.indicadorTopoDireito,
            anterior.indicadorTopoDireito
        ) != 0
    ) {
        desenharCabecalho(estado.titulo, estado.indicadorTopoDireito);
        ++campos;
    }

    if (estado.vistaAlarmes == VistaAlarmesUiTft::LISTA) {
        campos += atualizarListaParcial(
            estado.itensAlarmes,
            estado.quantidadeItensAlarmes,
            estado.itemAlarmeSelecionado,
            anterior.itensAlarmes,
            anterior.quantidadeItensAlarmes,
            anterior.itemAlarmeSelecionado
        );
    } else if (
        estado.vistaAlarmes == VistaAlarmesUiTft::DIAS_PERSONALIZADOS
    ) {
        for (uint8_t dia = 0; dia < 7; ++dia) {
            const uint8_t mascara = static_cast<uint8_t>(1U << dia);
            if (
                dia == estado.diaSelecionadoAlarme ||
                dia == anterior.diaSelecionadoAlarme ||
                (estado.mascaraDiasAlarme & mascara) !=
                    (anterior.mascaraDiasAlarme & mascara)
            ) {
                desenharDiaAlarme(estado, dia);
                ++campos;
            }
        }
        if (
            strcmp(estado.ajudaCampoAlarme, anterior.ajudaCampoAlarme) != 0
        ) {
            desenharAjudaDiasAlarme(estado);
            ++campos;
        }
    } else if (
        estado.vistaAlarmes != VistaAlarmesUiTft::CONFIRMAR_EXCLUSAO
    ) {
        if (
            strcmp(
                estado.rotuloCampoAlarme,
                anterior.rotuloCampoAlarme
            ) != 0
        ) {
            desenharRotuloCampoAlarme(estado);
            ++campos;
        }
        if (
            strcmp(estado.valorCampoAlarme, anterior.valorCampoAlarme) != 0
        ) {
            desenharValorCampoAlarme(estado);
            ++campos;
        }
        if (
            strcmp(estado.ajudaCampoAlarme, anterior.ajudaCampoAlarme) != 0
        ) {
            desenharAjudaCampoAlarme(estado);
            ++campos;
        }
    }

    if (
        estado.erroPersistenciaAlarme != anterior.erroPersistenciaAlarme
    ) {
        if (estado.erroPersistenciaAlarme) {
            desenharErroPersistenciaAlarme(estado);
        } else if (
            estado.vistaAlarmes == VistaAlarmesUiTft::DIAS_PERSONALIZADOS
        ) {
            desenharAjudaDiasAlarme(estado);
        } else if (estado.vistaAlarmes == VistaAlarmesUiTft::LISTA) {
            desenharErroPersistenciaAlarme(estado);
        } else {
            desenharAjudaCampoAlarme(estado);
        }
        ++campos;
    }
    return campos;
}

void desenharEstado(const EstadoUiTftPoc& estado) {
    switch (estado.tela) {
        case TelaUiTftPoc::CONFIGURACAO_WIFI:
            desenharWifi(estado);
            break;
        case TelaUiTftPoc::RADIO_WEB:
            desenharRadioWeb(estado);
            break;
        case TelaUiTftPoc::RADIO_FM:
            desenharRadioFm(estado);
            break;
        case TelaUiTftPoc::RELOGIO:
            desenharRelogio(estado);
            break;
        case TelaUiTftPoc::ALARME:
            desenharAlarmeAtivo(estado);
            break;
        case TelaUiTftPoc::CONFIGURACAO_ALARMES:
            desenharConfiguracaoAlarmes(estado);
            break;
        case TelaUiTftPoc::CONFIGURACOES:
            desenharConfiguracoes(estado);
            break;
        case TelaUiTftPoc::MENSAGEM:
        default:
            desenharMensagem(estado);
            break;
    }
}

void desenharSplash() {
    tft.fillScreen(0x0000);
    PaletaUiTft paleta = paletaUiTftPadrao();
    for (uint8_t indice = 0; indice < 3; ++indice) {
        const int x = 34 + indice * 30;
        tft.drawRoundRect(x, 24, 24, 37, 5, paleta.primaria);
        char digito[2] = {static_cast<char>('1' + indice), '\0'};
        desenharTexto(digito, x + 2, 30, 20, 24, FONTE_AA_NORMAL, paleta.primaria, paleta.fundo, true);
    }
    tft.drawRoundRect(27, 58, 98, 20, 4, paleta.primaria);
    tft.drawCircle(42, 68, 4, paleta.primaria);
    tft.drawCircle(110, 68, 4, paleta.primaria);
    tft.drawFastHLine(56, 64, 40, paleta.primaria);
    tft.drawFastHLine(56, 69, 40, paleta.primaria);
    desenharTexto("Rádio Nixie", 145, 29, 255, 38, FONTE_AA_DESTAQUE, paleta.primaria, paleta.fundo, true);
    desenharTexto("NV3007 · Inicializando módulos", 145, 70, 255, 20, FONTE_AA_PEQUENA, paleta.secundaria, paleta.fundo, true);
    tft.drawFastHLine(28, 108, 372, paleta.primaria);
}

}  // namespace

bool iniciarUiTftPoc() {
    const uint32_t heapAntes = ESP.getFreeHeap();
    const uint32_t psramAntes = ESP.getFreePsram();
    Serial.println("NV3007: preparando backlight GPIO46.");
    iniciarBacklight();
    Serial.printf(
        "NV3007: iniciando painel 142x428 a %lu Hz.\n",
        static_cast<unsigned long>(FREQUENCIA_SPI_TFT_HZ)
    );
    Serial.flush();
    const bool iniciou = tft.begin(FREQUENCIA_SPI_TFT_HZ);
    Serial.printf("NV3007: tft.begin=%s.\n", iniciou ? "OK" : "FALHA");
    Serial.flush();
    if (!iniciou) {
        disponivel = false;
        metricas.disponivel = false;
        aplicarBacklight(0, false);
        return false;
    }

    // Repete explicitamente a mesma sequencia do exemplo validado no painel.
    // begin() ja aplica a rotacao do construtor, mas esta chamada tambem
    // restabelece offsets e MADCTL antes das preferencias de cor.
    tft.setRotation(1);
    tft.invertDisplay(TFT_CORES_INVERTIDAS);
    tft.setTextWrap(false);
    disponivel =
        tft.width() == TFT_LARGURA && tft.height() == TFT_ALTURA;
    metricas.disponivel = disponivel;
    metricas.variacaoHeapBytes =
        static_cast<int32_t>(ESP.getFreeHeap()) -
        static_cast<int32_t>(heapAntes);
    metricas.variacaoPsramBytes =
        static_cast<int32_t>(ESP.getFreePsram()) -
        static_cast<int32_t>(psramAntes);
    if (disponivel) {
        Serial.println("NV3007: desenhando splash.");
        Serial.flush();
        desenharSplash();
        Serial.println("NV3007: splash concluida.");
        Serial.flush();
    }
    Serial.printf(
        "TFT NV3007 2.79: %s, %dx%d, SPI %lu Hz, heap %+ld bytes, "
        "PSRAM %+ld bytes.\n",
        disponivel ? "iniciado" : "falha/dimensoes inesperadas",
        tft.width(),
        tft.height(),
        static_cast<unsigned long>(FREQUENCIA_SPI_TFT_HZ),
        static_cast<long>(metricas.variacaoHeapBytes),
        static_cast<long>(metricas.variacaoPsramBytes)
    );
    return disponivel;
}

void processarUiTftPoc(const EstadoUiTftPoc& estado) {
    if (!disponivel) {
        return;
    }

    const bool corBaseMudou =
        estado.corBaseVerde6 != corBaseVerde6Aplicada;
    const bool corDestaqueMudou =
        estado.corDestaqueVerde6 != corDestaqueVerde6Aplicada;
    const bool coresMudaram = corBaseMudou || corDestaqueMudou;
    if (coresMudaram) {
        corBaseVerde6Aplicada = estado.corBaseVerde6;
        corDestaqueVerde6Aplicada = estado.corDestaqueVerde6;
        paletaAtual = criarPaletaUiTft(
            corBaseVerde6Aplicada,
            corDestaqueVerde6Aplicada
        );
    }

    const bool inversaoMudou =
        estado.coresInvertidas != coresInvertidasAplicadas;
    if (inversaoMudou) {
        tft.invertDisplay(estado.coresInvertidas);
        coresInvertidasAplicadas = estado.coresInvertidas;
    }

    const bool acordando = !tftLigadoAplicado && estado.tftLigado;
    const bool backlightMudou =
        !possuiEstadoAnterior ||
        estado.tftLigado != tftLigadoAplicado ||
        estado.brilhoTftPercentual != brilhoTftAplicado;
    if (backlightMudou && !acordando) {
        aplicarBacklight(estado.brilhoTftPercentual, estado.tftLigado);
        tftLigadoAplicado = estado.tftLigado;
        brilhoTftAplicado = estado.brilhoTftPercentual;
    }
    if (!estado.tftLigado) {
        estadoAnterior = estado;
        possuiEstadoAnterior = true;
        return;
    }

    if (
        possuiEstadoAnterior &&
        !acordando &&
        estado.revisao == estadoAnterior.revisao
    ) {
        return;
    }

    const bool podeAtualizarParcial =
        possuiEstadoAnterior &&
        !acordando &&
        !coresMudaram;
    const bool atualizacaoParcialFm =
        podeAtualizarParcial &&
        estado.tela == TelaUiTftPoc::RADIO_FM &&
        estadoAnterior.tela == TelaUiTftPoc::RADIO_FM;
    const bool atualizacaoParcialWeb =
        podeAtualizarParcial &&
        estado.tela == TelaUiTftPoc::RADIO_WEB &&
        estadoAnterior.tela == TelaUiTftPoc::RADIO_WEB;
    const bool atualizacaoParcialRelogio =
        podeAtualizarParcial &&
        estado.tela == TelaUiTftPoc::RELOGIO &&
        estadoAnterior.tela == TelaUiTftPoc::RELOGIO;
    const bool atualizacaoParcialAlarmes =
        podeAtualizarParcial &&
        estado.tela == TelaUiTftPoc::CONFIGURACAO_ALARMES &&
        estadoAnterior.tela == TelaUiTftPoc::CONFIGURACAO_ALARMES &&
        estado.vistaAlarmes == estadoAnterior.vistaAlarmes;
    const bool atualizacaoParcialConfiguracoes =
        podeAtualizarParcial &&
        estado.tela == TelaUiTftPoc::CONFIGURACOES &&
        estadoAnterior.tela == TelaUiTftPoc::CONFIGURACOES &&
        estado.configuracoesEmLista ==
            estadoAnterior.configuracoesEmLista &&
        ehMenuHorizontal(estado) == ehMenuHorizontal(estadoAnterior);

    const bool composicaoAlarmesMudou =
        possuiEstadoAnterior &&
        !acordando &&
        estado.tela == TelaUiTftPoc::CONFIGURACAO_ALARMES &&
        estadoAnterior.tela == TelaUiTftPoc::CONFIGURACAO_ALARMES &&
        estado.vistaAlarmes != estadoAnterior.vistaAlarmes;
    const bool composicaoConfiguracoesMudou =
        possuiEstadoAnterior &&
        !acordando &&
        estado.tela == TelaUiTftPoc::CONFIGURACOES &&
        estadoAnterior.tela == TelaUiTftPoc::CONFIGURACOES &&
        (
            estado.configuracoesEmLista != estadoAnterior.configuracoesEmLista ||
            ehMenuHorizontal(estado) != ehMenuHorizontal(estadoAnterior) ||
            (
                estado.configuracoesEmLista &&
                estado.quantidadeItensConfiguracoes !=
                    estadoAnterior.quantidadeItensConfiguracoes
            )
        );
    const bool telaInteiraMudou =
        !possuiEstadoAnterior ||
        acordando ||
        estado.tela != estadoAnterior.tela;
    const bool redesenharCores =
        possuiEstadoAnterior &&
        !acordando &&
        coresMudaram &&
        estado.tela == estadoAnterior.tela &&
        !composicaoAlarmesMudou &&
        !composicaoConfiguracoesMudou;
    const uint32_t inicioUs = micros();
    uint32_t camposRedesenhados = 0;
    if (composicaoAlarmesMudou) {
        limparConteudoTela();
        desenharConfiguracaoAlarmes(estado);
        camposRedesenhados = 1;
    } else if (composicaoConfiguracoesMudou) {
        limparConteudoTela();
        desenharConfiguracoes(estado);
        camposRedesenhados = 1;
    } else if (redesenharCores) {
        if (
            estado.tela == TelaUiTftPoc::CONFIGURACOES &&
            !estado.configuracoesEmLista
        ) {
            camposRedesenhados = atualizarCoresConfiguracao(
                estado,
                estadoAnterior,
                corBaseMudou,
                corDestaqueMudou
            );
        } else {
            desenharEstado(estado);
            camposRedesenhados = 1;
        }
    } else if (atualizacaoParcialFm) {
        camposRedesenhados = atualizarRadioFmParcial(estado, estadoAnterior);
    } else if (atualizacaoParcialWeb) {
        camposRedesenhados = atualizarRadioWebParcial(estado, estadoAnterior);
    } else if (atualizacaoParcialRelogio) {
        camposRedesenhados = atualizarRelogioParcial(estado, estadoAnterior);
    } else if (atualizacaoParcialAlarmes) {
        camposRedesenhados = atualizarConfiguracaoAlarmesParcial(
            estado,
            estadoAnterior
        );
    } else if (atualizacaoParcialConfiguracoes) {
        camposRedesenhados = atualizarConfiguracoesParcial(
            estado,
            estadoAnterior
        );
    } else {
        if (telaInteiraMudou) {
            tft.fillScreen(paletaAtual.fundo);
        }
        desenharEstado(estado);
        camposRedesenhados = 1;
    }
    if (acordando) {
        aplicarBacklight(estado.brilhoTftPercentual, true);
        tftLigadoAplicado = true;
        brilhoTftAplicado = estado.brilhoTftPercentual;
    }
    const uint32_t fimUs = micros();
    const uint32_t duracaoUs = fimUs - inicioUs;
    metricas.atualizacoes++;
    metricas.camposRedesenhados += camposRedesenhados;
    metricas.duracaoUltimaUs = duracaoUs;
    metricas.duracaoMaximaUs = max(metricas.duracaoMaximaUs, duracaoUs);
    somaDuracoesUs += duracaoUs;
    metricas.duracaoMediaUs = static_cast<uint32_t>(
        somaDuracoesUs / metricas.atualizacoes
    );
    metricas.latenciaUltimaMs =
        estado.momentoAlteracaoMs == 0
            ? 0
            : millis() - estado.momentoAlteracaoMs;

    if (
        estado.tela == TelaUiTftPoc::RADIO_FM &&
        camposRedesenhados > 0 &&
        estado.sequenciaEventoEncoderFm != 0
    ) {
        if (
            estado.fmBuscando &&
            estado.sequenciaEventoEncoderFm !=
                ultimaSequenciaBuscandoMedida
        ) {
            ultimaSequenciaBuscandoMedida =
                estado.sequenciaEventoEncoderFm;
            registrarAmostraLatencia(
                historicoBuscando,
                fimUs - estado.momentoEventoEncoderFmUs,
                metricas.latenciaBuscandoUltimaUs,
                metricas.latenciaBuscandoMaximaUs,
                metricas.latenciaBuscandoP95Us,
                metricas.amostrasLatenciaBuscando
            );
        }
        if (
            estado.fmBuscaConcluida &&
            estado.sequenciaEventoEncoderFm !=
                ultimaSequenciaResultadoMedida
        ) {
            ultimaSequenciaResultadoMedida =
                estado.sequenciaEventoEncoderFm;
            registrarAmostraLatencia(
                historicoResultado,
                fimUs - estado.momentoEventoEncoderFmUs,
                metricas.latenciaResultadoUltimaUs,
                metricas.latenciaResultadoMaximaUs,
                metricas.latenciaResultadoP95Us,
                metricas.amostrasLatenciaResultado
            );
        }
    }
    if (
        estado.tela == TelaUiTftPoc::CONFIGURACAO_ALARMES &&
        camposRedesenhados > 0 &&
        estado.sequenciaEventoEncoderAlarme != 0 &&
        estado.sequenciaEventoEncoderAlarme !=
            ultimaSequenciaAlarmesMedida
    ) {
        ultimaSequenciaAlarmesMedida =
            estado.sequenciaEventoEncoderAlarme;
        registrarAmostraLatencia(
            historicoAlarmes,
            fimUs - estado.momentoEventoEncoderAlarmeUs,
            metricas.latenciaAlarmesUltimaUs,
            metricas.latenciaAlarmesMaximaUs,
            metricas.latenciaAlarmesP95Us,
            metricas.amostrasLatenciaAlarmes
        );
    }
    estadoAnterior = estado;
    possuiEstadoAnterior = true;
}

MetricasUiTftPoc obterMetricasUiTftPoc() {
    return metricas;
}

#endif
