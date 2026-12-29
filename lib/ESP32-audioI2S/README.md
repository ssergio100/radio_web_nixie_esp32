# ESP32-audioI2S no rádio

Código da versão 3.4.7, baseado no [commit original](https://github.com/schreibfaul1/ESP32-audioI2S/tree/59bf36b214580ad2d1157748cd0268c9376d6640).
A licença original está em [LICENSE](LICENSE).

O firmware usa esta biblioteca local em `lib/`. O exemplo mínimo de AAC aponta
para a mesma pasta pelo campo `lib_dir`. Não há download nem aplicação de
patches durante a compilação desta biblioteca.

## Alterações locais

- Em `src/Audio.cpp`, a espera para consultar novamente a playlist HLS passou
  de 10 para 2 segundos para atender às playlists curtas da Cultura FM.
- Em `src/aac_decoder/aac_decoder.cpp`, o laço estéreo converte
  `m_validSamples` valores. O FAAD já inclui os dois canais nessa contagem.
- O medidor do Estúdio (`src/MedidorPcm.h` e `.cpp`) acumula RMS, pico e
  saturação no laço de `playChunk()`, antes dos filtros e do ganho. O rádio
  desativa o VU interno antes de `setPinout()`. Sem VU interno nem espectro,
  a biblioteca dispensa os buffers de atraso e FFT.

Ao atualizar a biblioteca, compare os fontes com a revisão indicada e confira
se as alterações ainda são necessárias. Não edite cópias em `.pio`.
