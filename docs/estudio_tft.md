# Estúdio TFT no ESP32-S3

O arquivo `web/editor_tft_autonomo.html` funciona offline e também pela rota
`/estudio`. O caminho em `docs/` é um link para a mesma página.

## Instalação em um rádio já configurado

1. Grave o firmware compatível. Pelo menu Arquivos, envie apenas
   `editor_tft_autonomo.html` e `index.html` da pasta `web`. A gravação da
   imagem FFat inteira substitui o conteúdo da partição, inclusive dados do usuário.
2. Abra `/estudio`. Para recuperar a última composição ativa use **Rádio →
   Carregar projeto do rádio**. Se trabalhou offline, use **Importar**.
3. Use **Rádio → Atualizar dados do equipamento** para conferir a amostra e
   revisar os identificadores em conflito. Não há consultas periódicas.
4. Use **Rádio → Enviar e aplicar as duas telas** e confirme o tamanho.
   Mantenha uma exportação JSON local antes de substituir um projeto.
5. **Rádio → Voltar às telas nativas** desativa a composição livre. O editor
   anterior continua em `/aparencia`. Os layouts nativos são independentes.

Apenas a página servida pelo próprio rádio oferece gravação. Use uma rede
local confiável. A interface de administração do projeto não autentica usuários.
A consulta offline usa o endereço completo de `/api/variaveis` e depende das
permissões de rede local do navegador.

## Contrato

- `GET /api/variaveis` fornece o catálogo versão 1, a amostra de dados, os
  índices de cada variável e a ordem dos ícones meteorológicos. Os campos
  `temp` (Agora), `minima` e `max` (próximo período), `minimaSeguinte` e
  `maxSeguinte` (período seguinte) usam °C. Valores ausentes vêm nulos.
- `POST /api/estudio` recebe um único arquivo multipart com cabeçalho
  `X-Estudio: TFT1`. O navegador prepara as imagens e os glifos. Variáveis
  manuais sem correspondente no firmware podem ser simuladas, mas precisam
  de vínculo real antes do envio. Para valores constantes use texto estático.
- `GET /api/estudio` retorna o JSON editável do projeto ativo ou HTTP 404.
- `DELETE /api/estudio` com o mesmo cabeçalho retorna às telas nativas.

O pacote TFT1 usa inteiros little-endian. Contém assinatura, tamanho e bytes do
JSON editável, tabelas de glifos A8, camadas do relógio e rádio e soma FNV-1a
de 32 bits. IDs de variáveis e ordem dos ícones existentes devem permanecer
estáveis no formato TFT1. A soma detecta corrupção e não autentica o arquivo.

Para envios completos, quando o catálogo anuncia `transfer: "TFZ1"` e o navegador oferece
`CompressionStream`, o Estúdio envia o menor dos dois formatos. TFZ1 contém
a assinatura ASCII TFZ1, o tamanho original em uint32 little-endian e o pacote
TFT1 comprimido com zlib. A FFat guarda o arquivo recebido. O firmware o
descompacta na PSRAM apenas ao carregar e valida o TFT1 antes da ativação.
Se a resposta do envio se perder, `GET /api/estudio/status` informa a soma
FNV-1a decimal do projeto ativo ou `inativo`, evitando repetir a gravação.

São aceitos até 2 MiB por pacote, 64 camadas visíveis por tela e 24 combinações
de fonte para dados dinâmicos. Textos dinâmicos usam até 191 caracteres
Latin-1, com substituição de glifos ausentes por `?`. Os estáticos são imagens.
A precisão e as unidades dos dados vivos seguem o contrato do equipamento e
os sufixos literais da composição. A transferência usa o WebServer síncrono
existente. Para os primeiros testes envie com o aparelho em modo relógio.

O catálogo fornece `active` (soma do projeto) e `resources` (pares de soma e
tamanho). Imagens com cor da paleta usam A8, tipos 5 e 6. Imagens originais
usam RGB565+A8. Os SVGs e fontes importados permanecem no JSON para edição.
Um projeto idêntico dispensa o POST. Havendo recursos reutilizáveis, o arquivo
`delta.bin` contém TFD1, tamanho reconstruído e comandos uint32 little-endian.
Os 31 bits inferiores indicam o tamanho. Com o bit superior ligado segue a
soma do recurso existente, caso contrário seguem os bytes literais.
A soma final do TFT1 reconstruído é conferida antes de ativar.

As bases `/studio1.bin` e `/studio2.bin` são alternadas. Alterações sem novos
recursos alternam apenas `/layout1.bin` e `/layout2.bin`. Índices 3/4 referem-se
à base 1 e 5/6 à base 2. Quando chega um recurso novo por diferença, o rádio
grava uma base TFT1 completa sem compressão para evitar cadeias de diferenças.
Reserve espaço na FFat para duas bases e dois arquivos de diferenças.
A chave NVS
`studio/ativo` muda somente após validar o arquivo candidato na PSRAM. O
índice zero seleciona o renderizador nativo. Durante uma substituição, os
dois projetos precisam caber juntos na PSRAM. Em caso de erro de carregamento
na inicialização, o display usa as telas nativas.

## Seleção múltipla

Na prévia ou nas camadas, use Ctrl, Cmd ou Shift com clique para adicionar ou
remover elementos. Em telas de toque, ative **Vários**. Ctrl+A seleciona a tela
inteira e Esc limpa a seleção. Arraste um dos elementos ou use as setas
(Shift para passos de 10 px). X e Y correspondem aos menores valores da
seleção. Ao alcançar uma borda, o conjunto para sem perder o espaçamento.

O painel permite mudar visibilidade e cor, além das propriedades comuns aos
tipos selecionados. Em ícones condicionais, a cor afeta o estado em edição.
É possível desfazer cada operação em conjunto. A seleção é temporária.

## Suíte de temas

Em **Temas → Servidor**, informe o endereço da [suíte Docker](../theme-server/README.md).
**Enviar tema atual** publica as duas telas com as prévias do momento.
**Aplicar** confirma e envia as duas telas ao rádio sem trocar a edição atual.
**Abrir no Estúdio** carrega o tema apenas no editor e permite desfazer. A lixeira remove permanentemente o tema da suíte após confirmação.
O serviço é opcional e o navegador se comunica com ele diretamente.

## Catálogo do Estúdio

O tema guarda a composição visual e os identificadores usados nos vínculos.
Importar um tema ou carregar o projeto do rádio mantém o catálogo da sessão,
inclusive edições manuais e exclusões. O Estúdio ignora catálogos embutidos
em temas antigos. Para reutilizar variáveis próprias em outra sessão, salve e
importe o catálogo separadamente ou consulte o equipamento.

## Posição da emissora e Noto Sans

Em **Variável → Rádio**, use `{posicaoRadio}/{totalRadios}` para exibir, por exemplo,
`3/25`. A posição começa em 1 e fica vazia antes da seleção. O total vem do cadastro.

Em **Tipografia → Família**, escolha **Noto Sans · nativa**. O Estúdio usa as
máscaras A4 do firmware nos pesos 400, 500, 600 e 700. Há texto em 12, 13, 14 e
15 px e dígitos de largura fixa também em 21, 44, 50 e 56 px. Outros tamanhos
usam a máscara mais próxima redimensionada no navegador. Caracteres ausentes
na face pequena selecionada usam a de 12 px. O navegador precisa oferecer
`DecompressionStream`. O pacote continua usando o formato de máscaras do Estúdio.

Após alterar as fontes do firmware, execute `python3 tools/ui_assets/embed_studio_noto.py`
na raiz para atualizar a cópia compactada no HTML.

## Imagem dinâmica

Em **Inserir → Imagem dinâmica**, escolha Agora (`clima`), Próximo período
(`climaProximo`) ou Período seguinte (`climaSeguinte`). O painel permite trocar a origem e simular a condição.
A simulação só afeta a prévia. O TFT usa o identificador da própria coluna
da previsão e deixa a imagem vazia quando não há condição disponível.

O catálogo anuncia `dynamicImages: 1`. A camada 9 guarda três bytes após o
cabeçalho comum: índice da variável gráfica, canais (1 ou 3) e referência.
O valor 255 indica que os pixels da coleção seguem em ordem de catálogo.
Outros valores apontam para uma camada anterior da mesma tela, com as
mesmas dimensões e formato. Máscaras A8 admitem cores diferentes por camada.

## Pulso dos segundos

Em **Inserir → Ícone**, escolha o coração ou outro ícone e selecione
**Alternar ícone por → Segundos · piscar**. Defina o intervalo entre 1 e
3.600 segundos. O ícone fica aceso por metade do intervalo e apagado pela outra metade. Pause a simulação para ver o ícone
continuamente durante a edição. **Estático** remove o pulso.

O tema salva o intervalo em `pulseEvery`. O firmware anuncia `pulseIcons: 1`.
A camada 10 usa o cabeçalho comum, o intervalo em segundos (uint16), a
quantidade de canais (1 ou 3) e uma única imagem A8 ou RGB565 com alfa.
O próprio DisplayService sincroniza o pulso com o relógio do aparelho.

## Ícones condicionais

Todo ícone da biblioteca e todo SVG importado entram como elementos estáticos.
Para associar um estado, escolha uma variável em **Alternar ícone por**.
Os vínculos do modelo inicial pertencem às camadas do modelo.
Para booleanos e listas, o Estúdio mostra automaticamente os estados do
catálogo. Selecione uma linha para simular e editar o estado ou clique na
miniatura para trocar o ícone. Posição e tamanho são compartilhados. Cada
estado pode ter suas próprias cores ou ocultar a camada. Sem valor, o ícone
fica oculto. A simulação não altera o equipamento.

O endpoint `/api/variaveis` envia `options` como pares de `value` e `label`.
O vínculo usa o valor, mesmo se mudar o nome ou a ordem. Em **Variáveis**,
cadastre uma **Lista** com um estado por linha, como `0 = Parado` e
`1 = Funcionando`. Use até 32 estados. Booleanos usam `true` e `false`.
Uma variável manual só pode ser enviada se o equipamento fornecer o campo
correspondente. Ao atualizar o catálogo, estados removidos perdem a variante.

O seletor de ícones oferece apenas **Wi-Fi** (`wifiQualidade`). O firmware
verifica primeiro se está desabilitado, depois se está sem conexão. Quando
conectado, classifica o sinal em excelente (≥ −55 dBm), bom (≥ −67), regular
(≥ −75) ou fraco (abaixo de −75), nessa ordem. O catálogo marca os campos
auxiliares com `iconSelectable: false`. Os textos continuam aceitando
`wifiLigado`, `wifiConectado` e `wifi` (dBm). As barras aceitam o valor numérico.

**Alarme** (`estadoAlarme`) mostra Habilitado se houver algum alarme ativo
e Desabilitado se nenhum estiver ativo. Durante o toque, a tela nativa de alarme tem prioridade sobre os
layouts do Estúdio. O texto `alarme` continua informando o próximo horário.
**Chime** (`chime`) reflete a configuração habilitada ou desabilitada, não
a duração do toque. O sino vem da máscara A4 de 12 × 15 px do firmware.
Por padrão, a variante desabilitada fica oculta. Escolha o recurso
no campo **Alternar ícone por**.

`provedorClima` indica a fonte efetiva da previsão (Google ou Open-Meteo).
Sem previsão válida a marca fica oculta. No Estúdio, controle a exibição
pela visibilidade da camada. A opção de mostrar a marca na tela nativa
continua independente.

Em variáveis livres, vale a primeira regra atendida. A última alternativa
começa oculta. Intervalos incluem os limites e o texto distingue maiúsculas
de minúsculas. Sem valor, apenas a regra de ausência ou a alternativa vale.

O catálogo anuncia `iconRules: 1`. A camada 8 contém o índice da variável e
a quantidade de variantes (32 regras mais uma alternativa, até 256 entradas
por projeto). Cada entrada contém o operador, zero a dois operandos UTF-8
com comprimento de um byte, até 71 bytes e terminador nulo, e o formato
da imagem. Formato 0 oculta a camada. Os demais incluem a cor RGB565 e
os pixels A8 (1), RGB565+A8 (3) ou o índice de uma imagem anterior (2).
As comparações usam o valor bruto da variável, sem unidade. O firmware
só reavalia as regras ao mudar o valor e invalida a região ao trocar de variante.

## Contêiner e carrossel

1. Adicione um **Contêiner** pela barra de ferramentas.
2. Selecione um ou mais elementos e escolha o destino no campo **Contêiner**. A sobreposição sozinha não vincula elementos. Para desvincular, selecione **Sem contêiner**.
3. Escolha fundo transparente ou uma cor da paleta. Em **Movimento**, mantenha o grupo estático ou selecione o sentido do carrossel. A velocidade vai de 1 a 120 px/s. O intervalo acrescenta de 0 a 428 px entre repetições.
4. Use **Pausar** para ajustar as posições iniciais. A lista de camadas permite selecionar elementos mesmo quando estiverem fora do recorte.

As posições iniciais continuam nas coordenadas do display de 428 × 142 px. O contêiner recorta o conteúdo e move todos os filhos juntos. A repetição inclui a largura da janela, o conteúdo que se estende para fora dela e o intervalo. Ocultar o contêiner oculta o conjunto. Excluir só o contêiner solta os filhos em suas posições iniciais.

O projeto guarda o vínculo em `parentId`. Cada contêiner ocupa uma camada, sem aninhamento. O pacote TFT usa o tipo 11 seguido das camadas vinculadas, exigindo `containers: 1` no catálogo. O DisplayService reaproveita o buffer da tela e limita o avanço a um quadro a cada 67 ms. A região é recomposta quando há deslocamento em pixels ou mudança de dados.

## Clima do rádio

O Estúdio mostra **Rádio → Clima** quando o catálogo anuncia `weatherSettings: 1`.
A busca de cidade consulta o geocodificador da Open-Meteo no navegador. As coordenadas
também podem ser digitadas. Cada botão de gravação atualiza somente a configuração
indicada no rádio. A chave não volta ao navegador nem integra o tema. Use uma rede
confiável, pois a interface local do rádio usa HTTP.

**Rever dados do rádio** lê a previsão disponível. **Atualizar previsão** solicita
um ciclo pela tarefa existente. O resumo e a prévia usam `GET /api/clima/previsao`.
O navegador acompanha a atualização por até 45 segundos e interrompe a espera ao fechar
a janela. Não é preciso reenviar o tema.

O download usa `GET /api/clima/original?ciclo=N&parte=P`. Cada arquivo contém os
bytes do corpo HTTP recebido, antes da leitura pelo ArduinoJson, sem remontar o JSON.
A parte 0 é a resposta da Open-Meteo ou as condições atuais do Google. As partes
1 e 2 são as horas e os dias do Google, quando consultados. Os campos solicitados
continuam sendo os mesmos do firmware. Só ficam em PSRAM as respostas do último
ciclo válido do provedor efetivo. Uma falha de alocação pode impedir o download
sem impedir a previsão. A troca de configuração invalida as respostas afetadas.

## Conferência no aparelho

- Aplicar um tema com segundos, sensor e barra, alternar de tela e conferir
  mudanças de largura, alinhamento e sobreposição.
- Reiniciar e conferir a persistência. Carregar o projeto pelo navegador.
- Conferir reprodução AAC e HLS com a tela ativa e observar a telemetria.
- Reativar as telas nativas e verificar o retorno dos layouts salvos.

## Barra de nível de áudio

Adicione uma **Barra** e selecione **Nível de áudio** (`audioNivel`). Se a
variável **Saturação persistente** (`audioSaturado`) estiver no catálogo, o
Estúdio a sugere automaticamente em **Mudar a cor quando**. Escolha a
**Cor alternativa** na paleta. A condição pode ser qualquer variável booleana.
Selecione **Nunca** para voltar à barra simples.

O comprimento da barra representa o RMS estéreo antes do ganho digital em
janelas de aproximadamente 50 ms. A escala de 0 a 100% vai de −30 a 0 dBFS.
Com `audioNivel` e `audioSaturado`, apenas o trecho preenchido acima de 60%
muda de cor durante o alerta. Esse limite visual de −12 dBFS RMS não é o
limiar de detecção de corte. Outras condições continuam mudando a cor de
todo o preenchimento.

O alerta permanece por 100 ms. Cada canal é analisado separadamente.
O detector dispara com 10 amostras seguidas no mesmo extremo digital ou
41 amostras em patamares de pelo menos 3 dentro de 4096 quadros.
São critérios do projeto para reduzir alertas breves. O PCM decodificado
não permite determinar a origem do corte nem confirmar sua audibilidade.

Em **Variável → Áudio**, adicione um texto e posicione-o ao lado da barra.
Use `{audioNivel}%` para o mesmo valor da barra, `{audioPicoDb} dBFS` para o
maior pico de amostra dos canais antes do ganho ou `{audioSaturado}` para
Sim/Não. O pico tem piso de −96 dBFS e resolução de 0,1 dB. Não é True Peak.
Um pico isolado de 0 dBFS pode aparecer sem acionar o alerta.

Na prévia, altere a flag nos dados simulados. A barra com condição exige
firmware com `barCondition: 1` no catálogo. Barras simples mantêm o formato
anterior. Atualize também `editor_tft_autonomo.html` no rádio.

O script `scripts/compilar.sh` incorpora os trechos marcados de `comum.css`
e `comum.js` no HTML para uso offline. Para sincronizar apenas a interface,
execute `python3 scripts/sincronizar_estudio.py` na raiz do projeto.

## Ponteiro

Adicione **Ponteiro** e escolha uma variável numérica. O padrão é
`audioNivel`. A posição usa os mesmos limites da barra e as marcações
mostram o percentual da escala, de 0 a 100. Configure **Cor do ponteiro**
e **Cor da escala** separadamente na paleta. Para um fundo sólido, coloque
uma forma retangular atrás do ponteiro.

Com `audioNivel`, a agulha simula a inércia de um VU com amortecimento de
segunda ordem. Atinge 99% do deslocamento em 300 ms na subida e na descida,
com ultrapassagem de 1,25% limitada à escala. O movimento começa na primeira
janela RMS disponível, sem fila ou atraso adicional programado. O Estúdio
simula essa resposta com a prévia em execução. Barras, alertas de saturação
e ponteiros ligados a outras variáveis continuam com resposta direta.

A altura varia de 32 a 142 px. A largura é sempre o dobro. A partir de
64 px de altura aparecem os números. Em tamanhos menores permanecem os
traços. A escala é exportada como máscara de um byte por pixel. O TFT
desenha a agulha sobre ela. Atualize o firmware e o Estúdio para enviar
temas com esse elemento (recurso `needle: 1` no catálogo).

## Área de texto e alinhamento

Em **Tipografia**, defina a largura do texto dinâmico para reservar uma área.
A borda tracejada aparece apenas no editor. Posicione a área livre de outros
elementos. O ajuste respeita os limites que você definiu e não reposiciona
outras camadas.

| Alinhamento | Ponto fixo | Sentido de crescimento |
| --- | --- | --- |
| Esquerda | Borda esquerda | Para a direita |
| Centralizado | Centro da área | Para os dois lados |
| Direita | Borda direita | Para a esquerda |

A variável `{radio}` começa centralizada. É possível arrastar a área,
editar X e escolher outro alinhamento. Em **Ajuste proporcional**, escolha
a altura da área e a fonte mínima. O tamanho da tipografia é o máximo.
O texto diminui proporcionalmente e recebe reticências se necessário.
Uma altura muito baixa pode exigir redução adicional. A fonte mínima
padrão é 12 px, limitada ao tamanho configurado.

## Alerta da escala do ponteiro

Em **Mudar a cor quando**, selecione **Saturação persistente** e defina
**Cor de alerta da escala**. Com a condição ativa, as marcações acima de
60% recebem essa cor. A agulha permanece com a cor original. Escolha
**Nunca** para desligar. O novo ponteiro com `audioNivel` já sugere
`audioSaturado`. Em ponteiros antigos, escolha a condição manualmente.

Atualize o firmware e o HTML do Estúdio antes de reenviar o tema.
Os novos recursos usam `fitText` e `needleCondition` no catálogo.
