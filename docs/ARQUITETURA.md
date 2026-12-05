# Arquitetura do firmware

## Estados do equipamento

O coordenador principal possui somente dois estados:

- `RELOGIO`: TFT, RTC, Nixies, alarmes e chime permanecem ativos; rede,
  decoder e I2S ficam suspensos.
- `RADIO_WEB`: Wi-Fi, servidor HTTP e `AudioService` ficam ativos; a estação
  selecionada é decodificada e enviada pela saída I2S.

O menu principal troca entre esses estados sem manter caminhos paralelos.

## Áudio

`src/audio/audio_radio.cpp` é o único proprietário do objeto `Audio`. Comandos
do coordenador entram por fila; a tarefa do serviço executa conexão, decoder,
I2S, volume e reconexão. O áudio decodificado segue pelo PCM5102A. Ao
suspender, o objeto é destruído e as linhas I2S ficam em nível baixo.

O TPA2016D2 compartilha o I2C. No boot, o driver aplica na RAM os parâmetros de
ganho, limitador e compressão definidos em `configuracao.h`, relê os sete
registradores e entra em shutdown por software. PCM5102A e DFPlayer registram
seu uso no driver: a primeira fonte acorda o amplificador e a última a parar
desabilita os dois canais e restaura o shutdown.

Chime e prévias do DFPlayer se sobrepõem à Rádio Web: o PCM5102A, a conexão e
a estação permanecem ativos, com atenuação temporária máxima da Rádio Web. O
registro independente das duas fontes mantém o TPA2016D2 ligado até ambas
terminarem. Alarmes com DFPlayer continuam usando exclusão de fonte e o
power-down do PCM5102A antes da reprodução.

## Alarmes e chime

Alarmes persistem em `/alarmes.json` e podem usar:

- uma estação de Rádio Web;
- um arquivo numerado do DFPlayer;
- o WAV padrão armazenado em FFat.

O chime usa o DFPlayer e respeita intervalo e silêncio noturno. A persistência
valida o documento completo antes da troca atômica entre arquivo temporário,
ativo e backup.

## Interface

`DisplayService` é o único escritor do TFT. Produtores atualizam o modelo sob
mutex; a tarefa de display copia um snapshot imutável e renderiza depois de
liberar o mutex. Encoders, ISR, streaming e drivers não desenham diretamente.

As telas permanentes são Relógio e Rádio Web. Alarmes, chime, configurações,
mensagens e seleção de estação são estados transitórios do mesmo modelo.

## Rede e armazenamento

O Wi-Fi é ativado sob demanda. O servidor HTTP administra estações e
alarmes. FFat mantém os documentos persistidos e o som padrão. O RTC fornece a
hora no boot e é corrigido pelo NTP quando a rede está disponível.

O firmware é compilado pelo PlatformIO com Arduino como componente do
ESP-IDF. A janela TCP e a mailbox de recepção usadas pelo streaming ficam em
`sdkconfig.defaults`; não há configuração de rede dependente da instalação
local do Arduino ou de bibliotecas modificadas fora do repositório.
