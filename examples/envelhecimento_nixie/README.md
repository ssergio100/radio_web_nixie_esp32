# Envelhecimento de Nixies sem multiplexação

Projeto PlatformIO independente para envelhecer as quatro válvulas Nixie do
relógio. Uma única válvula fica ligada por vez: o programa percorre as quatro,
mostrando os dígitos de 0 a 9 em sequência, com 100 ms por dígito.

A troca de dígito desliga a válvula antes de alterar o BCD, aguarda a
estabilização do decodificador K155ID1 e só então religa a válvula. Isso evita
que um cátodo errado acenda durante a transição.

Ligação usada:

- BCD A/B/C/D: GPIO4/6/7/5 (pesos 1, 2, 4 e 8);
- Válvulas 1/2/3/4: GPIO14/13/12/11, ativas em HIGH;
- Ordem física: unidade de minuto, dezena de minuto, unidade de hora e dezena
  de hora.

Se quiser envelhecer apenas uma válvula, altere no topo de `src/main.cpp`:

```cpp
constexpr bool USAR_SOMENTE_NIXIE_FIXA = true;
constexpr uint8_t NIXIE_FIXA = 0;  // 0 a 3
```

O monitor serial informa a cada transição qual Nixie e qual dígito estão acesos.

## Compilar e executar

```sh
pio run
pio run --target upload
pio device monitor
```

Monitor serial: 115200 baud.
