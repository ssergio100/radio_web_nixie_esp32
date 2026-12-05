# Teste mínimo do DFPlayer Mini

Projeto PlatformIO independente que usa somente o DFPlayer Mini. O programa
consulta a quantidade de arquivos do cartão SD e reproduz todos em sequência.
O monitor serial descreve cada etapa, comando, resposta, arquivo, evento e erro
para deixar explícito se o leitor foi encontrado e se a comunicação está ativa.

Ligação usada:

- UART2, 9600 baud;
- GPIO19: RX do ESP32-S3, recebe o TX do DFPlayer;
- GPIO20: TX do ESP32-S3, envia ao RX do DFPlayer.

O protocolo do DFPlayer não informa os nomes dos arquivos. A listagem exibida
no monitor serial contém os índices de reprodução retornados pelo módulo.
O diagnóstico valida separadamente a comunicação UART pela resposta à consulta
de volume e o cartão SD pela resposta à consulta de contagem de arquivos.
A inicialização continua processando respostas tardias após o prazo interno da
biblioteca. As consultas pendentes são repetidas a cada cinco segundos e uma
resposta só é aceita quando o código do comando corresponde à etapa atual.
Depois que a contagem do cartão é confirmada, o ACK é desabilitado sem reiniciar
o módulo. Eventos duplicados de término só avançam a sequência quando o número
informado corresponde ao arquivo atualmente reproduzido.

## Compilar e executar

```sh
pio run
pio run --target upload
pio device monitor
```

Monitor serial: 115200 baud.
