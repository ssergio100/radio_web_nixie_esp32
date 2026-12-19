# Coleção Google Weather V4

Os 25 arquivos `*_light.svg` nesta pasta são a referência original. A origem é a coleção em `www.gstatic.com/weather/conditions/v4/svg/`.

## Gerar os assets

Em Linux, use Python 3.10 ou posterior com as bibliotecas compartilhadas `librsvg-2.so.2`, `libcairo.so.2` e `libgobject-2.0.so.0`. No Debian/Ubuntu elas são fornecidas pelos pacotes de runtime de librsvg, Cairo e GLib. O gerador usa a biblioteca padrão do Python. Execute a partir da raiz do projeto:

```sh
python3 tools/ui_assets/generate_google_weather_v4.py
```

O comando regrava somente `src/render/google_weather_v4_assets.inc`. Use `--source` e `--output` para testar uma cópia da coleção e gravar a saída em outro local. Para comparar duas gerações, use a mesma versão de librsvg e Cairo.

## Formato e integração

- Cada SVG quadrado é rasterizado em 42 × 42 e centralizado no quadro de 48 × 42. A rasterização em escala maior e a média dos pixels premultiplicados preservam antialiasing e transparências.
- O registro `ROLES` do gerador associa os elementos visíveis, na ordem de pintura, a sol, lua, nuvens, chuva, neve, raios, gelo ou cor fixa. As formas internas das máscaras mantêm seus atributos. Ao atualizar um SVG, confira a ordem e a identidade dos caminhos, mesmo quando a quantidade permanece igual.
- O asset registra os pixels originais e as contribuições visíveis de cada componente nas sobreposições. As linhas têm índice para permitir recorte. Um dicionário local reduz os registros repetidos sem alterar os pixels.
- O TFT, a prévia editável e a galeria V4 usam o mesmo compositor. As cores personalizadas mudam a referência cromática do componente e mantêm a variação tonal e a cobertura alfa. O padrão usa os pixels originais. A coleção fornecida não tem estrelas separadas.
- Os ajustes ficam em `weatherIcons.googleV4` no JSON de aparência. `null` conserva a cor original do componente. O seletor e as três tintas da coleção removida são descartados ao ler temas legados. As cores V4 já salvas são preservadas.
- A previsão, o TFT, a prévia conectada e o JSON usam a seleção de `src/rede/mapeamento_clima.inc`. O indicador de luz vem da mesma amostra que o código. Para sincronizar a interface Web independente após editar a tabela, execute `python3 tools/ui_assets/sync_weather_mapping.py`.

## Equivalências da previsão

- Para a Open-Meteo, os códigos 61 e 80 usam `drizzle` na V4 para representar chuva e pancadas leves. Garoa continua identificada como garoa no texto. Os códigos 96 e 99 usam `sleet_hail`, com a trovoada indicada na descrição.
- A [tabela oficial de ícones do Google](https://developers.google.com/maps/documentation/weather/weather-condition-icons) usa desenhos ausentes da coleção V4 local para alguns tipos. Pancadas dispersas usam `rain_showers`, neve leve e moderada usam `flurries`, chuva misturada com neve usa `sleet_hail` e neve com vento usa `blizzard`. As trovoadas usam as variantes de dia e noite da coleção V4. Tempestade forte usa `strong_thunderstorms` e `WINDY` usa `windy`, ambos com a mesma arte de dia e à noite.
- Os [tipos regionais do Google](https://developers.google.com/maps/documentation/weather/reference/rest/v1/WeatherCondition#type) do Japão e da Coreia do Sul recebem `not_available` como ícone oficial. O rádio usa a representação da condição principal, com um resumo das combinações e transições quando couber no rodapé. `VERY_HOT` usa a representação de céu como aproximação visual, com o texto “Muito calor”.
- Quando falta a indicação de luz da API, o firmware compara a hora da amostra com o nascer e o pôr do sol da própria data local. O Google consulta a previsão diária somente quando esse dado é necessário. Se os eventos solares não resolverem a luminosidade, o firmware usa a variante diurna. O JSON conserva `isDay`, registra o valor usado em `diaIcone` e indica sua origem em `origemDiaIcone`. Dados inválidos ou sem condição reconhecida usam a máscara A8 original `FORECAST_UNKNOWN` como fallback isolado, com identificador HTTP `unknown`. Esse bitmap está na Flash e funciona sem FFat.

## Painel Clima agora

O painel usa uma variante V4 de 64 × 64 px rasterizada diretamente dos mesmos SVGs. Os indicadores de precipitação, umidade e vento usam os três SVGs fornecidos em `docs/icones_clima_agora`, rasterizados em A8 a 14 × 14 px.

```sh
python3 tools/ui_assets/generate_clima_agora.py
```

Esse comando gera `web/weather_v4_64.bin` para a FFat, o índice com CRCs e as máscaras dos indicadores em `src/render`. O firmware carrega um ícone grande por vez e verifica o CRC antes de usá-lo. Se o pacote estiver ausente ou incompatível, amplia o raster pequeno com interpolação bilinear. A variante de previsão **Por períodos** continua usando os recursos de 48 × 42 px.
