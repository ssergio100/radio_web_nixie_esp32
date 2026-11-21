# Plano de simplificacao da interface

**Status:** implementado em `codex/simplificacao-interface`, com calibracao de
cor reintroduzida posteriormente para o NV3007 por solicitacao do usuario.

## Objetivo

Reduzir a interface local ao uso cotidiano do aparelho e remover os caminhos
de configuracao que dificultam a evolucao visual. O firmware continuara com
Relogio, Radio FM, Radio Web, alarmes e chime, mas a navegacao principal tera
somente quatro entradas:

1. Relogio
2. Radio FM
3. Radio Web
4. Configuracoes

Alarmes e chime deixam o menu principal e passam a ser acessados pelo encoder
B na tela do Relogio.

## Navegacao final

```text
MENU PRINCIPAL (encoder A)
 |- Relogio
 |- Radio FM
 |- Radio Web
 `- Configuracoes
     |- Repouso do TFT
     |- Cor da interface
     `- Inversao de cores

RELOGIO (encoder B)
 |- Alarmes
 `- Chime
```

Regras implementadas para o encoder B no Relogio:

- giro: alterna o foco entre Alarmes e Chime;
- clique A: abre a opcao destacada;
- clique B: volta um nivel; na lista raiz, volta ao Relogio;
- inatividade: fecha o seletor e volta ao Relogio.

## Comportamento fixo

- Tema: Nixie laranja, sem paletas alternativas; somente os dois niveis de
  verde RGB565 da base e do destaque podem ser calibrados.
- Radio FM: sintonia sempre pelo scanner.
- TEF6686: configuracao de recepcao predefinida no firmware com os melhores
  valores atuais, sem editor local e sem preferencias de usuario.
- Radio Web: selecao e reproducao de estacoes permanecem; a tela adicional de
  rede/interface e seu menu contextual serao removidos.
- TFT: inversao, tempo de repouso e calibracao da cor laranja permanecem
  configuraveis.
- Brilho do backlight continua existindo como mecanismo interno para apagar e
  acordar o TFT, mas deixa de ser uma configuracao apresentada ao usuario.

## Remocoes obrigatorias

### Menu e estados

- Remover `ALARMES` e `CHIMES` de `ItemMenuPrincipal` e de
  `ORDEM_MENU_PRINCIPAL`.
- Remover os estados e controladores de contexto FM, grupos FM, editor FM,
  largura de banda e contexto Web.
- Remover o estado `INFORMACOES_REDE_WEB` e os dados usados somente por essa
  tela.
- Reduzir Configuracoes a uma lista direta, sem submenus de
  Relogio, Som, FM, Web ou Status.
- Remover os editores de hora, brilho, temas alternativos, ordem RGB/BGR, atenuacao por
  fonte, protecao Nixie e diagnosticos que eram acessiveis por Configuracoes.

### Modelo e renderizacao

- Remover do snapshot e do renderizador os campos exclusivos das telas
  eliminadas.
- Consolidar Alarmes, Chime e Configuracoes no renderizador de listas ja
  existente, sem criar uma segunda implementacao visual.
- Remover paletas e nomes de temas alternativos; manter apenas os tokens do
  Nixie laranja.
- Preservar `DisplayService` como unico escritor do TFT e o desenho a partir
  de snapshot imutavel.

### Persistencia

- Manter na NVS apenas as preferencias ainda expostas e necessarias:
  inversao de cores e repouso do TFT.
- Remover leitura, gravacao e estado de tema, ordem RGB/BGR, brilho escolhido,
  atenuacoes e ajustes FM que deixarem de ter consumidor.
- Nao criar flags de compatibilidade nem manter menus antigos ocultos.

### TEF6686

- Preservar em `src/radio/tef6686/` as funcoes de largura de banda, stereo,
  filtros, RDS, AGC, blend, offset e demais ajustes para uso futuro.
- Preservar em `src/radio/radio_fm.*` a camada que aplica esses comandos ao
  receptor, desde que ela continue sendo usada na inicializacao predefinida.
- Remover apenas a navegacao, o estado de edicao e a persistencia de escolhas
  do usuario no arquivo principal e em `configuracoes_usuario.*`.
- Centralizar em `radio_fm.cpp` uma unica configuracao recomendada e aplica-la
  na inicializacao; o modo de sintonia deve ser scanner sem alternativa
  manual na interface.

## Sequencia executada

1. Simplificar enums, estados globais e roteamento de eventos no arquivo
   principal.
2. Mover Alarmes e Chime para o seletor do encoder B no Relogio.
3. Fixar scanner e configuracao recomendada do TEF6686 em `radio_fm.cpp`.
4. Reduzir `ConfiguracoesUsuario` e a NVS aos dois ajustes mantidos.
5. Remover do modelo e do renderizador todas as telas e campos sem consumidor.
6. Atualizar `docs/funcionalidades.md` e `docs/UI_TFT.md` para refletir somente
   a interface final.
7. Procurar referencias residuais e excluir codigo morto antes de compilar.

## Validacao

- Compilar o sketch principal sem avisos novos.
- Confirmar que o menu A possui exatamente quatro itens.
- Confirmar acesso a Alarmes e Chime somente pelo encoder B no Relogio.
- Confirmar que o encoder B no FM sempre inicia busca por scanner.
- Confirmar selecao e reproducao de Radio Web sem a tela de rede/interface.
- Confirmar persistencia de inversao e repouso apos reiniciar.
- Confirmar tema Nixie laranja em todas as telas.
- Confirmar que alarme e chime continuam interrompendo/restaurando o audio.
- Confirmar que nenhum estado, renderizador ou preferencia removido permanece
  referenciado.
- Comparar linhas adicionadas e removidas; a implementacao deve resultar em
  reducao liquida relevante, sem condensar codigo artificialmente.

## Fora de escopo

- Alterar o driver ou apagar comandos avancados do TEF6686.
- Alterar as paginas web de cadastro de estacoes, alarmes ou chime.
- Redesenhar o layout visual nesta etapa; a simplificacao prepara esse trabalho.
