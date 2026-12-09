# Funcionalidades acessíveis pelo display

## Controles

| Controle | Tela principal | Menu ou lista | Editor |
| --- | --- | --- | --- |
| Encoder A | volume no Rádio Web; brilho Nixie no Relógio; clique abre o menu | gira e clica para entrar | confirma |
| Encoder B | seleciona estações Web; no Relógio, gira para ajustar o backlight e clica para alternar Wi-Fi/servidor web | volta ou cancela | gira para alterar e clica para cancelar |

O primeiro clique com o TFT em repouso apenas acorda a tela. Em toda a
interface, clique A entra ou confirma e clique B volta ou cancela.

## Navegação

```text
BOOT
 |- Configuração Wi-Fi, quando necessária
 `- Relógio

MENU PRINCIPAL (encoder A)
 |- Rádio Web
 |- Relógio
 |- Alarmes
 |- Chime
 `- Configurações
     |- Repouso do TFT
     |- Brilho do TFT
     |- Cor da interface
     |- Inversão de cores
     |- Nixies
     |   |- Intervalo da proteção
     |   |- Duração da proteção
     |   |- Válvula acesa
     |   |- Todas apagadas
     |   |- Estabilização BCD
     |   `- Restaurar padrão
     `- Áudio
         |- Ganho fixo
         |- Atenuação PCM
         |- Limitador
         |- Compressão
         |- Ganho máximo
         |- Noise gate
         |- Ataque
         |- Liberação
         |- Retenção
         `- Restaurar padrão
```

Ao abrir o menu, a seleção inicial oferece a outra tela principal: Rádio Web
quando o equipamento está no Relógio e Relógio quando está no Rádio Web.

## Rádio Web

- Giro A ajusta o volume.
- Clique A abre o menu principal.
- Giro B reproduz automaticamente a estação destacada.
- A primeira e a última estação limitam a navegação; girar para fora do
  catálogo não solicita outra reprodução.
- Clique B alterna o mudo fora da navegação; durante a navegação, encerra a lista.
- A troca mantém a tela da rádio e mostra o estado no campo da faixa.

## Relógio

Exibe hora, data, clima, próximo alarme, chime e estado de RTC/NTP. Giro A
ajusta o brilho das Nixies. Giro B ajusta a intensidade do backlight do TFT.
Clique B alterna o Wi-Fi e o servidor web sem iniciar streaming.

## Nixies

O menu Configurações > Nixies permite ajustar o intervalo e a duração da
proteção dos cátodos, além dos tempos de válvula acesa, todas apagadas e
estabilização BCD. O intervalo e a duração da proteção são persistidos na NVS;
os três tempos de multiplexação são voláteis. A opção Restaurar redefine todos
esses parâmetros para os padrões.

## Alarmes e chime

Alarmes e Chime são acessados diretamente pelo menu principal. Alarmes permitem
criação, edição, recorrência, data única, fonte, volume,
duração, estado, nome e exclusão. As fontes são Rádio Web, DFPlayer e som
padrão do relógio. O chime permite arquivo, volume, periodicidade e silêncio
noturno.
Durante o chime ou sua prévia, a Rádio Web continua ativa em segundo plano e é
temporariamente atenuada para que o DFPlayer seja ouvido por cima.

Durante um alarme, parar e soneca têm prioridade sobre a navegação normal.

## Repouso

O repouso apaga apenas o TFT. Fonte de áudio, alarmes e chime continuam no
estado corrente. O primeiro clique curto acorda a tela e é consumido.

## Áudio

As configurações do TPA2016D2 são persistidas na NVS e imediatamente aplicadas
sem alterar o estado de repouso do amplificador. O editor respeita as faixas dos
registradores do CI; restaurar padrão recupera os valores usados pelo projeto.

A atenuação digital do PCM5102A também é ajustável no menu Áudio, de 0 a −60 dB,
e persistida na NVS. O valor padrão fica em `ATENUACAO_DIGITAL_PCM5102A_DB`, em
`src/nucleo/configuracao.h`; o controle de volume continua atuando abaixo desse
teto.
