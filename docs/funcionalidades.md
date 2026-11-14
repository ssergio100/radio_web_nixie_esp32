# Funcionalidades acessíveis pelo display

Documento de levantamento das funcionalidades que o usuário consegue ver e
operar **pelo display TFT ST7789 320×240** (e pelas Nixies do relógio). O
objetivo é servir de base para outra IA projetar a **lógica de navegação**.

## 1. Escopo

### Está incluído

- Todas as telas desenhadas no TFT.
- Todos os comandos possíveis pelos dois encoders e seus botões.
- Indicadores do relógio nas válvulas Nixie (hora e brilho).
- Mensagens de estado, erros e sobreposições (volume, alarme).
- Repouso/apagamento do TFT.

### Não está incluído

- Páginas web (`/`, `/alarmes`, `/upload`), API HTTP, telemetria serial.
- Diagnóstico, gravação de firmware e manutenção de arquivos.
- Cadastro de emissoras (a lista de rádios só é editável pela web).
- Criação de alarme de execução única (data específica): existe no JSON e na
  web, mas **não** pelo editor do display.
- Escolha de "Som padrão" como fonte de alarme pelo display; essa fonte só é
  usada como fallback automático.
- Detalhes técnicos de recepção FM: a tela existe no backend, mas está
  desativada no firmware atual (`dados.detalhesTecnicos = false`).

## 2. Hardware de interação

Não há tela sensível ao toque nem teclado. Toda a navegação usa dois encoders
com botão:

| Nome no documento | Nome no firmware | GPIO (DT/CLK/SW) | Papel geral |
| --- | --- | --- | --- |
| **Encoder A** | encoder de volume / funções | 2 / 1 / 42 | volume, menu de funções, navegação de listas |
| **Encoder B** | encoder de navegação / rádios | 41 / 40 / 39 | sintonia FM, lista de estações, ajuste de valores, voltar |

Regras físicas:

- Giro entrega deslocamento assinado acumulado; não há aceleração.
- Clique curto: menos de 3 s. Pressões longas em A ou B são descartadas e não
  geram clique residual ao soltar.
- As telas usam as letras **A** e **B** nas dicas de rodapé com o sentido acima.
- Em vários ajustes do tipo liga/desliga (FM, chime e estado do alarme), o
  **sentido** do giro define o valor: um sentido liga, o sentido oposto
  desliga. Não é um toggle a cada detente.
- O texto das dicas do rodapé nem sempre corresponde ao comportamento real
  (ver seção 14).

## 3. Mapa geral de telas

```text
BOOT
 └─ Splash
     ├─ (sem rede configurada) Tela "CONFIGURAÇÃO WI-FI"
     └─ RELÓGIO  ← estado inicial

ESTADOS DE FONTE
 ├─ RELÓGIO
 ├─ RÁDIO WEB
 │   ├─ Lista de estações (pré-seleção)
 │   └─ Rede e interface (dados do Wi-Fi)
 └─ RÁDIO FM
     ├─ Ajustes FM
     │   ├─ Largura de recepção
     │   └─ FM avançado
     └─ (Dados de recepção — desativado no firmware)

MENU DE FUNÇÕES (aberto pelo clique do encoder A)
 ├─ Relógio
 ├─ Rádio FM
 ├─ Rádio Web
 ├─ Alarmes
 │   ├─ Lista de alarmes (+ criar novo)
 │   ├─ Editor do alarme
 │   │   ├─ Dias personalizados
 │   │   ├─ Editar nome
 │   │   └─ Confirmar exclusão
 ├─ Chime
 │   └─ Editor de cada campo
 └─ Configurações
     ├─ Relógio
     │   └─ Ajustar hora
     ├─ Tela
     │   ├─ Repouso do TFT
     │   └─ Cor da interface
     └─ Som
         └─ Atenuação por fonte

SOBREPOSIÇÕES
 ├─ Volume (Web/FM)
 ├─ Alarme tocando
 └─ Mensagens de estado/erro
```

## 4. Tela de seleção de funções (menu principal)

É a porta de entrada para tudo que não é fonte de áudio.

### Conteúdo

- Mostrada como uma **mensagem de tela cheia**, com o título "SISTEMA" e o nome
  da opção em destaque.
- **Não há lista visível**: aparece uma opção por vez.
- Ordem circular:
  1. Relógio
  2. Rádio FM
  3. Rádio Web
  4. Alarmes
  5. Chime
  6. Configurações

### Operação atual (referência)

| Ação | Efeito |
| --- | --- |
| Clique do encoder A | Abre o menu a partir das telas de fonte (Relógio, Web ou FM) |
| Giro do encoder A | Percorre as opções, inclusive circularmente |
| Clique do encoder A | Confirma a opção exibida |
| Encoder B | Ignorado |
| 10 s sem atividade | Cancela e volta à tela do estado atual |

Observações:

- Se a opção confirmada for a fonte que já está ativa, a tela atual apenas é
  redesenhada; nada é reiniciado.
- Relógio, Rádio FM e Rádio Web mudam o estado do equipamento.
- Alarmes, Chime e Configurações abrem seus respectivos menus.
- Ao sair de um desses três menus, o firmware **volta para o menu de funções**
  com a mesma opção destacada, e não para a tela anterior.
- Se uma ativação de Rádio Web ainda estiver pendente, abrir o menu cancela
  essa ativação e leva o equipamento ao Relógio antes de mostrar a seleção.

---

## 5. Estado Relógio

### Conteúdo no TFT

- Hora grande `HH:MM` e segundos separados.
- Data completa (dia, mês por extenso, ano).
- Dia da semana no título.
- Temperatura e umidade (SHT41), com `--` quando indisponível.
- Ícone de sino quando o chime está ativo.
- Cartão "PRÓXIMO ALARME": horário, recorrência, fonte e selo "ATIVO"; ou
  `--:-- / NENHUM`.
- Rodapé de serviços: **RTC** (OK/--), **NTP** (OK/--) e **ALARMES**
  (quantidade cadastrada).
- As válvulas Nixie mostram a hora continuamente.

### Operação atual (referência)

| Ação | Efeito |
| --- | --- |
| Giro do encoder A | Ajusta o brilho das Nixies (0 a 15) |
| Clique do encoder A | Abre o menu de funções |
| Encoder B | Sem ação (giro e clique) |

O Relógio é o estado inicial após o boot. Nesse modo, Wi-Fi, servidor HTTP,
decoder e I2S ficam inativos; o repouso continua sendo apenas o estado do TFT.

---

## 6. Estado Rádio Web

### 6.1 Tela principal

Conteúdo:

- Nome da estação em destaque; rola horizontalmente quando não cabe.
- Linha de faixa (título da música) ou, durante a pré-seleção, as estrelas de
  avaliação da estação.
- Linha de status: mostra as estrelas de avaliação da estação durante a
  reprodução normal (inclusive no estado degradado). Não exibe textos como
  `CONECTANDO...`, `BUFFERIZANDO...`, `RECONECTANDO...` ou
  `FALHA AO ABRIR A ESTAÇÃO`: esses estados aparecem como telas de mensagem de
  tela cheia (§11.3).
- Cartão com **CODEC**, **BITRATE** (kbps) e indicador **Wi-Fi**.
- Barra de **BUFFER DE ÁUDIO** com o tempo em segundos.
- Cabeçalho direito: `WEB · <volume>% · HH:MM`.
- Rodapé: `A: VOL · CLIQUE MENU` e `B: GIRA · CLIQUE DADOS`.

### 6.2 Lista de estações (pré-seleção)

- Aberta pelo **giro** do encoder B.
- Primeiro giro já abre a lista e aplica o deslocamento.
- Mostra o nome da estação, a posição na lista e as estrelas.
- Linha de status fixa: `PRÉ-SELEÇÃO · B PARA CONECTAR`.

### 6.3 Tela "Rede e interface"

- Aberta pelo **clique** do encoder B na tela principal.
- Exibe:
  - REDE (SSID)
  - MAC DO AP (BSSID)
  - INTERFACE (`http://IP`)
  - CANAL
  - SINAL (dBm)
- Quando desconectado, mostra "SEM CONEXÃO" e `-`.

### Operação atual (referência)

| Tela | Giro A | Clique A | Giro B | Clique B |
| --- | --- | --- | --- | --- |
| Principal | Volume (0–21) com sobreposição de volume | Abre o menu de funções | Abre a lista de estações e navega | Abre "Rede e interface" |
| Lista de estações | Volume | Abre o menu de funções | Navega circularmente pelas estações | Confirma e conecta a estação |
| Rede e interface | Volume | Fecha os dados e abre o menu de funções | — | Volta à tela principal |

- A lista de estações cancela sozinha após 10 s sem atividade e volta para a
  estação atual.
- Confirmar a estação que já está tocando apenas redesenha a tela.
- A sobreposição de volume permanece cerca de 2 s.

---

## 7. Estado Rádio FM

### 7.1 Tela principal

Conteúdo:

- Frequência em destaque (`100.10`).
- Linha `MHz · ...` com `BUSCANDO`, `ESTÉREO`, `MONO` ou o estado do rádio.
- Nome da emissora (RDS PS) quando disponível.
- Texto RDS (radio text) quando disponível.
- Nível do sinal em dBµV.
- Cabeçalho direito: `FM · <volume>% · HH:MM`.
- Rodapé: `A: VOL · CLIQUE MENU` e `B: BUSCA · CLIQUE DADOS`.

### Operação atual (referência)

| Ação | Efeito |
| --- | --- |
| Giro do encoder A | Volume |
| Clique do encoder A | Abre o menu de funções |
| Giro do encoder B | Busca a próxima/anterior (modo SCANNER) ou avança/recua o passo de sintonia (modo MANUAL) |
| Clique do encoder B | Abre **Ajustes FM** |

- Durante a ativação do FM (power-down do DAC), o giro do encoder B é
  acumulado e aplicado quando o receptor acorda; nenhum passo é descartado.
- A tela "Dados de recepção" existe no backend, mas está desativada: o clique
  do B abre os ajustes, ao contrário do que a dica do rodapé sugere.

### 7.2 Ajustes FM

Lista com 12 itens:

| # | Item | Valores exibidos | Ajuste |
| --- | --- | --- | --- |
| 0 | Modo de sintonia | SCANNER / MANUAL | Giro B define pelo sentido |
| 1 | Largura de recepção | `AUTO >` ou `NNN kHz >` | Clique A abre a lista de larguras |
| 2 | Estéreo | AUTO / MONO | Giro B define pelo sentido |
| 3 | Redução de multipath (iMS) | ON / OFF | Giro B define pelo sentido |
| 4 | Redução de estalos (Noise Blanker) | ON / OFF | Giro B define pelo sentido |
| 5 | Suavização de sinal fraco (Softmute) | ON / OFF | Giro B define pelo sentido |
| 6 | Corte de agudos (HighCut) | AUTO / OFF | Giro B define pelo sentido |
| 7 | Passo de sintonia | 50 / 100 / 200 kHz | Giro B percorre |
| 8 | Informações da emissora (RDS) | ON / OFF | Giro B define pelo sentido |
| 9 | Equalização de canal (CEQ) | ON / OFF | Giro B define pelo sentido |
| 10 | De-ênfase FM | 50 / 75 µs | Giro B define pelo sentido |
| 11 | Avançado | `>` | Clique A abre FM avançado |

Operação da lista:

- Giro A percorre os itens.
- Giro B altera o valor do item atual. Os itens 1 (Largura de recepção) e 11
  (Avançado) não têm ajuste por giro: ambos abrem um submenu.
- Clique A abre o submenu dos itens 1 e 11; nos demais, não faz nada.
- Clique B volta para a tela do FM.
- Cada alteração é aplicada no driver e persistida imediatamente.

### 7.3 Largura de recepção

- Lista com **AUTO** e as larguras fixas suportadas:
  56, 64, 72, 84, 97, 114, 133, 151, 168, 184, 200, 217, 236, 254, 287 e
  311 kHz.
- Giro A percorre e **aplica imediatamente** a largura destacada.
- Clique B volta para Ajustes FM.
- O texto de ajuda da tela informa "A: ESCOLHE · B: VOLTA".

### 7.4 FM avançado

| # | Item | Valores | Ajuste |
| --- | --- | --- | --- |
| 0 | Controle de ganho (RF AGC) | 84,0 a 92,0 dBµV, passo 1,0 | Giro B |
| 1 | Mistura estéreo (Stereo Blend) | AUTO / OFF | Giro B define pelo sentido |
| 2 | Agudos em estéreo (Stereo High Blend) | AUTO / OFF | Giro B define pelo sentido |
| 3 | Ajuste de nível (Level Offset) | −48,0 a +15,0 dB, passo 1,0 | Giro B |
| 4 | Opções de largura | IIR / DE-ÊNFASE / FIR | Giro B percorre |

- Giro A percorre os itens.
- Clique B volta para Ajustes FM.
- Cada alteração é aplicada e persistida imediatamente.

---

## 8. Alarmes

### 8.1 Lista de alarmes

Conteúdo:

- Até 4 itens visíveis, com janela de rolagem.
- Cada alarme mostra:
  - título `HH:MM  NOME`;
  - subtítulo com recorrência e fonte (`SEG-SEX · RÁDIO FM`, `21/12/2026 · ...`,
    etc.);
  - valor `ATIVO` ou `OFF`.
- Item extra final: **+ CRIAR NOVO ALARME**.
- Cabeçalho direito: fonte de áudio atual (`FM`, `WEB` ou `SEM ÁUDIO`) e hora.
- Rodapé: `A: GIRAR · NAVEGAR` / `A: ENTRAR · B: VOLTAR`.
- Em falha de gravação, o rodapé esquerdo mostra `ERRO AO SALVAR`.

Operação:

| Ação | Efeito |
| --- | --- |
| Giro A | Navega circularmente pela lista (alarmes + criar novo) |
| Clique A | Abre o alarme destacado, ou cria um novo |
| Clique B | Volta ao menu de funções, destacando "Alarmes" |

- Criar novo alarme usa valores iniciais: 07:00, SEG-SEX, Rádio FM, volume 10,
  duração 30 min, nome "Alarme", ativo. O registro só é gravado ao sair do
  editor.
- Limite de 20 alarmes cadastrados.

### 8.2 Editor do alarme

Ordem dos campos:

1. HORAS
2. MINUTOS
3. REPETIÇÃO
4. FONTE
5. ARQUIVO DFPLAYER (somente quando a fonte é DFPlayer)
6. VOLUME DO ALARME
7. TEMPO MÁXIMO
8. ESTADO
9. NOME
10. EXCLUIR

Operação:

| Ação | Efeito |
| --- | --- |
| Giro A | Percorre os campos circularmente |
| Giro B | Altera o valor do campo atual |
| Clique A | Ação especial do campo (ver abaixo) |
| Clique B | Salva as alterações e volta à lista |

Ações especiais do clique A:

- **REPETIÇÃO**: abre os dias personalizados (se o alarme for de execução
  única, converte primeiro para SEG-SEX).
- **ESTADO**: alterna ligado/desligado.
- **NOME**: abre o editor de nome.
- **EXCLUIR**: abre a confirmação de exclusão.
- Demais campos: sem ação.

Valores:

| Campo | Faixa / opções |
| --- | --- |
| Horas | 00–23 |
| Minutos | 00–59 |
| Repetição | SEG-SEX / FIM DE SEMANA / TODOS OS DIAS / PERSONALIZADO |
| Fonte | RÁDIO FM / RÁDIO WEB / DFPLAYER |
| Arquivo DFPlayer | 001.MP3 … último do catálogo; girar reproduz prévia |
| Volume | 1–21 (exibido em %) |
| Tempo máximo | 1–60 min |
| Estado | LIGADO / DESLIGADO |
| Nome | até 12 caracteres |
| Excluir | ação com confirmação |

Observações:

- O visor de repetição mostra `SEG-SEX`, `FIM DE SEMANA`, `TODOS OS DIAS` ou a
  lista compacta dos dias; alarmes de execução única mostram a data.
- Ao girar a repetição até **PERSONALIZADO**, o editor de dias abre
  automaticamente.
- A fonte RÁDIO FM usa a última frequência; RÁDIO WEB usa a última estação
  Web; DFPLAYER usa o arquivo escolhido.
- Escolher DFPLAYER reinicia o som em `001` e dispara a prévia.
- O display não cria alarme de execução única: ao mexer na repetição, um
  alarme desse tipo passa a ser semanal.

### 8.3 Dias personalizados

- Exibe os 7 dias da semana, na ordem DOM, SEG, TER, QUA, QUI, SEX, SÁB.
- O cursor começa em SEG.
- Giro A percorre os dias.
- Clique A marca/desmarca o dia destacado.
- Não é permitido desmarcar o último dia restante.
- Clique B volta ao editor.
- Rodapé: `A: GIRAR · MARCAR` / `B: VOLTAR`.

### 8.4 Editor de nome

- 12 posições, com o cursor destacado entre colchetes.
- Alfabeto: espaço, A–Z, 0–9 e hífen (38 caracteres).
- Giro A move o cursor.
- Clique A avança o cursor.
- Giro B troca o caractere da posição atual.
- Clique B conclui e volta ao editor.
- Nome vazio vira "Alarme". Letras minúsculas/acentos são normalizados para
  maiúsculas sem acento quando possível.
- Rodapé: `A: POSIÇÃO · AVANÇA` / `B: LETRA · VOLTAR`.

### 8.5 Confirmação de exclusão

- Pergunta "EXCLUIR ESTE ALARME?".
- Giro A alterna a escolha (confirmar/cancelar).
- Clique A confirma a exclusão (ou cancela, se a escolha estiver em cancelar).
- Clique B volta ao editor sem excluir.
- Após excluir, volta à lista com o primeiro item destacado.

---

## 9. Chime

### 9.1 Lista de campos

Sete itens:

| # | Campo | Valores |
| --- | --- | --- |
| 0 | CHIME ATIVO | SIM / NÃO |
| 1 | PERIODICIDADE | 1, 5, 15, 30 ou 60 min |
| 2 | ARQUIVO DFPLAYER | 001.MP3 … catálogo |
| 3 | VOLUME DO CHIME | 1–21 |
| 4 | SILÊNCIO NOTURNO | SIM / NÃO |
| 5 | INÍCIO DO SILÊNCIO | 00:00–23:00 |
| 6 | FIM DO SILÊNCIO | 00:00–23:00 |

Conteúdo auxiliar:

- Lista de até 4 itens visíveis.
- Cada item tem título, subtítulo explicativo e valor.
- O sino no relógio indica que o chime está ativo.

### 9.2 Operação

| Tela | Giro A | Clique A | Giro B | Clique B |
| --- | --- | --- | --- | --- |
| Lista | Navega pelos campos | Entra no campo | — | Volta ao menu de funções, destacando "Chime" |
| Campo | — | Salva o valor | Altera o valor | Descarta a alteração e volta à lista |

- A alteração de arquivo ou volume dispara uma **prévia** pelo DFPlayer.
- Sair do arquivo para o volume mantém a prévia; mudar para outro campo a
  encerra.
- Falha de validação ou de gravação mostra
  "Falha ao salvar ou som indisponível".
- Se início e fim do silêncio forem iguais, não há janela de silêncio.
- Qualquer comando físico durante um toque do chime apenas o silencia; o
  mesmo evento não navega.

---

## 10. Configurações

### 10.1 Lista principal

Três itens:

1. **RELÓGIO** — hora manual e sincronização.
2. **TELA** — repouso, brilho, paleta, inversão e ordem de cores do painel.
3. **SOM** — atenuação individual das fontes.

Operação:

| Ação | Efeito |
| --- | --- |
| Giro A | Navega circularmente |
| Clique A | Entra no item |
| Clique B | Volta ao menu de funções, destacando "Configurações" |

### 10.2 Relógio

Cinco itens:

| # | Item | Valor | Como ajusta |
| --- | --- | --- | --- |
| 0 | AJUSTAR HORA | `HH:MM` atual | Clique A abre o editor de hora |
| 1 | SINCRONIZAÇÃO AUTOMÁTICA | LIGADA / DESLIG. | Giro B alterna e salva |
| 2 | VÁLVULA ACESA | tempo em µs/ms/s | Giro B ajusta |
| 3 | TODAS APAGADAS | tempo em µs/ms/s | Giro B ajusta |
| 4 | BCD ESTABILIZANDO | tempo em µs/ms/s | Giro B ajusta |

- O giro A percorre os itens.
- O clique A só tem efeito no item 0; os itens 1 a 4 são ajustados diretamente
  pelo giro B, sem tela de valor.
- Os tempos das Nixies são voláteis (não persistem após reiniciar).
- A sincronização automática é persistida.
- Clique B volta à lista de Configurações.

### 10.3 Ajustar hora

- Cartão com `HH:MM` e o campo ativo (HORAS ou MINUTOS).
- Giro A alterna entre horas e minutos.
- Giro B altera o valor (24 h / 60 min, circular).
- Clique A salva a hora local (preserva a data).
- Clique B cancela e volta à lista de Relógio.
- Ajuda: "A gira: campo · B gira: valor".

### 10.4 Tela

Cinco itens:

| # | Item | Valores |
| --- | --- | --- |
| 0 | REPOUSO DO TFT | NUNCA, 1, 2, 5, 10, 15 ou 30 min |
| 1 | BRILHO TFT | 1 a 100% |
| 2 | COR DA INTERFACE | LARANJA, VERDE, AZUL, BRANCO, VERMELHO ou SÓ LARANJA |
| 3 | INVERSÃO DE CORES | NORMAL ou INVERTIDA |
| 4 | ORDEM DE CORES | RGB ou BGR |

Operação:

- Giro A navega; clique A entra no item; clique B volta.
- **Repouso**: giro B escolhe o tempo; clique A confirma e salva; clique B
  cancela.
- **Brilho TFT**: giro B aplica a prévia por PWM; clique A confirma e salva;
  clique B cancela e restaura o brilho anterior. No repouso, o backlight vai a
  0% e retorna ao valor salvo ao acordar.
- **Cor**: giro B aplica a prévia em todas as telas imediatamente; clique A
  confirma e salva; clique B cancela e restaura a cor anterior.
- **Inversão de cores**: corrige o painel que apresenta branco como preto
  (imagem em negativo). `NORMAL` envia `INVOFF`; `INVERTIDA` envia `INVON`.
- **Ordem de cores**: corrige módulos que trocam vermelho e azul. `RGB` é o
  padrão da biblioteca Adafruit; `BGR` reaplica o bit BGR no `MADCTL`.
- Inversão e ordem de cores usam prévia imediata; clique A confirma e persiste;
  clique B cancela e restaura o valor anterior.
- Ajuda exibida no cartão: "B gira: altera/prévia · A confirma".

### 10.5 Som

Três fontes com atenuação independente:

1. RÁDIO FM
2. RÁDIO WEB
3. DFPLAYER

- Faixa de 0 a 30 dB (`0 dB`, `-1 dB` … `-30 dB`).
- Giro A navega; clique A entra na fonte; clique B volta.
- Dentro da fonte: giro B ajusta; clique A salva e aplica; clique B cancela.
- Ajuda: "B gira: ajusta · A salva".

### 10.6 Repouso do TFT

- O tempo é contado desde a última atividade em qualquer controle.
- Ao expirar, o TFT é apagado (sem desligar áudio, alarmes, chime ou Nixies).
- O repouso vale em qualquer fonte, menu ou editor e preserva o contexto.
- Com o TFT apagado:
  - girar o encoder B ajusta o brilho das Nixies e **não** acende a tela;
  - girar o encoder A ajusta o volume e **não** acende a tela;
  - clicar em A ou B acende a tela, mas o clique é consumido e não executa a
    ação normal do botão.
- Padrão de fábrica: NUNCA.

---

## 11. Sobreposições e telas de sistema

### 11.1 Volume

- Cartão "VOLUME" com o valor de 0 a 21.
- Aparece sobre a tela de Rádio Web ou Rádio FM após o giro do encoder A.
- Some após cerca de 2 s.
- No Relógio não aparece: o giro A ajusta o brilho das Nixies.
- Volume 0 silencia a saída (mute); 21 é o máximo.

### 11.2 Alarme tocando

- Sobreposição de tela cheia com título "ALARME", nome, volume, soneca
  acumulada e as ações A/B.
- Encerra pelo tempo máximo configurado no alarme ou por interação do usuário.
- O giro de A ajusta somente o volume da execução atual.
- Cada clique em A silencia e agenda novo toque em 5 minutos. O total da cadeia
  cresce em passos de 5 até 30 minutos; no limite, A não reagenda.
- O clique em B cancela o alarme e qualquer soneca pendente. Soneca e
  cancelamento retornam ao modo Relógio.
- O giro de B é ignorado durante o alarme.

### 11.3 Mensagens de estado

Tela de mensagem central, usada para:

- `INICIANDO RÁDIO WEB...`
- `PREPARANDO ÁUDIO E CONECTANDO WI-FI...`
- `CONECTANDO AO WI-FI...`
- `CONECTANDO À ESTAÇÃO...`
- `BUFFERIZANDO ÁUDIO...`
- `RECONECTANDO À ESTAÇÃO...`
- `FALHA AO ABRIR A ESTAÇÃO`
- `Sem radios`
- Falhas de hardware: mute, áudio, alimentação FM, chaveamento, etc.

Não são interativas.

### 11.4 Configuração Wi-Fi (boot)

- Aparece quando o equipamento ainda não tem rede configurada.
- Mostra "CONECTE-SE À REDE", o nome da rede (SSID) e o endereço para acessar
  pelo navegador.
- Rodapé: "AGUARDANDO CONFIGURAÇÃO".
- Não é operável pelo display; a configuração é feita pelo navegador.

### 11.5 Splash

- Imagem de inicialização exibida durante o boot.
- Permanece até a inicialização dos módulos terminar.

---

## 12. Limites e valores de referência

| Item | Faixa / opções |
| --- | --- |
| Volume geral | 0–21 (0 = mute), padrão 10 |
| Brilho das Nixies | 0–15 |
| Atenuação por fonte | 0–30 dB |
| Repouso do TFT | NUNCA, 1, 2, 5, 10, 15 ou 30 min |
| Inversão de cores do TFT | NORMAL ou INVERTIDA |
| Ordem de cores do TFT | RGB ou BGR |
| Temas | 6 paletas |
| Passo de sintonia FM | 50, 100 ou 200 kHz |
| Largura FM | AUTO + 16 valores (56–311 kHz) |
| Rádio FM — RF AGC | 84,0–92,0 dBµV |
| Rádio FM — Level Offset | −48,0 a +15,0 dB |
| Rádio FM — Bandwidth Options | IIR / De-emphasis / FIR |
| Alarmes cadastrados | até 20; 4 visíveis por vez |
| Nome do alarme no display | 12 caracteres (A–Z, 0–9, espaço, hífen) |
| Volume do alarme | 1–21 |
| Duração do alarme | 1–60 min |
| Chime — intervalos | 1, 5, 15, 30, 60 min |
| Chime — volume | 1–21 |
| Silêncio noturno | hora cheia de 00 a 23; início = fim desativa |

## 13. Quando as preferências são gravadas

| Ação | Gravação |
| --- | --- |
| Sair do editor de alarme com clique B | Alarme novo/alterado é salvo (se mudou) |
| Confirmar exclusão de alarme | Exclusão é salva |
| Sair de um campo do chime com clique A | Chime é validado e salvo |
| Ajustar sincronização automática | Salva ao girar B |
| Confirmar hora | Salva a hora local |
| Confirmar repouso do TFT | Salva |
| Confirmar tema | Salva |
| Confirmar inversão de cores do TFT | Salva |
| Confirmar ordem de cores do TFT | Salva |
| Confirmar atenuação | Salva e aplica |
| Alterar ajuste de FM | Salva imediatamente (inclusive largura) |
| Ajustar tempos das Nixies | Não persiste |
| Volume geral | Não é uma preferência de navegação; permanece em RAM |

## 14. Pontos que a nova lógica de navegação precisa resolver

Os itens abaixo são inconsistências ou lacunas do comportamento atual. Foram
levantados para orientar o projeto da nova navegação, sem prescrever solução.

1. **Menu sem lista visível.** A seleção de funções mostra uma opção por vez,
   sem indicar posição, quantidade ou existência de mais itens. Não há pista
   visual de que o giro continua.
2. **Saída do menu só por inatividade.** Não existe "cancelar" explícito no
   menu de funções; o encoder B é ignorado. O usuário só sai confirmando uma
   opção ou esperando 10 s.
3. **Mesmo botão com significados diferentes.** O clique B é "voltar" nos
   menus, "confirmar" na lista de estações, "abrir dados" na Rádio Web em
   repouso e "abrir ajustes" no FM. O clique A abre o menu em quase todo lugar,
   mas salva/confirma dentro dos editores.
4. **Giro A ambíguo.** Em Relógio ajusta brilho das Nixies; em Web/FM ajusta
   volume; em listas navega; em telas de valor não faz nada. O usuário precisa
   descobrir o contexto.
5. **Clique na Rádio Web.** A dica do rodapé sugere que B gira e clica para
   interagir, mas o clique B abre "Rede e interface", não a lista de estações.
   A lista só abre pelo giro.
6. **Clique A na tela "Rede e interface".** Fecha os dados **e** abre o menu de
   funções no mesmo evento; o clique B fecha apenas os dados.
7. **FM sem tela de dados.** O rodapé promete "CLIQUE DADOS", mas o clique B
   abre Ajustes FM; a tela "Dados de recepção" está desativada.
8. **Itens de configuração sem editor.** Em Relógio, os itens de sincronização
   e tempos das Nixies são ajustados pelo giro B dentro da própria lista, sem
   tela de valor e sem confirmação. O clique A neles não faz nada.
9. **Rodapé genérico nas listas de configuração.** As listas de Configurações
   e Chime usam o rodapé genérico de listas ("A: GIRAR · NAVEGAR" /
   "A: ENTRAR · B: VOLTAR"), que não corresponde ao ajuste direto por B. A
   descrição de cada item aparece na própria linha e a ajuda específica
   aparece no cartão das telas de valor, mas o rodapé continua genérico.
10. **Alarme sem controle durante a execução.** O código prevê ajuste de
    volume durante o alarme, mas qualquer evento encerra a reprodução antes.
    README e comportamento divergem.
11. **Alarme de execução única.** Não é possível criar ou editar data
    específica pelo display; apenas alarmes semanais. Alarmes únicos criados
    pela web aparecem na lista, mas o editor os converte em semanais.
12. **Som padrão não selecionável.** A fonte "SOM PADRÃO" só existe como
    fallback; o editor cicla apenas FM, Web e DFPlayer.
13. **Voltar de submenus.** Sair de Alarmes, Chime ou Configurações leva ao
    menu de funções com o item destacado, e não à tela anterior. O padrão
    precisa ser decidido.
14. **Cancelamento por inatividade só no menu e na lista de estações.** Os
    editores de alarme, chime e configurações não têm timeout; ficam abertos
    indefinidamente.
15. **Sem confirmação de descarte.** Sair de um campo do chime com B descarta
    a alteração sem aviso; sair do editor de alarme com B salva sem aviso.
    São políticas opostas para ações parecidas.
16. **Repouso do TFT consome o primeiro comando.** Ao acordar, o evento é
    descartado; o usuário pode precisar repetir a ação. A exceção é o giro A,
    que ajusta o brilho das Nixies sem acender o TFT.
17. **Visualização de valores.** O volume do alarme é mostrado em porcentagem,
    enquanto o volume geral e o do chime aparecem em escala 0–21. Padronizar.
18. **Estado de gravação.** Só há indicação de erro; não há confirmação visual
    de "salvo". Em FM, cada giro já aplica e persiste.
19. **Navegação por estrelas.** As estrelas da estação são apenas informativas;
    não há ação para alterá-las no display.
20. **Duas representações de tempo.** O relógio tem TFT e Nixies; o brilho das
    Nixies é uma função do giro A no Relógio, mas não aparece em nenhuma tela
    de configuração.
21. **Liga/desliga pelo sentido do giro.** Nos ajustes booleanos, girar em um
    sentido liga e no sentido oposto desliga. Não há confirmação nem indicação
    de que é preciso inverter o giro para desligar. A nova navegação deve
    decidir se mantém isso ou usa um toggle por detente.
22. **Dias personalizados sem atalho de limpar.** Só é possível desmarcar dia a
    dia; não há "limpar tudo", "dias úteis" ou "fim de semana" dentro da tela
    personalizada.

## 15. Referências de implementação

- `radio_web_tef6686.ino` — modos de interface, eventos dos encoders, menus,
  editores, alarmes, chime e configurações.
- `src/render/display_radio.h/.cpp` — modelo das telas e sobreposições.
- `src/render/ui_tft.cpp` — desenho, textos de ajuda e rodapés.
- `src/nucleo/alarmes.h/.cpp` — limites e edição de nomes/dias.
- `src/audio/chime.h/.cpp` — intervalos e validação do chime.
- `src/nucleo/configuracoes_usuario.h/.cpp` — temas, repouso, atenuação e
  persistência.
- `src/radio/radio_fm.h/.cpp` — itens e faixas dos ajustes FM.
- `src/perifericos/nixie.cpp` — brilho e tempos das válvulas.
