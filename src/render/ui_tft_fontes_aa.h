#ifndef UI_TFT_FONTES_AA_H
#define UI_TFT_FONTES_AA_H

#include <Arduino.h>

struct GlifoFonteAa {
    uint16_t codigo;
    uint32_t offset;
    uint8_t largura;
    uint8_t altura;
    uint8_t avanco;
    int8_t deslocamentoX;
    int8_t deslocamentoY;
};

struct FonteAa {
    const uint8_t* bitmap;
    const GlifoFonteAa* glifos;
    uint16_t quantidadeGlifos;
    uint8_t ascendente;
    uint8_t descendente;
};

extern const FonteAa FONTE_AA_PEQUENA;
extern const FonteAa FONTE_AA_PEQUENA_MEDIUM;
extern const FonteAa FONTE_AA_NORMAL;
extern const FonteAa FONTE_AA_DESTAQUE;
extern const FonteAa FONTE_AA_FREQUENCIA;
extern const FonteAa FONTE_AA_RELOGIO_13;
extern const FonteAa FONTE_AA_RELOGIO_13_MEDIUM;
extern const FonteAa FONTE_AA_RELOGIO_14;
extern const FonteAa FONTE_AA_RELOGIO_14_MEDIUM;
extern const FonteAa FONTE_AA_RELOGIO_15;
extern const FonteAa FONTE_AA_RELOGIO_15_MEDIUM;
extern const FonteAa FONTE_AA_SEGUNDOS_RELOGIO;
extern const FonteAa FONTE_AA_RELOGIO;
extern const FonteAa FONTE_AA_VALOR;
extern const FonteAa FONTE_AA_FREQUENCIA_PESO500;
extern const FonteAa FONTE_AA_FREQUENCIA_PESO600;
extern const FonteAa FONTE_AA_FREQUENCIA_PESO700;
extern const FonteAa FONTE_AA_SEGUNDOS_RELOGIO_PESO500;
extern const FonteAa FONTE_AA_SEGUNDOS_RELOGIO_PESO600;
extern const FonteAa FONTE_AA_SEGUNDOS_RELOGIO_PESO700;
extern const FonteAa FONTE_AA_PEQUENA_PESO600;
extern const FonteAa FONTE_AA_PEQUENA_PESO700;
extern const FonteAa FONTE_AA_RELOGIO_13_PESO600;
extern const FonteAa FONTE_AA_RELOGIO_13_PESO700;
extern const FonteAa FONTE_AA_RELOGIO_14_PESO600;
extern const FonteAa FONTE_AA_RELOGIO_14_PESO700;
extern const FonteAa FONTE_AA_RELOGIO_15_PESO600;
extern const FonteAa FONTE_AA_RELOGIO_15_PESO700;

extern const FonteAa FONTE_AA_NOTO_21_PESO400;
extern const FonteAa FONTE_AA_NOTO_21_PESO500;
extern const FonteAa FONTE_AA_NOTO_21_PESO600;
extern const FonteAa FONTE_AA_NOTO_21_PESO700;
extern const FonteAa FONTE_AA_NOTO_44_PESO400;
extern const FonteAa FONTE_AA_NOTO_44_PESO500;
extern const FonteAa FONTE_AA_NOTO_44_PESO600;
extern const FonteAa FONTE_AA_NOTO_44_PESO700;
extern const FonteAa FONTE_AA_NOTO_50_PESO400;
extern const FonteAa FONTE_AA_NOTO_50_PESO500;
extern const FonteAa FONTE_AA_NOTO_50_PESO600;
extern const FonteAa FONTE_AA_NOTO_50_PESO700;
extern const FonteAa FONTE_AA_NOTO_56_PESO400;
extern const FonteAa FONTE_AA_NOTO_56_PESO500;
extern const FonteAa FONTE_AA_NOTO_56_PESO600;
extern const FonteAa FONTE_AA_NOTO_56_PESO700;
extern const FonteAa FONTE_AA_ORBITRON_21_PESO400;
extern const FonteAa FONTE_AA_ORBITRON_21_PESO500;
extern const FonteAa FONTE_AA_ORBITRON_21_PESO600;
extern const FonteAa FONTE_AA_ORBITRON_21_PESO700;
extern const FonteAa FONTE_AA_ORBITRON_32_PESO400;
extern const FonteAa FONTE_AA_ORBITRON_32_PESO500;
extern const FonteAa FONTE_AA_ORBITRON_32_PESO600;
extern const FonteAa FONTE_AA_ORBITRON_32_PESO700;
extern const FonteAa FONTE_AA_ORBITRON_36_PESO400;
extern const FonteAa FONTE_AA_ORBITRON_36_PESO500;
extern const FonteAa FONTE_AA_ORBITRON_36_PESO600;
extern const FonteAa FONTE_AA_ORBITRON_36_PESO700;
extern const FonteAa FONTE_AA_ORBITRON_38_PESO400;
extern const FonteAa FONTE_AA_ORBITRON_38_PESO500;
extern const FonteAa FONTE_AA_ORBITRON_38_PESO600;
extern const FonteAa FONTE_AA_ORBITRON_38_PESO700;
extern const FonteAa FONTE_AA_ORBITRON_40_PESO400;
extern const FonteAa FONTE_AA_ORBITRON_40_PESO500;
extern const FonteAa FONTE_AA_ORBITRON_40_PESO600;
extern const FonteAa FONTE_AA_ORBITRON_40_PESO700;
extern const FonteAa FONTE_AA_ORBITRON_53_PESO400;
extern const FonteAa FONTE_AA_ORBITRON_53_PESO500;
extern const FonteAa FONTE_AA_ORBITRON_53_PESO600;
extern const FonteAa FONTE_AA_ORBITRON_53_PESO700;

#endif
