# Teste mínimo de rádios AAC

Projeto PlatformIO independente para separar o codec e o transporte HTTP dos
demais serviços do rádio. Ele usa o mesmo ESP32-S3 N16R8, PCM5102A, TPA2016D2
e configuração de rede do firmware principal. A ESP32-audioI2S está fixada no
commit `59bf36b214580ad2d1157748cd0268c9376d6640`, tag oficial 3.4.7 e base da
cópia anteriormente vendorizada no projeto.

O teste percorre, na ordem do programa principal, todas as estações confirmadas
como AAC: Antena 1, BBC Radio 6 Music, Nova Brasil, Antena 1 Newradio, Clube FM
99.1 e Kiss FM São Paulo. Cada clique no encoder A (GPIO 42) avança
circularmente. A cada cinco segundos, o monitor serial informa codec, bitrate,
frequência de amostragem, ocupação física do buffer, memória, sinal Wi-Fi e
pilha da tarefa de áudio. Não existem tela, servidor web, relógio, alarmes ou
reconexão criada pelo exemplo. O boot também informa a frequência efetiva da
CPU. O exemplo não chama a extensão local de pré-buffer que existia na antiga
cópia vendorizada: capacidade, limiar de início e recepção são os originais da
versão 3.4.7.

## Executar

Na pasta deste exemplo:

```sh
pio run
pio run --target upload
pio device monitor
```

Por padrão, a placa reutiliza as credenciais Wi-Fi gravadas na NVS. Se elas não
existirem, copie `include/credenciais_wifi.h.example` para
`include/credenciais_wifi.h` e preencha a rede. O arquivo preenchido é ignorado
pelo Git.
