# Retomada do editor de layout do relógio

## Estado da Etapa 1

- O último commit é `8ac4b41` (`feat: amplia a personalização do relógio e os modos de previsão`). A Etapa 1 está no diretório de trabalho, sem commit.
- O editor rodando em **Aparência → Layout do relógio** seleciona elementos pela prévia ou pela lista. Permite arrastar, editar X/Y, mover 1 px pelas setas, ocultar, mostrar grade, aplicar, cancelar, restaurar o padrão e importar/exportar JSON.
- Chime, Wi-Fi, segundos e divisor central têm uma configuração comum. Os ícones e as temperaturas de **Clima agora** e **Por períodos** têm posições próprias.
- O firmware define a geometria padrão e as capacidades. A prévia devolve caixas padrão e pixels RGB565 renderizados com os mesmos assets e fontes do TFT. O contorno acompanha o arraste e a prévia é recalculada ao soltar.
- O layout é validado no firmware e persistido em NVS na chave `layout_v1`, independente do tema. Só o botão **Aplicar** grava. O DisplayService continua responsável pelas escritas no TFT. A aplicação pode redesenhar toda a tela uma vez. Em operação normal, o relógio personalizado recompõe as regiões atingidas pelas mudanças.

## Onde continuar

- Registro e persistência — `src/nucleo/layout_relogio.h` e `src/nucleo/configuracoes_usuario.cpp`.
- API — `src/rede/api_web.cpp`, `src/rede/api_web.h` e `src/rede/rede.cpp`. As rotas são `GET/PUT /api/aparencia/layout` e `POST /api/aparencia/layout/previa`.
- Renderizador — `src/render/display_radio.cpp`, `src/render/display_radio.h`, `src/render/ui_tft.cpp`, `src/render/google_weather_v4.cpp` e `src/render/google_weather_v4.h`.
- Editor — `web/editor_tema_nv3007.html` e `web/layout_relogio.js`.

## Validação pendente

O JavaScript passou na verificação de sintaxe e na simulação dos fluxos de edição, incluindo arraste de 1 px a 200%, teclado, visibilidade, importação e aplicação. A revisão estática conferiu constantes do layout padrão, âncora dos segundos, recorte e persistência separada. Nenhum build, PlatformIO ou upload foi executado.

Com autorização para testar no TFT, comparar o padrão com o firmware anterior. Depois, mover um elemento 1 px, aplicar e conferir a posição e a limpeza da área anterior. Testar os segundos com sobreposição, os dois modos de clima, a persistência após reiniciar e a reprodução de áudio durante os ajustes.

## Etapa 2 proposta

Validar a Etapa 1 no hardware antes de ampliar o editor. A proposta é adicionar seleção múltipla e grupos, alinhamento por bordas, centros e linha de base, distribuição, ordem de sobreposição e novos elementos editáveis (horas, minutos, data, sensor interno e rodapé). Deixar o redimensionamento para uma etapa posterior.

A Etapa 2 ainda não foi autorizada. Preserve as telas Rádio FM e Rádio Web. Não execute compilação, PlatformIO ou gravação sem autorização.
