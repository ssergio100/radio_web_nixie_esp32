# CONTRATO FUNCIONAL E DE NAVEGAÇÃO — RÁDIO FM / WEB / RELÓGIO NIXIE

**Versão:** 1.3 — 05/11/2026
**Destino:** agente de implementação (Codex)  
**Hardware:** ESP32-S3, TEF6686, TFT ST7789 horizontal 320 × 240, relógio Nixie, RTC DS3231, dois encoders com botão, DFPlayer, sensores já integrados.  
**Natureza:** especificação de comportamento. **Não** autoriza redesenhar livremente telas, ícones ou alterar o circuito eletrônico.

## 0. Ordem de autoridade e limites

1. Este documento define o **comportamento-alvo da navegação e dos controles**. Em caso de conflito com o comportamento atual, este contrato prevalece para a interface física.
2. O levantamento original, `Markdown colado(6).md`, é a fonte de verdade para os **recursos, limites e integrações já existentes**; números aqui preservados provêm dele. Não inferir capacidade implementada apenas por um rótulo de menu.
3. O agente deve auditar o firmware antes de alterar arquivos. Se alguma capacidade exigida neste contrato não existir, implementar apenas a camada de navegação que seja viável **sem simular funcionalidades**; registrar dependência com arquivo/função e não apresentar item que não execute operação real.
4. Os recursos FM inspirados em projetos maduros — **memórias/presets, AF automático, DX Scan/auto memória** — compõem uma **etapa posterior explicitamente isolada**, não a entrega da migração v1. Nenhuma tela fictícia desses recursos poderá aparecer na v1.
5. **Fora do escopo:** páginas web e suas APIs, cadastro de estações Web pelo TFT, mudança dos GPIOs, driver elétrico das Nixies, alterações de áudio não relacionadas à navegação, novos ícones improvisados, reformulação gráfica completa e alterações de política de energia sem medição.
6. Preservar os recursos de rádio/relógio operacionais, estações e configurações persistidas; nenhuma migração pode apagá-los.

## 1. Critérios fundamentais de UX

- **A** = controle geral: volume/brilho na tela principal; navegação e confirmação em menus.
- **B** = função da fonte: sintonizar/selecionar na tela principal; editar valores ou voltar em menus.
- Ações são definidas **por estado**. O rodapé nunca deve mostrar uma instrução que não corresponda àquele estado.
- Cada evento físico provoca **no máximo uma transição lógica de interface**. Um clique não pode fechar uma tela e abrir outra simultaneamente.
- A única ação de pressão longa é manter **A** pressionado por 3 s. Com o TFT aceso, ela desliga logicamente o sistema; no repouso automático, apenas acorda a tela; com o sistema desligado, religa no Relógio. Ela dispara ao completar o tempo e não gera clique ao soltar. Pressão longa em **B**, duplo clique e gestos combinados continuam sem ação.
- A seleção deve ser visível, com pelo menos quatro linhas por página nas telas de lista. Não usar menus com uma única opção central sem indicar os vizinhos.
- **A clica = entrar/confirmar; B clica = voltar/cancelar**, em menus e editores. Exceções exclusivas das telas de operação e do seletor rápido Web são descritas explicitamente neste documento.
- Editores nunca persistem uma alteração sem confirmação; prévias são reversíveis. Ações destrutivas exigem confirmação separada.
- Uma navegação abandonada não deve alterar a fonte, o alarme ou qualquer valor persistido.

## 2. Hardware e normalização de eventos

| Controle | GPIO DT / CLK / SW | Tela principal | Menu/lista | Editor de valor |
|---|---|---|---|---|
| Encoder A | 2 / 1 / 42 | Volume (FM/Web), brilho Nixies (Relógio); clique abre Menu | Giro seleciona, clique entra | Giro escolhe **campo** quando houver vários; clique confirma |
| Encoder B | 41 / 40 / 39 | Ação da fonte; clique abre contexto (FM/Relógio), seletor (Web) | Clique volta; giro não altera nada | Giro altera valor; clique cancela |

**Eventos canônicos:** `A_ROTATE(±n)`, `A_CLICK`, `B_ROTATE(±n)`, `B_CLICK`, `SCREEN_WAKE`, `TIMER`, `ALARM_START`, `ALARM_STOP`, `CHIME_START`, `SOURCE_READY`, `SOURCE_ERROR`. Descartar ruído e cliques duplicados com o debounce já adotado; não criar aceleração nesta versão. Giro rápido é somado apenas enquanto o mesmo estado permanece ativo. Ao mudar de estado, invalidar deltas pendentes, exceto nas regras específicas de inicialização do receptor FM.

### 2.1 Navegação circular (360° lógicos)

- Toda **lista ou menu finito** é circular nos dois sentidos: avançar depois do último item retorna ao primeiro; recuar antes do primeiro retorna ao último. Nenhuma extremidade pode consumir detentes sem alterar o foco.
- Em **todas** as telas de menu/lista, independentemente da quantidade de itens, a faixa visual de seleção permanece fixa na segunda das quatro linhas visíveis. O giro do encoder desloca os itens por baixo dessa faixa; a marcação nunca percorre fisicamente as linhas.
- Ao abrir uma lista, o item inicialmente focado deve ser posicionado imediatamente na faixa fixa. Cada detente desloca o conteúdo em uma linha lógica e mantém o novo item focado na mesma posição visual.
- Listas com menos de quatro itens seguem a mesma regra, sem repetir itens apenas para preencher a tela: cada item aparece no máximo uma vez e as linhas restantes ficam vazias. A circulação lógica continua funcionando entre os itens existentes.
- A seleção fixa aplica-se a menus e listas de linhas, incluindo Menu principal, contextos, alarmes, chime, configurações, grupos FM, BW e seletores Web. Editores de valor e modais que não usam lista de linhas mantêm sua apresentação específica.
- Todo **editor de opções enumeradas** também é circular nos dois sentidos. Isso inclui `SIM/NÃO`, `ON/OFF`, `AUTO/MONO`, fontes, recorrências, temas, repouso do TFT, periodicidades, passos, larguras e modais com opções.
- Em seletores booleanos com duas opções, **qualquer detente válido**, horário ou anti-horário, alterna para a outra opção. Portanto, `SIM` nunca exige um sentido específico para chegar a `NÃO`, nem o inverso.
- Valores numéricos ordenados e potencialmente sensíveis — volume, brilho, duração, atenuação, RF AGC, Level Offset e temporizações Nixie — permanecem limitados no mínimo/máximo e **não** saltam automaticamente entre extremos. Hora, minuto, dia, mês e outros campos que este contrato declara com `wrap` continuam circulares.
- O giro deve aplicar todos os detentes recebidos ao estado atual usando módulo pela quantidade de opções; deltas negativos devem produzir o mesmo comportamento circular no sentido inverso.

### 2.2 Prioridade de eventos

1. Alarme disparado (sobreposição modal e áudio).
2. Chime em execução (interação silencia o chime, sem navegar).
3. Erro crítico que impede a operação atual.
4. Editor/modal de confirmação.
5. Seletor rápido e menu contextual.
6. Menu principal.
7. Tela principal da fonte.
8. Repouso do TFT.

Um evento consumido numa prioridade superior **não pode** ser reprocessado numa inferior. Com TFT apagado, os eventos permitidos acordam a tela e executam a ação uma única vez; exceção: giro A no modo Relógio ajusta o brilho das Nixies sem acordar o TFT, mantendo o comportamento de acesso direto a brilho.

## 3. Estados e pilha de navegação

```text
BOOT
  ├── SPLASH
  └── CLOCK_HOME (padrão; aviso de provisionamento Wi-Fi se necessário)

SOURCE = CLOCK | FM | WEB  (um único estado de fonte ativo)

SOURCE_HOME
  ├── A_CLICK -> MAIN_MENU
  │    ├── Relógio -> CLOCK_HOME
  │    ├── Rádio FM -> FM_HOME
  │    ├── Rádio Web -> WEB_HOME
  │    ├── Alarmes -> ALARM_LIST -> ALARM_EDITOR -> ...
  │    ├── Chime -> CHIME_LIST -> VALUE_EDITOR
  │    └── Configurações -> SETTINGS -> ...
  └── B_CLICK -> CONTEXT_MENU (CLOCK/FM) ou WEB_QUICK_SELECTOR (WEB)

FM_CONTEXT -> Sintonia / Largura / Áudio e recepção / RDS e dados / Avançado
CLOCK_CONTEXT -> Hora / Alarmes / Chime / Brilho / Status
WEB_CONTEXT (acessível no Menu principal > Configurações > Rádio Web) -> Rede e interface / Reconectar

OVERLAYS -> VOLUME | BRIGHTNESS | STATUS | WARNING | ALARM_ACTIVE
```

- O sistema guarda `activeSource`, `navigationStack`, `focusedItem`, `draft`, `isDirty` e `overlay` separadamente.
- Entrar em Alarmes, Chime ou Configurações **não desliga a fonte nem altera o áudio**.
- `B_CLICK` retorna exatamente ao pai imediato da pilha; no `MAIN_MENU`, retorna à tela principal da fonte anterior. Submenus nunca retornam arbitrariamente ao menu principal.
- A seleção de fonte só é efetivada após `A_CLICK` no item do menu principal. Selecionar a fonte já ativa não reinicializa tuner, decoder ou Wi-Fi.
- Abrir o menu enquanto o Web conecta **não altera a fonte para Relógio**. Se uma troca de fonte for confirmada, cancelar a operação assíncrona anterior e impedir que seu callback tardio altere a tela.
- A inicialização deve ser **não bloqueante** para navegação e alarmes. Mostrar progresso sem perder comandos válidos.

### 3.1 Timeout

| Estado | Inatividade | Ação |
|---|---:|---|
| Menu principal | 15 s | Fecha e retorna à fonte sem mudança |
| Menu contextual | 20 s | Fecha e retorna à fonte sem mudança |
| Seletor rápido Web | 8 s | Descarta pré-seleção, mantém estação tocando |
| Listas gerais | Sem timeout próprio | Permanecem até B voltar ou TFT entrar em repouso permitido |
| Editor com alterações | Sem timeout | Nunca salvar/descartar silenciosamente |
| Mensagem de êxito | 1,2 s | Remove sobreposição, mantém o contexto |
| Sobreposição volume/brilho | 2 s | Remove sobreposição |

Se houver edição aberta, **não apagar TFT por inatividade**. A tela pode mostrar um aviso discreto de edição pendente; não criar timeout que descarte dados. O repouso é retomado ao sair do editor.

## 4. Layout funcional do TFT — sem criar nova identidade visual

- Resolução lógica e orientação: **320 × 240 horizontal**.
- Menus/listas: cabeçalho **y=0..31**, área de itens **y=32..203** (4 linhas de **43 px**), rodapé **y=204..239**. A **segunda linha** é sempre a faixa fixa de seleção; os itens são reposicionados circularmente sob ela. Recalcular largura de texto conforme a fonte real; não cortar conteúdo em controles.
- O destaque da segunda linha permanece visualmente estável; o nome e valor do item que passa por ela devem caber ou usar truncamento explícito `…`. Haverá indicação da posição lógica (`2/7` ou barra discreta), nunca baseada apenas na linha física fixa.
- Títulos de tela e ações do rodapé derivam do estado real (`A: SELECIONA / CONFIRMA`, `B: VOLTA`, etc.). Nunca deixar rodapé de tela anterior após transição.
- Telas principais **preservam sua composição, bitmaps e paleta atualmente aprovada**. A navegação pode usar lista sobreposta sem redesenhar toda a tela principal.
- Não substituir ícones de sino, calendário, Wi-Fi ou estrelas por desenhos genéricos. Reutilizar bitmaps existentes; se faltarem, registrar dependência e não improvisar.
- Renderização parcial: não redesenhar o TFT completo a cada atualização de volume, relógio, intensidade de sinal ou foco; respeitar o proprietário único do render e a sincronização do estado.

## 5. Matriz completa — telas principais

| Estado | A gira | A clica | B gira | B clica |
|---|---|---|---|---|
| CLOCK_HOME | Brilho Nixies 0..15 | Menu principal | Alterna cartão inferior | Contexto Relógio |
| FM_HOME / modo SCAN | Volume 0..21 | Menu principal | Busca próxima/anterior emissora | Contexto FM |
| FM_HOME / modo MANUAL | Volume 0..21 | Menu principal | Avança/recua passo de 50/100/200 kHz | Contexto FM |
| WEB_HOME | Volume 0..21 | Menu principal | Abre seletor rápido e desloca destaque | Abre seletor rápido sem deslocamento |
| WEB_QUICK_SELECTOR | Volume 0..21 | Cancela seletor (não abre Menu no mesmo clique) | Muda destaque sem trocar o áudio | Confirma estação destacada |
| MENU/LISTA | Desloca itens sob a seleção fixa | Entra/confirma | Sem ação | Volta |
| VALUE_EDITOR | Campo (se houver) | Confirma valor/edição | Altera o valor | Cancela a edição |
| ALARM_ACTIVE | Ajusta volume do alarme 0..21 | Soneca +5 min (máx. 30) | Sem ação | Cancela e volta ao Relógio |
| CHIME_ACTIVE | Silencia chime | Silencia chime | Silencia chime | Silencia chime |

### 5.1 MENU PRINCIPAL

Ordem exata: **Relógio; Rádio FM; Rádio Web; Alarmes; Chime; Configurações**. Mostrar lista visível, foco inicial na fonte atual (ou último item utilizado para utilitários), navegação A circular, A clique confirma, B clique volta. Não parar áudio para abrir menu. Ao regressar de um utilitário, voltar a este menu com item anterior focado; B novamente retorna à fonte de origem.

## 6. Relógio e Nixies

### CLOCK_HOME

Preservar hora `HH:MM`, segundos, dia/data, temperatura e umidade do SHT41 (inteiros com `--` quando indisponíveis), sino do chime, próximo alarme, RTC/NTP e quantidade de alarmes. O relógio Nixie acompanha a hora enquanto o acionamento de alta tensão estiver habilitado pela política elétrica já existente. O TFT pode dormir sem interromper Nixies, RTC, chime ou alarmes.

- `A_ROTATE`: ajusta brilho Nixie **0..15**, feedback visual se TFT aceso. `0` desliga os dígitos conforme o comportamento atual; não desligar o processamento RTC.
- `B_ROTATE`: alterna o **cartão inferior**, sem alterar a hora: `Próximo alarme` (padrão), `Sensores`, `Estado RTC/NTP`. Girar para trás/para frente percorre circularmente.
- `B_CLICK`: abre **Contexto Relógio**: Ajustar hora; Alarmes; Chime; Brilho Nixies; Status do sistema. `B_CLICK` dentro de menu volta.
- Mostrar `NTP: última sincronização` e não `NTP: OK` como se estivesse conectado continuamente: no modo relógio o Wi-Fi pode estar desligado, segundo o firmware original. Tela de status distingue `não conectado`, `sincronizado anteriormente` e `RTC válido`.

### Ajustar hora

Exibir `HH:MM`; `A_ROTATE` alterna horas/minutos, `B_ROTATE` modifica campo com wrap (00..23 / 00..59), `A_CLICK` confirma e atualiza RTC sem alterar data, `B_CLICK` cancela. Falha de gravação mantém editor e mostra erro real.

### Nixies avançado

`Válvula acesa`, `Todas apagadas`, `BCD estabilizando` são parâmetros técnicos **existentes e voláteis**; ficam em Configurações > Relógio > Nixies > Temporizações (Avançado), nunca como ajuste de uso cotidiano. Respeitar as unidades e limites reais do código: não inventar intervalos nem persistência. Exibir aviso `Avançado: alterações até reiniciar`.

## 7. Rádio Web

### WEB_HOME

Preservar nome, faixa quando existir, estrelas, codec, bitrate, Wi-Fi, barra de buffer em segundos, hora e volume. O estado de conexão aparece **sem substituir toda a interface por tela modal**, salvo erro impeditivo: `CONECTANDO`, `BUFFERIZANDO`, `RECONECTANDO`, `SEM ÁUDIO` como faixa de status. A informação técnica permanece disponível sempre que conhecida. Não exibir metadados antigos como se pertencessem à nova estação.

### WEB_QUICK_SELECTOR

- `B_ROTATE` abre o seletor no primeiro detente e aplica esse deslocamento **uma vez**. Nunca troca de estação até confirmação.
- Mostrar `nome`, `posição N/N`, `estrelas` e rótulo `PRÉ-SELEÇÃO`. O áudio da estação atual continua.
- `B_CLICK` confirma; se a estação é a mesma, fecha sem reconectar. Para outra estação, inicia conexão assíncrona e volta à tela principal com indicador adequado.
- `A_CLICK` apenas cancela a pré-seleção; é necessário outro clique A para abrir Menu Principal. Timeout de 8 s cancela.
- `A_ROTATE` altera volume normalmente, sem mexer na estação destacada.
- Lista vazia: exibir `Nenhuma rádio cadastrada` e instrução para cadastrar pela interface Web; não mostrar botões inexistentes.
- Cadastro, exclusão, ordenação e avaliação das rádios permanecem **exclusivamente na interface Web**. Estrelas são informativas no TFT.

### Informações e recuperação

Em **Configurações > Rádio Web** disponibilizar `Informações da rede` (SSID, BSSID, IP/interface, canal, dBm) e `Reconectar estação atual` (ação explícita). Esses dados deixam de ocupar o clique principal de B. Se Wi-Fi estiver ausente, indicar status real; não inventar IP.

## 8. Rádio FM — uso direto inspirado em receptores TEF6686 maduros

### FM_HOME

Preservar frequência, `STEREO/MONO/BUSCANDO`, nome RDS PS, Radiotext, nível `dBµV`, hora e volume. Acrescentar **indicadores textuais discretos de modo**, passo e BW atual onde couber, sem redesenho arbitrário: por exemplo `MANUAL · 100 kHz · BW AUTO`.

- `A_ROTATE`: volume 0..21; sobreposição 2 s.
- `B_ROTATE` no modo `SCAN`: inicia busca para frente/trás. Uma busca ativa não deve receber fila infinita de giros; ao novo comando, cancelar/substituir a busca quando o driver permitir. Exibir `BUSCANDO`.
- `B_ROTATE` no modo `MANUAL`: aplica o passo configurado e respeita os limites reais de faixa do firmware. Não presumir região nova.
- `B_CLICK`: abre **Contexto FM**.
- Se o tuner ainda estiver ativando, reter o último comando/delta válido de sintonia de maneira limitada; nunca perder silêncio ou criar fila descontrolada.

### FM_CONTEXT — ordem exata v1

1. **Sintonia** — modo `SCAN/MANUAL`; passo `50/100/200 kHz`.
2. **Largura (BW)** — `AUTO` + 16 larguras fixas.
3. **Áudio e recepção** — `ESTÉREO AUTO/MONO`, `Softmute ON/OFF`, `HighCut AUTO/OFF`, `De-ênfase 50/75 µs`, `Noise Blanker ON/OFF`.
4. **RDS e dados** — `RDS ON/OFF`, dados PS/RT/PI quando efetivamente fornecidos; não ativar interface técnica inexistente sem implementar leitura.
5. **Avançado** — RF AGC, iMS, CEQ, Stereo Blend, Stereo High Blend, Level Offset, Bandwidth Options.

**Não mostrar na v1:** `Memórias FM`, `AF`, `DX Scan`, `Auto memória` ou `Squelch` se não existirem backend e dados persistentes validados. Contrato de futura integração na seção 15.

### Valores exatos, sem reinterpretar

| Parâmetro | Valores |
|---|---|
| BW | AUTO, 56, 64, 72, 84, 97, 114, 133, 151, 168, 184, 200, 217, 236, 254, 287, 311 kHz |
| Passo | 50 / 100 / 200 kHz |
| Estéreo | AUTO / MONO |
| iMS, CEQ, Noise Blanker, Softmute, RDS | ON / OFF |
| HighCut | AUTO / OFF |
| De-ênfase | 50 / 75 µs |
| RF AGC | 84,0 a 92,0 dBµV, passo 1,0 |
| Stereo Blend / Stereo High Blend | AUTO / OFF |
| Level Offset | −48,0 a +15,0 dB, passo 1,0 |
| Bandwidth Options | IIR / DE-ÊNFASE / FIR |

**Política de edição:** na lista FM `A gira = navega; A clica = abre editor; B clica = volta`. No editor `B gira = prévia (quando reversível)`, `A clica = aplica e persiste`, `B clica = cancela e restaura valor anterior`. Listas e opções enumeradas FM seguem a navegação circular da seção 2.1; booleanos e pares como `AUTO/MONO` ou `50/75 µs` alternam com qualquer sentido de giro. Nunca persistir uma opção FM a cada detente no modo de navegação. Para parâmetros que não admitam reversão imediata no driver, **não aplicar prévia**: aplicar apenas ao confirmar. Sinalizar indisponibilidade técnica sem fingir sucesso.

### BW

O seletor BW é uma lista circular com `AUTO` seguido dos 16 valores. `A gira` percorre em 360° lógicos, `A clica` confirma e salva, `B clica` cancela sem deixar a largura de teste persistida. Na lista principal não executar alteração apenas por focar um item.

### Informações técnicas FM

A tela técnica completa consta como **desabilitada** no levantamento original (`dados.detalhesTecnicos = false`). Na v1, a seção `RDS e dados` deve exibir só métricas já disponíveis e verificadas: frequência, PS/RT, nível e estéreo. Não prometer PI, USN, WAM, offset ou MOD sem ligação comprovada do estado de leitura ao TFT; esses campos só poderão entrar após implementação e validação separada.

## 9. Alarmes — lista, editor e execução

### Lista

Mostrar até 4 linhas visíveis com `HH:MM · nome`, recorrência, fonte e estado `ATIVO/OFF`; item final `+ CRIAR ALARME`. Limite: **20 alarmes**. `A gira` seleciona; `A clica` edita/cria; `B clica` volta ao pai. Ao criar, abrir rascunho com **07:00, SEG–SEX, FM, volume 10/21, duração 30 min, ativo, nome Alarme**; nada é salvo até confirmação explícita.

### Editor — ordem e estrutura

1. **Hora** (`HH:MM`, um único editor com 2 campos, sem submenus separados de hora/minuto).
2. **Repetição** (`SEG–SEX`, `SÁB–DOM`, `TODOS`, `PERSONALIZADO`, `DATA ÚNICA`).
3. **Fonte** (`RÁDIO FM`, `RÁDIO WEB`, `DFPLAYER`, `SOM PADRÃO`, se o fallback existente admitir seleção direta; se não admitir, esta opção deve ser oculta e documentada como pendência de backend).
4. **Arquivo DFPlayer** (somente quando a fonte é DFPlayer; 001.MP3 até último válido).
5. **Volume** (`1..21`, nunca converter para porcentagem).
6. **Tempo máximo** (`1..60 min`).
7. **Nome** (`12 caracteres`, espaço/A–Z/0–9/hífen; sem acento na representação atual).
8. **Ativo** (`SIM/NÃO`).
9. **Excluir** (apenas alarmes já persistidos, com confirmação).

Comportamento: `A gira` foca campo; `A clica` abre editor desse campo; `B gira` ajusta o valor dentro do editor; `A clica` confirma o **rascunho** do campo e volta; `B clica` cancela o campo. Campos enumerados seguem a circulação da seção 2.1. Em **Ativo**, qualquer detente de `B`, em qualquer sentido, alterna `SIM ↔ NÃO`; não existe sentido exclusivo para ativar ou desativar. No editor principal, `B clica` descarta imediatamente um rascunho novo sem alterações e volta à lista. Havendo alterações, o primeiro `B clica` abre o modal circular `Salvar / Descartar / Continuar editando`, inicialmente em **Descartar**; o segundo `B clica` descarta o rascunho e volta à lista, sem exigir que o usuário procure uma opção. `A gira` e `A clica` continuam permitindo escolher e confirmar qualquer opção do modal. Ao salvar mostrar `SALVO` ou mensagem de erro e manter rascunho em caso de falha.

### Repetição

- **SEG–SEX**, **SÁB–DOM**, **TODOS**: conjuntos predefinidos.
- **PERSONALIZADO**: abrir grade DOM, SEG, TER, QUA, QUI, SEX, SÁB. `A gira` escolhe dia ou `CONCLUÍDO`; `A clica` marca/desmarca ou confirma em `CONCLUÍDO`. Impedir conjunto vazio. `B clica` cancela e retorna sem mudar o rascunho anterior. `CONCLUÍDO` é item visível, não gesto escondido.
- **DATA ÚNICA**: editor `DD/MM/AAAA` usando `A gira` para alternar campo, `B gira` para mudar valor respeitando dias do mês/ano bissexto, `A clica` confirma, `B clica` cancela. Não converter um alarme de data única em semanal ao simplesmente abrir/fechar o editor. Validar data no passado com mensagem clara. Reusar o armazenamento do JSON/WEB existente; se o editor do TFT não conseguir preservar esse esquema, bloquear somente essa nova criação até corrigir backend, sem danificar alarmes existentes.

### Fonte sonora de alarme

- FM toca **última frequência efetivamente utilizada**; Web toca **última estação efetivamente selecionada**. O editor **não** introduz seleção de emissora/URL.
- DFPlayer permite escolher arquivo e ouvir prévia. A prévia deve permanecer ativa ao confirmar **Arquivo DFPlayer** e continuar durante o editor de **Volume**; ao abrir diretamente o volume de um alarme DFPlayer, iniciar a prévia do arquivo selecionado. Encerrar a prévia ao cancelar qualquer um desses campos, ao sair do conjunto `Arquivo/Volume` ou ao abandonar o editor do alarme, restaurando o áudio/arquivo anterior.
- `Som padrão` já funciona como fallback automático no firmware de origem; não inventar arquivo ou mecanismo novo. Seleção direta só deve aparecer após comprovação de suporte ao mesmo mecanismo.
- Falha na fonte escolhida aciona o fallback existente, com aviso; se nem fallback existir, mostrar falha de alarme sem travar relógio/navegação.

### ALARM_ACTIVE

Sobreposição prioritária em tela cheia: `ALARME`, nome, `VOLUME n/21`, soneca acumulada e ações dos botões. `A gira` ajusta **somente o volume desse alarme**. `A clica` silencia o toque, soma 5 minutos à cadeia de soneca e retorna ao Relógio; o total acumulado é limitado a 30 minutos. Ao atingir 30 minutos, A não agenda nova soneca. `B clica` cancela o alarme e qualquer soneca pendente e retorna ao Relógio. `B gira` não faz nada e **não** encerra. Não reabrir edição antiga nem alterar permanentemente volume geral/fonte favorita. Respeitar duração configurada. O alarme deve ocorrer mesmo com TFT apagado, durante FM/Web ou com menus abertos.

## 10. Chime

**Lista exata:** Chime ativo (SIM/NÃO); Periodicidade (1/5/15/30/60 min); Arquivo DFPlayer (catálogo real); Volume (1..21); Silêncio noturno (SIM/NÃO); Início silêncio (00:00..23:00 em hora cheia); Fim silêncio (00:00..23:00 em hora cheia).

- Lista: A gira destaca, A clica abre editor, B clica volta.
- Editor: B gira altera valor; A clica confirma, aplica e persiste; B clica cancela restaurando valor original. Campos enumerados são circulares; em `Chime ativo` e `Silêncio noturno`, qualquer sentido de giro alterna `SIM ↔ NÃO`.
- Prévia de som/volume só durante edição pertinente; parar ao cancelar ou sair para outro campo que não seja volume/arquivo. Não interromper o rádio permanentemente após prévia.
- Início igual a fim significa **janela desabilitada**, mesmo que silêncio noturno esteja marcado; texto explicita `SEM JANELA DE SILÊNCIO`.
- Qualquer giro ou clique durante a execução do **chime** apenas silencia o chime, consumindo o evento. Não navegar nem mudar parâmetro no mesmo evento. Alarme programado preempta chime.

## 11. Configurações

**Lista principal v1, ordem:** Relógio; Tela; Som; Rádio FM; Rádio Web; Sistema. A lista e todas as sublistas são circulares conforme a seção 2.1. Alguns itens são apenas agrupamentos/atalhos para capacidades existentes; **não** adicionar controles de hardware não comprovados.

### Relógio

- Ajustar hora (editor definido acima).
- Sincronização automática (SIM/NÃO; persistência após confirmação).
- Brilho Nixies (0..15, mesmo valor que A na tela Relógio; aplicar ao confirmar).
- Nixies > Temporizações (Avançado): válvula acesa / todas apagadas / BCD estabilizando. Somente valores reais do firmware e **sem persistência**, conforme original.

### Tela

- Repouso TFT: `DESLIGADO, 1, 2, 5, 10, 15, 30 min`.
- Tema: `LARANJA, VERDE, AZUL, BRANCO, VERMELHO, SÓ LARANJA` (6 paletas existentes). Alteração durante editor é prévia reversível; cancelar restaura paleta anterior e força repintura consistente.
- **Não** apresentar `Brilho TFT` se o driver/backlight não oferecer controle real.

### Som

- Atenuação individual: FM, WEB, DFPLAYER, de `0` até `−30 dB` (passo de 1 dB); editor com aplicação e salvamento ao confirmar.
- Volume geral 0..21 continua acessível diretamente pelas telas de áudio e não ganha persistência nova por acidente.

### Rádio FM

- Acesso às preferências FM definidas na seção 8, sem criar valores duplicados com estados divergentes. Usar o mesmo modelo e a mesma persistência da tela contextual FM.

### Rádio Web

- `Rede e interface`: SSID, BSSID, IP, canal, RSSI em dBm, e mensagem de ausência de conexão.
- `Reconectar estação atual`: solicitação explícita sem trocar para outra estação.
- Cadastro da lista de Web é **somente pela interface Web existente**.

### Sistema

- Informações de firmware/hardware **apenas se os dados já estiverem disponíveis**; status RTC/NTP/rede realmente conhecido.
- Configuração de Wi-Fi segue pelo navegador, não inventar teclado virtual no TFT.
- `Reiniciar` ou `Restaurar padrões` **não entram nesta versão** sem rotina já existente e confirmação de segurança adequada.

## 12. Repouso do TFT, modo relógio e boot

- TFT apagado **não** significa fonte desligada. Web/FM, alarmes, RTC, Nixies e chime seguem com a política existente.
- O desligamento lógico é um estado distinto do repouso do TFT: com o TFT aceso, pressão longa em A encerra as fontes de uso normal e desliga TFT/Wi-Fi/servidor, preservando RTC, Nixies, alarmes e chime. Se somente o repouso automático do TFT estiver ativo, a pressão longa apenas acorda a tela; não inicia o desligamento lógico. Quando o sistema estiver efetivamente desligado, outra pressão longa religa no modo Relógio.
- A entrada em `Desligado` não navega nem renderiza `CLOCK_HOME`: o TFT apaga diretamente da tela atual e uma rotina de standby independente encerra silenciosamente as fontes. `CLOCK_HOME` apenas reutiliza essa rotina elétrica quando o usuário seleciona Relógio.
- Em `Desligado`, `A_ROTATE` continua ajustando o brilho Nixie sem acordar o TFT. Se um alarme estiver em execução, a prioridade de `A_ROTATE` passa temporariamente ao volume do alarme e retorna ao brilho quando o evento termina.
- Os tempos de repouso são os da seção 11. Não apagar enquanto houver editor não salvo, alerta crítico ou alarme tocando.
- Com o TFT apagado: `A_ROTATE` em Relógio altera brilho sem acender; outros eventos acordam e executam sua ação uma vez. Em FM/Web `A_ROTATE` acorda e altera volume; `B_ROTATE` acorda e realiza sintonia/pré-seleção. Um evento não deve ser aplicado duas vezes.
- Boot: Splash não bloqueia indefinidamente. Estado inicial `CLOCK_HOME`. Sem Wi-Fi configurado, mostrar aviso de configuração com SSID/IP do modo de provisionamento **somente se o serviço realmente estiver ativo**, mas relógio/RTC/alarmes permanecem utilizáveis; não deixar o usuário preso num aviso enquanto não configurar rede.
- Alternância FM ↔ WEB ↔ CLOCK deve cancelar operações pendentes da fonte abandonada, respeitando mute/power-sequencing existente, sem estalos e sem liberar hardware ainda em uso. A navegação não modifica etapas elétricas ou de áudio fora do escopo.

## 13. Confirmações, erros e persistência

- **Preview** = efeito temporário reversível; **Confirmar** = aplicar + persistir (quando a preferência é persistente); **Cancelar** = restaurar valor efetivo anterior.
- Sucesso: pequeno aviso `SALVO` durante 1,2 s, sem mudar a tela de origem.
- Falha de gravação: `NÃO FOI POSSÍVEL SALVAR`, manter editor e valores de rascunho, não afirmar êxito.
- Falha de rede Web: manter estação selecionada/última disponível com status real e oferecer `Reconectar`; não congelar a interface. Se impossível, mensagem de erro e retorno seguro ao modo anterior, não reinicialização espontânea.
- Configurações FM antes salvas a cada detente passam a persistir **apenas na confirmação**; manter driver e armazenamento sincronizados e restaurar em cancelamento quando houver prévia.
- Relógio/Nixies: brilho segue política original de persistência, e os três tempos de multiplexação continuam voláteis.
- Operações assíncronas carregam identificador de geração: resultado tardio de uma conexão/scan anterior não modifica fonte ou tela atual.
- Não gravar NVS a cada refresh de nível, segundo, scroll ou giro não confirmado; evitar desgaste e inconsistências.

## 14. Matriz de aceitação (obrigatória)

| ID | Teste | Resultado esperado |
|---|---|---|
| NAV-01 | A clica na tela Relógio/FM/Web | Menu principal aparece com 4 itens visíveis e seleção clara |
| NAV-02 | B clica no Menu principal | Retorna à fonte anterior sem mudança |
| NAV-03 | Entrar e sair de Alarmes por B | Retorna ao menu que o abriu; outro B retorna à fonte |
| NAV-04 | Abrir menu durante conexão Web | Não troca fonte para Relógio; não trava |
| NAV-05 | Trocar fonte com Web ainda conectando | Callback velho não modifica fonte/tela nova |
| NAV-06 | Todo rodapé | Descreve ações reais do estado atual |
| NAV-07 | A gira em FM/Web | Volume muda entre 0 e 21, overlay 2 s |
| NAV-08 | A gira no Relógio | Nixies 0..15, sem interferir em áudio |
| NAV-09 | B gira em Web | Apenas pré-seleção; áudio anterior continua |
| NAV-10 | B clica em Web quick selector | Confirma a estação; estação igual não reconecta |
| NAV-11 | A clica em Web quick selector | Só cancela; não abre outro menu no mesmo clique |
| NAV-12 | Seletor Web inativo por 8 s | Cancela prévia e mantém áudio anterior |
| NAV-13 | FM em MANUAL, giro B | Aplica passo configurado e respeita limites |
| NAV-14 | FM em SCAN, giro B | Busca no sentido correto com feedback |
| NAV-15 | BW focada e B clica (cancelar editor) | Mantém BW anterior, não grava |
| NAV-16 | Editar RF AGC e confirmar | Valor válido aplicado uma vez e persistido |
| NAV-17 | Abrir dados FM | Só mostra métricas implementadas, nunca campo inventado |
| NAV-18 | Editar alarme 07:00 em 07:30 | Hora e minuto alterados na mesma tela de campo |
| NAV-19 | Sair do alarme com mudanças | Oferece Salvar/Descartar/Continuar editando |
| NAV-20 | Cancelar campo de alarme | Rascunho anterior não muda |
| NAV-21 | Criar alarme data única | Preserva data no JSON e não converte em recorrente |
| NAV-22 | Alterar alarme de data única sem mexer em repetição | Mantém `DATA ÚNICA` |
| NAV-23 | Desmarcar último dia de alarme personalizado | Operação recusada com aviso curto |
| NAV-24 | Escolher FM/Web em alarme | Usa última frequência/estação, sem seletor novo |
| NAV-25 | Disparar alarme em menu/TFT apagado | Alarme toca e mostra sobreposição |
| NAV-26 | Girar A durante alarme | Ajusta volume; não encerra |
| NAV-27 | Clicar A durante alarme | Silencia, soma 5 min de soneca e volta ao Relógio |
| NAV-27B | Clicar B durante alarme | Cancela a cadeia e volta ao Relógio |
| NAV-28 | Girar durante chime | Silencia chime sem navegar no mesmo evento |
| NAV-29 | Cancelar prévia de cor | Tema antigo reaparece completamente |
| NAV-30 | Cancelar editor de atenuação | Valor efetivo anterior preservado |
| NAV-31 | Falhar gravação de alarme | Rascunho mantido e erro mostrado |
| NAV-32 | Repouso TFT durante FM/Web | Áudio e Nixies/RTC não sofrem mudança involuntária |
| NAV-33 | A gira no relógio com TFT apagado | Muda brilho, não acorda TFT |
| NAV-34 | B gira com TFT apagado no Web | Acorda e faz pré-seleção exatamente uma vez |
| NAV-35 | Alterar fonte durante scan/conexão | Sem telas tardias nem comandos na fonte antiga |
| NAV-36 | Lista Web sem estações | Informa ausência e mantém navegação funcional |
| NAV-37 | Long press A de 3 s | Acorda o TFT em repouso ou alterna sistema desligado/Relógio; não gera clique ao soltar |
| NAV-38 | Percorrer menus 5 min | Sem flicker excessivo, deadlock, perda de estado ou uso irregular de heap |
| NAV-39 | Confirmar arquivo DFPlayer e ajustar volume do alarme | Prévia permanece audível entre Arquivo e Volume; cancelar ou sair desse conjunto encerra e restaura o áudio anterior |
| NAV-40 | Girar nos dois sentidos em listas e opções finitas, incluindo `Ativo` do alarme | Listas dão a volta entre primeiro/último; booleanos alternam em qualquer sentido; nenhum detente fica travado na extremidade |
| NAV-41 | Percorrer listas longas e curtas | A faixa de seleção permanece fixa na segunda linha; os itens se movem circularmente sob ela, sem duplicação para preencher linhas vazias |
| NAV-42 | Abandonar criação/edição de alarme com B | Sem alterações, `B` volta direto à lista; com alterações, o primeiro `B` abre a confirmação e o segundo `B` descarta e sai, sem navegar pelas opções |

## 15. Extensões maduras TEF6686 — **NÃO implementar na migração v1**

A referência principal de comportamento de receptores especializados é o projeto **PE5PVB/TEF6686_ESP32**, que documenta scan manual/automático, S-meter, RDS, memórias, AF, DX e auto memória. Isso inspira a organização, **não** prova que o firmware atual possua essas funções.

**Contrato para futura etapa aprovada separadamente:**

- **Memórias FM:** lista com frequências e PS salvo quando válido, foco A, confirmação A, B volta; salvar emissora atual com confirmação; excluir com confirmação; nenhum armazenamento inventado sem schema persistente. Quantidade de slots é decisão de backend, não pressupor 20.
- **AF automático:** habilitar apenas se tabela AF confiável e lógica de comutação estiverem presentes; nunca alterar frequência silenciosamente sem indicadores, e preservar opção OFF.
- **DX Scan:** execução iniciada e interrompida explicitamente, progresso visível, sem bloquear RTC/alarmes; memórias de scan separadas de rádio normal; não executar scan ao entrar numa tela.
- **Auto memória:** exige política validada de qualidade e deduplicação por PI; não sobrescrever memórias existentes sem consentimento.
- **Squelch e sensibilidade de busca:** requerem confirmação do suporte do driver e avaliação em sinais fracos; não exibir valores fictícios.

A inclusão futura desses recursos usa o mesmo contrato de A/B e as mesmas regras de persistência, e depende de nova aprovação do escopo.

## 16. Instruções fechadas ao agente implementador

**Executar exatamente nesta ordem:**

1. **Auditoria estática:** identificar em `radio_web_tef6686.ino` o dispatcher dos encoders, estados, temporizadores e pilha atual; em `src/render/display_radio.h/.cpp` e `src/render/ui_tft.cpp` os modelos/rodapés; em `src/nucleo/alarmes.h/.cpp`, `src/audio/chime.h/.cpp`, `src/nucleo/configuracoes_usuario.h/.cpp`, `src/radio/radio_fm.h/.cpp` e `src/perifericos/nixie.cpp` os APIs e limites reais.
2. **Matriz de rastreabilidade:** para cada requisito desta especificação, apontar `EXISTE`, `ALTERAR`, `CRIAR UI`, `DEPENDE BACKEND` ou `FORA V1`, citando arquivo e símbolo. Não modificar código antes dessa matriz.
3. **Centralizar o dispatcher:** introduzir uma camada de eventos/estados reutilizando o controle de render já existente. Não criar novos donos do TFT nem acessar driver a partir de telas.
4. **Implementar na ordem:** menu principal/pilha → menus contextuais → Web quick selector → FM → Relógio → Chime → Alarmes → Configurações → overlays/repouso.
5. **Manter compatibilidade de dados:** configurações, JSON de alarmes, rádios Web e último FM/Web; não eliminar campos usados pela interface Web existente.
6. **Testes de aceitação:** executar NAV-01..NAV-42; para testes que dependam de hardware, registrar `PENDENTE DE HARDWARE`, não marcar como aprovado por inspeção de código.
7. **Entrega:** fornecer changelog por arquivo, matriz de rastreabilidade, evidências de teste, limitações verificadas e lista de pendências reais. Não afirmar implementação de memórias/AF/DX se não foi feita.

**Proibição expressa:** não redesenhar ícones, temas, tamanhos de fonte e telas principais por iniciativa própria. Não reinterpretar `A`/`B`, salvar dados silenciosamente, criar controles sem backend ou remover funções existentes para simplificar o fluxo.

## 17. Referências técnicas

- Levantamento do próprio projeto: `Markdown colado(6).md` — informações atuais de interface e limites.
- [PE5PVB — TEF6686_ESP32](https://github.com/PE5PVB/TEF6686_ESP32) — referência de experiência de receptores DX e menus.
- [Wiki — Menu options explained](https://github.com/PE5PVB/TEF6686_ESP32/wiki/Menu-options-explained) — categorias FM, scan, RDS, AF, memória.
- [TEF6686 PA1RKT Arduino](https://github.com/renekint/tef6686_pa1rkt_arduino) — referência alternativa para tuning, largura, squelch e navegação por encoder.
- [NXP TEF668x — características técnicas](https://www.nxp.com/docs/en/brochure/75017468.pdf) — funções reais do receptor e distinção entre recursos base e avançados.

---

**Critério de conclusão:** a migração v1 está concluída quando a navegação satisfaz os requisitos comportamentais verificáveis deste documento, sem regressões nos recursos documentados no levantamento original, com dependências de backend explicitamente apontadas e nenhuma função simulada no TFT.
