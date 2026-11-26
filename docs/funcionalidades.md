# Funcionalidades acessiveis pelo display

## Controles

| Controle | Tela principal | Menu ou lista | Editor |
| --- | --- | --- | --- |
| Encoder A | volume em FM/Web; brilho Nixie no Relogio; clique abre o menu | gira para navegar e clica para entrar | confirma |
| Encoder B | busca FM, selecao Web ou acesso a Alarmes/Chime no Relogio | sempre volta ou cancela | gira para alterar e clica para cancelar |

O primeiro clique com o TFT em repouso apenas acorda a tela. Pressao longa nao
gera clique residual.

Menus e listas usam foco convencional: a selecao se move entre as linhas,
avanca por paginas quando necessario e para nas duas extremidades. Nao existe
faixa fixa no centro nem retorno automatico do ultimo item para o primeiro.

Em toda a interface, clique A entra ou confirma e clique B volta ou cancela.
Ao sair do nivel raiz de um fluxo, a tela retorna diretamente a fonte que
estava ativa: Relogio, Radio FM ou Radio Web.

## Mapa de navegacao

```text
BOOT
 |- Configuracao Wi-Fi, quando necessaria
 `- Relogio

MENU PRINCIPAL (encoder A)
 |- Relogio
 |- Radio FM
 |- Radio Web
 `- Configuracoes
     |- Repouso do TFT
     |- Brilho do TFT
     |- Cor da interface
     `- Inversao de cores

RELOGIO (encoder B)
 |- Alarmes
 `- Chime
```

## Menu principal

- Clique A abre o menu a partir de Relogio, FM ou Web.
- Giro A percorre os quatro itens e para no primeiro ou no último.
- Clique A confirma.
- Clique B cancela.
- Dez segundos sem atividade cancelam a selecao.

## Relogio

Exibe hora, segundos, data, dia da semana, temperatura, umidade, proximo
alarme, chime e estado de RTC/NTP/alarmes. As Nixies continuam mostrando a
hora.

- Giro A ajusta o brilho das Nixies.
- Clique A abre o menu principal.
- Clique B abre o seletor Alarmes/Chime com Alarmes em foco.
- Giro B, sem um menu aberto, nao inicia outro fluxo.

No seletor do Relogio:

- giro B alterna Alarmes e Chime;
- clique A entra;
- clique B volta ao Relogio;
- inatividade volta ao Relogio.

## Radio FM

Exibe frequencia, estado da busca, stereo/mono, RDS e nivel do sinal.

- Giro A ajusta o volume.
- Clique A abre o menu principal.
- Giro B procura a proxima ou a emissora anterior pelo scanner.
- Clique B nao abre configuracoes.

Os ajustes recomendados de largura, stereo, filtros, RDS, AGC, blends,
de-enfase e equalizacao sao aplicados automaticamente por `radio_fm.cpp`.
As APIs de baixo nivel continuam em `src/radio/` para manutencao futura.

## Radio Web

Exibe estacao, faixa, estrelas, codec, bitrate, sinal Wi-Fi e buffer.

- Giro A ajusta o volume.
- Clique A abre o menu principal.
- Giro B abre e percorre a pre-selecao de estacoes.
- Clique A confirma a estacao pre-selecionada.
- Clique B cancela e volta para a Radio Web atual.
- A pre-selecao expira apos dez segundos.
- A navegacao para na primeira ou na ultima estacao; nao retorna pela outra
  extremidade.

Nao existe tela local de rede, BSSID, IP ou reconexao. O cadastro de estacoes
continua na interface web.

## Configuracoes

A lista possui:

1. Repouso do TFT: 1, 2, 5, 10, 15, 30 minutos ou nunca.
2. Brilho do TFT: PWM do backlight de 1% a 100%, com previa imediata.
3. Cor da interface: encoder A ajusta a cor-base e encoder B ajusta os valores
   de destaque, ambos no canal verde RGB565 de 0 a 63 e com previa imediata.
4. Inversao de cores: normal ou invertida, com previa.

Giro A navega, clique A entra/confirma, giro B altera e clique B cancela. Ao
editar a cor, os dois giros ficam ativos: A altera a base e B o destaque.
Ao cancelar brilho, cor ou inversao, a aparencia anterior e
restaurada. Os valores salvos persistem na NVS.

O tema permanece laranja Nixie, com vermelho fixo em 31, azul em 0, base G6=30
e destaque G6=38 como padroes. Ordem RGB/BGR, protecao Nixie, ajuste de hora,
configuracoes FM e diagnostico nao possuem interface local.

## Alarmes

O seletor do Relogio abre a lista de alarmes. Permanecem disponiveis criacao,
edicao, recorrencia, data unica, fonte, arquivo DFPlayer, volume, duracao,
estado, nome e exclusao.

- Giro A navega por listas e campos.
- Clique A entra ou confirma.
- Giro B altera valores nos editores.
- Clique B cancela ou volta.
- Ao sair da lista raiz, a interface retorna diretamente ao Relogio.

Durante a execucao, os controles de parar e soneca mantem prioridade sobre a
navegacao normal.

## Chime

O seletor do Relogio abre a configuracao de chime. Permanecem ativo,
periodicidade, arquivo, volume, silencio noturno e horarios do silencio.

- Giro A navega.
- Clique A entra ou confirma.
- Giro B altera.
- Clique B cancela ou volta.
- Ao sair da lista raiz, a interface retorna diretamente ao Relogio.

## Repouso

O repouso apaga apenas o TFT. Fonte de audio, alarmes e chime continuam no
estado corrente. O primeiro clique curto de qualquer encoder acorda a tela e
e consumido, sem executar outra acao.
