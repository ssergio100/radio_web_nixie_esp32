# Proposta visual da migração para o NV3007

## Estado desta etapa

Estas telas formaram a etapa de desenho anterior à implementação e foram
aprovadas na branch `migracao_nv3007`. A tela do relógio foi revisada para
manter apenas o ícone, a hora e os detalhes do próximo alarme, sem o rótulo
"Próximo alarme".

Cada PNG individual tem exatamente `428 × 142 px`. As pranchas apenas ampliam
essas imagens em escala inteira para facilitar a revisão.

## Evidências do hardware

O levantamento em `examples/radio_nv3007_nixie` confirmou:

- painel nativo `142 × 428 px`, usado horizontalmente em `428 × 142 px`;
- rotação `1` no `Arduino_NV3007`;
- offsets do módulo de 2,79 polegadas: `12 / 0 / 14 / 0`;
- SPI a `20 MHz`, com SCK GPIO10, MOSI GPIO9, CS GPIO8, DC GPIO18 e RST GPIO15;
- backlight no GPIO46, ativo em nível alto e acionado por PWM LEDC a
  `5 kHz / 12 bits`;
- inicialização `nv3007_279_init_operations` da Arduino_GFX 1.6.9.

Esses parâmetros não foram inferidos pela aparência do módulo: são os valores
já exercitados pelo exemplo independente.

## Métricas visuais usadas

- Fonte: Noto Sans Regular, a mesma origem dos bitmaps AA do firmware.
- Tamanhos existentes: 12, 16, 24, 40, 56 e 96 px.
- Paleta RGB565 usada nestas imagens: primária `0xFC80`, secundária `0xA240`,
  atenuada `0x8180`, superfície `0x30E0` e fundo `0x0000`.

A calibração persistente de cor foi acrescentada depois desta proposta. No
firmware, os padrões atuais são base `0xFBC0` e destaque `0xFCC0`, ajustáveis
separadamente pelos dois encoders.
- Cabeçalho: `y=0..21` (`22 px`).
- Conteúdo: `y=22..119` (`98 px`).
- Rodapé: `y=120..141` (`22 px`).
- Margem lateral mínima das telas principais: `8 px`.

As prévias foram renderizadas com o TTF usado para gerar os assets e cada
texto foi novamente validado contra o avanço e a altura visível dos glifos em
`src/render/ui_tft_fontes_aa.cpp`. Caracteres fora do conjunto Latin-1 foram
evitados. Assim, os rótulos não dependem de estimativas de largura.

## Decisões de composição

### Modos principais

- Rádio FM mantém frequência como foco, com RDS e sinal em uma segunda coluna.
- Rádio Web mantém estação e faixa como foco, reservando um cartão compacto
  para codec, bitrate, Wi-Fi e buffer.
- Relógio usa a largura para manter hora, segundos, clima, chime, próximo
  alarme e estados RTC/NTP. O ano e o nome extenso do mês foram retirados; a
  data curta e o dia da semana permanecem.

![Modos principais](prancha_01_modos.png)

### Menus horizontais

- O item selecionado fica sempre no centro e recebe borda, superfície e cor
  primária.
- O item anterior fica à esquerda e o próximo à direita.
- Nos menus de dois itens, a posição inexistente permanece vazia. Nenhuma
  opção artificial foi criada e o item selecionado continua centralizado.
- A ordem e os limites da navegação atual são preservados.

![Menus horizontais](prancha_02_menus.png)

### Listas e editores

- Listas mostram duas linhas completas por página. Isso preserva fonte de
  16 px, subtítulo de 12 px e foco inequívoco sem comprimir quatro linhas na
  altura disponível.
- A ordem dos itens, o movimento limitado e as ações dos encoders não mudam.
- Editores reutilizam um único cartão de valor. Dias personalizados e
  confirmação de exclusão conservam composições próprias por terem interação
  distinta.

![Listas e editores](prancha_03_editores.png)

### Estados do sistema

- Configuração Wi-Fi, mensagens, alarme em execução e volume usam os mesmos
  textos, cores, ícone de alarme e comandos atuais.
- Busca FM, ausência de dados, bufferização e demais mensagens apenas trocam o
  conteúdo dos moldes já desenhados; não criam um segundo renderizador.
- Repouso continua sendo tela apagada, portanto não possui prévia adicional.

![Estados do sistema](prancha_04_sistema.png)

## Arquivos individuais

As telas-base estão numeradas de `01_radio_fm.png` a
`22_web_selecao.png`. Elas incluem os três modos principais, duas posições do
menu principal, as duas posições de Configurações, as duas posições do menu
do Relógio, editores, alarmes, chime, Wi-Fi, mensagens e sobreposições.

## Validação restante

A proposta foi aprovada e aplicada ao renderer NV3007. A validação final ainda
deverá ser feita no display físico; imagens e compilação não substituem a
conferência de brilho, ordem de cores, inversão e legibilidade no painel.
