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
  `max` e `minima` pertencem ao próximo período. Valores ausentes vêm nulos.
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

## Conferência no aparelho

- Aplicar um tema com segundos, sensor e barra, alternar de tela e conferir
  mudanças de largura, alinhamento e sobreposição.
- Reiniciar e conferir a persistência. Carregar o projeto pelo navegador.
- Conferir reprodução AAC e HLS com a tela ativa e observar a telemetria.
- Reativar as telas nativas e verificar o retorno dos layouts salvos.
