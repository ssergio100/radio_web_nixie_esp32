#include "../minecraft_clock_renderer.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <string>
#include <vector>

namespace {

struct Imagem {
    std::vector<uint16_t> pixels;

    Imagem()
        : pixels(
            MinecraftClock::LARGURA * MinecraftClock::ALTURA,
            uint16_t{0}
        ) {}
};

void preencherRetangulo(
    void* contexto,
    int16_t x,
    int16_t y,
    int16_t largura,
    int16_t altura,
    uint16_t cor
) {
    Imagem& imagem = *static_cast<Imagem*>(contexto);
    for (int16_t py = y; py < y + altura; ++py) {
        if (py < 0 || py >= MinecraftClock::ALTURA) {
            continue;
        }
        for (int16_t px = x; px < x + largura; ++px) {
            if (px < 0 || px >= MinecraftClock::LARGURA) {
                continue;
            }
            imagem.pixels[
                static_cast<size_t>(py) * MinecraftClock::LARGURA + px
            ] = cor;
        }
    }
}

bool salvarPpm(const std::string& caminho, const Imagem& imagem) {
    FILE* arquivo = fopen(caminho.c_str(), "wb");
    if (arquivo == nullptr) {
        return false;
    }
    fprintf(
        arquivo,
        "P6\n%d %d\n255\n",
        MinecraftClock::LARGURA,
        MinecraftClock::ALTURA
    );
    for (uint16_t cor : imagem.pixels) {
        const uint8_t rgb[3] = {
            static_cast<uint8_t>(((cor >> 11) & 0x1F) * 255 / 31),
            static_cast<uint8_t>(((cor >> 5) & 0x3F) * 255 / 63),
            static_cast<uint8_t>((cor & 0x1F) * 255 / 31)
        };
        fwrite(rgb, sizeof(rgb), 1, arquivo);
    }
    fclose(arquivo);
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        fprintf(stderr, "uso: %s DIRETORIO_SAIDA HORA\n", argv[0]);
        return 2;
    }

    const int hora = atoi(argv[2]);
    if (hora < 0 || hora > 23) {
        fprintf(stderr, "hora invalida: %s\n", argv[2]);
        return 2;
    }

    Imagem imagem;
    MinecraftClock::Superficie superficie;
    superficie.contexto = &imagem;
    superficie.preencherRetangulo = preencherRetangulo;

    MinecraftClock::Dados dados;
    dados.hora = static_cast<uint8_t>(hora);
    dados.dataValida = true;
    dados.diaSemana = 2;
    dados.diaMes = 10;
    dados.climaValido = true;
    dados.temperaturaC = 25;
    dados.umidade = 65;

    const MinecraftClock::Resultado resultado =
        MinecraftClock::renderizar(dados, superficie);

    char nome[64];
    snprintf(nome, sizeof(nome), "relogio_%02dh.ppm", hora);
    const std::string caminho = std::string(argv[1]) + "/" + nome;
    if (!salvarPpm(caminho, imagem)) {
        fprintf(stderr, "nao foi possivel salvar %s\n", caminho.c_str());
        return 1;
    }

    printf(
        "%s: angulo=%.2f, retangulos=%lu\n",
        caminho.c_str(),
        resultado.anguloGraus,
        static_cast<unsigned long>(resultado.retangulos)
    );
    return 0;
}
