#include "src/render/google_weather_v4.h"

#include <cstring>
#include <FFat.h>
#include <esp_heap_caps.h>
#include <esp_rom_crc.h>

namespace {

#include "google_weather_v4_assets.inc"
#include "weather_unknown_a8.inc"

static_assert(sizeof(MASCARA_DESCONHECIDO) == LARGURA_GOOGLE_WEATHER_V4 * ALTURA_GOOGLE_WEATHER_V4);

static_assert(sizeof(ICONES_V4) / sizeof(*ICONES_V4) == static_cast<size_t>(IconeGoogleV4::QUANTIDADE));
static_assert(sizeof(NOMES_V4) / sizeof(*NOMES_V4) == static_cast<size_t>(IconeGoogleV4::QUANTIDADE));

struct EntradaIconeGrande {
    uint32_t offset;
    uint32_t tamanho;
    uint32_t crc;
};

#include "google_weather_v4_large.inc"
static_assert(sizeof(ICONES_V4_GRANDES) / sizeof(*ICONES_V4_GRANDES) ==
    static_cast<size_t>(IconeGoogleV4::QUANTIDADE));

constexpr uint32_t capacidadeCacheIconeGrande() {
    uint32_t tamanho = 0;
    for (const auto& entrada : ICONES_V4_GRANDES) {
        if (entrada.tamanho > tamanho) tamanho = entrada.tamanho;
    }
    return tamanho;
}

struct PixelPremultiplicado {
    int alfa;
    int vermelho;
    int verde;
    int azul;
};

uint8_t lerByte(const uint8_t*& dados) {
    return pgm_read_byte(dados++);
}

uint16_t lerUint16(const uint8_t* dados) {
    return static_cast<uint16_t>(pgm_read_byte(dados)) |
        (static_cast<uint16_t>(pgm_read_byte(dados + 1)) << 8);
}

PixelPremultiplicado lerPixel(const uint8_t*& dados, int alfa) {
    return {alfa, lerByte(dados), lerByte(dados), lerByte(dados)};
}

int tonalizar(int luminancia, int alfa, int alvo) {
    // A cor escolhida é a referência de meio-tom. A contribuição de luminância
    // mantém variação mesmo com preto/branco puros como referências.
    const int diferenca = luminancia * 255 - alfa * 128;
    const int tom = diferenca < 0
        ? (alvo * luminancia + 64) / 128
        : (alvo * alfa + (255 - alvo) * diferenca / 127 + 127) / 255;
    return (9 * tom + luminancia + 5) / 10;
}

PixelPremultiplicado aplicarCor(PixelPremultiplicado pixel, uint32_t cor) {
    if (cor == COR_ORIGINAL_V4) {
        return pixel;
    }
    const int luminancia = min(pixel.alfa,
        (54 * pixel.vermelho + 183 * pixel.verde + 19 * pixel.azul + 128) / 256);
    pixel.vermelho = tonalizar(luminancia, pixel.alfa, (cor >> 16) & 255);
    pixel.verde = tonalizar(luminancia, pixel.alfa, (cor >> 8) & 255);
    pixel.azul = tonalizar(luminancia, pixel.alfa, cor & 255);
    return pixel;
}

PixelPremultiplicado lerCorIcone(const uint8_t*& dados, int alfa, const AparenciaIconesClima& tema, bool personalizado) {
    auto original = lerPixel(dados, alfa);
    unsigned cores = lerByte(dados);
    if (!personalizado) {
        // Após o original há quatro bytes para cada contribuição, exceto a última.
        dados += 4 * (__builtin_popcount(cores) - 1);
        return original;
    }
    PixelPremultiplicado resultado{alfa, 0, 0, 0};
    auto restante = original;
    while (cores != 0) {
        const unsigned papel = __builtin_ctz(cores);
        cores &= cores - 1;
        auto parte = restante;
        if (cores != 0) {
            const int cobertura = lerByte(dados);
            parte = lerPixel(dados, cobertura);
            restante.alfa -= parte.alfa;
            restante.vermelho -= parte.vermelho;
            restante.verde -= parte.verde;
            restante.azul -= parte.azul;
        }
        if (papel != 0) {
            parte = aplicarCor(parte, tema.coresV4[papel - 1]);
        }
        resultado.vermelho += parte.vermelho;
        resultado.verde += parte.verde;
        resultado.azul += parte.azul;
    }
    return resultado;
}

} // namespace

const char* nomeIconeGoogleV4(IconeGoogleV4 icone) {
    return icone == IconeGoogleV4::DESCONHECIDO ? "unknown" : NOMES_V4[static_cast<size_t>(icone)];
}

const uint8_t* carregarIconeGoogleV4Grande(IconeGoogleV4 icone) {
    if (icone == IconeGoogleV4::DESCONHECIDO) {
        return nullptr;
    }
    static uint8_t* cache = nullptr;
    static IconeGoogleV4 ultimo = IconeGoogleV4::QUANTIDADE;
    static bool valido = false;
    static uint32_t ultimaTentativa = 0;
    if (icone == ultimo && (valido || millis() - ultimaTentativa < 5000)) {
        return valido ? cache : nullptr;
    }

    ultimaTentativa = millis();
    ultimo = icone;
    valido = false;
    const auto& entrada = ICONES_V4_GRANDES[static_cast<size_t>(icone)];
    File arquivo = FFat.open("/weather_v4_64.bin", FILE_READ);
    if (!arquivo || arquivo.size() < entrada.offset + entrada.tamanho || !arquivo.seek(entrada.offset)) {
        return nullptr;
    }
    if (cache == nullptr) {
        cache = static_cast<uint8_t*>(heap_caps_malloc(capacidadeCacheIconeGrande(),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    }
    valido = cache != nullptr && arquivo.read(cache, entrada.tamanho) == entrada.tamanho &&
        esp_rom_crc32_le(0, cache, entrada.tamanho) == entrada.crc;
    return valido ? cache : nullptr;
}

PintorGoogleV4::PintorGoogleV4(IconeGoogleV4 icone, const uint8_t* grande)
    : dicionario(icone == IconeGoogleV4::DESCONHECIDO ? nullptr :
          (grande != nullptr ? grande : ICONES_V4[static_cast<size_t>(icone)]) + 2),
      linhas(dicionario != nullptr ? dicionario + lerUint16(dicionario - 2) : nullptr),
      largura(grande != nullptr ? TAMANHO_GOOGLE_V4_AGORA : LARGURA_GOOGLE_WEATHER_V4),
      altura(grande != nullptr ? TAMANHO_GOOGLE_V4_AGORA : ALTURA_GOOGLE_WEATHER_V4) {}

void PintorGoogleV4::comporLinha(
    uint8_t linha, uint16_t* destino, uint16_t fundo, const AparenciaIconesClima& tema, bool atenuado
) const {
    for (uint8_t x = 0; x < largura; ++x) {
        destino[x] = fundo;
    }
    if (linhas == nullptr) {
        constexpr uint16_t tinta = corRgb565(0xD9CFB7U);
        const auto* mascara = MASCARA_DESCONHECIDO + linha * largura;
        const auto compor = [atenuado](int base, int cor, int alfa, int deslocamento) {
            if (atenuado) {
                cor = (base * 8 + cor * 7 + 7) / 15;
            }
            return (((base << deslocamento) * (255 - alfa) +
                (cor << deslocamento) * alfa + 127) / 255) >> deslocamento;
        };
        for (uint8_t x = 0; x < largura; ++x) {
            const int alfa = mascara[x];
            const int r = compor(fundo >> 11, tinta >> 11, alfa, 3);
            const int g = compor((fundo >> 5) & 63, (tinta >> 5) & 63, alfa, 2);
            const int b = compor(fundo & 31, tinta & 31, alfa, 3);
            destino[x] = (r << 11) | (g << 5) | b;
        }
        return;
    }
    const uint8_t* dados = linhas + 2 * altura + lerUint16(linhas + 2 * linha);
    const uint8_t inicio = lerByte(dados);
    const uint8_t quantidade = lerByte(dados);
    const int fundoR = ((fundo >> 11) & 31) * 255 / 31;
    const int fundoG = ((fundo >> 5) & 63) * 255 / 63;
    const int fundoB = (fundo & 31) * 255 / 31;

    bool personalizado = false;
    for (uint32_t cor : tema.coresV4) {
        personalizado |= cor != COR_ORIGINAL_V4;
    }
    for (uint8_t x = inicio; x < inicio + quantidade; ++x) {
        const uint8_t referencia = lerByte(dados);
        const bool literal = referencia == 255;
        const uint8_t* registro = literal ? dados : dicionario + lerUint16(dicionario + 2 * referencia);
        const int alfa = lerByte(registro);
        if (alfa == 0) {
            if (literal) dados = registro;
            continue;
        }
        const auto pixel = lerCorIcone(registro, alfa, tema, personalizado);
        if (literal) dados = registro;
        const int opacidade = atenuado ? 119 : 255;
        const int cobertura = (pixel.alfa * opacidade + 127) / 255;
        const auto misturar = [cobertura, opacidade](int valor, int base) {
            return min(255, (valor * opacidade + base * (255 - cobertura) + 127) / 255);
        };
        destino[x] = static_cast<uint16_t>((misturar(pixel.vermelho, fundoR) >> 3) << 11) |
            static_cast<uint16_t>((misturar(pixel.verde, fundoG) >> 2) << 5) |
            static_cast<uint16_t>(misturar(pixel.azul, fundoB) >> 3);
    }
}
