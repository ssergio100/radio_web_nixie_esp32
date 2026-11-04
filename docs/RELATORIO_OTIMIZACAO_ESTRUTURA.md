# Relatório de otimização de estrutura — `radio_web_refatorado`

**Data:** 02/11/2026
**Branch analisada:** `configuracoes_radio_fm`
**Commit:** `363421c` — *Implementacao do relogio nixie e sendor de H e T*
**Escopo:** todos os arquivos versionados do projeto (firmware, web, exemplos, documentos, scripts e configuração de build).
**Natureza:** análise estática. Nenhum arquivo de código foi alterado.
**Cópia de trabalho:** `radio_web_refatorado` — o arquivo principal foi renomeado para `radio_web_refatorado.ino` para casar com o nome da pasta; o projeto original permanece em `radio_web_1`.

---

## 1. Resumo executivo

O projeto tem **107 arquivos versionados**, sendo **70 arquivos-fonte** (`.cpp`, `.h`, `.ino`). Desses, **61 são de produção** e ficam todos na raiz do sketch; os outros 9 são o driver TEF6686 (`src/tef6686/`) e os exemplos.

O problema central não é o tamanho do firmware, mas a **fronteira dos módulos**. Várias informações que deveriam ser contrato de uma interface estão soltas no arquivo principal ou repetidas em módulos que não são seus donos. Isso produz:

- constantes duplicadas em até cinco arquivos;
- tabelas de hardware reimplementadas fora do driver;
- modelos de tela paralelos ao modelo real da UI;
- JSON de status montado em dois lugares, com campos divergentes;
- lógica de configuração, edição de alarme e pré-escuta de chime morando no `.ino`;
- dependências apontando na direção errada (configuração de usuário conhece paleta de UI; módulo de FM conhece configuração persistida).

A proposta reduz **61 → 43 arquivos de produção (−18, −30%)**, sem criar um arquivo novo de “cola” e sem aumentar a complexidade. Desses 43, **39 são arquivos de lógica** e 4 são artefatos gerados (fontes, ícones e splash). A meta de 43 inclui a fusão de rede (`wifi_radio` + `servidor_web` → `rede`); se essa fusão for adiada, o resultado é **45 arquivos (41 de lógica)**.

| Métrica | Hoje | Meta | Variação |
|---|---:|---:|---:|
| Arquivos de produção | 61 | 43 | −18 (−30%) |
| `.ino` | 1 | 1 | 0 |
| `.cpp` de produção | 28 | 20 | −8 |
| `.h` de produção | 32 | 22 | −10 |
| Arquivos de lógica (sem gerados) | 57 | 39 | −18 (−32%) |
| Linhas de código de produção | 37.904 | ~37.600 | −1% |
| Linhas de lógica (sem bitmaps gerados) | ~21.000 | ~21.000 | ~0% |

> Sem a fusão de rede (a de maior risco), a meta é **45 arquivos de produção / 41 de lógica** (−16, −26%).

> **Observação importante:** 16.918 das 37.904 linhas de produção (44%) são bitmaps gerados (`ui_tft_fontes_aa.cpp`, `splash_creeper.h`, `icones_bitmap.h`). O código realmente escrito à mão é de aproximadamente **21 mil linhas**. O `.ino` sozinho tem 5.093 linhas, ou 24% da lógica.

### Entregas recomendadas

1. **Fase 0 — Higiene:** remover código morto, corrigir o status da API, eliminar constantes duplicadas e a inclusão órfã. Baixo risco, ganho imediato.
2. **Fase 1 — Interfaces:** devolver para cada módulo o que é seu (tabela de larguras FM, ajustes de recepção, limites de alarme, estado de tela, JSON de diagnóstico).
3. **Fase 2 — Fusões:** consolidar 18 arquivos em até 7 commits independentes (API web, persistência, relógio, upload, diagnóstico, cabeçalhos de display e rede).
4. **Fase 3 — Periferia:** limpar `docs/`, `examples/`, `web/` e `build/`. Não altera o firmware.

### Lacuna de verificação

Não há `arduino-cli` disponível no `PATH` desta máquina. O diretório `build/` existente está **desatualizado** (artefatos de 26/10) e o próprio `build/compile_result.json` registra `{"result": false}`. Portanto, **nenhuma alteração deve ser considerada validada sem nova compilação** e sem o teste de hardware descrito na seção 9.

---

## 2. Método

- Inventário por `git ls-files`, contagem de linhas e tamanho.
- Mapa de dependências por `#include` e por uso real de símbolos.
- Busca de duplicações por comparação de nomes, corpos de função e constantes.
- Busca de código morto por ocorrências do símbolo em todos os `.cpp`, `.h` e `.ino`.
- Leitura dirigida dos módulos maiores (`radio_web_refatorado.ino`, `display_radio.cpp`, `ui_tft_poc.cpp`, `alarmes.cpp`, `api_status.cpp`, `servidor_web.cpp`).
- Inventário de `web/`, `docs/`, `examples/`, `scripts/`, `tools/` e `build/`.

Não foram executados testes nem compilação. As referências de linha correspondem ao commit analisado.

---

## 3. Inventário

### 3.1 Distribuição atual

| Grupo | Arquivos | Observação |
|---|---:|---|
| Produção na raiz | 61 | 28 `.cpp`, 32 `.h`, 1 `.ino` |
| Driver TEF6686 | 3 | `RadioTef6686.cpp/.h` + patch do tuner |
| Exemplos | 10 | 6 sketches, 4 README/`sketch.yaml` |
| Web | 4 | 3 HTML + `radios.json` |
| Documentação | 25 | 23 em `docs/` + `README.md` + `revisao_codigo_morto.md` |
| Scripts/ferramentas | 2 | `scripts/compilar.sh`, `tools/ui_assets/generate_aa_fonts.py` |
| Configuração | 2 | `sketch.yaml`, `.gitignore` |
| **Total versionado** | **107** | |

### 3.2 Maiores arquivos de lógica

| Arquivo | Linhas | Papel atual |
|---|---:|---|
| `radio_web_refatorado.ino` | 5.093 | setup/loop + alarmes + configurações + editor de alarme + chime + navegação |
| `ui_tft_poc.cpp` | 3.386 | renderizador TFT e comparação de snapshot |
| `audio_radio.cpp` | 1.651 | streaming web, tarefa de áudio, player de arquivo |
| `display_radio.cpp` | 1.312 | fachada de display + tradução de modelo + ~60 variáveis de estado |
| `radio_fm.cpp` | 941 | fachada do TEF6686 + sintonia + RDS |
| `alarmes.cpp` | 816 | domínio de alarmes + geração de WAV + JSON |
| `persistencia_alarmes.cpp` | 619 | validação/persistência de `alarmes.json` (alarmes + chime) |
| `dfplayer.cpp` | 502 | DFPlayer + chaveamento de saída |
| `nixie.cpp` | 496 | multiplexação e timings das válvulas |
| `servidor_web.cpp` | 393 | FFat/HTTP + rotas |
| `api_alarmes.cpp` | 386 | CRUD HTTP de alarmes |
| `chaveamento_audio.cpp` | 374 | MCP23017 e mute dos amplificadores |
| `upload_arquivos.cpp` | 351 | upload multipart para a FFat |

### 3.3 Mapa de dependências (resumo)

```text
radio_web_refatorado.ino
 ├─ configuracao.h
 ├─ alarmes.h ────────────── configuracao.h
 │   └─ persistencia_alarmes.h   (implementação)
 ├─ radios.h
 │   └─ persistencia_radios.h    (implementação)
 ├─ audio_radio.h ── alarmes.h, radios.h
 ├─ radio_fm.h ───── configuracoes_usuario.h ── ui_tft_paleta.h
 ├─ display_radio.h ─ ui_tft_paleta.h
 │   └─ ui_tft_poc.h ─ configuracao.h, ui_tft_paleta.h
 ├─ servidor_web.h ─ api_*.h, upload_arquivos.h
 ├─ telemetria.h
 └─ ... (controles, nixie, led, clima, relógio, chime, dfplayer)
```

Dependências que **apontam na direção errada**:

| Dependência | Problema | Direção correta |
|---|---|---|
| `radio_fm.h` → `configuracoes_usuario.h` | O módulo de rádio depende do formato persistido pelo usuário. | `AjustesRecepcaoRadioFm` deve morar em `radio_fm.h`; `configuracoes_usuario.h` inclui `radio_fm.h`. |
| `configuracoes_usuario.h` → `ui_tft_paleta.h` | A configuração persistida conhece a paleta da UI. | `TemaUiTft` deve morar em `configuracoes_usuario.h`; a paleta passa a depender da configuração. |
| `alarmes.cpp` ↔ `persistencia_alarmes.cpp` | Domínio e persistência se incluem mutuamente. | Persistência só precisa de `ArduinoJson` + limites neutros em `configuracao.h`. |
| `display_radio.cpp` → `wifi_radio.h` | Inclusão sem nenhum uso (o arquivo usa `WiFi.h` diretamente). | Remover. |
| `api_status.cpp` → `alarmes.h`, `audio_radio.h`, `chime.h`, `dfplayer.h` | A rota HTTP conhece todos os domínios para montar status. | Um módulo `diagnostico` monta o JSON; a rota só serializa. |

### 3.4 Ciclos e acoplamentos

- `alarmes.cpp` inclui `persistencia_alarmes.h`; `persistencia_alarmes.cpp` inclui `alarmes.h`.
- `radios.cpp` inclui `persistencia_radios.h`; `persistencia_radios.cpp` inclui `radios.h`.
- `chime.cpp` inclui `persistencia_alarmes.h` porque o chime é gravado dentro de `alarmes.json`.
- `display_radio.cpp` inclui `ui_tft_poc.h`; o modelo `EstadoUiTftPoc` é o estado real, mas a fachada mantém um segundo conjunto de variáveis.

Os dois primeiros não impedem a compilação (o ciclo está nos `.cpp`, não nos cabeçalhos), mas indicam que a separação “domínio × persistência” não está pagando o custo: a persistência precisa conhecer os limites do domínio e o domínio precisa chamar a persistência.

---

## 4. Código perdido que deveria fazer parte de uma interface

Esta é a seção central do pedido. Cada item é um trecho que existe fora do módulo dono e que só funciona porque o `.ino` ou outro módulo conhece detalhes internos.

### 4.1 Tabela de achados

| # | Trecho | Onde está | Onde deveria estar | Consequência |
|---|---|---|---|---|
| 1 | `LARGURAS_RADIO_FM[]` (17 valores, incluindo `0` = automático) | `radio_web_refatorado.ino:1586` | `radio_fm.h`, derivada de `RadioTef6686::largurasBandaSuportadas()` | Duas tabelas de banda; a do `.ino` pode divergir do driver. O driver já expõe a lista pública em `RadioTef6686.cpp:629`, que hoje está sem uso. |
| 2 | `ATENUACAO_MAXIMA_DB = 30` | `radio_fm.cpp:11`, `audio_radio.cpp:88`, `dfplayer.cpp:25`, `configuracoes_usuario.cpp:9` e `ATENUACAO_MAXIMA_FONTE_DB` em `radio_web_refatorado.ino:1583` | `configuracao.h` (limite de comportamento único) | Cinco cópias do mesmo limite; mudar a faixa exige alterar cinco arquivos. |
| 3 | `indiceDiaSemana()` | `alarmes.cpp:174` e `persistencia_alarmes.cpp:105` | `alarmes.h` (ou utilitário de tempo compartilhado) | Duas implementações do mesmo mapeamento `dom..sab`; risco de divergência. |
| 4 | Listas de dias da semana | `alarmes.cpp:176`, `alarmes.cpp:631`, `persistencia_alarmes.cpp:107` e `display_radio.cpp:246` | Uma única fonte em `alarmes.h` | Quatro grafias (`dom`, `DOM`, `DOMINGO`, etc.) mantidas em paralelo. |
| 5 | Campos `arquivoAlarmeSolicitado` / `arquivoAlarmeDisponivel` | `api_status.cpp:40-41` grava `false` fixo | Ler de `StatusAudio` (`audio_radio.h:30-31`, publicado em `audio_radio.cpp:219-220`) | A API mente sobre o estado do alarme; o dado já existe na interface. |
| 6 | `TAMANHO_NOME_ALARME_UI = 12` e alfabeto do editor | `radio_web_refatorado.ino:125` e `radio_web_refatorado.ino:3394-3484` | `alarmes.h` (limite do domínio) + módulo de edição | O editor local trunca em 12 caracteres e só aceita maiúsculas, enquanto a API e a persistência aceitam 63 (`alarmes.h:9`). |
| 7 | `TelaDisplay` | `display_radio.cpp:98` | `ui_tft_poc.h` / `display_radio.h` (`TelaUiTftPoc`) | Dois enums para a mesma tela; `RADIO` vs `RADIO_WEB` naming divergente. |
| 8 | `VistaConfiguracaoAlarmes`, `VistaConfiguracoes`, `ItemListaAlarmesDisplay`, `MAXIMO_ITENS_ALARMES_VISIVEIS` | `display_radio.h:72-134` | `ui_tft_poc.h` (modelo real) | Duplicam `VistaAlarmesUiTft`, `VistaConfiguracoesUiTft`, `ItemListaAlarmesUiTft` e `MAXIMO_ITENS_ALARMES_UI_TFT`. |
| 9 | `DadosDisplayRadioFm`, `DadosDisplayConfiguracaoAlarmes`, `DadosDisplayConfiguracoes` | `display_radio.h:46,88,122` | `EstadoUiTftPoc` (snapshot único) | A fachada traduz três structs em um snapshot em `preencherEstadoUiTftPoc()` — 421 linhas (`display_radio.cpp:271-690`). |
| 10 | `preencherAjustePrincipalRadioFm()`, `preencherAjusteAvancadoRadioFm()`, `indiceLarguraFm()` | `radio_web_refatorado.ino:1643,1673,1768` | `radio_fm.h` | O `.ino` monta a apresentação dos ajustes de recepção, que são detalhe do módulo de FM. |
| 11 | `nomeTemaTft()`, `nomeTemaTftCurto()` | `radio_web_refatorado.ino:1878,1896` | `configuracoes_usuario.h` / `display_radio.h` | Nomes de tema são dado de configuração/UI, não do coordenador. |
| 12 | `formatarArquivoChime()`, `indiceIntervaloChime()`, `chimePodeSerAtivado()` | `radio_web_refatorado.ino:2820-2865` | `chime.h` | Regras do chime (nome do arquivo, intervalo, pré-condições) estão no `.ino`. |
| 13 | `salvarAtenuacaoFonteSelecionada()`, `obterAtenuacaoFonte()`, `nomeFonteAtenuacao()` | `radio_web_refatorado.ino:1822-1876` | `configuracoes_usuario.h` | Persistência de atenuação por fonte é detalhe da configuração. |
| 14 | `prepararEdicaoNomeAlarme()`, `montarNomeAlarmeComCursor()`, `alterarCaractereNomeAlarme()`, `finalizarEdicaoNomeAlarme()` | `radio_web_refatorado.ino:3394-3484` | `alarmes.h` ou módulo de edição | O formato do nome do alarme é regra do domínio, não da navegação. |
| 15 | `inicioJanelaLista()` | `radio_web_refatorado.ino:1598` | `display_radio.h` | Cálculo de janela de lista é detalhe de apresentação. |
| 16 | Geração do WAV padrão (`escreverUint16`, `escreverUint32`, `gerarSomPadrao`, `somPadraoValido`) | `alarmes.cpp:14-162` | `persistencia`/`audio` (bootstrap de arquivo) | O domínio de alarme escreve cabeçalho RIFF e amostras; isso é armazenamento/áudio, não agendamento. |
| 17 | `CAMINHO_SOM_PADRAO_ALARME` | `alarmes.h:12`, usado por `audio_radio.cpp:400-444` | `configuracao.h` ou `audio_radio.h` | O caminho do arquivo é compartilhado por dois módulos, mas é declarado no domínio de alarme. |
| 18 | `responderRadiosParaAlarmes()` | `api_alarmes.cpp:366` | `api_radios` (ou `api_web`) | Uma rota de alarmes responde o catálogo de rádios. |
| 19 | `salvarListaRadiosRecebida()` / `salvarListaAlarmesRecebida()` | `upload_arquivos.cpp:147-207` | `persistencia` (validação) | O upload conhece o schema JSON de dois domínios. |

### 4.2 Exemplos concretos de correção

**(1) Larguras de FM — usar o driver, não recriar a tabela**

```cpp
// radio_fm.h
const uint16_t* largurasBandaFm(size_t& quantidade); // inclui 0 = automático
uint8_t indiceLarguraFm(uint16_t larguraKHz);
uint16_t larguraFmPorIndice(uint8_t indice);
```

A implementação monta a lista uma vez a partir de
`RadioTef6686::largurasBandaSuportadas(Banda::FM, quantidade)` e prefixa `0`.
O `.ino` deixa de ter a tabela e passa a usar os três acessores.

**(2) Limite de atenuação — uma constante**

```cpp
// configuracao.h
constexpr uint8_t ATENUACAO_MAXIMA_DB = 30;
```

Todos os módulos já incluem `configuracao.h` (direta ou indiretamente via
`alarmes.h`). Remover as cinco definições locais e `ATENUACAO_MAXIMA_FONTE_DB`.

**(3) Status da API — ler a interface existente**

```cpp
// api_status.cpp
documento["arquivoAlarmeSolicitado"] =
    statusAudio.arquivoAlarmeSolicitado;
documento["arquivoAlarmeDisponivel"] =
    statusAudio.arquivoAlarmeDisponivel;
```

**(4) Ajustes de recepção — mover o tipo para o dono**

```cpp
// radio_fm.h
struct AjustesRecepcaoRadioFm { /* ... */ };
void configurarAjustesRadioFm(const AjustesRecepcaoRadioFm& ajustes);

// configuracoes_usuario.h
#include "radio_fm.h"
struct ConfiguracoesUsuario {
    AjustesRecepcaoRadioFm radioFm;
    // ...
};
```

**(5) Nome do alarme — um único limite**

```cpp
// alarmes.h
constexpr size_t TAMANHO_MAXIMO_NOME_ALARME = 63;
constexpr size_t TAMANHO_NOME_ALARME_UI = TAMANHO_MAXIMO_NOME_ALARME;
```

Se o editor local não couber na tela, o limite visual deve ser outro
(`LARGURA_NOME_ALARME_UI`, por exemplo), mas o **buffer e a validação** devem
usar o limite do domínio.

---

## 5. Código morto e órfão

Símbolos sem nenhuma chamada no firmware atual (verificados em todos os
`.cpp`, `.h` e `.ino`, excluindo `build/` e `examples/`):

| Símbolo | Local | Ação |
|---|---|---|
| `deslocarSomDfPlayer()` | `dfplayer.cpp:410`, `dfplayer.h:85` | Remover |
| `mostrarEstadoRadio()` | `display_radio.cpp:1007`, `display_radio.h:35` | Remover ou ligar à UI |
| `obterNivelBrilhoNixie()` | `nixie.cpp:434`, `nixie.h:28` | Remover |
| `obterTextoEstadoRadioFm()` | `radio_fm.cpp:922`, `radio_fm.h:89` | Remover (o texto é montado no display) |
| `sincronizacaoAutomaticaRelogioAtiva()` | `relogio.cpp:184`, `relogio.h:21` | Remover |
| `desenharIconeMono1Bpp()` | `ui_tft_poc.cpp:493` (static) | Remover |
| `metrosSWAtuais()` | `src/tef6686/RadioTef6686.cpp:361` | Remover ou usar na UI de SW |
| `obterFaixaSW()`, `proximaFaixaSW()`, `faixasSW()`, `nomeBanda()`, `proximaBanda()` | `RadioTef6686.cpp/.h` | Sem uso: remover ou documentar como API futura |
| `largurasBandaSuportadas()` | `RadioTef6686.cpp:629` | **Não remover**: deve ser usado pelo item 1 da seção 4 |
| `FREQUENCIA_CARTAO_PLAYER_HZ` | `configuracao.h:224` | Remover |
| `REPRODUCAO_SEQUENCIAL_PLAYER` | `configuracao.h:228` | Remover |

Inclusões órfãs e dependência direta:

- `display_radio.cpp:10` — `#include "wifi_radio.h"` sem uso. Remover. Isso
  também quebra o ciclo de implementação `display_radio.cpp` →
  `wifi_radio.cpp` → `display_radio.cpp`.
- `display_radio.cpp:12` — `#include <WiFi.h>` é usado diretamente para montar
  o snapshot de rede. O ideal é consultar uma interface de `wifi_radio`
  (por exemplo, `obterSnapshotRede()`), em vez de ler `WiFi` no display; se
  isso for feito, a inclusão de `wifi_radio.h` volta de forma intencional e o
  ciclo de implementação deve ser resolvido publicando o snapshot em um
  cabeçalho neutro (ver seção 6.6).

Duplicações de implementação (não são código morto, mas devem ser unificadas):

- `copiarTexto()` em `radio_fm.cpp:45` e `audio_radio.cpp:141`.
- `limparErro()` em `radio_fm.cpp:125` e `audio_radio.cpp:203`.
- `enviarComando()` em `sensor_clima.cpp:42`, `audio_radio.cpp:1246` e
  `RadioTef6686.cpp:1519` — homônimos com semânticas diferentes; aceitável,
  mas convém renomear para evitar confusão.
- `inicioJanelaLista()` e `preencherItemConfiguracao()` no `.ino` fazem
  trabalho de apresentação que pertence ao display.

Configuração de build duplicada:

- `sketch.yaml` já declara o perfil `esp32s3` com FQBN completo, mas
  `scripts/compilar.sh` repete o FQBN à mão. Usar `--profile esp32s3`
  (ou ler o YAML) para ter uma única fonte de verdade.

---

## 6. Diagnóstico por área

### 6.1 `.ino` — coordenador que virou aplicação inteira

O arquivo tem 5.093 linhas e 10 blocos funcionais:

| Linhas | Bloco | Destino recomendado |
|---:|---|---|
| 258-477 | `setup()` / `loop()` | Permanece |
| 479-1208 | Execução de alarmes (fonte, áudio, finalização) | Permanece como coordenação; regras de fonte podem ir para `alarmes`/`audio_radio` |
| 1210-1385 | Eventos dos controles | Permanece |
| 1386-1570 | Seleção de fonte | Permanece |
| 1572-2750 | Configurações locais (relógio, TFT, FM, atenuação) | `configuracoes_usuario`, `radio_fm`, `display_radio` |
| 2752-3322 | Configuração de chime | `chime` |
| 3323-4276 | Interface de alarmes (lista/editor) | `alarmes` + `display_radio` |
| 4277-5093 | Transições de estado e navegação | Permanece |

O `.ino` deve ficar com **setup, loop, máquina de estados e coordenação**. Tudo
que é regra de um módulo (nome do alarme, intervalo de chime, ajuste de FM,
tema) deve sair. A meta realista é **~3.500 linhas**, sem criar um novo
“coordenador”.

### 6.2 Display — dois modelos para a mesma tela

Hoje existem:

- `EstadoUiTftPoc` (`ui_tft_poc.h`), snapshot real consumido pelo renderizador;
- `DadosDisplayRadioFm`, `DadosDisplayConfiguracaoAlarmes`,
  `DadosDisplayConfiguracoes` (`display_radio.h`), entradas da fachada;
- ~60 variáveis de estado paralelas em `display_radio.cpp`
  (`statusAudioTft*`, `wifiTft*`, `frequenciaRadioFm10kHz`,
  `pilotoEstereoRadioFm*`, `chimeAtivoRelogio`, etc.);
- dois enums de tela e dois enums de vista.

O custo está em `preencherEstadoUiTftPoc()`: 421 linhas que copiam, comparam e
traduzem estado. A fusão dos **cabeçalhos** (`ui_tft_poc.h` + `ui_tft_paleta.h`
→ `display_radio.h`) é barata e já elimina a duplicação de tipos. A fusão dos
**`.cpp`** não é recomendada: criaria um arquivo de ~4.700 linhas.

Recomendação em duas etapas:

1. **Barata (Fase 2):** um único cabeçalho `display_radio.h` com
   `TemaUiTft`, `PaletaUiTft`, `EstadoUiTftPoc`, `TelaUiTft`, `Vista*` e
   `ItemLista*`. `ui_tft_poc.cpp` é renomeado para `ui_tft.cpp` e passa a ser o
   backend de renderização.
2. **Estrutural (Fase 3, opcional):** os produtores preenchem
   `EstadoUiTftPoc` diretamente; a fachada deixa de manter variáveis espelho e
   `preencherEstadoUiTftPoc()` desaparece. É a maior redução de complexidade do
   projeto, mas exige teste de hardware tela a tela.

### 6.3 API web — cinco módulos para quatro rotas

`api_alarmes`, `api_chime`, `api_dfplayer`, `api_radios` e `api_status` somam
10 arquivos e ~1.070 linhas. Todos seguem o mesmo padrão:

- namespace anônimo com `responderErro`;
- leitura de corpo JSON;
- validação de campos;
- chamada ao domínio;
- resposta.

`api_status` não é um CRUD: ele monta um retrato do sistema e se sobrepõe a
`telemetria.cpp`, que monta outro retrato com os mesmos domínios. Além disso,
`api_status.cpp:40-41` fixa dois campos em `false`, ignorando o que
`StatusAudio` publica.

Recomendação:

- `api_web.cpp/.h`: rotas de alarmes, chime, DFPlayer e rádios (−6 arquivos).
- `diagnostico.cpp/.h`: um único construtor de status, consumido por
  `/api/status` e pela telemetria periódica (−2 arquivos).
- `responderRadiosParaAlarmes()` vai para o módulo de rádios/API.

### 6.4 Persistência — separação que criou ciclo

`persistencia_alarmes` e `persistencia_radios` validam JSON, escolhem entre
arquivo ativo e backup e salvam. Isso é útil, mas hoje:

- `alarmes.cpp` ↔ `persistencia_alarmes.cpp` se incluem;
- `radios.cpp` ↔ `persistencia_radios.cpp` se incluem;
- `chime.cpp` depende de `persistencia_alarmes.h` porque o chime mora no mesmo
  `alarmes.json`;
- `upload_arquivos.cpp` também conhece o schema dos dois arquivos.

Recomendação: um único `persistencia.cpp/.h` com as duas responsabilidades
(`alarmes.json` e `radios.json`). Para eliminar o ciclo de implementação, mover
os limites de schema (`QUANTIDADE_MAXIMA_ALARMES`,
`TAMANHO_MAXIMO_NOME_ALARME`, `DURACAO_MAXIMA_CONFIGURAVEL_ALARME_MINUTOS`,
`QUANTIDADE_MAXIMA_RADIOS`, `TAMANHO_MAXIMO_NOME_RADIO`,
`TAMANHO_MAXIMO_URL_RADIO`) para `configuracao.h`. A persistência passa a
depender só de `ArduinoJson` + `configuracao.h`; os domínios dependem da
persistência, e não o contrário.

### 6.5 Relógio — dois módulos para um serviço

`relogio.cpp/.h` (224 + 31 linhas) e `relogio_rtc.cpp/.h` (119 + 23 linhas)
implementam o mesmo serviço: RTC DS3231, hora local, SNTP e confiabilidade.
A separação não é usada por mais ninguém e cria duas APIs públicas
(`iniciarRelogio` e `iniciarRelogioRtc`). Fusão direta em `relogio.cpp/.h`
(−2 arquivos), mantendo as funções internas de RTC no namespace anônimo.

### 6.6 Rede e servidor

`wifi_radio.cpp` (415 linhas) cuida de conexão, portal, BSSID permitido e
supervisão; `servidor_web.cpp` (393 linhas) monta a FFat, registra rotas e
serve páginas; `upload_arquivos.cpp` (351 linhas) implementa o multipart.
São três arquivos para um subsistema coeso.

- **Obrigatório:** `upload_arquivos` → `servidor_web` (−2 arquivos). O upload é
  uma rota do servidor; a separação atual só existe para isolar o estado
  global do multipart.
- **Segunda etapa:** `wifi_radio` → `servidor_web`, renomeando o conjunto para
  `rede.cpp/.h` (−2 arquivos). Ganho de coesão, mas o portal de configuração e
  a supervisão de BSSID são delicados; deixar para o último commit. Essa fusão
  é o que leva a meta de 45 para 43 arquivos; se for adiada, o restante do
  plano continua válido.

### 6.7 Alarmes, chime e áudio

`alarmes.cpp` mistura três responsabilidades:

1. domínio (configuração, recorrência, disparo);
2. geração do WAV padrão (linhas 14-162);
3. serialização para JSON (linhas 588-816).

O item 2 deve sair para `persistencia` (é criação de arquivo em FFat) ou para
`audio_radio` (é áudio). O item 3 pode ficar no domínio **se** a persistência
for unificada e os limites forem neutros; caso contrário, migra para
`persistencia`.

`chime.cpp` é um agendador de som periódico que compartilha `alarmes.json` com
o domínio de alarmes. **Não** recomendo fundir chime + alarmes: são regras
diferentes (recorrência semanal × intervalo fixo) e o arquivo resultante
passaria de 1.000 linhas. Recomendo apenas que o chime use a interface de
persistência, não a de alarmes.

`audio_radio.cpp` (1.651 linhas) tem três blocos: streaming web, player de
arquivo e tarefa FreeRTOS. Não recomendo dividir agora: a tarefa de áudio é
sensível a timing e o risco de regressão é alto. A única limpeza segura é
remover o helper duplicado `copiarTexto`/`limparErro` e usar a interface de
`chaveamento_audio`.

### 6.8 Configuração e temas

`configuracoes_usuario.h` inclui `ui_tft_paleta.h` apenas para obter
`TemaUiTft`. Isso faz a configuração persistida depender de um cabeçalho de
ativos visuais.

Correção:

- mover `TemaUiTft` para `configuracoes_usuario.h`;
- manter `PaletaUiTft` e as constantes de cor em `display_radio.h` (após a
  fusão dos cabeçalhos) ou em `ui_tft_paleta.h`, que passa a incluir
  `configuracoes_usuario.h`;
- `configuracoes_usuario.cpp` deixa de incluir paleta.

### 6.9 Web

| Arquivo | Linhas | CSS inline | JS inline |
|---|---:|---:|---:|
| `web/index.html` | 1.507 | 572 | 679 |
| `web/alarmes.html` | 1.036 | 352 | 479 |
| `web/upload.html` | 401 | 140 | 200 |
| **Total** | **2.944** | **1.064** | **1.358** |

Há 56 classes CSS compartilhadas entre `index.html` e `alarmes.html`, além de
helpers duplicados:

- `escaparHtml()` / `escapar()`;
- `abrirModal()` / `fecharModal()`;
- wrappers de `fetch` e tratamento de erro;
- formatação de estrelas e de programação.

Recomendação: extrair `web/comum.css` e `web/comum.js` e referenciá-los nas
três páginas. Isso **adiciona 2 arquivos** ao repositório, mas remove a
duplicação entre as páginas (parte das 1.064 linhas de CSS e 1.358 de JS) e
evita correções em triplicata. Como as páginas são servidas da FFat, a extração
exige subir os dois arquivos junto com o HTML; o formulário de recuperação
embutido em `servidor_web.cpp` continua funcionando se `upload.html` faltar.

Se a prioridade for exclusivamente reduzir contagem de arquivos, a alternativa
é manter o CSS/JS inline e apenas remover os helpers duplicados entre as
páginas. Não recomendo gerar as páginas em tempo de build: o firmware ficaria
dependente de um passo extra de geração.

### 6.10 Documentação, exemplos e `build/`

| Item | Situação | Recomendação |
|---|---|---|
| `docs/ui_handoff/` | 16 arquivos, 164 KB, kit de handoff já executado; única referência é um comentário em `ui_tft_paleta.h` | Arquivar ou remover. Se houver valor histórico, manter só `prototipo_radio_v5.html` em `docs/referencia/`. |
| `revisao_codigo_morto.md` (raiz) | Registro de mudanças já aplicadas em 22/08/2026 | Mover para `docs/historico/` ou remover. Não é documento ativo. |
| `docs/UI_TFT_POC.md` | Nome “PoC” para UI que já é produção | Renomear para `docs/UI_TFT.md` e atualizar referências. |
| `docs/ARQUITETURA.md` + `README.md` | Tabela de módulos repetida | Manter `README` como índice e linkar a arquitetura. |
| `examples/diagnostico_stream_mp3` | 1.416 linhas que reimplementam parser MP3 e rede | Mover para `tools/diagnostico/` (não é exemplo de produto) ou remover após registrar as conclusões. |
| `examples/teste_*` | 4 sketches de bancada que duplicam helpers de produção | Manter: são bring-up isolado e não entram no build. Apenas documentar que não são fonte de verdade. |
| `examples/radio_web_exemplo_minimo` | 1 arquivo, citado no README | Manter. |
| `build/` | 393 MB, artefatos de 26/10, `compile_result.json` = `false` | Apagar antes de qualquer medição. Já está no `.gitignore`. |

---

## 7. Plano de consolidação de arquivos

### 7.1 Fusões recomendadas

| # | Antes | Depois | Arquivos | Ganho | Risco |
|---|---|---|---:|---|---|
| 1 | `api_alarmes.*`, `api_chime.*`, `api_dfplayer.*`, `api_radios.*` | `api_web.*` | 8 → 2 | −6 | Baixo: handlers independentes, mesmo padrão |
| 2 | `persistencia_alarmes.*`, `persistencia_radios.*` | `persistencia.*` | 4 → 2 | −2 | Baixo/médio: schema e backup |
| 3 | `relogio_rtc.*` | `relogio.*` (absorvido) | 2 → 0 | −2 | Baixo: funções internas |
| 4 | `upload_arquivos.*` | `servidor_web.*` | 2 → 0 | −2 | Baixo: rota do servidor |
| 5 | `telemetria.*`, `api_status.*` | `diagnostico.*` | 4 → 2 | −2 | Médio: contrato do JSON |
| 6 | `ui_tft_poc.h`, `ui_tft_paleta.h` | `display_radio.h` | 2 → 0 | −2 | Médio: incluir em todos os consumidores |
| 7 | `wifi_radio.*` + `servidor_web.*` | `rede.*` | 4 → 2 | −2 | Alto: portal/BSSID; deixar por último |
| **Total** | | | **26 → 8** | **−18** | |

Resultado: **61 → 43** arquivos de produção, dos quais 4 são gerados; a contagem
de lógica fica em **39**. Se a fusão de rede (linha 7) for adiada, o total é
**45 arquivos (41 de lógica)**. As seis primeiras fusões, isoladas, dão
**61 → 45**.

### 7.2 Fusões que **não** recomendo

| Fusão | Motivo |
|---|---|
| `audio_radio` + `alarmes` | Streaming/tarefa FreeRTOS × agendamento. O arquivo passaria de 2.400 linhas e o timing de áudio é crítico. |
| `display_radio.cpp` + `ui_tft_poc.cpp` | Criaria um arquivo de ~4.700 linhas. Fundir apenas os cabeçalhos. |
| `nixie` + `indicador_led` | Multiplexação de válvulas × LED RGB; hardwares e timings distintos. |
| `chime` + `alarmes` | Regras diferentes (intervalo × recorrência semanal) e `alarmes.cpp` já tem 816 linhas. |
| `sensor_clima` + `relogio` | Barramentos e responsabilidades diferentes; a fusão só juntaria dois arquivos pequenos. |
| `src/tef6686/*` + `radio_fm` | O driver é reutilizável e tem 1.500+ linhas; a fachada `radio_fm` é a interface correta. |
| Gerados (`ui_tft_fontes_aa.*`, `icones_bitmap.h`, `splash_creeper.h`) + lógica | Bitmaps devem continuar separados e regeráveis por `tools/`. |
| `.ino` + módulos | O `.ino` é o mapa de execução; puxar módulos para dentro dele aumentaria o monolito. |

### 7.3 Estrutura-alvo

```text
radio_web_refatorado/
├── radio_web_refatorado.ino            # setup, loop, máquina de estados, coordenação
├── configuracao.h             # hardware, pinos, limites e caminhos
├── configuracoes_usuario.h/.cpp
├── alarmes.h/.cpp             # domínio de alarmes
├── radios.h/.cpp              # domínio de rádios
├── chime.h/.cpp
├── audio_radio.h/.cpp
├── dfplayer.h/.cpp
├── chaveamento_audio.h/.cpp
├── radio_fm.h/.cpp            # fachada do TEF6686 + ajustes de recepção
├── relogio.h/.cpp             # RTC + SNTP + hora local
├── persistencia.h/.cpp        # alarmes.json + radios.json
├── display_radio.h            # modelo, temas, paletas, vistas
├── display_radio.cpp          # fachada de display
├── ui_tft.cpp                 # backend de renderização (ex-ui_tft_poc.cpp)
├── controles.h/.cpp
├── nixie.h/.cpp
├── indicador_led.h/.cpp
├── sensor_clima.h/.cpp
├── api_web.h/.cpp             # rotas de alarmes, chime, DFPlayer e rádios
├── diagnostico.h/.cpp         # status + telemetria
├── rede.h/.cpp                # FFat, HTTP, upload, páginas e Wi-Fi
├── ui_tft_fontes_aa.h/.cpp    # gerado
├── icones_bitmap.h            # gerado
└── splash_creeper.h           # gerado
```

Não é necessário mover tudo para subpastas para atingir a meta. Se o objetivo
for navegabilidade, uma etapa posterior pode agrupar em `src/` (o Arduino
compila `src/` recursivamente, como já ocorre com `src/tef6686/`), mas isso
muda caminhos de inclusão e deve ser feito depois das fusões, com compilação a
cada grupo.

Se a fusão de rede for adiada, a árvore mantém `servidor_web.h/.cpp` e
`wifi_radio.h/.cpp` separados, e a meta passa a **45 arquivos**.

---

## 8. Roteiro por fases

### Fase 0 — Higiene (baixo risco, 1-2 commits)

1. Remover os símbolos mortos da seção 5 e suas declarações nos cabeçalhos.
2. Corrigir `api_status.cpp:40-41` para ler `StatusAudio`.
3. Remover `#include "wifi_radio.h"` de `display_radio.cpp`.
4. Criar `ATENUACAO_MAXIMA_DB` em `configuracao.h` e remover as cinco cópias.
5. Remover `FREQUENCIA_CARTAO_PLAYER_HZ` e `REPRODUCAO_SEQUENCIAL_PLAYER`.
6. Unificar `indiceDiaSemana()` e as listas de dias em `alarmes.h`.
7. Fazer `scripts/compilar.sh` usar `--profile esp32s3`.
8. Apagar `build/` e arquivar `docs/ui_handoff/`.

**Aceite:** compilar; verificar que nenhum símbolo removido é referenciado;
testar `/api/status` com alarme de arquivo ativo.

### Fase 1 — Interfaces (2-4 commits)

1. Mover `AjustesRecepcaoRadioFm` para `radio_fm.h`; inverter a inclusão em
   `configuracoes_usuario.h`.
2. Expor `largurasBandaFm()`, `indiceLarguraFm()` e `larguraFmPorIndice()` em
   `radio_fm.h`; remover `LARGURAS_RADIO_FM` do `.ino`.
3. Mover `preencherAjuste*RadioFm()` e `indiceLarguraFm()` para `radio_fm.cpp`.
4. Mover o enum `TemaUiTft` para `configuracoes_usuario.h`; deixar a paleta
   dependente da configuração.
5. Mover os limites de schema para `configuracao.h`.
6. Mover as regras de nome de alarme e o limite `TAMANHO_NOME_ALARME_UI` para
   `alarmes.h`.
7. Mover `formatarArquivoChime`, `indiceIntervaloChime` e `chimePodeSerAtivado`
   para `chime.cpp`.
8. Mover `salvarAtenuacaoFonteSelecionada` e auxiliares para
   `configuracoes_usuario.cpp`.
9. Extrair a geração do WAV padrão de `alarmes.cpp` para `audio_radio.cpp`
   (ou para o futuro `persistencia.cpp`, se essa fusão já tiver ocorrido).

**Aceite:** o `.ino` não contém mais tabelas de hardware nem regras de nome,
tema ou chime; compilar; testar edição de alarme, ajustes de FM e chime.

### Fase 2 — Fusões (7 commits, um por linha da tabela 7.1)

Ordem sugerida (da menor para a maior área de risco):

1. `relogio_rtc` → `relogio`.
2. `upload_arquivos` → `servidor_web`.
3. `persistencia_*` → `persistencia`.
4. `api_*` → `api_web`.
5. `telemetria` + `api_status` → `diagnostico`.
6. Cabeçalhos `ui_tft_poc.h` + `ui_tft_paleta.h` → `display_radio.h`;
   renomear `ui_tft_poc.cpp` → `ui_tft.cpp`.
7. `wifi_radio` + `servidor_web` → `rede` (último commit; se adiado, a meta é
   45 arquivos).

**Aceite por commit:** `./scripts/compilar.sh` limpo; boot; páginas web; uma
rota de cada grupo; um alarme de cada fonte.

### Fase 3 — Periferia (opcional)

1. Extrair `web/comum.css` e `web/comum.js`; remover helpers duplicados.
2. Arquivar/remover `docs/ui_handoff/`; renomear `UI_TFT_POC.md`.
3. Mover `diagnostico_stream_mp3` para `tools/` ou remover.
4. Mover `revisao_codigo_morto.md` para `docs/historico/`.
5. Avaliar agrupamento em `src/` (uma pasta por commit).

---

## 9. Verificação e riscos

### 9.1 Lacuna atual

- `arduino-cli` não está no `PATH`.
- `build/` tem 393 MB e artefatos de 26/10; `build/compile_result.json` diz
  `{"result": false}`.
- Não há testes automatizados no repositório.

Antes de iniciar a Fase 0, é necessário instalar o Arduino CLI e rodar uma
compilação de referência no commit atual. Sem isso, qualquer fusão é uma
aposta.

### 9.2 Checklist mínimo de hardware após cada fase

- Boot e splash; TFT nos temas disponíveis; repouso e despertar.
- Portal Wi-Fi, conexão, BSSID permitido e reconexão.
- `index.html`, `alarmes.html`, `upload.html` e página de recuperação.
- Rádio web: play, troca de estação, buffer, reconexão.
- Rádio FM: sintonia, busca, RDS, estéreo, larguras de banda.
- Alarme: rádio web, rádio FM, DFPlayer e som padrão; execução única e semanal.
- Chime: configuração, pré-escuta e silêncio noturno.
- Nixie: multiplexação, dígitos e relógio.
- RTC: leitura, gravação e confiabilidade.
- Upload de `radios.json` e `alarmes.json`; backup e recuperação.
- `/api/status` e telemetria periódica.

### 9.3 Riscos

| Risco | Probabilidade | Mitigação |
|---|---|---|
| Cabeçalho fundido expor dependência transitiva | Média | Incluir explicitamente o que cada `.cpp` usa; compilar após cada fusão |
| `display_radio.h` virar “cabeçalho de tudo” | Média | Manter `ui_tft.cpp` como backend; não expor detalhes do renderizador |
| Perda de timing no áudio | Baixa | Não tocar em `audio_radio.cpp` além de helpers |
| JSON de diagnóstico mudar de contrato | Média | Congelar as chaves atuais; comparar antes/depois |
| Upload quebrar com a fusão no servidor | Baixa | Testar multipart, arquivo grande e falha de FFat |
| Web perder página se CSS/JS externos faltarem | Média | Só extrair se o upload estiver estável; manter recuperação inline |
| Build sem validação | Alta | Instalar toolchain antes da Fase 0 |

---

## 10. Métricas de sucesso

| Indicador | Antes | Depois |
|---|---:|---:|
| Arquivos de produção | 61 | 43 (45 sem a fusão de rede) |
| Arquivos de lógica | 57 | 39 (41 sem a fusão de rede) |
| Definições de `ATENUACAO_MAXIMA_DB` | 5 | 1 |
| Tabelas de largura FM | 2 | 1 |
| Implementações de `indiceDiaSemana` | 2 | 1 |
| Listas de dias da semana | 4 | 1 |
| Enums de tela | 2 | 1 |
| Construtores de status do sistema | 2 | 1 |
| Linhas do `.ino` | 5.093 | ~3.500 |
| Linhas de `preencherEstadoUiTftPoc` | 421 | 0 (Fase 3 opcional) |
| Includes diretos no `.ino` | 19 | ~17 |
| Símbolos públicos sem chamada | 14 | 0 |
| Tamanho de `build/` | 393 MB | 0 (limpo) |

As métricas de flash/RAM devem permanecer neutras. Qualquer aumento relevante
indica que uma fusão trouxe código não utilizado.

---

## 11. Conclusão

O projeto não precisa de uma reescrita. Precisa devolver a cada módulo o que é
seu e parar de manter cópias de contratos no `.ino`, no display e na API. As
duas maiores fontes de complexidade são bem localizadas:

1. o **modelo de display duplicado**, que gera 421 linhas de tradução e dezenas
   de variáveis espelho;
2. o **`.ino` como depósito de regras** de alarme, chime, tema e FM.

A sequência de menor risco é: limpar o que está morto, corrigir as interfaces
existentes, só então fundir arquivos. A meta de **43 arquivos de produção
(39 de lógica)** inclui a fusão de rede; sem ela, o resultado é **45 (41 de
lógica)**. Em qualquer cenário, a meta é atingível sem aumentar a complexidade
e sem tocar no `audio_radio.cpp` além de duplicações triviais. A fusão de rede
deve ser a última decisão, depois que o restante estiver compilando e testado
em hardware.
