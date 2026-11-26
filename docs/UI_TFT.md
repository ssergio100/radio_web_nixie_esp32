# Interface TFT NV3007 428x142

## Escopo

A interface local apresenta Relogio, Radio FM, Radio Web, Alarmes, Chime e
quatro configuracoes do TFT. Ela nao consulta diretamente o TEF6686, RTC,
decoder ou rede.

## Arquitetura

```text
produtores (FM / Web / volume / RTC / alarmes)
                         |
                         v
              modelo display_radio
                         |
               snapshot imutavel
                         |
                         v
              DisplayService (unico escritor)
                         |
                     NV3007
```

O snapshot e montado sob mutex e desenhado depois que o mutex e liberado.
Encoder, ISR, streaming e drivers nunca escrevem no TFT. O backend compara o
snapshot com o anterior e redesenha apenas os campos alterados.

Cabecalho, rodape, molduras, rotulos e unidades sao elementos estaveis. Uma
mudanca de selecao ou valor nao pode redesenha-los se seu proprio conteudo nao
mudou. Valores periodicos, como segundos, atualizam somente o retangulo do
valor; o rotulo da unidade permanece intacto. Redesenho do conteudo inteiro de
uma tela fica reservado a mudanca real de composicao.

A sobreposicao de volume tambem segue essa regra: a entrada desenha somente o
cartao, cada passo posterior atualiza apenas numero e segmentos, e a saida
recompoe somente os componentes que estavam cobertos. Redesenho integral fica
restrito a primeira apresentacao, troca de tela ou despertar. Ao despertar, a
recomposicao termina antes de o backlight acender. A inversao usa somente o
comando do controlador, e a previa das cores repinta os elementos
no lugar. Cabecalho e rodape sao compostos completos em memoria e enviados em
uma unica transferencia, sem quadro intermediario vazio.

## Hardware e aparencia

- Painel NV3007 142x428 rotacionado para 428x142.
- SPI a 20 MHz: SCK GPIO10, MOSI GPIO9, CS GPIO8, DC GPIO18 e RST GPIO15.
- Inicializacao do modulo de 2,79 polegadas com offsets 12/0/14/0.
- Backlight no GPIO46, com PWM a 5 kHz/12 bits.
- Fonte Noto Sans convertida para bitmaps antialiasing 4-bpp.
- Textos usam caixa de frase: primeira palavra e nomes proprios com inicial
  maiuscula. Caixa alta fica restrita a siglas, unidades convencionais e
  estados muito curtos, como FM, RTC, NTP, ON, OFF e OK; nunca e usada apenas
  como enfase.
- Tema unico: fundo preto e paleta laranja Nixie. O canal verde RGB565 da
  base e dos valores de destaque pode ser calibrado separadamente entre 0 e
  63; os padroes sao 30 e 38, respectivamente.
- Cor configuravel com previa pelos dois encoders e persistencia em NVS.
- Brilho do backlight configuravel de 1% a 100%, com previa e persistencia.
- Inversao de cores configuravel e persistida.
- Repouso apaga temporariamente o backlight e conserva o estado do aparelho.

## Telas mantidas

- Relogio, com hora, data, clima, proximo alarme e estado dos servicos.
- Radio FM, com frequencia, RDS, sinal e busca por scanner.
- Radio Web, com estacao em ate 24 px e faixa/estado em 12 px, alem de estrelas,
  codec, bitrate, Wi-Fi e buffer.
- Lista e edicao de alarmes.
- Lista e edicao do chime.
- Menu principal, configuracoes e menu do Relogio com item selecionado em
  fonte maior ao centro, anterior a esquerda e proximo a direita em fonte
  menor.
- Listas paginadas com duas linhas completas por tela.
- Mensagens, configuracao inicial de Wi-Fi, volume e alarme em execucao.

Nao existem telas locais de ajustes FM, detalhes de rede Web, outros temas,
ordem de cores, atenuacao, ajuste de relogio ou diagnostico.

## Validacao no equipamento

1. Confirmar tema laranja, ausencia de sobreposicao e atualizacao parcial.
2. Percorrer as quatro entradas do menu principal e conferir a composicao
   anterior/selecionado/proximo.
3. No Relogio, clicar B para acessar Alarmes e Chime.
4. No FM, girar B nos dois sentidos e confirmar busca por scanner.
5. No Web, selecionar e reproduzir estacoes sem tela adicional de rede.
6. Alterar brilho, as duas cores, inversao e repouso, reiniciar e conferir
   persistencia.
7. Confirmar que o primeiro clique durante o repouso apenas acorda o TFT.
8. Testar alarme e chime durante Relogio, FM e Web.
9. Observar audio, passos dos encoders, cintilacao, heap e PSRAM.

Compilacao e metricas do linker nao substituem a validacao fisica.
