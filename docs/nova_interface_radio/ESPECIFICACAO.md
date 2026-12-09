# NV3007 — Relógio com previsão meteorológica

**Contrato de implementação** · 428 × 142 px · Open-Meteo · ícones próprios

## 1. Escopo e ordem de trabalho

Leia `AGENTS.md` do repositório antes de alterar qualquer arquivo. Inspecione pontualmente o serviço de display, fontes AA, paleta, RTC/NTP, Wi-Fi, cliente HTTP/TLS, parser JSON, serviço de alarmes e chime existentes. Reutilize essas estruturas; não crie uma segunda infraestrutura paralela. Não execute compilação, upload, monitor serial ou PlatformIO sem autorização. Não refatore Rádio FM, Rádio Web, menus ou rotinas de áudio. Não crie seletor de biblioteca meteorológica no firmware.

Referências normativas deste pacote:

- `referencia/relogio_428x142.png`: arte aprovada (resolução nativa); `referencia/relógio_aprovado_4x.png`: ampliação original.
- `layout.json`: coordenadas e âncoras extraídas do HTML aprovado. Este documento define semântica e comportamento.
- `assets/weather_icons_complete.h`: **14 bitmaps próprios**, únicos ícones meteorológicos autorizados. Contém enum, descritores, mapeamento WMO, prioridade e seletor. Substituir definições meteorológicas antigas de forma coordenada, sem duplicar símbolos. A nova assinatura `weatherIcon(kind)` retorna sempre 48×42; localizar e adaptar chamadas antigas no escopo da funcionalidade. Se outros modos precisarem dos antigos assets pequenos, preservar apenas a compatibilidade necessária sem desenhar duplicatas no relógio.
- `assets/wmo_icon_map.csv`: mapeamento explícito por código e `is_day`; `icon_manifest.json`: dimensões, nomes, bytes e hashes das máscaras; `assets/png/` e `mapa_visual.png`: conferência visual, não arquivos que o firmware precise decodificar.
- `exemplos/`: resposta completa fictícia da API, estado processado esperado e casos de aceitação. Não embutir dados fictícios no firmware de produção.

A tela tem exatamente três colunas meteorológicas. A primeira mostra **temperatura e condição atuais** com o nome do período em curso; as demais mostram mínima, máxima e condição prevista dos dois próximos períodos. Não adicionar quadro Agora, título de previsão, umidade, percentual de chuva, temperatura no header, legenda de `+1`, ano, borda externa ou cartões. Não baixar imagens na rede. Não adicionar configurações nem mudar o comportamento dos alarmes/chime/Wi-Fi.

## 2. Geometria e tipografia

Origem (0,0) no canto superior esquerdo. Todas as coordenadas em pixels lógicos da tela em orientação horizontal, independentemente do offset físico do driver. Retângulos (x,y,w,h) têm limites exclusivos x+w e y+h. Fundo #000000. As medidas de referência são do canvas HTML, não medidas presumidas do display físico.

| Região | Retângulo | Altura |
|---|---|---:|
| Header | (0,0,428,28) | 28 |
| Body | (0,28,428,92) | 92 |
| Footer | (0,120,428,22) | 22 |

Cores RGB888 de referência: texto principal `#D9CFB7`, atenuado `#A9A18E`, divisores `#605C51`, sol/lua `#E8B104`, destaque meteorológico `#F37736`. Usar os equivalentes no tema ativo e converter uma única vez a RGB565. Não alterar calibração, inversão ou ordem de canais do display.

Divisores de 1 px: horizontais de x=10 a 418 em y=27 e 119; verticais em x=200,275,352, y=36 a 111; rodapé, x=83, y=125 a 137. Sem moldura adicional. O canvas usa alinhamento de meio pixel para linhas; no TFT desenhar linha de 1 pixel. Margens laterais nominais de 10 px.

### Header

| Elemento | Âncora/caixa | Fonte / alinhamento |
|---|---|---|
| Data | (10,13), área (10,0,385,27) | 14 px, peso regular, esquerda, centro vertical |
| Chime | (403,6,14,16) | ícone de sino existente, canto direito |

Formato exato de referência: `quarta-feira, 9 de dez.`. Dia da semana por extenso, minúsculas, hífen quando aplicável. Dias: domingo, segunda-feira, terça-feira, quarta-feira, quinta-feira, sexta-feira, sábado. Meses abreviados `jan. fev. mar. abr. mai. jun. jul. ago. set. out. nov. dez.`; usar `dia de mês`, sem ano, sem zero à esquerda no dia. A data vem do relógio local RTC/NTP, não da API. Não centralizar. Não invadir a área do chime. Preservar estado visual do sino existente conforme chime ativo/inativo, sem criar indicador textual.

### Body — relógio

Área de limpeza (10,35,190,78); divisor x=200 não pertence à área. Texto `HH:MM` com zeros à esquerda, formato 24 h, fonte nominal 54 px peso 500, cor principal, baseline alfabética y=91. Borda **visível** esquerda x=10, alinhada à data. Ajustar o bearing inicial da fonte, não alinhar apenas a caixa de avanço. Segundos `SS` sem dois-pontos, 25 px regular, cor atenuada, mesma baseline y=91. Âncora esquerda dos segundos: `10 + largura_de_avanco("00:00", fonte54) + 6`; reservar largura estável para todos os dígitos (preferir tabulares). A largura real do conjunto deve terminar antes de x=200; verificar todos os dígitos, incluindo 00:00 e 23:59. Se a fonte disponível não couber, ajustar somente a escala/tamanho de fonte para preservar a geometria e registrar a diferença; não deslocar divisores. Não modificar as fontes globais do projeto.

### Body — meteorologia

| Coluna | Retângulo útil de limpeza | Centro X | Ícone (x,y,w,h) |
|---|---|---:|---|
| 1 | (201,35,74,78) | 237 | (213,54,48,42) |
| 2 | (276,35,76,78) | 314 | (290,54,48,42) |
| 3 | (353,35,66,78) | 390 | (366,54,48,42) |

Em todas: rótulo centrado em (centro X,43), fonte 13 px regular atenuada; com ` +1`, fonte 12 px. Ícone na caixa especificada, sem escala, margens transparentes incluídas. Temperatura centrada em (centro X,106), fonte 15 px regular principal (atenuada se ausente/obsoleta). As âncoras de texto de rótulo e temperatura usam centro vertical, não baseline nem topo. Converter para a métrica do renderizador real usando ascendente/descendente ou caixa visível; o relógio usa baseline alfabética. Não estimar y com metade do tamanho nominal sem verificar a fonte. Para textos longos/extremos (por exemplo `-12–-5°`), medir largura e reduzir somente o tamanho local até caber com 2 px de margem útil; se necessário, registrar limitação antes de alterar layout. Nunca sobrepor divisores ou cortar números. Usar o travessão curto `–` (U+2013), glifo de grau `°` e caracteres acentuados presentes na fonte; incluir glifos faltantes na fonte local, não trocar os textos por abreviações.

Coluna 1: `21°C`. Colunas 2–3: `27–29°` (mínima primeiro); se arredondadas iguais, `27°`. Celsius em todas. `--°C` para atual indisponível; `--` para faixa indisponível. Não imprimir `0` como fallback. As temperaturas são externas, estimadas pelo modelo meteorológico.

### Footer

| Elemento | Coordenada | Fonte/estado |
|---|---|---|
| Alarme | (10,122,18,18) | despertador clássico, não sino do chime |
| Horário próximo alarme | (33,131) | 14 px principal, esquerda, centro vertical |
| Separador | x=83, y=125..137 | linha 1 px |
| Fonte próximo alarme | (92,131) | 12 px atenuada, esquerda, centro vertical |
| Estado Wi-Fi | (392,131) | 12 px atenuada, direita, centro vertical |
| Ícone Wi-Fi | centro (408,130), área (398,120,20,21) | reutilizar ícone on/off existente |

A referência mostra `06:30 | Rádio Web` e Wi-Fi `Off`. **Não fixar** estes exemplos: horário e fonte devem vir do mesmo próximo alarme calculado pelo serviço existente; usar `Rádio Web`, `DFPlayer`, `Som padrão` conforme enum real, sem mostrar rótulo “Próximo alarme”. Se o produto já suporta outras fontes, não renomeá-las silenciosamente. Sem próximo alarme: manter a política visual existente; caso não definida, usar ícone atenuado, `--:--` e fonte vazia. Wi-Fi `On`/`Off` representa ativação configurada, não a validade do cache meteorológico; conexão efetiva governa a consulta. Reutilizar os ativos existentes de chime, despertador e Wi-Fi; os desenhos de referência do HTML não são substitutos obrigatórios do bitmap do firmware. Não modificar os serviços correspondentes. Nenhum desses campos pertence à resposta meteorológica.

## 3. API — requisição mínima

Documentação oficial: https://open-meteo.com/en/docs (consultada em 09/12/2026). Endpoint HTTPS GET, sem chave para uso pessoal no serviço público; verificar condições de uso caso o produto seja comercializado. Usar TLS com validação de certificado. Não desativar validação para contornar RTC sem hora.

Coordenadas de exemplo, aproximadas de Itaquera (não endereço do usuário). Reutilizar configuração de localização existente; se não existir, definir constantes configuráveis, sem criar tela adicional neste escopo. Fuso explícito `America/Sao_Paulo` para esse local; se o firmware já permite outros locais, manter fuso meteorológico e relógio coerentes (não usar fuso fixo de São Paulo em outra cidade). Sem inferir a localização por IP.

```text
https://api.open-meteo.com/v1/forecast?latitude=-23.5428&longitude=-46.4717&current=temperature_2m,weather_code,is_day&hourly=temperature_2m,weather_code,is_day&forecast_days=2&timezone=America%2FSao_Paulo&temperature_unit=celsius
```

Teste manual fora do firmware (mesma URL):

```sh
curl --fail --show-error --silent --max-time 20 'https://api.open-meteo.com/v1/forecast?latitude=-23.5428&longitude=-46.4717&current=temperature_2m,weather_code,is_day&hourly=temperature_2m,weather_code,is_day&forecast_days=2&timezone=America%2FSao_Paulo&temperature_unit=celsius'
```

`forecast_days=2` retorna hoje e amanhã a partir de 00:00 local, normalmente 48 horas em São Paulo. Não solicitar `daily`, umidade, probabilidade, chuva em mm, vento ou ícones: não alimentam a interface aprovada. Manter seleção de modelos padrão da API. Não consultar uma vez por coluna.

Exemplo de trecho de resposta (fictício; arrays abreviados aqui, fixture completa em `exemplos/resposta_api_ficticia.json`):

```json
{
  "timezone": "America/Sao_Paulo",
  "utc_offset_seconds": -10800,
  "current_units": {"temperature_2m": "°C"},
  "current": {"time":"2026-12-09T07:15", "interval":900,
              "temperature_2m":21.4, "weather_code":0, "is_day":1},
  "hourly_units": {"temperature_2m":"°C"},
  "hourly": {
    "time":["2026-12-09T12:00","2026-12-09T13:00","2026-12-09T14:00"],
    "temperature_2m":[24.0,25.2,26.1],
    "weather_code":[0,0,80],
    "is_day":[1,1,1]
  }
}
```

| Campo | Uso |
|---|---|
| `current.time` | validade temporal da condição atual; não é a hora de obtenção HTTP |
| `current.temperature_2m` | temperatura da coluna 1 |
| `current.weather_code` | código WMO da coluna 1 |
| `current.is_day` | 1 dia, 0 noite, desconhecido se ausente |
| `hourly.time[i]` | timestamp de referência para o mesmo índice i dos outros três arrays |
| `hourly.temperature_2m[i]` | valores instantâneos para extremos das colunas 2 e 3 |
| `hourly.weather_code[i]` | condição instantânea para céu/neblina; precipitação da hora anterior |
| `hourly.is_day[i]` | seleção de variantes sol/lua das colunas futuras |
| `timezone`, `utc_offset_seconds`, unidades | validação de coerência temporal e Celsius |

Datas ISO8601 sem `Z` no modo padrão são locais do fuso solicitado. Não interpretar como UTC nem aplicar o offset duas vezes. Para idade, converter relógio e timestamp ao mesmo referencial; em São Paulo o offset esperado é -10800 no período de referência. `current.interval=900` não é cadência de atualização do firmware. A condição atual é baseada em dados de modelo, não pluviômetro local nem garantia de chuva neste exato minuto. Não usar sensor interno como fallback.

Validação antes de publicar: HTTP 200, JSON válido, ausência de `error:true`, fuso coerente, unidades °C, campos e arrays com tamanhos iguais, timestamps válidos, ordenados, únicos e cobertura temporal necessária. Não exigir exatamente 48 registros para todo fuso, mas limitar armazenamento (por exemplo 50 registros para dois dias e margem de transição); faltas de amostras são tratadas por período. Aceitar valores nulos individuais como indisponíveis; rejeitar tipos incorretos, números não finitos, códigos não inteiros, `is_day` diferente de 0/1. `weather_code` não mapeado vira UNKNOWN, nunca sol por default. Rejeitar temperaturas fisicamente inverossímeis (limite defensivo proposto -100..100 °C, não faixa climática local). Não usar conversões implícitas de null/string para zero. Resposta estruturalmente inválida não substitui snapshot válido; valores inválidos pontuais ficam sinalizados individualmente. Limitar corpo HTTP e memória JSON (proposta inicial 16 KiB de corpo, revisar contra resposta real e biblioteca existente); usar filtro/stream quando suportado. Não armazenar o JSON textual após extrair os campos.

## 4. Carrossel automático — sem quarta coluna

O carrossel é uma janela de três posições fixas, não uma animação nem um menu. O RTC local determina o rótulo da primeira coluna. Os próximos dois rótulos vêm da sequência cíclica Manhã → Tarde → Noite → Manhã do dia seguinte. A primeira coluna usa exclusivamente `current`, mesmo que haja previsão de chuva mais tarde no mesmo período. Essa é a escolha da tela aprovada; não substituir temperatura atual por mínima/máxima do período nem introduzir previsão adicional. Entre 00:00 e 05:59, manter rótulo Manhã como convenção aprovada, ainda usando condições atuais (lua se `is_day=0`), sem criar coluna Madrugada.

| Hora local | Coluna 1 (atual) | Coluna 2 (previsão) | Coluna 3 (previsão) |
|---|---|---|---|
| 00:00–11:59 | Manhã D | Tarde D | Noite D |
| 12:00–17:59 | Tarde D | Noite D | Manhã D+1 |
| 18:00–23:59 | Noite D | Manhã D+1 | Tarde D+1 |

D = data local atual. Rótulo visível de amanhã: `Manhã +1`, `Tarde +1`; não exibir D nem texto explicativo. Os três x nunca mudam. Às 06:00 não há troca de colunas (apenas dados atuais/relógio). Às 12:00, 18:00 e 00:00, trocar os conteúdos imediatamente no próximo tick do relógio, sem aguardar HTTP; na virada de data, solicitar atualização adicional. A mudança de dia usa calendário real, incluindo mês, ano bissexto e ano novo. Não somar 1 à string do dia nem usar módulo 31.

```text
periodos = [(Manhã,6,12,9),(Tarde,12,18,15),(Noite,18,24,21)]
first = hora < 12 ? 0 : hora < 18 ? 1 : 2
para i de 0 a 2:
    n = first + i
    p = periodos[n % 3]
    offset = n / 3 (divisão inteira)
    data = adicionar_dias_calendario(data_local, offset)
    label = p.nome + (offset == 1 ? " +1" : "")
    col[0] usa current; col[1..2] usam agregado de data e p
```

### Agregação de um período futuro

Limites locais inclusivo/exclusivo para temperaturas e códigos instantâneos: manhã [06:00,12:00), tarde [12:00,18:00), noite [18:00,00:00 do dia seguinte). Selecionar pela data e hora completas, nunca `i % 24`, nunca um índice fixo relativo ao recebimento da API.

1. Temperatura: coletar `hourly.temperature_2m` válida de timestamps `inicio <= t < fim` e `t >= agora`. São seis amostras em um bloco completo. Calcular mínima e máxima em float antes de arredondar. Arredondar ao inteiro mais próximo; para coincidir com `Math.round` do HTML, empate em .5 na direção de +infinito (`floorf(v+0.5f)`); não truncar. Se uma amostra válida, mostrar valor único; se nenhuma, mostrar `--`. Não interpolar uma amostra faltante. Estes extremos são das amostras horárias, não previsão contínua minuto a minuto.
2. Ícone: para códigos instantâneos (0–3,45,48), usar a mesma janela da temperatura. Para precipitação (demais grupos conhecidos), o timestamp **encerra** a hora anterior segundo a documentação oficial. Usar `inicio < t <= fim` e `t > agora`. Ex.: código 95 às 18:00 descreve 17–18 h e pertence à Tarde; código 65 às 00:00 de amanhã pertence à Noite de hoje. Incluir esse registro mesmo que a temperatura daquele timestamp fique fora da janela. Não incluir chuva terminada antes do período. Manter dados dos dois dias disponíveis para esse cruzamento.
3. Escolher código válido de maior `weatherWmoPriority(code)`; em empate, maior valor numérico (desempate estável). Não calcular média de WMO nem simplesmente usar código numericamente maior. É uma política conservadora do produto, não escala meteorológica oficial; um episódio adverso prevalece sobre muitas horas de sol. Sem código conhecido: UNKNOWN.
4. `is_day` de referência: entre amostras instantâneas válidas no próprio bloco, buscar a hora mais próxima de 09:00, 15:00 ou 21:00, respectivamente; empate escolhe a anterior. Sem amostra válida: -1. Não presumir que 18h já é noite astronômica; usar `is_day` da API. Só céu limpo e parcialmente nublado trocam sol por lua; chuva permanece chuva mesmo à noite.
5. Resolver `WeatherKind k = weatherKindFromWmo(code, isDay); const WeatherIcon& icon = weatherIcon(k);`. Renderizar na caixa fixa. Não acrescentar descrição textual da condição. A condição atual usa o mesmo seletor e o mesmo tamanho, mas os campos do objeto `current`, sem agregação.

Na coluna 1, se `current.time` estiver mais de 60 min atrasado ou mais de 15 min à frente do RTC (tolerância defensiva proposta), invalidar dado atual. Validar temperatura e ícone independentemente. Em particular, `is_day` ausente invalida apenas variantes dependentes de sol/lua, não chuva/neblina. Não usar extrema futura como se fosse temperatura atual. Não reutilizar temperatura de um período passado para preencher outro.

## 5. Mapa de ícones — contrato de nomenclatura

Todos os símbolos abaixo têm prefixo `WEATHER_FORECAST_`; esse nome histórico é mantido, inclusive para a coluna atual. O sufixo corresponde ao enum `WeatherKind` e não a uma posição de tela. A API entrega números, não nomes de imagem. O parser fornece `code` e `isDay`; o seletor resolve o símbolo, sem concatenação de strings em runtime no ESP32.

| WMO | Sufixo dia | Sufixo noite | Prioridade |
|---|---|---|---:|
| 0 | SUN | NIGHT_CLEAR | 0 |
| 1,2 | PARTLY | NIGHT_CLOUD | 1 |
| 3 | CLOUD | CLOUD | 2 |
| 45,48 | FOG | FOG | 3 |
| 51,53,55 | DRIZZLE | DRIZZLE | 4 |
| 61,63,80,81 | RAIN | RAIN | 5 |
| 65,82 | HEAVY_RAIN | HEAVY_RAIN | 6 |
| 71,73,75,77,85,86 | SNOW | SNOW | 7 |
| 56,57,66,67 | FREEZING | FREEZING | 8 |
| 95 | STORM | STORM | 9 |
| 96,99 | HAIL | HAIL | 10 |
| outros/null | UNKNOWN | UNKNOWN | -1 |

O código 97 é aceito como STORM apenas por compatibilidade com o mapa original; não consta na tabela padrão da Open-Meteo. Para 0,1,2 com `is_day` inválido usar UNKNOWN. CSV detalha todos os códigos, inclusive compatibilidade. Os valores dos arrays são máscaras originais, não redesenhos. O PNG de cada ícone foi verificado contra os pixels originais do HTML aprovado.

### Renderização A8/RGB565

Cada `WeatherIcon` contém `width`, `height`, `layers`, `inkA`, `inkB`, `inkC`, `data`. Todos têm 48×42, com 1 ou 2 camadas no conjunto atual. Índice do pixel: `(y*width+x)*layers`; armazenadas por linha, canais intercalados. Cada alpha é a contribuição visível da respectiva cor (oclusão já aplicada). Não aplicar as camadas uma sobre outra como alpha blend sequencial. Para cada componente R,G,B, em inteiros de 32 bits:

```cpp
// Pseudocódigo: cores já resolvidas conforme tema ativo.
uint32_t total = a0 + a1 + a2; // canais ausentes valem zero; <= 255
uint8_t out = (bg * (255 - total) + c0*a0 + c1*a1 + c2*a2 + 127) / 255;
// converter cada pixel RGB888 uma vez no final
uint16_t rgb565 = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
```

Não tratar byte A8 como cor RGB565; não desenhar o PNG no firmware. Manter dados `const` em flash/rodata; verificar comportamento do linker existente para evitar cópias em RAM ou múltiplas TUs com arrays `static`. Incluir o header em uma unidade proprietária dos assets ou usar convenção equivalente já adotada. O total das máscaras é 44.352 bytes, sem descritores; não criar framebuffer integral novo (428×142×2 = 121.552 bytes). Usar buffer de linha/retângulo existente; uma linha de ícone RGB565 tem 96 bytes. Renderizar contra fundo efetivo da região, inclusive alpha zero. Se cache estiver atenuado, resolver tintas atenuadas antes da composição, sem alterar os bytes originais.

## 6. Arquitetura e ciclo de vida

Manter separação entre aquisição, processamento, estado e renderização. Nomes abaixo são responsabilidades lógicas, não exigência de criar classes se o projeto já dispõe de equivalentes.

```text
Wi-Fi + relógio válido -> agendamento -> tarefa de rede existente
       -> GET TLS -> validação/parsing -> snapshot de clima (atômico)
       -> agregador puro (RTC + snapshot) -> modelo de 3 colunas
       -> DisplayService (dono único do TFT) -> diff de regiões -> driver
RTC/NTP + alarmes + chime + Wi-Fi -> modelo do relógio/rodapé -> mesmo display
```

- Aquisição em tarefa/serviço de rede, nunca no loop de encoder, callback de áudio, ISR ou dentro do draw. Não bloquear streaming, decodificador, RTC nem alarmes; respeitar prioridade/recursos e mecanismos de TLS existentes. Uma requisição em voo por vez. Se localização/fuso mudarem durante requisição, descartar resposta de geração antiga.
- Consultar quando Wi-Fi efetivamente conectar e RTC estiver confiável, depois a cada 30 min (temporizador monotônico), na virada do dia local e após alteração de local/fuso. Agendamento independente do modo visual (pode suspender conforme política de rede existente, mas atualizar ao voltar ao relógio se vencido). Não ligar Wi-Fi automaticamente para consultar. Não disparar HTTP ao mudar coluna ou segundo. Coalescer gatilhos simultâneos; atualização de meia-noite deve ocorrer mesmo que a última consulta tenha sido há poucos minutos, sem laço de repetição.
- Timeout finito, proposta 20 s total; abortar/concluir ao perder conexão. Em falha, esperar pelo menos 5 min antes de novo retry automático (ou política existente equivalente), sem flood de logs; reconexão não pode gerar múltiplas chamadas. HTTP não-200, TLS, timeout e JSON inválido tratados como falha; preservar snapshot válido e registrar diagnóstico enxuto. Usar temporizador monotônico para polling, RTC para datas e carrossel.
- Estrutura compacta sugerida: `WeatherSample{timestampLocal, tempFloat, wmoInt, isDayInt, flags}`; `WeatherSnapshot{locationGeneration, timezone/offset, fetchedAt, currentSample, hourly[capacidade], count, validity}`; `WeatherColumn{date, periodId, tomorrow, typeCurrent, temp/min/max com flags, kind, stale}`. Sem strings JSON dinâmicas permanentes nem armazenamento flash a cada consulta. Reaproveitar PSRAM se arquitetura atual usa, sem competir desnecessariamente com buffers de áudio.
- Construir snapshot temporário fora do mutex, validar e publicar por troca/cópia consistente sob mutex existente. Não segurar mutex durante rede, parsing pesado, cálculos repetidos ou SPI. Copiar somente o estado mínimo necessário sob lock, calcular modelo fora do lock. Garantir vida útil do snapshot até terminar leitura. DisplayService único dono do TFT; tarefa de rede nunca chama driver. Não enviar referências a buffers JSON destruídos.
- Cache RAM: ao falhar ou ficar offline, manter previsões válidas dos timestamps futuros já recebidos, em cor atenuada, apenas enquanto não vencidas. Condição atual expira conforme `current.time`; previsões têm validade máxima defensiva de 24 h desde obtenção (proposta para não apresentar cache antigo como novo), além de exigir cobertura do período. Na virada do dia, descartar amostras passadas que não possam contribuir para colunas futuras; reaproveitar amanhã que virou hoje, não invalidar cegamente toda previsão; pedir novo horizonte. Na ausência de amanhã, coluna correspondente `--` e UNKNOWN até novo snapshot. Nunca copiar hoje para amanhã. Se relógio local não confiável, não apresentar previsão com rótulos/datas falsos: usar estados indisponíveis e aguardar RTC/NTP; manter política existente para exibir hora.
- Não emitir novo indicador de cache/erro no layout. Estado Wi-Fi continua ligado/desligado conforme configuração, independente de status do GET. Alarmes, chime, hora e navegação seguem funcionando mesmo sem dados meteorológicos.
- Recalcular carrossel quando mudar o dia/período local, quando chegar snapshot ou RTC/fuso for ajustado, e quando validade expirar. Atualizar segundos a cada segundo, horas/minutos na mudança; não recalcular JSON nem previsão a cada pixel. No retorno à tela ou troca de tema/fonte, invalidar áreas necessárias; na entrada inicial pode desenhar toda a tela uma vez.

### Redesenho parcial obrigatório

Comparar modelo exibido anterior e novo (strings formatadas, kind, tintas, flags de disponibilidade; não floats crus). Cada área tem retângulo de limpeza fixo que inclui a caixa anterior. Atualizar somente a área alterada: data no header; chime isolado; HH:MM e segundos separadamente (limitar segundos à faixa depois da hora); cada coluna em sua caixa; rodapé com alarme, horário, fonte e Wi-Fi isolados. Uma mudança de segundos não deve redesenhar os ícones, data ou rodapé. Na transição do carrossel, redesenhar as três colunas de uma mesma geração lógica, sem piscar a tela toda. A limpeza não pode apagar divisores. Não usar `fillScreen` a cada tick; não introduzir renderização fora do DisplayService. Atualização visual deve refletir instantaneamente novo modelo sem interromper o áudio.

## 7. Aceitação e entrega do agente

Use `exemplos/resposta_api_ficticia.json` para verificar o parser, não como fallback de produção. Para RTC `2026-12-09 07:15:32`, compare com `exemplos/estado_0715_esperado.json`: 21°C e SUN na manhã, 24–25° e STORM na tarde (95 às 18:00), 26–27° e HEAVY_RAIN na noite (65 às 00:00 do dia seguinte). O estado processado não é o formato da API; é contrato de depuração, não exigir serialização em produção. Alarmes e Wi-Fi não entram no JSON meteorológico.

Conferir todos os casos em `exemplos/TESTES.md`. Inspecionar as funções e diffs sem compilar; não declarar testado no hardware sem teste real. A fonte do HTML é Noto Sans com fallback Arial, enquanto o firmware pode usar versões rasterizadas diferentes; confirmar métricas visíveis antes de afirmar fidelidade pixel a pixel. Os ícones meteorológicos foram validados; o ajuste final de tipografia e ativos de sistema depende do repositório e painel. Não criar novas artes para resolver diferença de fonte.

Relatório de entrega do agente: arquivos alterados, reaproveitamentos de serviços, modelo/cache e agendamento, resultado dos testes que realmente executou, diferenças visuais e bloqueios. Indicar se não compilou conforme instrução. Não apresentar explicações genéricas sobre meteorologia nem modificar outros modos por conveniência.
