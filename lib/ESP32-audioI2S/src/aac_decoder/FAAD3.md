# FAAD3 no rádio

A pasta `faad3` contém a versão 3.1.2 do [projeto oficial](https://github.com/FreewareAdvancedAudio/faac/tree/5f67c5ab9e031f4a98f4c721a9ece6b3e5cc419b), sob LGPL-2.1 ou posterior. A licença acompanha o código em `faad3/COPYING`. A integração local foi feita em 31/12/2026. O firmware usa apenas os fontes locais.

## Origem e alterações

- A lista de fontes C corresponde a `libfaad/meson.build` com SBR e PS, sem USAC ou uniDRC, mais `fft.c`, `sbr_tables.c` e `sfb_tables.c` de `common`. Os cabeçalhos de `libfaad`, `common` e `include/faad3.h` estão na mesma pasta.
- Cada fonte C inclui `radio_config.h` antes dos cabeçalhos originais. Ele limita a saída a dois canais, desabilita downmix multicanal, seleciona tabelas constantes e reserva o estado dinâmico na PSRAM. A pilha estática da tarefa de áudio usa 12 KiB internos inclusive durante a reprodução MP3.
- Em `decoder.c`, o include de USAC está condicionado ao recurso e o leitor RAW limita o consumo ao primeiro ID_END alinhado ao próximo byte. O leitor M4A da biblioteca entrega várias unidades AAC-LC no mesmo bloco. ADTS usa o tamanho de quadro do cabeçalho.
- O adaptador em `aac_decoder.cpp` solicita PCM16 e usa o formato resolvido pelo FAAD3. O bloco PCM16 comporta 2048 amostras por canal. O rádio mantém o caminho estéreo PCM32 para VU, ganho e I2S. O decodificador atende AAC-LC e HE-AAC v1/v2. Arquivos M4A dependem de uma configuração AAC-LC compatível com o leitor existente. Não há suporte a Main, SSR, LTP ou xHE-AAC nesta configuração.

## Validação no equipamento

Comparar a mesma emissora, tema e VU após estabilizar o buffer, por várias janelas de 10 segundos. Conferir o consumo de decodificação, a RAM livre, os canais, a frequência de saída e a presença de estalos. Verificar trocas entre AAC-LC, HE-AAC e MP3 e reprodução de M4A. O ponto de comparação com o FAAD2 é o commit `4b8a39c`.
