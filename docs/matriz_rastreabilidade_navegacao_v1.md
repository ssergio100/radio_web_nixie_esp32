# MATRIZ DE RASTREABILIDADE — NAVEGAÇÃO v1

**Fonte:** [`contrato_navegacao_radio_fm_web_nixie_v1.md`](contrato_navegacao_radio_fm_web_nixie_v1.md) v1.0.
**Data da auditoria:** 04/11/2026.
**Branch:** `navegacao_v1`.
**Método:** leitura estática do firmware; nenhuma capacidade foi presumida por rótulo de menu.

## Legenda

| Estado | Significado |
|---|---|
| `EXISTE` | Comportamento/API já implementado e compatível com o contrato |
| `ALTERAR` | Existe, mas precisa mudar para cumprir o contrato |
| `CRIAR UI` | Não existe camada de navegação/tela; o backend pode existir |
| `DEPENDE BACKEND` | Exige API, persistência ou driver que não foi comprovado |
| `FORA V1` | Explicitamente adiado pelo contrato |

> Linhas marcadas `ALTERAR` ou `CRIAR UI` não bloqueiam a fase de auditoria; elas dimensionam a implementação.

---

## 1. Critérios de UX e eventos

| ID | Requisito | Contrato | Estado | Evidência / observação |
|---|---|---|---|---|
| UX-01 | `A` = volume/brilho na tela principal; navegação/confirmação em menus | §1 | `ALTERAR` | `processarLeituraControles` já separa A/B, mas o significado muda por `ModoInterface` sem camada única |
| UX-02 | `B` = função da fonte na tela principal; editar/voltar em menus | §1 | `ALTERAR` | `processarLeituraControles` |
| UX-03 | Rodapé sempre corresponde ao estado atual | §1, §4 | `ALTERAR` | `desenharRodapeAlarmes` genérico para Configurações/Chime; `ui_tft.cpp` |
| UX-04 | No máximo uma transição lógica por evento | §1 | `ALTERAR` | `A_CLICK` em `DETALHES_RADIO_WEB` fecha dados e abre menu no mesmo evento |
| UX-05 | Sem clique longo/duplo/gesto combinado | §1 | `EXISTE` | `detectarEventoBotaoConfirmado` descarta `PRESSAO_LONGA` (`controles.cpp`) |
| UX-06 | Listas com pelo menos 4 linhas visíveis | §1, §4 | `ALTERAR` | Menu principal usava uma opção por tela; listas de alarmes/configurações já usam 4 |
| UX-07 | `A` confirma / `B` volta em menus e editores | §1 | `ALTERAR` | Vários editores usam `B` para salvar (`EDITOR_ALARME`) ou não tratam `B` no menu |
| UX-08 | Editor só persiste ao confirmar | §1, §8 | `EXISTE` | FM aplica prévia e persiste somente ao confirmar (`processarControlesEditorAjusteFm`) |
| UX-09 | Navegação abandonada não altera valor/fonte | §1 | `ALTERAR` | Seleção de fonte e editores não têm pilha/rascunho uniforme |
| EV-01 | Eventos canônicos normalizados | §2 | `EXISTE` | `LeituraControles` + `lerControles()` |
| EV-02 | Debounce de cliques duplicados | §2 | `EXISTE` | `INTERVALO_MINIMO_CLIQUES_ENCODER_MS` / `ultimoClique` |
| EV-03 | Sem aceleração de giro | §2 | `EXISTE` | `disableAcceleration()` em `iniciarRotacaoEncoder` |
| EV-04 | Giro somado apenas no mesmo estado; deltas invalidados na transição | §2 | `ALTERAR` | FM mantém fila durante power-down (`navegacaoFmDurantePowerDown`) |
| EV-05 | Prioridade alarme → chime → erro → editor → menu → fonte → repouso | §2.1 | `ALTERAR` | Alarme/chime têm precedência no `loop()`, mas não há pilha de prioridade formal |
| EV-06 | Evento consumido não é reprocessado | §2.1 | `ALTERAR` | Em repouso, o primeiro evento é descartado após acordar (`leituraControles = {}`) |
| EV-07 | TFT apagado: B ajusta brilho; A ajusta volume; cliques acordam e são consumidos | §2.1, §12 | `EXISTE` | `loop()` preserva os giros diretos e consome os cliques no despertar; `processarLeituraControles` aplica brilho/volume em qualquer modo |

---

## 2. Estados, pilha e timeouts

| ID | Requisito | Contrato | Estado | Evidência / observação |
|---|---|---|---|---|
| ST-01 | `BOOT`, `SPLASH`, `CLOCK_HOME`, fontes `CLOCK/FM/WEB` | §3 | `ALTERAR` | `EstadoEquipamento` + `ModoInterface`; sem `BOOT/SPLASH` como estados navegáveis |
| ST-02 | Uma única fonte ativa | §3 | `EXISTE` | `estadoEquipamento` |
| ST-03 | `navigationStack`, `focusedItem`, `draft`, `isDirty`, `overlay` separados | §3 | `CRIAR UI` | Estado atual disperso em globais (`modoInterface`, índices, flags) |
| ST-04 | Entrar em Alarmes/Chime/Configurações não desliga a fonte | §3 | `EXISTE` | `entrarListaAlarmes`, `entrarConfiguracaoChime`, `entrarListaConfiguracoes` não alteram áudio |
| ST-05 | `B` retorna ao pai imediato | §3 | `ALTERAR` | Menu principal ignora `B`; utilitários voltam ao menu, não ao pai |
| ST-06 | Submenus não retornam arbitrariamente ao menu principal | §3 | `ALTERAR` | `voltarAoMenuPrincipalPelasConfiguracoes` / `...PeloChime` |
| ST-07 | Seleção de fonte só após `A_CLICK` | §3 | `EXISTE` | `confirmarSelecaoFonte` |
| ST-08 | Selecionar fonte ativa não reinicializa tuner/decoder/Wi-Fi | §3 | `EXISTE` | `confirmarSelecaoFonte` redesenha a tela atual |
| ST-09 | Abrir menu durante conexão Web não troca para Relógio | §3 | `ALTERAR` | `entrarModoSelecaoFonte` não troca mais, mas `entrarEstadoRadioWeb` coloca `estadoEquipamento = RELOGIO` durante ativação |
| ST-10 | Troca de fonte cancela operação assíncrona e ignora callback tardio | §3 | `ALTERAR` | `ativacaoRadioPendente` é cancelado, mas não há geração de operação |
| ST-11 | Inicialização não bloqueante | §3 | `ALTERAR` | `setup()` usa `delay(1000)` e inicializações síncronas |
| TO-01 | Menu principal 15 s | §3.1 | `EXISTE` | `TEMPO_INATIVIDADE_MENU_PRINCIPAL_MS` (novo) em `cancelarSelecaoFontePorInatividade` |
| TO-02 | Menu contextual 20 s | §3.1 | `EXISTE` | `cancelarMenuContextoPorInatividade` cobre Relógio e FM; contexto Web ainda não existe |
| TO-03 | Seletor Web 8 s | §3.1 | `EXISTE` | `TEMPO_INATIVIDADE_SELECAO_RADIO_MS` (8 s) em `cancelarSelecaoRadioPorInatividade` |
| TO-04 | Listas sem timeout próprio | §3.1 | `EXISTE` | Alarmes/Chime/Configurações permanecem até `B` |
| TO-05 | Repouso do TFT vale também em editor, preservando o rascunho | §3.1 | `EXISTE` | `processarRepousoTft` apaga somente o TFT; o modo e o rascunho permanecem intactos |
| TO-06 | Mensagem de êxito 1,2 s | §3.1 | `ALTERAR` | Não há overlay `SALVO` padronizado |
| TO-07 | Overlay de volume/brilho 2 s | §3.1 | `ALTERAR` | `TEMPO_BARRA_VOLUME_MS = 1000` |
| LY-01 | 320 × 240 horizontal | §4 | `EXISTE` | `TFT_LARGURA` / `TFT_ALTURA` |
| LY-02 | Cabeçalho 0..31, itens 32..203 (4 × 43), rodapé 204..239 | §4 | `EXISTE` | `ui_tft.cpp` (`ALTURA_TOPO`, `TOPO_RODAPE`, `ALTURA_ITEM = 43`) |
| LY-03 | Destaque claro do item selecionado | §4 | `EXISTE` | `desenharItemListaAlarmes` |
| LY-04 | Truncamento `…` e indicação de posição/rolagem | §4 | `ALTERAR` | Sem indicador de posição nas listas; truncamento varia por fonte |
| LY-05 | Título/rodapé derivados do estado | §4 | `ALTERAR` | `desenharRodapeAlarmes` genérico; `indicadorTopoDireito` não é desenhado em Configurações |
| LY-06 | Preservar telas principais, bitmaps e paleta | §4 | `EXISTE` | `ui_tft.cpp` mantém composição atual |
| LY-07 | Reutilizar ícones existentes | §4 | `EXISTE` | `icones_bitmap.h` |
| LY-08 | Renderização parcial e proprietário único | §4 | `EXISTE` | `display_radio.cpp` / tarefa de display; `ui_tft.cpp` atualiza por campos |

---

## 3. Telas principais e menus

| ID | Requisito | Contrato | Estado | Evidência / observação |
|---|---|---|---|---|
| HM-01 | `CLOCK_HOME`: A gira brilho, A clica menu, B gira cartão, B clica contexto | §5 | `ALTERAR` | A gira/clique e B clica (contexto) existem; B gira cartão pendente |
| HM-02 | `FM_HOME` SCAN: volume, menu, busca, contexto | §5 | `EXISTE` | `entrarMenuContextoFm` no `B_CLICK`; volume e busca preservados |
| HM-03 | `FM_HOME` MANUAL: volume, menu, passo, contexto | §5 | `EXISTE` | `entrarMenuContextoFm` no `B_CLICK`; passo preservado |
| HM-04 | `WEB_HOME`: volume, menu, seletor por B gira/clique | §5 | `EXISTE` | `B_CLICK` abre `SELECAO_RADIO` sem deslocamento; dados técnicos foram para Configurações |
| HM-05 | `WEB_QUICK_SELECTOR`: A clica só cancela; B gira destaca; B clica confirma | §5, §7 | `EXISTE` | `SELECAO_RADIO`: A clique cancela (`cancelarSelecaoRadio`), B gira/clica confirmam |
| HM-06 | `MENU/LISTA`: A gira seleciona, A clica entra, B gira nada, B clica volta | §5 | `ALTERAR` | Menu principal agora lista 4 itens e B volta; listas de alarmes/configurações ainda divergem |
| HM-07 | `VALUE_EDITOR`: A gira campo, A clica confirma, B gira valor, B clica cancela | §5 | `ALTERAR` | Alguns editores usam B para salvar; FM usa B para valor e A para abrir |
| HM-08 | `ALARM_ACTIVE`: A gira volume, A clica soneca, B gira nada, B clica cancela | §5, §9 | `EXISTE` | Fluxo prioritário no `loop()` |
| HM-09 | `CHIME_ACTIVE`: qualquer evento silencia | §5, §10 | `EXISTE` | `loop()` finaliza chime antes de navegar |
| MM-01 | Ordem exata do menu principal | §5.1 | `EXISTE` | `ORDEM_MENU_PRINCIPAL` |
| MM-02 | Lista visível com 4 itens | §5.1 | `EXISTE` | `apresentarMenuPrincipal` → `mostrarConfiguracoes` |
| MM-03 | Foco inicial na fonte atual / último utilitário | §5.1 | `EXISTE` | `obterItemMenuDoEstadoAtual` |
| MM-04 | A gira circular, A clica confirma, B clica volta | §5.1 | `EXISTE` | `processarNavegacaoFontes` / `cancelarSelecaoFonte` |
| MM-05 | Abrir menu não para o áudio | §5.1 | `EXISTE` | Nenhuma chamada de áudio em `entrarModoSelecaoFonte` |
| MM-06 | Regressar de utilitário com item anterior focado | §5.1 | `EXISTE` | `voltarAoMenuPrincipal...` define `itemMenuPrincipalEmSelecao` |
| MM-07 | Menu contextual Web acessível em Configurações > Rádio Web | §3, §11 | `EXISTE` | `entrarMenuContextoWeb` / `apresentarMenuContextoWeb` |

---

## 4. Relógio e Nixies

| ID | Requisito | Contrato | Estado | Evidência / observação |
|---|---|---|---|---|
| CK-01 | Preservar hora, segundos, data, clima, sino, próximo alarme, RTC/NTP | §6 | `EXISTE` | `mostrarTelaRelogio` / `ui_tft.cpp` |
| CK-02 | A gira brilho 0..15 com feedback | §6 | `EXISTE` | `ajustarBrilhoNixie` |
| CK-03 | B gira alterna cartão inferior | §6 | `CRIAR UI` | Não tratado no Relógio |
| CK-04 | B clica abre Contexto Relógio | §6 | `EXISTE` | `MENU_CONTEXTUAL_RELOGIO` / `entrarMenuContextoRelogio` |
| CK-05 | NTP: última sincronização, nunca “OK” | §6 | `ALTERAR` | `ui_tft.cpp` / `display_radio.cpp` |
| CK-06 | Distinguir não conectado / sincronizado / RTC válido | §6 | `EXISTE` | `apresentarStatusSistema` (RTC, NTP, Wi-Fi e memória) |
| CK-07 | Ajustar hora: A alterna campo, B altera, A confirma, B cancela | §6 | `EXISTE` | `processarControlesConfiguracoes` / `AJUSTE_HORA` |
| CK-08 | Falha de gravação mantém editor e mostra erro | §6 | `ALTERAR` | `AJUSTE_HORA` não tem fluxo de erro explícito |
| CK-09 | Nixies avançado volátil e com aviso | §6 | `EXISTE` | `configuracoesUsuario` / `nixie.cpp`; aviso “até reiniciar” a confirmar na UI |
| CK-10 | Brilho segue persistência original | §6, §13 | `EXISTE` | `configuracoesUsuario` |

---

## 5. Rádio Web

| ID | Requisito | Contrato | Estado | Evidência / observação |
|---|---|---|---|---|
| WB-01 | Preservar nome, faixa, estrelas, codec, bitrate, Wi-Fi, buffer, hora, volume | §7 | `EXISTE` | `mostrarNomeRadio` / `mostrarStatusAudio` |
| WB-02 | Status de conexão como faixa, não modal | §7 | `ALTERAR` | `atualizarDisplayEstadoAudio` usa `mostrarMensagem` em tela cheia |
| WB-03 | Informação técnica sempre disponível quando conhecida | §7 | `EXISTE` | `DadosDisplayRadioWeb` |
| WB-04 | Não exibir metadados antigos como da nova estação | §7 | `ALTERAR` | `statusAudioTftDisponivel` mantém último status; validar por geração |
| WB-05 | B gira abre seletor e aplica o primeiro detente uma vez | §7 | `EXISTE` | `entrarModoSelecaoRadio` + `processarNavegacaoRadios` |
| WB-06 | B gira no seletor muda destaque sem trocar áudio | §7 | `EXISTE` | `mostrarSelecaoRadio` |
| WB-07 | B clica confirma; mesma estação não reconecta | §7 | `EXISTE` | `confirmarSelecaoRadio` |
| WB-08 | A clica no seletor só cancela | §7 | `EXISTE` | `processarLeituraControles` chama `cancelarSelecaoRadio` |
| WB-09 | Timeout do seletor 8 s | §7 | `EXISTE` | `cancelarSelecaoRadioPorInatividade` usa `TEMPO_INATIVIDADE_SELECAO_RADIO_MS` |
| WB-10 | A gira altera volume sem mexer no destaque | §7 | `EXISTE` | `processarAjusteVolume` |
| WB-11 | Lista vazia informa ausência e instrução para a Web | §7 | `ALTERAR` | Hoje `mostrarMensagem("Sem radios")` |
| WB-12 | Cadastro/exclusão/ordenação/avaliação só pela Web | §7 | `EXISTE` | `radios.cpp` / API Web |
| WB-13 | Dados de rede em Configurações > Rádio Web | §7, §11 | `EXISTE` | `apresentarInformacoesRedeWeb` usa `obterInformacoesRedeWifi` |
| WB-14 | “Reconectar estação atual” explícito | §7, §11 | `EXISTE` | `entrarMenuContextoWeb` → `solicitarReproducaoRadio(indiceRadioAtual)` |
| WB-15 | Não inventar IP quando Wi-Fi ausente | §7 | `EXISTE` | `obterInformacoesRedeWifi` deixa IP vazio e a tela mostra `-`/`SEM CONEXÃO` |

---

## 6. Rádio FM

| ID | Requisito | Contrato | Estado | Evidência / observação |
|---|---|---|---|---|
| FM-01 | Preservar frequência, estéreo, RDS PS/RT, dBµV, hora, volume | §8 | `EXISTE` | `DadosDisplayRadioFm` / `mostrarRadioFm` |
| FM-02 | Indicadores de modo, passo e BW | §8 | `ALTERAR` | Só há `estado` textual parcial |
| FM-03 | A gira volume 0..21 com overlay 2 s | §8 | `ALTERAR` | Volume existe; overlay dura 1 s |
| FM-04 | B gira SCAN busca e mostra BUSCANDO | §8 | `EXISTE` | `navegarRadioFm` |
| FM-05 | Busca ativa não recebe fila infinita; novo comando substitui | §8 | `ALTERAR` | Driver mantém fila de etapas |
| FM-06 | B gira MANUAL aplica passo e respeita limites | §8 | `EXISTE` | `sintonizarPassosRadioFm` |
| FM-07 | B clica abre Contexto FM | §8 | `EXISTE` | `entrarMenuContextoFm` |
| FM-08 | Contexto na ordem Sintonia/Largura/Áudio/RDS/Avançado | §8 | `EXISTE` | `apresentarMenuContextoFm` + `entrarGrupoAjustesFm` |
| FM-09 | Valores exatos de BW, passo, estéreo, RDS, de-ênfase, AGC, offset, bandwidth options | §8 | `EXISTE` | `radio_fm.h` / `radio_fm.cpp` |
| FM-10 | Lista FM: A navega, A abre editor, B volta | §8 | `EXISTE` | `processarControlesListaGrupoFm` |
| FM-11 | Editor: B gira prévia, A aplica/persiste, B cancela/restaura | §8 | `EXISTE` | `processarControlesEditorAjusteFm` |
| FM-12 | Parâmetro não reversível aplica só ao confirmar | §8 | `ALTERAR` | Prévia aplica todos os parâmetros reversíveis; validar por parâmetro |
| FM-13 | BW: AUTO + 16, A percorre, A confirma, B cancela | §8 | `EXISTE` | `entrarSelecaoLarguraFm` / `processarControlesSelecaoLarguraFm` |
| FM-14 | Não alterar ao apenas focar item | §8 | `EXISTE` | Foco não aplica; só `A_CLICK` confirma |
| FM-15 | Dados técnicos só com métricas verificadas | §8 | `EXISTE` | `dados.detalhesTecnicos = false` |
| FM-16 | Sem memórias/AF/DX/auto memória/squelch na v1 | §8, §15 | `FORA V1` | Não existem no firmware |
| FM-17 | Configurações > Rádio FM usa o mesmo modelo/persistência | §8, §11 | `CRIAR UI` | Ainda não há entrada em Configurações |

---

## 7. Alarmes

| ID | Requisito | Contrato | Estado | Evidência / observação |
|---|---|---|---|---|
| AL-01 | Lista com 4 linhas, HH:MM/nome, recorrência, fonte, ATIVO/OFF, +CRIAR | §9 | `EXISTE` | `apresentarListaAlarmes` |
| AL-02 | Limite de 20 alarmes | §9 | `EXISTE` | `QUANTIDADE_MAXIMA_ALARMES = 20` |
| AL-03 | A gira seleciona, A clica edita/cria, B volta | §9 | `EXISTE` | `processarControlesAlarmes` |
| AL-04 | Rascunho novo: 07:00, SEG–SEX, FM, 10/21, 30 min, ativo, “Alarme” | §9 | `ALTERAR` | `criarConfiguracaoAlarme` persiste na abertura; defaults a conferir |
| AL-05 | Nada salvo antes da confirmação explícita | §9 | `ALTERAR` | `abrirAlarmeSelecionado` chama `criarConfiguracaoAlarme` imediatamente |
| AL-06 | Hora em editor único com 2 campos | §9 | `ALTERAR` | Editor tem campos separados `HORA` e `MINUTO` |
| AL-07 | Ordem do editor: Hora, Repetição, Fonte, Arquivo, Volume, Tempo, Nome, Ativo, Excluir | §9 | `ALTERAR` | Ordem atual difere (`NOME` antes de `ATIVO`, hora/minuto separados) |
| AL-08 | A gira foca, A clica abre campo, B gira valor, A confirma, B cancela | §9 | `ALTERAR` | B clica no editor principal salva direto |
| AL-09 | B clica no editor principal abre modal se houver mudanças | §9 | `CRIAR UI` | Não existe modal Salvar/Descartar/Continuar |
| AL-10 | Salvar mostra SALVO ou erro mantendo rascunho | §9 | `ALTERAR` | `erroPersistenciaAlarme` existe; sem overlay `SALVO` |
| AL-11 | Repetição predefinida + PERSONALIZADO + CONCLUÍDO visível | §9 | `EXISTE` | `DIAS_ALARME` / `montarCamposEditorAlarme` |
| AL-12 | Impedir conjunto vazio | §9 | `EXISTE` | `alarmeEmEdicao.diasSemana == 0` em `processarControlesAlarmes` |
| AL-13 | DATA ÚNICA com DD/MM/AAAA e validação | §9 | `CRIAR UI` | Modelo tem `execucaoUnica/ano/mes/dia`; editor não expõe |
| AL-14 | Não converter DATA ÚNICA em semanal ao abrir/fechar | §9 | `ALTERAR` | `REPETICAO` desativa `execucaoUnica` ao abrir |
| AL-15 | FM usa última frequência; Web usa última estação | §9 | `EXISTE` | `prepararFonteAlarme` / `DisparoAlarme` |
| AL-16 | DFPlayer escolhe arquivo com prévia e restaura ao cancelar | §9 | `ALTERAR` | Prévia existe; restauração ao cancelar/editar a confirmar |
| AL-17 | SOM PADRÃO só direto se suportado | §9 | `DEPENDE BACKEND` | Hoje é fallback automático; seleção direta não comprovada |
| AL-18 | Falha da fonte aciona fallback com aviso | §9 | `EXISTE` | `usarSomPadraoAposFalhaRadioFm` |
| AL-19 | ALARM_ACTIVE: A gira volume, A clica soneca, B gira nada, B clica cancela | §9 | `EXISTE` | `loop()` prioriza os controles do alarme |
| AL-20 | Soneca de +5 min até 30 min; B cancela e volta ao Relógio | §9 | `EXISTE` | `agendarSonecaAlarme` / `finalizarExecucaoAlarme` |
| AL-21 | Alarme toca com TFT apagado, durante FM/Web ou menus | §9 | `EXISTE` | `processarAgendamentoAlarmes` no `loop()` |

---

## 8. Chime

| ID | Requisito | Contrato | Estado | Evidência / observação |
|---|---|---|---|---|
| CH-01 | Lista exata de 7 campos | §10 | `EXISTE` | `CampoConfiguracaoChime` |
| CH-02 | Lista A gira/A entra/B volta | §10 | `EXISTE` | `processarControlesChime` |
| CH-03 | Editor B gira valor, A confirma/persiste, B cancela/restaura | §10 | `EXISTE` | `processarControlesChime` |
| CH-04 | Prévia só no campo pertinente e para ao sair | §10 | `ALTERAR` | `encerrarPreviaConfiguracaoChime` existe; validar todas as saídas |
| CH-05 | Início = fim → janela desabilitada | §10 | `EXISTE` | `horarioEmSilencioNoturno` em `chime.cpp` |
| CH-06 | Texto `SEM JANELA DE SILÊNCIO` | §10 | `ALTERAR` | Não há texto na UI |
| CH-07 | Evento durante chime só silencia | §10 | `EXISTE` | `loop()` |
| CH-08 | Alarme preempta chime | §10 | `EXISTE` | `iniciarExecucaoAlarme` finaliza chime |

---

## 9. Configurações

| ID | Requisito | Contrato | Estado | Evidência / observação |
|---|---|---|---|---|
| CF-01 | Lista principal: Relógio, Tela, Som, Rádio FM, Rádio Web, Sistema | §11 | `EXISTE` | `apresentarConfiguracoes` em 6 itens com janela de 4 linhas |
| CF-02 | Relógio: hora, sincronização, brilho, Nixies avançado | §11 | `ALTERAR` | `CONFIGURACOES_RELOGIO` tem hora/sincronização/tempos; falta brilho e sincronização confirma antes de persistir |
| CF-03 | Tela: repouso e 6 temas | §11 | `EXISTE` | `OPCOES_REPOUSO_TFT` / `TemaUiTft` |
| CF-04 | Tema com prévia reversível e repintura ao cancelar | §11 | `EXISTE` | `CONFIGURAR_TEMA_TFT` restaura `temaTftAntesDaPrevia` no `B_CLICK` |
| CF-05 | Sem brilho TFT sem controle real | §11 | `EXISTE` | Não há opção |
| CF-06 | Som: atenuação FM/WEB/DFPLAYER 0..−30 dB, confirmar | §11 | `EXISTE` | `CONFIGURAR_ATENUACAO_SOM` |
| CF-07 | Volume geral 0..21 direto, sem persistência nova | §11 | `EXISTE` | `volumeAtual` |
| CF-08 | Rádio FM em Configurações com mesmo modelo | §11 | `EXISTE` | Item 3 abre `MENU_CONTEXTUAL_FM`; retorno para Configurações |
| CF-09 | Rádio Web: rede e reconectar | §11 | `EXISTE` | `MENU_CONTEXTUAL_WEB` / `INFORMACOES_REDE_WEB` |
| CF-10 | Sistema: firmware/hardware e status reais | §11 | `EXISTE` | Item 5 abre `apresentarStatusSistema` |
| CF-11 | Wi-Fi só pelo navegador; sem teclado virtual | §11 | `EXISTE` | Provisionamento via WiFiManager |
| CF-12 | Sem Reiniciar/Restaurar padrões na v1 | §11 | `FORA V1` | Não existem |

---

## 10. Repouso, boot, persistência e erros

| ID | Requisito | Contrato | Estado | Evidência / observação |
|---|---|---|---|---|
| SL-01 | TFT apagado não desliga fonte/RTC/Nixies/chime/alarmes | §12 | `EXISTE` | `processarRepousoTft` só controla `configurarTftLigado` |
| SL-02 | Repouso vale em qualquer modo e preserva o contexto | §12 | `EXISTE` | `processarRepousoTft` não altera `modoInterface`, fonte nem rascunhos |
| SL-03 | A no Relógio ajusta brilho sem acender | §12 | `EXISTE` | `processarLeituraControles` |
| SL-04 | Outros eventos acordam e executam uma vez | §12 | `ALTERAR` | Primeiro evento é descartado em `loop()` |
| SL-05 | Boot: splash não bloqueia, CLOCK_HOME, provisionamento sem prender | §12 | `ALTERAR` | `setup()` bloqueia em `delay(1000)` e inicializações |
| SL-06 | Troca de fonte cancela pendências, sem estalo/liberação precoce | §12 | `ALTERAR` | Sem geração/cancelamento uniforme |
| PS-01 | Preview/Confirmar/Cancelar definidos | §13 | `ALTERAR` | FM persiste por detente; editores variam |
| PS-02 | `SALVO` 1,2 s sem mudar tela | §13 | `ALTERAR` | Sem overlay padronizado |
| PS-03 | Falha mostra mensagem e mantém rascunho | §13 | `EXISTE` | `erroPersistenciaAlarme` / `erroPersistenciaChime` |
| PS-04 | Falha Web mantém estação e oferece reconectar | §13 | `ALTERAR` | Sem ação explícita de reconexão |
| PS-05 | FM persiste só na confirmação | §13 | `ALTERAR` | `aplicarAjusteRadioFmEPersistir` a cada detente |
| PS-06 | Brilho segue política; tempos Nixie voláteis | §13 | `EXISTE` | `configuracoesUsuario` / `nixie.cpp` |
| PS-07 | Operações assíncronas com geração | §13 | `CRIAR UI` | Sem identificador de geração |
| PS-08 | Sem NVS em refresh/segundo/scroll/giro não confirmado | §13 | `EXISTE` | Persistência só em ações explícitas, exceto FM |

---

## 11. Etapa posterior (não implementar na v1)

| ID | Recurso | Contrato | Estado | Observação |
|---|---|---|---|---|
| P1 | Memórias/presets FM | §15 | `FORA V1` | Exige schema persistente |
| P2 | AF automático | §15 | `FORA V1` | Exige tabela AF e comutação validadas |
| P3 | DX Scan | §15 | `FORA V1` | Exige execução/progresso e memórias próprias |
| P4 | Auto memória | §15 | `FORA V1` | Exige política de qualidade/deduplicação por PI |
| P5 | Squelch/sensibilidade de busca | §15 | `FORA V1` | Exige confirmação do driver |
| P6 | PI/USN/WAM/offset/MOD no TFT | §8 | `FORA V1` | Exige leitura comprovada |

---

## Resumo por estado

| Estado | Quantidade |
|---|---:|
| `EXISTE` | 90 |
| `ALTERAR` | 56 |
| `CRIAR UI` | 6 |
| `DEPENDE BACKEND` | 1 |
| `FORA V1` | 8 |
| **Total** | **161** |

> Contagem gerada a partir das linhas desta matriz; revisar ao final de cada fase.
