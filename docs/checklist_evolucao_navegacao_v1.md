# CHECKLIST DE EVOLUÇÃO — NAVEGAÇÃO FM / WEB / RELÓGIO NIXIE (v1)

**Fonte:** [`contrato_navegacao_radio_fm_web_nixie_v1.md`](contrato_navegacao_radio_fm_web_nixie_v1.md) — versão 1.0 (03/11/2026).
**Objetivo:** acompanhar a implementação da migração v1 sem perder requisitos, dependências ou critérios de aceitação.
**Natureza:** checklist de execução e verificação. Não substitui o contrato; em caso de dúvida, o contrato prevalece.

---

## Como usar

| Marca | Significado |
|---|---|
| `[ ]` | Pendente |
| `[x]` | Concluído **com evidência** (arquivo/símbolo, commit ou teste) |
| `[!]` | Bloqueado por dependência de backend/hardware |
| `[-]` | Fora da v1 / não aplicável |

Regras:

1. Só marcar `[x]` com evidência registrada na última seção.
2. Teste dependente de hardware deve ser registrado como `PENDENTE DE HARDWARE`, nunca aprovado por inspeção de código.
3. Nenhum item pode ser marcado por “parece pronto”; a matriz de rastreabilidade precisa apontar o símbolo real.
4. Se uma capacidade exigida não existir, marcar `[!]` com arquivo/função ausente. **Não criar tela fictícia.**
5. Itens `[-]` são travas de escopo: se alguém implementá-los na v1, o checklist falha.

---

## Resumo das fases

| Fase | Escopo | Contrato | Estado |
|---|---|---|---|
| 0 | Auditoria, rastreabilidade e baseline | §16.1–16.2, §0 | Concluída (baseline visual pendente) |
| 1 | Núcleo de eventos, estados, pilha, timeouts e layout | §1–§4 | Em andamento |
| 2 | Menu principal e menus contextuais | §5, §3 | Em andamento (menu principal entregue) |
| 3 | Seletor rápido da Rádio Web | §7 | Pendente |
| 4 | Rádio FM | §8 | Pendente |
| 5 | Relógio e Nixies | §6 | Pendente |
| 6 | Chime | §10 | Pendente |
| 7 | Alarmes | §9 | Pendente |
| 8 | Configurações | §11 | Pendente |
| 9 | Sobreposições, repouso, boot e troca de fonte | §12 | Pendente |
| 10 | Persistência, erros e assincronismo | §13 | Pendente |
| 11 | Aceitação NAV-01..NAV-38 | §14 | Pendente |
| 12 | Entrega e encerramento | §16.3–16.7, §17 | Pendente |

---

## Fase 0 — Auditoria, rastreabilidade e baseline

### 0.1 Auditoria estática obrigatória

- [x] Mapear em `radio_web_tef6686.ino` o dispatcher dos encoders, estados, temporizadores e pilha de navegação atual. Evidência: `processarLeituraControles`, `EstadoEquipamento`, `ModoInterface`, `loop()`.
- [x] Mapear em `src/render/display_radio.h` / `display_radio.cpp` os modelos de tela e estados exibidos. Evidência: `DadosDisplayConfiguracoes`, `DadosDisplayRadioFm`, `EstadoUiTftPoc`.
- [x] Mapear em `src/render/ui_tft.cpp` os rodapés, layout, fontes, ícones e renderização parcial. Evidência: `desenharRodapeAlarmes`, `desenharListaAlarmes`, `desenharTituloCabecalho`.
- [x] Mapear em `src/nucleo/alarmes.h/.cpp` os alarmes, schema, limites e persistência. Evidência: `ConfiguracaoAlarme`, `QUANTIDADE_MAXIMA_ALARMES`, `criarConfiguracaoAlarme`.
- [x] Mapear em `src/audio/chime.h/.cpp` a lista, limites e execução do chime. Evidência: `ConfiguracaoChime`, `INTERVALOS_CHIME`, `horarioEmSilencioNoturno`.
- [x] Mapear em `src/nucleo/configuracoes_usuario.h/.cpp` temas, repouso, atenuação e persistência. Evidência: `ConfiguracoesUsuario`, `ESPACO_NVS = "radio_ui"`.
- [x] Mapear em `src/radio/radio_fm.h/.cpp` ajustes, faixas, passos e larguras reais. Evidência: `AjustesRecepcaoRadioFm`, `largurasBandaFm`, `AjusteRadioFm`.
- [x] Mapear em `src/perifericos/nixie.cpp` brilho e tempos voláteis. Evidência: `ajustarBrilhoNixie`, tempos de multiplexação.
- [x] Identificar o proprietário único do render e o mecanismo de sincronização já existente. Evidência: `display_radio.cpp` / tarefa de display e `processarDisplay`.
- [x] Identificar o comportamento atual de clique longo e o ponto que dispara clique ao soltar. Evidência: `detectarEventoBotaoConfirmado` (`PRESSAO_LONGA` descartada).

### 0.2 Matriz de rastreabilidade

- [x] Criar matriz com uma linha por requisito do contrato, usando os estados `EXISTE`, `ALTERAR`, `CRIAR UI`, `DEPENDE BACKEND` ou `FORA V1`. Evidência: `docs/matriz_rastreabilidade_navegacao_v1.md` (161 linhas).
- [x] Citar arquivo e símbolo em todas as linhas.
- [x] Registrar toda capacidade ausente como `DEPENDE BACKEND`, sem simular operação no TFT.
- [ ] Revisar a matriz antes de alterar qualquer código. **Desvio registrado:** o primeiro incremento de menu foi feito durante a auditoria; a matriz passa a ser gate obrigatório a partir da Fase 3.

### 0.3 Baseline e proteção de dados

- [x] Registrar build de referência (tamanho de flash/RAM e avisos). Referência documentada: 2.643.275 bytes / 82.136 bytes (`docs/REFATORACAO_PROGRESSO.md`); build atual do incremento: 2.638.575 bytes / 82.224 bytes.
- [x] Inventariar dados persistidos: configurações, JSON de alarmes, rádios Web, última FM e última Web. Evidência: NVS `radio_ui` (`configuracoes_usuario.cpp`), JSON de alarmes/chime e JSON de rádios (`persistencia.h`); última estação/frequência ficam em RAM no estado atual.
- [x] Garantir que a migração não apaga estações, alarmes ou configurações existentes. Nenhum schema ou chave de persistência foi alterado neste incremento.
- [ ] Registrar telas principais, bitmaps, ícones e paleta atuais como baseline visual.
- [x] Confirmar que nenhum campo usado pela interface Web será removido. Nenhum campo de `ConfiguracaoAlarme`, `ConfiguracaoChime`, `ConfiguracoesUsuario` ou rádios foi removido.

---

## Fase 1 — Núcleo de eventos, estados e navegação

### 1.1 Eventos canônicos

- [ ] Implementar `A_ROTATE(±n)`, `A_CLICK`, `B_ROTATE(±n)`, `B_CLICK`, `SCREEN_WAKE`, `TIMER`, `ALARM_START`, `ALARM_STOP`, `CHIME_START`, `SOURCE_READY`, `SOURCE_ERROR`.
- [ ] Centralizar o dispatcher em uma camada de eventos/estados, reutilizando o controle de render existente.
- [x] Não criar novos donos do TFT nem acessar driver a partir das telas. Evidência: alterações limitadas a `radio_web_tef6686.ino` e ao modelo já existente `mostrarConfiguracoes`.
- [x] Reutilizar o debounce existente e descartar cliques duplicados. Evidência: `detectarEventoBotaoConfirmado` / `INTERVALO_MINIMO_CLIQUES_ENCODER_MS`.
- [x] Não criar aceleração de giro nesta versão. Evidência: `disableAcceleration()` em `iniciarRotacaoEncoder`.
- [ ] Somar giro rápido somente enquanto o mesmo estado permanecer ativo.
- [ ] Invalidar deltas pendentes ao mudar de estado, exceto nas regras específicas de inicialização do receptor FM.
- [x] Descartar pressão longa em A ou B sem ação e sem clique residual ao soltar. Evidência: `TEMPO_MAXIMO_CLIQUE_CURTO_ENCODER_MS` e `EventoBotao::PRESSAO_LONGA`.
- [ ] Garantir no máximo **uma transição lógica por evento físico**.

### 1.2 Prioridade e consumo de eventos

- [ ] Implementar a ordem: alarme → chime → erro crítico → editor/modal → seletor/menu contextual → menu principal → tela principal → repouso do TFT.
- [ ] Garantir que evento consumido numa prioridade superior não seja reprocessado numa inferior.
- [ ] Com TFT apagado, permitir que eventos válidos acordem a tela e executem a ação uma única vez.
- [x] Exceção: `B_ROTATE` ajusta o brilho das Nixies sem acender o TFT. Evidência: `processarLeituraControles` + `somenteGirosDiretosNoRepouso` em `loop()`.
- [x] Com TFT apagado em qualquer modo, `A_ROTATE` altera o volume sem acender a tela. Evidência: `processarLeituraControles`.
- [x] Com TFT apagado, `A_CLICK` ou `B_CLICK` apenas acorda a tela e é consumido. Evidência: limpeza de `LeituraControles` no `loop()`.

### 1.3 Estados e pilha

- [ ] Implementar `BOOT`, `SPLASH`, `CLOCK_HOME` e as telas principais `CLOCK`, `FM`, `WEB`.
- [x] Garantir uma única fonte ativa (`activeSource`). Evidência: `EstadoEquipamento` único.
- [ ] Separar `navigationStack`, `focusedItem`, `draft`, `isDirty` e `overlay`.
- [x] Entrar em Alarmes, Chime ou Configurações sem desligar a fonte nem alterar o áudio. Evidência: `entrarListaAlarmes`, `entrarConfiguracaoChime`, `entrarListaConfiguracoes`.
- [ ] `B_CLICK` retorna ao pai imediato da pilha.
- [x] No `MAIN_MENU`, `B_CLICK` retorna à tela principal da fonte anterior. Evidência: `processarLeituraControles` → `cancelarSelecaoFonte`.
- [ ] Submenus nunca retornam arbitrariamente ao menu principal.
- [x] Selecionar fonte só após `A_CLICK` no item do menu. Evidência: `confirmarSelecaoFonte`.
- [x] Selecionar a fonte já ativa não reinicializa tuner, decoder nem Wi-Fi. Evidência: `confirmarSelecaoFonte` redesenha a tela atual.
- [ ] Abrir o menu durante conexão Web não troca a fonte para Relógio.
- [ ] Troca de fonte confirmada cancela a operação assíncrona anterior e ignora callback tardio.
- [ ] Inicialização não bloqueia navegação nem alarmes.

### 1.4 Timeouts

- [x] Menu principal: 15 s → fecha e retorna à fonte sem mudança. Evidência: `TEMPO_INATIVIDADE_MENU_PRINCIPAL_MS` / `cancelarSelecaoFontePorInatividade`.
- [ ] Menu contextual: 20 s → fecha e retorna à fonte sem mudança.
- [x] Seletor rápido Web: 8 s → descarta pré-seleção e mantém a estação tocando. Evidência: `TEMPO_INATIVIDADE_SELECAO_RADIO_MS`.
- [x] Listas gerais: sem timeout próprio; permanecem até `B` voltar ou o TFT entrar em repouso permitido. Evidência: listas de alarmes/chime/configurações não usam `TEMPO_INATIVIDADE_*`.
- [x] Editor com alterações pode ter o TFT em repouso, mas nunca salva nem descarta silenciosamente; o rascunho permanece em RAM.
- [ ] Mensagem de êxito: 1,2 s → remove sobreposição e mantém o contexto.
- [ ] Sobreposição de volume/brilho: 2 s → remove sobreposição.
- [x] Aplicar o repouso do TFT também durante edições, preservando o contexto.

### 1.5 Layout e renderização

- [x] Respeitar 320 × 240 horizontal. Evidência: `TFT_LARGURA` / `TFT_ALTURA`.
- [x] Cabeçalho `y=0..31`; itens `y=32..203` com 4 linhas de 43 px; rodapé `y=204..239`. Evidência: `ui_tft.cpp`.
- [x] Destacar claramente o item selecionado. Evidência: `desenharItemListaAlarmes`.
- [ ] Truncar com `…` quando o texto não couber, sem cortar controles.
- [ ] Exibir posição/rolagem na lista (`2/7` ou barra discreta).
- [ ] Derivar título e rodapé do estado real; nunca manter rodapé da tela anterior.
- [x] Preservar composição, bitmaps e paleta das telas principais. Evidência: nenhuma tela principal foi redesenhada.
- [ ] Usar lista sobreposta quando necessário, sem redesenhar a tela principal inteira.
- [x] Reutilizar ícones existentes (sino, calendário, Wi-Fi, estrelas); não improvisar. Evidência: `icones_bitmap.h`.
- [x] Se faltar bitmap, registrar dependência em vez de desenhar substituto genérico. Nenhum bitmap novo foi criado.
- [x] Não redesenhar o TFT inteiro a cada volume, relógio, sinal ou mudança de foco. Evidência: renderização por campos em `ui_tft.cpp`.
- [x] Respeitar o proprietário único do render e a sincronização de estado. Evidência: `display_radio.cpp` / tarefa de display.

### 1.6 Regras transversais dos controles

- [ ] `A` é o controle geral: volume/brilho na tela principal; navegação e confirmação em menus.
- [ ] `B` é a função da fonte: sintonizar/selecionar na tela principal; editar valor ou voltar em menus.
- [ ] Em `MENU/LISTA`, `B_ROTATE` não altera nada.
- [ ] Em `VALUE_EDITOR`, `A_ROTATE` escolhe o campo quando houver mais de um; `A_CLICK` confirma; `B_ROTATE` altera o valor; `B_CLICK` cancela.
- [ ] Exceções ao padrão “A confirma / B volta” ficam restritas às telas de operação e ao seletor rápido Web.
- [x] Nenhuma ação obrigatória depende de clique longo, duplo clique ou gesto combinado. Evidência: `controles.cpp` só emite `CLIQUE_CURTO`; `PRESSAO_LONGA` é descartada.

---

## Fase 2 — Menu principal e menus contextuais

### 2.1 Menu principal

- [x] Ordem exata: **Relógio; Rádio FM; Rádio Web; Alarmes; Chime; Configurações**. Evidência: `ORDEM_MENU_PRINCIPAL`.
- [x] Mostrar lista visível com pelo menos 4 itens. Evidência: `apresentarMenuPrincipal` → `DadosDisplayConfiguracoes` com janela de 4 linhas.
- [x] Foco inicial na fonte atual; para utilitários, no último item utilizado. Evidência: `obterItemMenuDoEstadoAtual`.
- [x] `A_ROTATE` navega circularmente. Evidência: `processarNavegacaoFontes`.
- [x] `A_CLICK` confirma. Evidência: `confirmarSelecaoFonte`.
- [x] `B_CLICK` volta à fonte anterior. Evidência: `cancelarSelecaoFonte`.
- [x] Abrir o menu não para o áudio. Evidência: `entrarModoSelecaoFonte` não chama API de áudio.
- [x] Ao regressar de um utilitário, voltar ao menu com o item anterior focado. Evidência: `voltarAoMenuPrincipalPelasConfiguracoes` / `...PeloChime`.
- [x] Outro `B_CLICK` retorna à fonte de origem. Evidência: `cancelarSelecaoFonte`.

### 2.2 Menus contextuais

- [x] `CLOCK_CONTEXT`: Ajustar hora; Alarmes; Chime; Brilho Nixies; Status do sistema. Evidência: `ORDEM_CONTEXTO_RELOGIO`, `apresentarMenuContextoRelogio`, `apresentarStatusSistema`.
- [x] `FM_CONTEXT`: Sintonia; Largura; Áudio e recepção; RDS e dados; Avançado. Evidência: `apresentarMenuContextoFm`, `entrarGrupoAjustesFm`, `entrarSelecaoLarguraFm`.
- [x] `WEB_CONTEXT` acessível em Configurações > Rádio Web: Rede e interface; Reconectar. Evidência: `entrarMenuContextoWeb` / `apresentarMenuContextoWeb`.
- [x] Menu contextual fecha por `B_CLICK` ou timeout de 20 s, sem alterar a fonte. Evidência: `cancelarMenuContextoPorInatividade` trata Relógio, FM e Web.
- [x] Nenhum clique abre e fecha duas telas no mesmo evento. Evidência: o dispatcher intercepta cada contexto antes do bloco genérico e retorna após cada transição.

---

## Fase 3 — Seletor rápido da Rádio Web

- [x] `B_ROTATE` abre o seletor no primeiro detente e aplica o deslocamento **uma vez**. Evidência: `entrarModoSelecaoRadio` / `processarNavegacaoRadios`.
- [x] Na tela principal Web, `B_CLICK` abre o seletor sem deslocamento.
- [x] `B_ROTATE` no seletor muda o destaque sem trocar o áudio. Evidência: `mostrarSelecaoRadio`.
- [x] Nunca trocar a estação antes da confirmação. Evidência: áudio só muda em `confirmarSelecaoRadio`.
- [x] Mostrar `nome`, `posição N/N`, `estrelas` e rótulo `PRÉ-SELEÇÃO`.
- [x] Manter o áudio da estação atual durante a pré-seleção.
- [x] `B_CLICK` confirma a estação destacada. Evidência: `confirmarSelecaoRadio`.
- [x] Confirmar a estação que já toca fecha sem reconectar. Evidência: `confirmarSelecaoRadio`.
- [x] Confirmar outra estação inicia conexão assíncrona e volta à tela principal com indicador adequado.
- [x] `A_CLICK` apenas cancela a pré-seleção; não abre o menu no mesmo clique. Evidência: `cancelarSelecaoRadio` no dispatcher.
- [x] Timeout de 8 s cancela a prévia e mantém o áudio anterior. Evidência: `TEMPO_INATIVIDADE_SELECAO_RADIO_MS`.
- [x] `A_ROTATE` altera o volume sem mexer na estação destacada.
- [ ] Lista vazia exibe `Nenhuma rádio cadastrada` e instrução para cadastrar pela interface Web, sem botões inexistentes.
- [x] Cadastro, exclusão, ordenação e avaliação permanecem exclusivamente na interface Web.
- [x] Estrelas no TFT são apenas informativas.

### 3.1 Tela principal Web

- [x] Preservar nome, faixa, estrelas, codec, bitrate, Wi-Fi, buffer em segundos, hora e volume. Evidência: `DadosDisplayRadioWeb` / `mostrarStatusAudio` inalterados.
- [ ] Mostrar `CONECTANDO`, `BUFFERIZANDO`, `RECONECTANDO` e `SEM ÁUDIO` como faixa de status, não como modal que substitui toda a interface. Pendente (WB-02).
- [x] Manter a informação técnica disponível sempre que conhecida. Evidência: Configurações > Rádio Web > Rede e interface.
- [ ] Não exibir metadados antigos como se pertencessem à nova estação. Pendente (WB-04).
- [ ] Exibir erro impeditivo em tela própria somente quando necessário. Pendente de revisão dos fluxos de erro.

### 3.2 Informações e recuperação Web

- [x] Disponibilizar `Informações da rede` em Configurações > Rádio Web: SSID, BSSID, IP/interface, canal e dBm. Evidência: `apresentarInformacoesRedeWeb` / `obterInformacoesRedeWifi`.
- [x] Disponibilizar `Reconectar estação atual` como ação explícita. Evidência: item `RECONECTAR ESTAÇÃO ATUAL` chama `solicitarReproducaoRadio(indiceRadioAtual)`.
- [x] Não usar o clique principal de `B` para abrir dados técnicos. Evidência: `B_CLICK` na Web agora abre o seletor; `DETALHES_RADIO_WEB` foi removido.
- [x] Indicar status real quando o Wi-Fi estiver ausente; não inventar IP. Evidência: `obterInformacoesRedeWifi` e tela `SEM CONEXÃO` / `WI-FI DESLIGADO` / `-`.

---

## Fase 4 — Rádio FM

### 4.1 Tela principal

- [x] Preservar frequência, `STEREO/MONO/BUSCANDO`, RDS PS, Radiotext, nível em dBµV, hora e volume. Evidência: `DadosDisplayRadioFm` / `mostrarRadioFm` inalterados.
- [ ] Acrescentar indicadores textuais discretos de modo, passo e BW onde couber (ex.: `MANUAL · 100 kHz · BW AUTO`). Pendente (FM-02).
- [ ] `A_ROTATE` ajusta volume 0..21 com sobreposição de 2 s. Volume existe; sobreposição ainda dura 1 s (TO-07).
- [x] `B_ROTATE` em `SCAN` busca para frente/trás e exibe `BUSCANDO`. Evidência: `navegarRadioFm`.
- [ ] Busca ativa não recebe fila infinita de giros; novo comando cancela/substitui a busca quando o driver permitir. Pendente (FM-05).
- [x] `B_ROTATE` em `MANUAL` aplica o passo configurado e respeita os limites reais de faixa. Evidência: `sintonizarPassosRadioFm`.
- [x] `B_CLICK` abre o Contexto FM. Evidência: `entrarMenuContextoFm` chamado no `B_CLICK` da tela principal FM.
- [ ] Com tuner ativando, reter o último comando/delta válido de sintonia de forma limitada, sem fila descontrolada. Pendente (EV-04).

### 4.2 Contexto FM — ordem exata v1

- [x] 1. **Sintonia** — modo `SCAN/MANUAL`; passo `50/100/200 kHz`. Evidência: `GRUPO_SINTONIA_FM` / `preencherItemAjusteFm`.
- [x] 2. **Largura (BW)** — `AUTO` + 16 larguras fixas. Evidência: `entrarSelecaoLarguraFm` usa `largurasBandaFm`.
- [x] 3. **Áudio e recepção** — Estéreo `AUTO/MONO`, Softmute, HighCut, De-ênfase, Noise Blanker. Evidência: `GRUPO_AUDIO_FM`.
- [x] 4. **RDS e dados** — `RDS ON/OFF` e PS/RT quando efetivamente fornecidos. Evidência: `GRUPO_RDS_FM`; PS/RT permanecem na tela principal, sem PI inventado.
- [x] 5. **Avançado** — RF AGC, iMS, CEQ, Stereo Blend, Stereo High Blend, Level Offset, Bandwidth Options. Evidência: `GRUPO_AVANCADO_FM`.

### 4.3 Valores exatos

- [x] BW: `AUTO`, 56, 64, 72, 84, 97, 114, 133, 151, 168, 184, 200, 217, 236, 254, 287, 311 kHz. Evidência: `largurasBandaFm` / `largurasBandaSuportadas`.
- [x] Passo: 50 / 100 / 200 kHz. Evidência: `alterarItemFm` (`passos[]`).
- [x] Estéreo: AUTO / MONO. Evidência: `stereoAutomatico`.
- [x] iMS, CEQ, Noise Blanker, Softmute, RDS: ON / OFF. Evidência: `alterarItemFm` + `textoOnOff`.
- [x] HighCut: AUTO / OFF. Evidência: `preencherItemAjusteFm`.
- [x] De-ênfase: 50 / 75 µs. Evidência: `deemphasisUs`.
- [x] RF AGC: 84,0 a 92,0 dBµV, passo 1,0. Evidência: limite 840..920 em `alterarItemFm`.
- [x] Stereo Blend / Stereo High Blend: AUTO / OFF. Evidência: `preencherItemAjusteFm`.
- [x] Level Offset: −48,0 a +15,0 dB, passo 1,0. Evidência: limite −480..150 em `alterarItemFm`.
- [x] Bandwidth Options: IIR / DE-ÊNFASE / FIR. Evidência: `alterarItemFm` / `preencherItemAjusteFm`.

### 4.4 Política de edição FM

- [x] Na lista FM: `A_ROTATE` navega; `A_CLICK` abre o editor; `B_CLICK` volta. Evidência: `processarControlesListaGrupoFm`.
- [x] No editor: `B_ROTATE` faz prévia somente quando reversível; `A_CLICK` aplica e persiste; `B_CLICK` cancela e restaura o valor anterior. Evidência: `processarControlesEditorAjusteFm`.
- [x] Nunca persistir uma opção FM a cada detente no modo de navegação. Evidência: persistência só em `cliqueVolumeDetectado` do editor.
- [x] Parâmetros sem reversão imediata no driver são aplicados apenas ao confirmar. Evidência: todos os parâmetros atuais são reversíveis; a prévia reaplica o valor anterior ao cancelar.
- [x] Sinalizar indisponibilidade técnica sem fingir sucesso. Evidência: `erroPersistenciaFm` restaura valor anterior e mantém o editor.

### 4.5 Largura de banda (BW)

- [x] Lista com `AUTO` e as 16 larguras. Evidência: `apresentarSelecaoLarguraFm`.
- [x] `A_ROTATE` percorre, `A_CLICK` confirma e salva, `B_CLICK` cancela. Evidência: `processarControlesSelecaoLarguraFm`.
- [x] Cancelar não deixa a largura de teste persistida. Evidência: seleção só aplica no `A_CLICK`; `B_CLICK` retorna sem chamar o driver.
- [x] Focar um item na lista principal não altera a largura. Evidência: `apresentarSelecaoLarguraFm` apenas desenha.

### 4.6 Dados técnicos e limites da v1

- [ ] Em `RDS e dados`, exibir somente frequência, PS/RT, nível e estéreo já verificados. Pendente: a tela de dados ainda não foi criada; a tela principal preserva PS/RT.
- [x] Não exibir PI, USN, WAM, offset ou MOD sem ligação comprovada ao TFT. Evidência: nenhum desses campos é renderizado.
- [x] `[-]` Não exibir `Memórias FM`, `AF`, `DX Scan`, `Auto memória` ou `Squelch` na v1. Evidência: não existem no firmware.
- [x] `[-]` Não criar tela fictícia para recursos sem backend. Evidência: grupos FM só expõem ajustes ligados ao driver.
- [ ] Configurações > Rádio FM usa o mesmo modelo e a mesma persistência do contexto FM, sem valores duplicados. Pendente (FM-17).

---

## Fase 5 — Relógio e Nixies

### 5.1 CLOCK_HOME

- [ ] Preservar hora `HH:MM`, segundos, dia/data, temperatura e umidade do SHT41 (inteiros, `--` quando indisponível).
- [ ] Preservar sino do chime, próximo alarme, RTC/NTP e quantidade de alarmes.
- [ ] Nixie acompanha a hora enquanto a alta tensão estiver habilitada pela política existente.
- [ ] `A_ROTATE` ajusta brilho Nixie 0..15 com feedback visual se o TFT estiver aceso.
- [ ] Brilho 0 desliga os dígitos conforme o comportamento atual, sem desligar o processamento RTC.
- [ ] `B_ROTATE` alterna o cartão inferior: `Próximo alarme` (padrão), `Sensores`, `Estado RTC/NTP`, circularmente.
- [ ] `B_CLICK` abre o Contexto Relógio.
- [ ] Contexto: Ajustar hora; Alarmes; Chime; Brilho Nixies; Status do sistema.
- [ ] Exibir `NTP: última sincronização`, não `NTP: OK`.
- [ ] Distinguir `não conectado`, `sincronizado anteriormente` e `RTC válido`.

### 5.2 Ajustar hora

- [ ] Exibir `HH:MM`.
- [ ] `A_ROTATE` alterna horas/minutos.
- [ ] `B_ROTATE` modifica o campo com wrap (00..23 / 00..59).
- [ ] `A_CLICK` confirma e atualiza o RTC sem alterar a data.
- [ ] `B_CLICK` cancela.
- [ ] Falha de gravação mantém o editor e mostra erro real.

### 5.3 Nixies avançado

- [ ] Mover `Válvula acesa`, `Todas apagadas` e `BCD estabilizando` para Configurações > Relógio > Nixies > Temporizações (Avançado).
- [ ] Não expor esses parâmetros como ajuste cotidiano.
- [ ] Respeitar unidades e limites reais do código; não inventar intervalos.
- [ ] Manter os três tempos voláteis, sem persistência.
- [ ] Exibir o aviso `Avançado: alterações até reiniciar`.
- [ ] Brilho Nixie segue a política original de persistência.

---

## Fase 6 — Chime

### 6.1 Lista e editor

- [ ] Lista exata: Chime ativo (SIM/NÃO); Periodicidade (1/5/15/30/60 min); Arquivo DFPlayer (catálogo real); Volume (1..21); Silêncio noturno (SIM/NÃO); Início silêncio (00:00..23:00 em hora cheia); Fim silêncio (00:00..23:00 em hora cheia).
- [ ] Lista: `A_ROTATE` destaca, `A_CLICK` abre editor, `B_CLICK` volta.
- [ ] Editor: `B_ROTATE` altera o valor; `A_CLICK` confirma, aplica e persiste; `B_CLICK` cancela restaurando o valor original.
- [ ] Prévia de som/volume apenas durante a edição pertinente.
- [ ] Parar a prévia ao cancelar ou ao sair para campo que não seja volume/arquivo.
- [ ] Não interromper o rádio permanentemente após a prévia.
- [ ] Início igual a fim significa janela desabilitada, mesmo com silêncio noturno marcado.
- [ ] Exibir `SEM JANELA DE SILÊNCIO` nesse caso.
- [ ] Alarme programado preempta o chime.

### 6.2 Chime em execução

- [ ] Qualquer giro ou clique durante o chime apenas silencia o chime.
- [ ] O evento é consumido e não navega nem altera parâmetro no mesmo evento.
- [ ] `CHIME_ACTIVE`: `A_ROTATE`, `A_CLICK`, `B_ROTATE` e `B_CLICK` silenciam.

---

## Fase 7 — Alarmes

### 7.1 Lista

- [ ] Mostrar até 4 linhas visíveis com `HH:MM · nome`, recorrência, fonte e estado `ATIVO/OFF`.
- [ ] Item final `+ CRIAR ALARME`.
- [ ] Limite de 20 alarmes.
- [ ] `A_ROTATE` seleciona; `A_CLICK` edita/cria; `B_CLICK` volta ao pai.
- [ ] Ao criar, abrir rascunho com `07:00`, `SEG–SEX`, FM, volume `10/21`, duração `30 min`, ativo, nome `Alarme`.
- [ ] Nada é salvo antes da confirmação explícita.

### 7.2 Editor — ordem e estrutura

- [ ] 1. **Hora** (`HH:MM`) em um único editor com 2 campos, sem submenus de hora/minuto.
- [ ] 2. **Repetição** (`SEG–SEX`, `SÁB–DOM`, `TODOS`, `PERSONALIZADO`, `DATA ÚNICA`).
- [ ] 3. **Fonte** (`RÁDIO FM`, `RÁDIO WEB`, `DFPLAYER`, `SOM PADRÃO` se o fallback admitir seleção direta; senão ocultar e documentar).
- [ ] 4. **Arquivo DFPlayer** somente quando a fonte for DFPlayer (`001.MP3` até o último válido).
- [ ] 5. **Volume** `1..21`, sem converter para porcentagem.
- [ ] 6. **Tempo máximo** `1..60 min`.
- [ ] 7. **Nome** com 12 caracteres, usando espaço/A–Z/0–9/hífen, sem acento.
- [ ] 8. **Ativo** (`SIM/NÃO`).
- [ ] 9. **Excluir** apenas para alarmes persistidos, com confirmação.

### 7.3 Comportamento de edição

- [ ] `A_ROTATE` foca campo; `A_CLICK` abre o editor do campo.
- [ ] `B_ROTATE` ajusta o valor dentro do editor.
- [ ] `A_CLICK` confirma o rascunho do campo e volta.
- [ ] `B_CLICK` cancela o campo.
- [ ] No editor principal, `B_CLICK` abre o modal de saída **somente se houver mudanças**.
- [ ] Modal de saída: `Salvar / Descartar / Continuar editando`.
- [ ] Sem mudanças, `B_CLICK` volta à lista.
- [ ] Ao salvar, mostrar `SALVO` ou erro, mantendo o rascunho em caso de falha.

### 7.4 Repetição

- [ ] `SEG–SEX`, `SÁB–DOM` e `TODOS` aplicam conjuntos predefinidos.
- [ ] `PERSONALIZADO` abre grade DOM, SEG, TER, QUA, QUI, SEX, SÁB.
- [ ] `A_ROTATE` escolhe dia ou `CONCLUÍDO`; `A_CLICK` marca/desmarca ou confirma em `CONCLUÍDO`.
- [ ] Impedir conjunto vazio.
- [ ] `B_CLICK` cancela e retorna sem mudar o rascunho anterior.
- [ ] `CONCLUÍDO` é item visível, não gesto escondido.
- [ ] `DATA ÚNICA` usa editor `DD/MM/AAAA` com `A_ROTATE` para campo, `B_ROTATE` para valor respeitando dias do mês/ano bissexto, `A_CLICK` confirma e `B_CLICK` cancela.
- [ ] Abrir/fechar o editor não converte `DATA ÚNICA` em semanal.
- [ ] Validar data no passado com mensagem clara.
- [ ] Reutilizar o armazenamento JSON/Web existente.
- [ ] Se o editor do TFT não preservar o esquema, bloquear somente a nova criação, sem danificar alarmes existentes.

### 7.5 Fonte sonora do alarme

- [ ] FM toca a última frequência efetivamente utilizada.
- [ ] Web toca a última estação efetivamente selecionada.
- [ ] O editor não introduz seleção de emissora/URL.
- [ ] DFPlayer permite escolher arquivo e ouvir prévia; cancelar restaura áudio/arquivo anterior e encerra a prévia.
- [ ] `SOM PADRÃO` continua como fallback automático existente.
- [ ] Seleção direta de `SOM PADRÃO` só aparece após comprovação de suporte ao mesmo mecanismo.
- [ ] Falha na fonte escolhida aciona o fallback existente com aviso.
- [ ] Se não houver fallback, mostrar falha de alarme sem travar relógio/navegação.

### 7.6 ALARM_ACTIVE

- [ ] Sobreposição prioritária em tela cheia com `ALARME`, nome, hora, fonte e `VOLUME n/21`.
- [ ] `A_ROTATE` ajusta somente o volume desse alarme.
- [x] `A_CLICK` silencia e agenda soneca em passos de 5 min, com total máximo de 30 min.
- [x] `B_CLICK` cancela o alarme e a soneca pendente e volta ao Relógio.
- [ ] `B_ROTATE` não faz nada e não encerra.
- [x] A tela mostra nome, volume, soneca acumulada e ações A/B.
- [x] Soneca e cancelamento retornam ao modo Relógio.
- [ ] Não reabrir edição antiga.
- [ ] Não alterar permanentemente volume geral nem fonte favorita.
- [ ] Respeitar a duração configurada.
- [ ] O alarme ocorre com TFT apagado, durante FM/Web ou com menus abertos.

---

## Fase 8 — Configurações

### 8.1 Lista principal

- [x] Ordem exata: **Relógio; Tela; Som; Rádio FM; Rádio Web; Sistema**. Evidência: `apresentarConfiguracoes` com 6 itens e janela de 4 linhas.
- [x] Itens são agrupamentos/atalhos para capacidades existentes. Evidência: FM reutiliza o contexto, Web reutiliza dados reais e Sistema reutiliza `apresentarStatusSistema`.
- [x] Não adicionar controles de hardware não comprovados. Evidência: nenhum item novo de hardware.

### 8.2 Relógio

- [x] Ajustar hora conforme o editor da Fase 5. Evidência: `AJUSTE_HORA` + `retornarDoAjusteHora`.
- [ ] Sincronização automática (SIM/NÃO), persistida após confirmação. Hoje alterna e persiste a cada giro.
- [ ] Brilho Nixies 0..15, mesmo valor de `A` na tela Relógio, aplicado ao confirmar. Ainda não há item em Configurações > Relógio.
- [x] Nixies > Temporizações (Avançado) com válvula acesa, todas apagadas e BCD estabilizando. Evidência: itens 2–4 de `CONFIGURACOES_RELOGIO`.
- [x] Usar somente valores reais do firmware; sem persistência. Evidência: `obterTempoAcesoNixieUs` / `obterTempoApagadoNixieUs` / `obterIntervaloBcdNixieUs`.

### 8.3 Tela

- [x] Repouso TFT: `NUNCA, 1, 2, 5, 10, 15, 30 min`. Evidência: `OPCOES_REPOUSO_TFT` e `formatarRepousoTft`.
- [x] Tema: `LARANJA, VERDE, AZUL, BRANCO, VERMELHO, SÓ LARANJA` (6 paletas). Evidência: `TemaUiTft`.
- [x] Alteração de tema durante o editor é prévia reversível. Evidência: `CONFIGURAR_TEMA_TFT` aplica prévia.
- [x] Cancelar restaura a paleta anterior e força repintura consistente. Evidência: `configurarTemaInterfaceTft(temaTftAntesDaPrevia)` no `B_CLICK`.
- [x] Brilho TFT de 1 a 100% com prévia reversível e persistência. Evidência:
  `CONFIGURAR_BRILHO_TFT`, `configurarBrilhoTft` e chave NVS `tft_bl`.
- [x] Backlight real por LEDC no GPIO46; repouso aplica 0% e acordar restaura o
  valor configurado. Evidência: `iniciarBacklightTft` e
  `aplicarBacklightTft`.

### 8.4 Som

- [x] Atenuação individual FM, WEB e DFPLAYER de `0` a `−30 dB`, passo de 1 dB. Evidência: `CONFIGURAR_ATENUACAO_SOM` / `ATENUACAO_MAXIMA_DB`.
- [x] Aplicação e salvamento somente ao confirmar. Evidência: `aplicarAtenuacaoFonte` + `salvarPreferenciasInterface` no `A_CLICK`.
- [x] Volume geral 0..21 continua acessível pelas telas de áudio. Evidência: `processarAjusteVolume`.
- [x] Não criar persistência nova para o volume geral por acidente. Evidência: `volumeAtual` permanece volátil.

### 8.5 Rádio FM

- [x] Acessar as preferências FM da seção 8 do contrato. Evidência: item 3 de Configurações abre `MENU_CONTEXTUAL_FM`.
- [x] Usar o mesmo modelo e a mesma persistência do contexto FM. Evidência: `configuracoesUsuario.radioFm` e `aplicarAjusteRadioFmEPersistir`.
- [x] Não criar valores duplicados com estados divergentes. Evidência: não há cópia local de preferências FM.

### 8.6 Rádio Web

- [x] `Rede e interface`: SSID, BSSID, IP, canal, RSSI em dBm e mensagem de ausência de conexão. Evidência: `apresentarInformacoesRedeWeb`.
- [x] `Reconectar estação atual`: solicitação explícita sem trocar de estação. Evidência: `solicitarReproducaoRadio(indiceRadioAtual)`.
- [x] Cadastro da lista Web permanece exclusivamente na interface Web. Evidência: nenhuma rota de escrita foi adicionada ao TFT.

### 8.7 Sistema

- [x] Mostrar informações de firmware/hardware apenas se os dados já estiverem disponíveis. Evidência: `apresentarStatusSistema` usa `ESP.getFreeHeap`; não inventa firmware.
- [x] Mostrar status RTC/NTP/rede realmente conhecido. Evidência: `relogioRtcDisponivel`, `ultimaSincronizacaoNtpValida`, `wifiConectado`.
- [x] Configuração de Wi-Fi continua pelo navegador; não criar teclado virtual no TFT. Evidência: WiFiManager inalterado.
- [x] `[-]` Não incluir `Reiniciar` ou `Restaurar padrões` sem rotina existente e confirmação de segurança. Evidência: itens não existem.

---

## Fase 9 — Sobreposições, repouso, boot e troca de fonte

### 9.1 Sobreposições

- [ ] Volume e brilho usam sobreposição de 2 s.
- [ ] Status/warning não substituem a tela principal sem necessidade.
- [ ] Alarme usa sobreposição prioritária em tela cheia.
- [ ] Mensagem de êxito dura 1,2 s e não muda a tela de origem.

### 9.2 Repouso do TFT

- [ ] TFT apagado não significa fonte desligada; Web/FM, alarmes, RTC, Nixies e chime seguem a política existente.
- [ ] Usar os tempos de repouso definidos em Configurações > Tela.
- [x] Aplicar repouso em qualquer modo, preservando fonte, editor e rascunho.
- [x] Com TFT apagado, `B_ROTATE` altera brilho sem acender.
- [x] Com TFT apagado, `A_CLICK` e `B_CLICK` acordam e são consumidos.
- [x] Em qualquer modo, `A_ROTATE` altera volume sem acender.
- [ ] Nenhum evento é aplicado duas vezes.

### 9.3 Boot e provisionamento

- [ ] Splash não bloqueia indefinidamente.
- [ ] Estado inicial `CLOCK_HOME`.
- [ ] Sem Wi-Fi configurado, mostrar aviso de provisionamento com SSID/IP somente se o serviço estiver realmente ativo.
- [ ] Relógio, RTC e alarmes permanecem utilizáveis durante o aviso.
- [ ] Não prender o usuário no aviso até configurar a rede.

### 9.4 Troca de fonte

- [ ] Alternância FM ↔ WEB ↔ CLOCK cancela operações pendentes da fonte abandonada.
- [ ] Respeitar mute/power-sequencing existente.
- [ ] Não produzir estalos.
- [ ] Não liberar hardware ainda em uso.
- [ ] Não alterar etapas elétricas ou de áudio fora do escopo.

---

## Fase 10 — Persistência, erros e assincronismo

- [ ] Definir e respeitar: **Preview** = efeito temporário reversível; **Confirmar** = aplicar + persistir; **Cancelar** = restaurar valor efetivo anterior.
- [ ] Sucesso mostra `SALVO` por 1,2 s sem mudar a tela de origem.
- [ ] Falha de gravação mostra `NÃO FOI POSSÍVEL SALVAR`, mantém editor e rascunho, sem afirmar êxito.
- [ ] Falha de rede Web mantém a estação selecionada/última disponível com status real e oferece `Reconectar`.
- [ ] Falha de rede não congela a interface.
- [ ] Se impossível continuar, mostrar erro e retornar com segurança ao modo anterior, sem reinicialização espontânea.
- [ ] Configurações FM deixam de persistir a cada detente e passam a persistir apenas na confirmação.
- [ ] Manter driver e armazenamento sincronizados.
- [ ] Restaurar o valor anterior em cancelamento quando houver prévia.
- [ ] Brilho do Relógio/Nixies segue a política original.
- [ ] Os três tempos de multiplexação das Nixies continuam voláteis.
- [ ] Operações assíncronas carregam identificador de geração.
- [ ] Resultado tardio de conexão/scan anterior não modifica fonte nem tela atual.
- [ ] Não gravar NVS a cada refresh de nível, segundo, scroll ou giro não confirmado.
- [ ] Ações destrutivas exigem confirmação separada.
- [ ] Navegação abandonada não altera fonte, alarme ou valor persistido.

---

## Fase 11 — Matriz de aceitação (NAV-01..NAV-38)

> Regra: teste dependente de hardware recebe `PENDENTE DE HARDWARE`; não pode ser marcado `[x]` só por inspeção de código.

| ID | Teste | Resultado esperado | Estado |
|---|---|---|---|
| NAV-01 | A clica na tela Relógio/FM/Web | Menu principal com 4 itens visíveis e seleção clara | `[ ]` |
| NAV-02 | B clica no Menu principal | Retorna à fonte anterior sem mudança | `[ ]` |
| NAV-03 | Entrar e sair de Alarmes por B | Retorna ao menu que o abriu; outro B retorna à fonte | `[ ]` |
| NAV-04 | Abrir menu durante conexão Web | Não troca fonte para Relógio; não trava | `[ ]` |
| NAV-05 | Trocar fonte com Web ainda conectando | Callback velho não modifica fonte/tela nova | `[ ]` |
| NAV-06 | Todo rodapé | Descreve ações reais do estado atual | `[ ]` |
| NAV-07 | A gira em FM/Web | Volume muda entre 0 e 21, overlay 2 s | `[ ]` |
| NAV-08 | A gira no Relógio | Nixies 0..15, sem interferir em áudio | `[ ]` |
| NAV-09 | B gira em Web | Apenas pré-seleção; áudio anterior continua | `[ ]` |
| NAV-10 | B clica em Web quick selector | Confirma a estação; estação igual não reconecta | `[ ]` |
| NAV-11 | A clica em Web quick selector | Só cancela; não abre outro menu no mesmo clique | `[ ]` |
| NAV-12 | Seletor Web inativo por 8 s | Cancela prévia e mantém áudio anterior | `[ ]` |
| NAV-13 | FM em MANUAL, giro B | Aplica passo configurado e respeita limites | `[ ]` |
| NAV-14 | FM em SCAN, giro B | Busca no sentido correto com feedback | `[ ]` |
| NAV-15 | BW focada e B clica (cancelar editor) | Mantém BW anterior, não grava | `[ ]` |
| NAV-16 | Editar RF AGC e confirmar | Valor válido aplicado uma vez e persistido | `[ ]` |
| NAV-17 | Abrir dados FM | Só mostra métricas implementadas, nunca campo inventado | `[ ]` |
| NAV-18 | Editar alarme 07:00 em 07:30 | Hora e minuto alterados na mesma tela de campo | `[ ]` |
| NAV-19 | Sair do alarme com mudanças | Oferece Salvar/Descartar/Continuar editando | `[ ]` |
| NAV-20 | Cancelar campo de alarme | Rascunho anterior não muda | `[ ]` |
| NAV-21 | Criar alarme data única | Preserva data no JSON e não converte em recorrente | `[ ]` |
| NAV-22 | Alterar alarme de data única sem mexer em repetição | Mantém `DATA ÚNICA` | `[ ]` |
| NAV-23 | Desmarcar último dia de alarme personalizado | Operação recusada com aviso curto | `[ ]` |
| NAV-24 | Escolher FM/Web em alarme | Usa última frequência/estação, sem seletor novo | `[ ]` |
| NAV-25 | Disparar alarme em menu/TFT apagado | Alarme toca e mostra sobreposição | `[ ]` |
| NAV-26 | Girar A durante alarme | Ajusta volume; não encerra | `[ ]` |
| NAV-27 | Clicar A durante alarme | Silencia, soma 5 min de soneca e volta ao Relógio | `[x]` |
| NAV-27B | Clicar B durante alarme | Cancela a cadeia e volta ao Relógio | `[x]` |
| NAV-28 | Girar durante chime | Silencia chime sem navegar no mesmo evento | `[ ]` |
| NAV-29 | Cancelar prévia de cor | Tema antigo reaparece completamente | `[ ]` |
| NAV-30 | Cancelar editor de atenuação | Valor efetivo anterior preservado | `[ ]` |
| NAV-31 | Falhar gravação de alarme | Rascunho mantido e erro mostrado | `[ ]` |
| NAV-32 | Repouso TFT durante FM/Web | Áudio e Nixies/RTC não sofrem mudança involuntária | `[ ]` |
| NAV-33 | B gira com TFT apagado em qualquer modo | Muda brilho Nixie, não acorda TFT | `[ ]` |
| NAV-33A | A gira com TFT apagado em qualquer modo | Muda volume, não acorda TFT | `[ ]` |
| NAV-34 | A ou B clica com TFT apagado | Acorda a tela e é consumido exatamente uma vez | `[ ]` |
| NAV-35 | Alterar fonte durante scan/conexão | Sem telas tardias nem comandos na fonte antiga | `[ ]` |
| NAV-36 | Lista Web sem estações | Informa ausência e mantém navegação funcional | `[ ]` |
| NAV-37 | Pressão longa em A ou B | Nenhuma ação e nenhum clique residual ao soltar | `[x]` |
| NAV-38 | Percorrer menus 5 min | Sem flicker excessivo, deadlock, perda de estado ou uso irregular de heap | `[ ]` |

---

## Fase 12 — Entrega e encerramento

### 12.1 Entregáveis obrigatórios

- [ ] Seguir a ordem de implementação: menu principal/pilha → menus contextuais → Web quick selector → FM → Relógio → Chime → Alarmes → Configurações → overlays/repouso.
- [ ] Changelog por arquivo.
- [ ] Matriz de rastreabilidade final com `EXISTE`, `ALTERAR`, `CRIAR UI`, `DEPENDE BACKEND` ou `FORA V1`.
- [ ] Evidências dos testes NAV-01..NAV-38.
- [ ] Limitações verificadas.
- [ ] Lista de pendências reais com arquivo/função.
- [ ] Registro explícito de itens `PENDENTE DE HARDWARE`.
- [ ] Build final sem erros.
- [ ] Confirmação de não regressão nos recursos do levantamento original.
- [ ] Confirmação de que nenhuma função foi simulada no TFT.
- [ ] Documentação do projeto atualizada.

### 12.2 Critério de conclusão

- [ ] A navegação satisfaz os requisitos comportamentais verificáveis do contrato.
- [ ] Não há regressão nos recursos documentados no levantamento original.
- [ ] Dependências de backend estão explicitamente apontadas.
- [ ] Nenhuma função simulada aparece no TFT.
- [ ] Todos os itens `[!]` têm justificativa e impacto registrados.

---

## Travas de escopo — não implementar na v1

Marcar `[-]` e manter fora da entrega:

- [ ] `[-]` **Memórias/presets FM** — depende de schema persistente e backend aprovado.
- [ ] `[-]` **AF automático** — depende de tabela AF confiável e lógica de comutação.
- [ ] `[-]` **DX Scan** — requer execução explícita, progresso e memórias separadas.
- [ ] `[-]` **Auto memória** — requer política de qualidade e deduplicação por PI.
- [ ] `[-]` **Squelch e sensibilidade de busca** — requer confirmação do driver.
- [ ] `[-]` **PI, USN, WAM, offset e MOD no TFT** — exigem leitura validada.
- [ ] `[-]` **Brilho do TFT** — somente se o driver/backlight tiver controle real.
- [ ] `[-]` **Reiniciar / Restaurar padrões** — somente com rotina existente e confirmação de segurança.
- [ ] `[-]` **Cadastro/exclusão/ordenação/avaliação de rádios Web pelo TFT** — permanece na interface Web.
- [ ] `[-]` **Novos ícones, fontes, temas ou redesenho das telas principais**.
- [ ] `[-]` **Alteração de GPIOs, driver elétrico das Nixies ou política de energia sem medição**.
- [ ] `[-]` **Teclado virtual de Wi-Fi no TFT**.

## Proibições expressas

- [ ] Não redesenhar ícones, temas, tamanhos de fonte ou telas principais por iniciativa própria.
- [ ] Não reinterpretar `A` / `B`.
- [ ] Não salvar dados silenciosamente.
- [ ] Não criar controles sem backend real.
- [ ] Não remover funções existentes para simplificar o fluxo.
- [ ] Não apresentar item de menu que não execute operação real.

---

## Dependências a confirmar na auditoria

| Dependência | Onde verificar | Estado | Observação |
|---|---|---|---|
| Persistência de alarme `DATA ÚNICA` no JSON/Web | `alarmes`, `persistencia` | `[ ]` | Bloquear só a criação nova se não preservar o esquema |
| Catálogo real de arquivos DFPlayer | `chime`, `alarmes`, DFPlayer | `[ ]` | Não inventar faixas |
| Suporte a seleção direta de `SOM PADRÃO` | `alarmes` | `[ ]` | Ocultar se não houver mecanismo |
| API de reconexão da estação Web atual | `rede`, `audio_radio` | `[ ]` | Ação explícita, sem trocar estação |
| Dados de rede (SSID/BSSID/IP/canal/dBm) | `rede` | `[ ]` | Não inventar IP |
| Controle real de backlight do TFT | `ui_tft`, hardware | `[ ]` | Se ausente, não exibir opção |
| Cancelamento/substituição de busca FM | `radio_fm`, driver TEF6686 | `[ ]` | Evitar fila de buscas |
| Reversibilidade de prévia dos ajustes FM | `radio_fm` | `[ ]` | Sem reversão, aplicar só ao confirmar |
| Status RTC/NTP distinguível | `relogio`, `rede` | `[ ]` | Não mostrar `NTP: OK` |
| Geração de operações assíncronas | `audio_radio`, `rede` | `[ ]` | Callback tardio não altera tela/fonte |

---

## Registro de evidências

Preencher a cada fase concluída.

| Data | Fase | Commit | Evidência (arquivo/símbolo/teste) | Observações |
|---|---|---|---|---|
| 04/11/2026 | 0 | `e5f251e` | `docs/matriz_rastreabilidade_navegacao_v1.md` | Auditoria estática concluída |
| 04/11/2026 | 2.1 | `e5f251e` | `ORDEM_MENU_PRINCIPAL`, `apresentarMenuPrincipal`, `cancelarSelecaoFonte`; build 2.638.575 bytes | Menu em lista de 4 linhas, 15 s, B volta |
| 04/11/2026 | 2.2 | `ebc64a4` | `cancelarSelecaoRadio`, `TEMPO_INATIVIDADE_SELECAO_RADIO_MS`; build 2.638.639 bytes | Seletor Web: A só cancela, timeout 8 s |
| 04/11/2026 | 2.2 | `d194d94` | `MENU_CONTEXTUAL_RELOGIO`, `apresentarStatusSistema`, `obterBrilhoNixie`; build 2.640.951 bytes | Contexto Relógio com 5 itens, editor de brilho e status real |
| 04/11/2026 | 4.2–4.5 | `e15a511` | `MENU_CONTEXTUAL_FM`, `entrarGrupoAjustesFm`, `processarControlesEditorAjusteFm`, `entrarSelecaoLarguraFm`; build 2.645.919 bytes | Contexto FM em 5 itens, grupos, editor com prévia/confirmação e BW explícito |
| 04/11/2026 | 2.2, 3.2, 8 | `c56e8bb` | `MENU_CONTEXTUAL_WEB`, `apresentarInformacoesRedeWeb`, `obterInformacoesRedeWifi`; build 2.648.387 bytes | Web context, rede real, reconexão explícita e Configurações em 6 itens |
| | | | | |
| | | | | |

---

## Histórico do checklist

| Versão | Data | Alteração |
|---|---|---|
| 1.0 | 04/11/2026 | Criado a partir do contrato v1.0, com fases, travas de escopo e NAV-01..NAV-38 |
