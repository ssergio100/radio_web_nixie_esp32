# Casos de aceitação

Os dados são fictícios. Usar relógio injetável em testes puros/temporários; não mudar RTC real do dispositivo para testar nem ativar alarme real. Não rodar PlatformIO sem autorização.

| RTC local | Rótulos esperados (esquerda → direita) |
|---|---|
| 00:00 / 05:59 / 06:00 / 07:15 / 11:59:59 | Manhã, Tarde, Noite |
| 12:00 / 17:59:59 | Tarde, Noite, Manhã +1 |
| 18:00 / 23:59:59 | Noite, Manhã +1, Tarde +1 |
| 31/dez 23:59:59 | Noite do dia 31, Manhã e Tarde de 1/jan |
| 1/jan 00:00 | Manhã, Tarde, Noite de 1/jan |
| 28/fev de ano bissexto às 18:00 | amanhã = 29/fev |
| 28/fev de ano não bissexto às 18:00 | amanhã = 1/mar |

**API / agregação**

- Fixture completa: conferir resultado `estado_0715_esperado.json`. Chuvas às 18h e 00h pertencem ao período que termina nesses horários; temperaturas nesses mesmos timestamps não pertencem a esse período. Neblina/nuvem às 18h são instantâneas, pertencem à Noite.
- Códigos 0/1/2 com is_day=0 e 1 geram respectivamente as variantes noturna e diurna; com null, UNKNOWN. Códigos 61/95 com is_day=null continuam RAIN/STORM. Testar todos os códigos do CSV e código 1234 desconhecido.
- Seleção conservadora: cinco códigos 0 e um 95 no intervalo de precipitação → STORM. Código 82 + 71 no bloco → SNOW pela prioridade especificada, não por valor numérico; 61 + 81 → 81, RAIN.
- Temperaturas 21.4 e 21.6 → 21–22°; 21.1 e 21.4 → 21°; -1.5 → -1° conforme arredondamento do HTML. Nulos não se tornam zero. Arrays desalinhados/HTTP 400/JSON truncado preservam cache anterior. Código inválido não elimina temperatura válida.
- Às 12h, a primeira coluna usa `current`, não o agregado da Tarde. Às 18h, usa `current`, não código WMO 95 de 18h da previsão horária da fixture. Não usar `hourly` como condição atual.
- `current.time` 61 min no passado → dados atuais indisponíveis; condição atual não recebe dados de sensor. Cache futuro ausente/inválido não vira previsão do dia anterior. À meia-noite reutilizar os dados ainda válidos do dia que virou hoje e solicitar novo horizonte.
- Wi-Fi desativado: nenhum GET; não ligar automaticamente. Conectado: consulta inicial, 30 min, virada de data. Falha: retry controlado e no máximo uma em voo. Simular perda Wi-Fi, retorno, RTC corrigido, troca de localização durante GET, TLS inválido.

**Visual / integração**

- Conferir referência 428×142, sem ano/data abreviada no dia da semana, sem quadro Agora nem umidade/chuva. Chime no header direito; despertador e hora/fonte no footer esquerdo; Wi-Fi à direita. Verificar nomes de fontes de alarme com os três valores. Checar todos os sete dias e `Manhã +1`/`Tarde +1`, maior largura de HH:MM e valores negativos/100°C defensivos.
- Ícones: PNGs de conferência e mapa A8 devem corresponder aos 14 nomes no manifesto. Usar 48×42 nas três colunas; sem biblioteca externa ou escala. Condições desconhecidas usam UNKNOWN.
- Observar diffs/contadores de desenho: tick de segundos não redesenha header/footer/colunas; atualização de uma coluna não apaga outras; alterações de alarme/Wi-Fi não redesenham previsão. Não usar framebuffer novo ou redraw integral por segundo. Testar em reprodução de rádio web quando autorizado; verificar ausência de dropout e bloqueios de encoder.
- Registrar o que foi realmente testado, o que depende da compilação e o que depende do painel físico.
