# Substituição dos ícones meteorológicos — NV3007

Substituir apenas o `weather_icons_complete.h` existente pelo arquivo deste pacote. Não mudar layout, dimensões, coordenadas, API Open-Meteo, mapeamento WMO nem cores do tema. Preservar o arquivo anterior no controle de versão.

## Contrato preservado

- `WeatherInk`, `WeatherIcon`, `WeatherKind`, `weatherKindFromWmo`, `weatherWmoPriority`, `weatherIcon` e os nomes dos descritores/arrays.
- 14 ícones de previsão (48 × 42), 14 de cabeçalho (28 × 24) e a máscara original de umidade (16 × 20), preservada integralmente.
- Máscaras A8 intercaladas por pixel, uma a três camadas, com oclusão pré-calculada e soma de alphas <= 255. Não são imagens RGB565 fixas.
- Resolver `WeatherInk::TEXT`, `AMBER`, `ACCENT` pelas cores parametrizadas já existentes. As cores da prévia são apenas exemplos: #D9CFB7, #E8B104, #F37736.
- `NIGHT_CLEAR` passou de uma a duas camadas (estrelas AMBER, lua TEXT); `STORM` passou de duas a três (AMBER, TEXT, ACCENT). Verificar se o renderizador existente processa `layers`, `inkA`, `inkB` e `inkC` dinamicamente. Não assumir quantidade fixa de camadas. Caso o código atual ignore a terceira camada, corrigir apenas esse ponto.
- Composição por componente: `(bg*(255-somaAlpha) + soma(corCanal*alphaCanal) + 127)/255`, depois conversão para RGB565. Não aplicar alpha blend sequencial. O preto usado para recortes nos SVG corresponde a transparência nas máscaras, não tinta preta fixa no firmware.

## Revisão: apenas a nuvem-base

Em relação ao pacote anterior, foi modificada exclusivamente a geometria do caminho CLOUD no gerador. A nuvem ficou aproximadamente 15% mais alta e 5% mais larga, mantendo a mesma base inferior e o eixo horizontal. Todos os demais caminhos SVG são idênticos. A maior nuvem pode ocultar uma área maior do sol ou da lua nos ícones compostos; não houve mudança de posição desses elementos. Foram preservados inclusive os bytes dos ícones SUN, NIGHT_CLEAR e HUMIDITY.

## Alterações gráficas

Nuvem única, com mesma geometria e coordenadas por tamanho; UNKNOWN tem recorte interno de interrogação. Não centralizar individualmente os desenhos nem alterar a âncora da nuvem. Sol e lua aparecem atrás; garoa = 13 pontos pequenos, chuva = 3 gotas, chuva intensa = 5 gotas, neve = 2 cristais compactos, chuva congelante = gota + cristal, temporal = raio + 2 gotas, granizo = 5 quadrados e pequeno raio (códigos 96/99). O granizo não usa círculos. A representação de chuva congelante é uma simplificação visual.

## Validação

O `mapa_visual.png` e os PNG individuais foram calculados a partir dos mesmos bytes A8 que constam no header. O mapa exibe a previsão ampliada 3×, o header 2× e ambos em tamanho real. Os SVG servem como fontes geométricas; os PNG, como referência visual, não como entrada de firmware. As imagens são uma reconstrução vetorial da coleção aprovada, não uma extração literal da imagem gerada por IA.

O total de máscaras é 64.832 bytes (incluindo umidade). Não criar framebuffer adicional. Usar o mecanismo de renderização existente. Não executar PlatformIO, compilar o firmware ou gravar no dispositivo sem autorização.

## Entrega ao agente

Fornecer o arquivo `weather_icons_complete.h` e este README. Conferir no código atual se todas as camadas são processadas e se os ícones não são recentralizados pelo bounding box. Substituir apenas o asset; não redesenhar os ícones nem alterar o layout. Testar visualmente no hardware somente após autorização.

Para regenerar os assets fora do firmware (opcional), executar `python generate_weather.py /caminho/para/weather_icons_complete.h` passando o header original ou a versão deste pacote. Dependências: Python, Pillow, NumPy e CairoSVG. Não é necessário regenerar para integrar o arquivo entregue.
