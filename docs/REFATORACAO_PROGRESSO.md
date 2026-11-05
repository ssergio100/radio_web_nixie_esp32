# Progresso da refatoração — `radio_web_tef6686`

**Origem:** cópia de `radio_web_1` no commit `363421c`
(branch `configuracoes_radio_fm`).
**Cópia criada em:** 02/11/2026.
**Branch de trabalho:** `otimizacao_estrutura`.
**Arquivo principal:** `radio_web_tef6686.ino` (renomeado para casar com o
nome da pasta, exigência do Arduino CLI).

## Ferramentas

| Item | Versão / estado |
|---|---|
| `arduino-cli` | 1.5.1 (instalado em `~/.local/bin`) |
| Core `esp32:esp32` | 3.3.11 (symlink `3.3.10` → `3.3.11`) |
| Bibliotecas | versões de `sketch.yaml` já presentes em `~/Arduino/libraries` |

## Baseline (antes da Fase 0)

Compilação limpa com o script antigo (FQBN explícito):

```text
Sketch uses 2610567 bytes (82%) of program storage space.
Global variables use 82356 bytes (25%) of dynamic memory.
```

Com `--profile esp32s3` (script novo, resolve as bibliotecas do `sketch.yaml`):

```text
Sketch uses 2643275 bytes (84%) of program storage space.
Global variables use 82136 bytes (25%) of dynamic memory.
```

O perfil usa versões próprias das bibliotecas, por isso a diferença de ~32 KB
em relação ao FQBN explícito. Todas as comparações de fase usam o perfil.

## Fases

- [x] **Preparação** — cópia, instalação do `arduino-cli`, conferência do core
      e das bibliotecas, compilação de referência.
- [x] ~~**Fase 0 — Higiene**~~ — concluída no commit `cbcd916`
  - [x] remover símbolos mortos e declarações
  - [x] corrigir `api_status` para ler `StatusAudio`
  - [x] remover inclusão órfã `wifi_radio.h` de `display_radio.cpp`
  - [x] criar `ATENUACAO_MAXIMA_DB` em `configuracao.h`
  - [x] remover constantes mortas do player
  - [x] unificar `indiceDiaSemana()` e listas de dias
  - [x] fazer `scripts/compilar.sh` usar `--profile esp32s3`
  - [x] arquivar `docs/ui_handoff/`
  - [x] compilar e registrar resultado
- [x] ~~**Fase 1 — Interfaces**~~ — concluída no commit `fdc1ca9`
  - [x] `AjustesRecepcaoRadioFm` movido para `radio_fm.h`
  - [x] `largurasBandaFm()`, `indiceLarguraFm()` e `larguraFmPorIndice()` em `radio_fm`
  - [x] `preencherAjuste*RadioFm()` movidos para `radio_fm.cpp`
  - [x] `TemaUiTft` e nomes de tema movidos para `configuracoes_usuario`
  - [x] limites de schema movidos para `configuracao.h`
  - [x] regras e estado do editor de nome em `alarmes`
  - [x] regras do chime em `chime`
  - [x] atenuação por fonte em `configuracoes_usuario`
  - [x] geração do WAV padrão movida para `audio_radio`
- [x] ~~**Fase 2 — Fusões**~~ — concluída em 7 commits
  - [x] `relogio_rtc` → `relogio` (`37e4207`)
  - [x] `upload_arquivos` → `servidor_web` (`a45ea57`)
  - [x] `persistencia_alarmes` + `persistencia_radios` → `persistencia` (`e19d94f`)
  - [x] `api_alarmes` + `api_chime` + `api_dfplayer` + `api_radios` → `api_web` (`1292fe4`)
  - [x] `telemetria` + `api_status` → `diagnostico` (`25a9350`)
  - [x] cabeçalhos `ui_tft_poc.h` + `ui_tft_paleta.h` → `display_radio.h`; `ui_tft_poc.cpp` → `ui_tft.cpp` (`aa81d40`)
  - [x] `wifi_radio` + `servidor_web` → `rede` (`1208638`)
  - [x] meta atingida: **43 arquivos de produção** (61 → 43)
- [x] ~~**Fase 3 — Periferia**~~ — concluída
  - [x] `docs/UI_TFT_POC.md` renomeado para `docs/UI_TFT.md`
  - [x] `revisao_codigo_morto.md` movido para `docs/historico/`
  - [x] `examples/diagnostico_stream_mp3` movido para `tools/diagnostico/`
  - [x] `build/` apagado antes da compilação final
  - [x] extração de `web/comum.css` + `web/comum.js` (`0cde2b3`): 17 regras
        e 2 funções retiradas de `index.html`/`alarmes.html`; rotas
        `/comum.css` e `/comum.js` servidas da FFat
  - [x] agrupamento em `src/` por domínio (6 commits):
        `src/nucleo` (`63149d9`), `src/audio` (`d8e38e5`), `src/render`
        (`25cf3f7`), `src/rede` (`93ead5d`), `src/perifericos` (`040b063`) e
        `src/radio` (`f7200f0`)

## Registro de execução

| Data | Fase | Commit | Resultado |
|---|---|---|---|
| 02/11/2026 | Preparação | — | Toolchain OK; baseline compila (82% flash, 25% RAM) |
| 02/11/2026 | Fase 0 | `cbcd916` | Compila limpo: 2643195 bytes (84%) flash, 82136 bytes (25%) RAM. Delta vs. perfil: −80 bytes flash, 0 RAM. |
| 02/11/2026 | Fase 1 | `fdc1ca9` | Compila limpo: 2645003 bytes (84%) flash, 82200 bytes (25%) RAM. Delta vs. Fase 0: +1808 bytes flash, +64 bytes RAM. |
| 02/11/2026 | Fase 2.1 | `37e4207` | Compila limpo: 2644951 bytes (84%) flash, 82200 bytes (25%) RAM. Delta: −52 bytes flash, 0 RAM. |
| 02/11/2026 | Fase 2.2 | `a45ea57` | Compila limpo: 2643787 bytes (84%) flash, 82208 bytes (25%) RAM. Delta: −1164 bytes flash, +8 RAM. |
| 02/11/2026 | Fase 2.3 | `e19d94f` | Compila limpo: 2642855 bytes (84%) flash, 82208 bytes (25%) RAM. Delta: −932 bytes flash, 0 RAM. |
| 02/11/2026 | Fase 2.4 | `1292fe4` | Compila limpo: 2637579 bytes (83%) flash, 82208 bytes (25%) RAM. Delta: −5276 bytes flash, 0 RAM. |
| 02/11/2026 | Fase 2.5 | `25a9350` | Compila limpo: 2637503 bytes (83%) flash, 82208 bytes (25%) RAM. Delta: −76 bytes flash, 0 RAM. |
| 02/11/2026 | Fase 2.6 | `aa81d40` | Compila limpo: 2637503 bytes (83%) flash, 82208 bytes (25%) RAM. Delta: 0. |
| 02/11/2026 | Fase 2.7 | `1208638` | Compila limpo: 2637367 bytes (83%) flash, 82216 bytes (25%) RAM. Delta: −136 bytes flash, +8 RAM. |
| 02/11/2026 | Fase 3 | `5564138` | Compila limpo do zero: 2637367 bytes (83%) flash, 82216 bytes (25%) RAM. Sem alteração de firmware. |
| 02/11/2026 | Fase 3 / `src` | `63149d9` | Agrupa núcleo. 2636615 bytes (83%) flash, 82208 bytes (25%) RAM. |
| 02/11/2026 | Fase 3 / `src` | `d8e38e5` | Agrupa áudio. 2636499 bytes (83%) flash, 82224 bytes (25%) RAM. |
| 02/11/2026 | Fase 3 / `src` | `25cf3f7` | Agrupa render. 2636547 bytes (83%) flash, 82232 bytes (25%) RAM. |
| 02/11/2026 | Fase 3 / `src` | `93ead5d` | Agrupa rede. 2637803 bytes (83%) flash, 82216 bytes (25%) RAM. |
| 02/11/2026 | Fase 3 / `src` | `040b063` | Agrupa periféricos. 2637807 bytes (83%) flash, 82208 bytes (25%) RAM. |
| 02/11/2026 | Fase 3 / `src` | `f7200f0` | Agrupa rádio FM + driver. 2637795 bytes (83%) flash, 82224 bytes (25%) RAM. |
| 02/11/2026 | Fase 3 / web | `0cde2b3` | Extrai `comum.css`/`comum.js` e cria as rotas. 2638311 bytes (83%) flash, 82224 bytes (25%) RAM. |

## Navegação v1 (branch `navegacao_v1`)

A refatoração estrutural acima está concluída. A evolução da navegação física
segue o contrato `docs/contrato_navegacao_radio_fm_web_nixie_v1.md` e é
acompanhada em `docs/checklist_evolucao_navegacao_v1.md`, que é o checklist
vivo desta fase.

| Data | Fase | Commit | Resultado |
|---|---|---|---|
| 04/11/2026 | 2.1 | `e5f251e` | Menu principal em lista, 4 linhas, 15 s. 2638575 bytes (83%) flash, 82224 bytes (25%) RAM. |
| 04/11/2026 | 2.2 | `ebc64a4` | Seletor Web: A cancela, timeout 8 s. 2638639 bytes (83%) flash, 82224 bytes (25%) RAM. |
| 04/11/2026 | 2.2 | `d194d94` | Contexto do Relógio, brilho Nixie e status real. 2640951 bytes (83%) flash, 82224 bytes (25%) RAM. |
| 04/11/2026 | 4.2–4.5 | `e15a511` | Contexto FM com grupos, editor com prévia/confirmação e BW explícito. 2645919 bytes (84%) flash, 82272 bytes (25%) RAM. |
| 04/11/2026 | 2.2, 3.2, 8 | (pendente) | Contexto Web, rede real, reconexão explícita e Configurações em 6 itens. 2648387 bytes (84%) flash, 82272 bytes (25%) RAM. |
