# Interface TFT NV3007 428x142

## Arquitetura

```text
produtores (Web / volume / RTC / alarmes)
                    |
                    v
         modelo display_radio
                    |
          snapshot imutável
                    |
                    v
         DisplayService (escritor único)
                    |
                 NV3007
```

O snapshot é montado sob mutex e desenhado depois que o mutex é liberado.
Encoder, ISR, streaming e drivers nunca escrevem no TFT. O backend compara o
snapshot atual com o anterior e redesenha apenas campos alterados.

## Hardware e aparência

- Painel NV3007 142x428 rotacionado para 428x142.
- SPI a 20 MHz: SCK GPIO10, MOSI GPIO9, CS GPIO8, DC GPIO18 e RST GPIO15.
- Backlight no GPIO46, com PWM a 5 kHz/12 bits.
- Fonte Noto Sans em bitmaps antialiasing 4-bpp.
- Tema preto e laranja Nixie, com canais de destaque configuráveis.
- Splash Minecraft RGB565 em 428×142 durante a inicialização.
- Brilho, inversão, cor, tempo de repouso, proteção dos cátodos e ajustes de
  áudio persistidos em NVS.

## Telas

- Relógio e Rádio Web compartilham o mesmo header: data, temperatura, umidade,
  chime e divisores em cor primária; cada campo possui atualização parcial.
- Relógio: `HH:MM`, segundos, RTC, NTP, alarmes, próximo alarme e estado do
  Wi-Fi no footer.
- Rádio Web: estação, estado e estrelas à esquerda; codec, bitrate e buffer sem
  cartão à direita; volume, posição e RSSI no footer compartilhado.
- Ao entrar no Rádio Web, a ilustração estática «Conectando» permanece até a
  reprodução começar; falhas usam a tela de mensagem existente.
- Listas e editores de alarmes e chime.
- Menu principal e configurações.
- Mensagens, configuração inicial de Wi-Fi, volume e alarme ativo.

## Validação no equipamento

1. Confirmar ausência de sobreposição e atualização parcial.
2. Percorrer Relógio, Rádio Web e Configurações no menu principal.
3. Selecionar e reproduzir estações Web.
4. Editar alarmes e chime pelos dois encoders.
5. Alterar brilho, cores, inversão, repouso, Nixies e áudio; reiniciar e
   conferir NVS.
6. Confirmar que o primeiro clique durante o repouso apenas acorda o TFT.
7. Observar áudio, passos dos encoders, cintilação, heap e PSRAM.

Compilação e métricas do linker não substituem a validação física.
