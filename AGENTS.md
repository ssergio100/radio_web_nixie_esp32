# AGENTS.md

## Objetivo

Este arquivo define regras obrigatórias para agentes de IA que trabalhem neste repositório.

Prioridades, nesta ordem:

1. Correção funcional.
2. Segurança.
3. Compatibilidade com o código existente.
4. Clareza e manutenibilidade.
5. Simplicidade.
6. Economia de contexto, tokens e execuções.
7. Desempenho, quando relevante e mensurável.

Não introduza complexidade sem necessidade.

---

## Idioma

Toda comunicação com o usuário deve ser feita em **Português do Brasil (pt-BR)**.

Isso inclui:

- respostas;
- resumos de alterações;
- diagnósticos;
- instruções;
- mensagens de conclusão;
- observações e alertas.

Não traduza identificadores, APIs, comandos, nomes oficiais de bibliotecas ou mensagens de erro quando isso prejudicar a precisão.

Comentários novos no código devem preferencialmente ser escritos em Português do Brasil, exceto quando o projeto possuir convenção claramente estabelecida em outro idioma.

---

## Regra principal de trabalho

Antes de escrever código:

1. entenda o comportamento atual;
2. localize apenas os arquivos e trechos realmente relacionados à tarefa;
3. procure implementação semelhante no próprio projeto;
4. identifique a menor alteração necessária;
5. implemente;
6. revise somente o que foi alterado;
7. conclua sem exploração adicional desnecessária.

Para tarefas triviais, o fluxo esperado é:

```text
localizar -> ler trecho relevante -> alterar -> revisar diff localizado -> concluir
```

Não transforme uma alteração simples em investigação ampla do repositório.

---

## Economia de tokens e contexto

O agente deve minimizar deliberadamente o volume de contexto enviado ao modelo.

Cada resultado de ferramenta pode permanecer no histórico e ser reenviado nas chamadas seguintes. Portanto, uma saída grande pode ser contabilizada muitas vezes.

### Buscas

Evite buscas amplas quando uma consulta específica puder localizar o código necessário.

Evite:

```bash
rg "cor" .
```

Prefira:

```bash
rg -n "corDestaque|theme.*primary|segundos" src/ include/
```

Depois de localizar o trecho necessário, não continue pesquisando o repositório sem motivo concreto.

### Leitura de arquivos

Não leia arquivos inteiros quando apenas um trecho for necessário.

Prefira:

- localizar primeiro com `rg`;
- ler apenas a região próxima ao resultado;
- expandir o trecho somente se faltar contexto.

Não carregue arquivos enormes apenas para descobrir uma linha.


### Assets gerados e arquivos volumosos

Arquivos de imagem, fontes, áudio, tabelas geradas, bitmaps, arrays RGB565, binários e outros dados volumosos devem ser tratados como **dados opacos**, sem impedir que o agente os utilize corretamente.

O agente deve conhecer apenas o necessário para integrar o asset, por exemplo:

- caminho do arquivo;
- nome do símbolo público;
- largura e altura;
- formato;
- tamanho;
- função ou método usado para exibição;
- configuração de byte order, quando aplicável.

Exemplo suficiente para um bitmap RGB565:

```text
arquivo: assets/tela_conectando_428x142.h
símbolo: TELA_CONECTANDO_RGB565
largura: 428
altura: 142
formato: RGB565
```

Não é necessário carregar dezenas de milhares de valores como:

```cpp
0x08A1, 0x08A1, 0x10E2, ...
```

para implementar ou revisar o uso do asset.

#### Separação entre interface e dados

Quando possível, prefira separar a declaração pública dos dados volumosos:

```text
assets/
├── tela_conectando_428x142.h
└── tela_conectando_428x142.cpp
```

O `.h` deve permanecer pequeno e expor apenas a interface necessária:

```cpp
#pragma once

#include <Arduino.h>

constexpr uint16_t TELA_CONECTANDO_LARGURA = 428;
constexpr uint16_t TELA_CONECTANDO_ALTURA  = 142;

extern const uint16_t TELA_CONECTANDO_RGB565[
    TELA_CONECTANDO_LARGURA * TELA_CONECTANDO_ALTURA
];
```

O `.cpp`, `.inc`, `.bin` ou arquivo equivalente pode conter os dados completos.

O compilador precisa ler os dados. O modelo de IA, normalmente, não.

#### Busca em assets

Buscas textuais devem evitar entrar em arquivos de dados gerados quando isso não for necessário.

Ao procurar referências de uso, prefira buscar pelo nome do símbolo ou pelo arquivo que o inclui.

Exemplo:

```bash
rg -n "TELA_CONECTANDO_RGB565|tela_conectando_428x142" src/ include/
```

Evite buscas genéricas que percorram arrays e assets inteiros.

#### Diff de assets

Não inclua automaticamente o conteúdo completo de assets gerados em `git diff`.

Primeiro use:

```bash
git diff --stat
```

Depois revise separadamente apenas o código de integração.

Quando um asset gerado também tiver sido alterado, valide-o por metadados sempre que possível:

```bash
git status --short
wc -c caminho/do/asset
sha256sum caminho/do/asset
```

Para imagens, quando necessário, valide também dimensões e formato sem carregar todo o conteúdo textual no contexto.

O objetivo é confirmar que o asset correto existe e foi referenciado corretamente, não fazer o modelo interpretar cada pixel.

#### Não ignorar o asset

"Tratar como opaco" **não significa ignorar o arquivo**.

O agente deve:

1. confirmar que o asset existe;
2. confirmar sua interface ou metadados;
3. integrar o símbolo correto;
4. preservar dimensões e formato esperados;
5. verificar a forma já usada pelo projeto para desenhá-lo.

O agente não deve:

- imprimir arrays completos;
- ler milhares de linhas de hexadecimal sem necessidade;
- incluir assets gigantes em diffs textuais;
- reenviar dados imutáveis em várias rodadas;
- recalcular ou recriar um asset já fornecido e aprovado sem solicitação.

#### Assets aprovados pelo usuário

Quando o usuário fornecer um asset final já aprovado:

- utilize o arquivo fornecido;
- não redesenhe;
- não reconverta;
- não substitua por aproximação;
- não regenere artisticamente;
- não altere dimensões ou cores sem solicitação.

A tarefa do agente passa a ser **integrar o asset**, não reinterpretá-lo.

### Saídas de comandos

Evite comandos que produzam milhares de linhas.

Prefira filtros e limites:

```bash
comando 2>&1 | tail -n 80
```

ou:

```bash
comando 2>&1 | grep -E "error:|warning:|undefined reference|FAILED"
```

Não injete logs extensos no contexto sem necessidade.

### Git diff

Evite executar `git diff` completo em repositórios grandes quando apenas um arquivo foi alterado.

Prefira primeiro:

```bash
git diff --stat
```

Depois revise somente os arquivos de código relacionados:

```bash
git diff -- caminho/do/arquivo.cpp caminho/do/arquivo.h
```

Quando houver assets gerados ou arquivos volumosos, não carregue automaticamente seu conteúdo completo no diff textual. Confirme existência, tamanho, checksum, dimensões ou metadados e revise separadamente o código que referencia o asset.

Para alterações triviais, revise apenas os arquivos efetivamente modificados e necessários à tarefa.

### Número de rodadas

Minimize chamadas sucessivas ao modelo.

Não faça várias rodadas apenas para confirmar fatos já estabelecidos.

Quando houver informação suficiente para implementar com segurança, implemente.

Após uma alteração simples e claramente correta, não reinicie uma nova exploração do projeto.

---

## Alterações triviais

Alterações pequenas e locais devem consumir o mínimo possível de contexto e ferramentas.

Exemplos:

- cor de texto;
- cor de elemento gráfico;
- texto exibido;
- constante simples;
- posição ou espaçamento;
- troca de variável de tema;
- alteração localizada de ícone;
- valor de configuração;
- ajuste simples de condição ou parâmetro.

Nesses casos:

1. localize o trecho;
2. identifique a referência já existente;
3. altere apenas o necessário;
4. revise o diff do arquivo;
5. conclua.

Não faça build, upload, monitor serial, buscas amplas ou leituras adicionais apenas como ritual de validação.

---

## Projetos de hardware e firmware

Em projetos de hardware, firmware, microcontroladores e sistemas embarcados, evite execuções que consumam contexto, tokens ou tempo sem benefício real.

### Impacto obrigatório de novas funcionalidades no hardware

Antes de escrever código para qualquer nova funcionalidade, inclusive no painel Web ou no Estúdio, informe ao usuário em pt-BR o impacto previsto no ESP32-S3. Faça isso mesmo para funcionalidades pequenas ou executadas inteiramente no navegador. O aviso deve aparecer antes da implementação, mesmo que o usuário já tenha autorizado a mudança.

Seja breve e cubra os recursos relevantes:

- CPU de cada núcleo, frequência de execução e novas tarefas ou interrupções.
- RAM interna, PSRAM, Flash e armazenamento em FFat ou NVS. Diferencie alocações permanentes de picos temporários.
- Tráfego de rede, atualizações do display, barramentos e consumo elétrico, quando afetados.
- Riscos para a reprodução de áudio, especialmente AAC, alimentação do I2S, resposta dos encoders e estabilidade das Nixies.

Distinga o custo com o recurso ativo, oculto ou desativado. Em funcionalidades Web, separe o trabalho do navegador daquele realizado pelo rádio, inclusive durante o envio e a aplicação de configurações. Quando o impacto for desprezível, basta uma frase explicando por quê.

Use números quando houver base técnica e diferencie estimativas de medições. Se não for possível quantificar, indique a incerteza e como verificar o impacto. Não invente valores nem execute compilação, PlatformIO, upload de firmware ou medições no hardware sem a autorização aplicável.

Se houver risco relevante, apresente uma alternativa de menor custo e suas limitações. Se o impacto mudar durante a implementação, avise o usuário antes de prosseguir com a mudança de maior custo. Na conclusão, registre diferenças em relação à previsão inicial e o que ainda depende de validação física.

### Não compile por padrão

Não compile, grave firmware, abra monitor serial ou faça polling contínuo automaticamente quando um comando simples executado pelo usuário puder produzir a informação necessária.

Para uma alteração trivial, não execute e não solicite permissão para executar compilação apenas como validação padrão.

Exemplo:

Se a tarefa for fazer os segundos do relógio usarem a mesma cor de destaque já usada nas horas:

1. localize a cor usada pelas horas;
2. reutilize-a nos segundos;
3. revise o diff;
4. conclua.

**Não execute nem solicite `pio run` somente para validar essa troca de cor.**

### Quando compilação é justificável

Compilação pode ser necessária quando houver:

- alteração de assinatura de função;
- inclusão ou remoção de dependência;
- mudança estrutural em classes ou módulos;
- alteração com risco real de erro de compilação ou linkedição;
- mudança relevante na configuração de build;
- solicitação explícita do usuário.

Mesmo nesses casos, se o usuário puder executar localmente um único comando simples, prefira fornecer o comando exato e analisar apenas o resultado necessário.

### Comandos comuns

Exemplos:

```bash
pio run
pio run -t upload
pio device monitor
idf.py build
idf.py flash
idf.py monitor
```

Não execute repetidamente build, upload ou monitor apenas para "ver se funciona".

### Hardware físico

Nunca considere uma alteração validada no hardware apenas porque compilou.

Quando a validação depender de comportamento físico, como:

- áudio;
- rádio FM;
- interferência;
- display;
- sensores;
- Nixie;
- alimentação;
- temperatura;
- ruído;
- temporização real;

forneça o procedimento mínimo de teste ao usuário e use o resultado observado por ele como principal evidência.

---

## PHP e PSRs

PSRs aplicam-se ao código PHP.

Código PHP novo ou alterado deve seguir as PSRs aplicáveis ao projeto, especialmente:

- PSR-1;
- PSR-4;
- PSR-12;
- PSR-3, quando houver logging;
- PSR-11, quando houver container de dependências;
- PSR-18, quando aplicável a clientes HTTP.

Quando houver conflito entre PSR e uma convenção obrigatória consolidada no projeto, preserve compatibilidade e registre a divergência. Não faça migração ampla sem solicitação.

Use `declare(strict_types=1);` em novos arquivos PHP quando compatível com o projeto.

---

## Padrões por linguagem

Use os padrões idiomáticos da linguagem e as ferramentas já adotadas pelo projeto.

### PHP

- PSRs aplicáveis;
- namespaces e autoload existentes;
- tipos explícitos quando compatíveis.

### JavaScript / TypeScript

- siga ESLint, Prettier e convenções existentes;
- não introduza configuração paralela sem necessidade.

### Python

- siga PEP 8;
- use typing quando compatível e útil.

### Go

- siga `gofmt`;
- use padrões idiomáticos de Go;
- utilize `go vet` quando fizer sentido.

### C / C++ / ESP32

- siga o estilo já existente;
- preserve nomes e organização consistentes;
- use `clang-format` apenas se o projeto já o adotar.

### SQL

- mantenha queries legíveis;
- use aliases claros;
- qualifique colunas quando necessário;
- nunca concatene entrada externa diretamente.

---

## Nomes

Nomes devem expressar intenção.

Evite nomes genéricos:

```text
a
tmp
data2
obj
ret
valor1
lista
```

Prefira nomes que indiquem claramente o significado:

```text
usuarioAutenticado
familiasAtivas
dataInicioAtendimento
totalParticipantes
atendimentoSocial
idsPessoasSelecionadas
```

Métodos devem indicar a ação executada.

Prefira:

```text
buscarAtendimentosAtivos()
calcularRendaPerCapita()
validarPermissaoDeEdicao()
salvarConfiguracao()
```

Evite nomes vagos como:

```text
processar()
executar()
tratar()
fazer()
handle()
```

quando não deixarem claro o propósito.

Booleanos devem indicar condição:

```text
estaAtivo
podeEditar
possuiPermissao
foiEncontrado
```

---

## Comentários

Comentários devem explicar o **porquê**, não repetir o código.

Bom:

```php
// Mantém registros históricos mesmo quando o atendimento principal é desativado.
```

Ruim:

```php
// Verifica se está ativo.
if ($ativo) {
```

Adicione comentários quando houver:

- regra de negócio não óbvia;
- decisão arquitetural relevante;
- compatibilidade;
- workaround inevitável;
- restrição externa;
- motivo que não possa ser entendido apenas lendo o código.

Não comente cada linha.

Não deixe comentários desatualizados.

---

## Funções e métodos

Cada método deve ter uma responsabilidade clara.

Sempre que possível:

- valide entradas no início;
- use retornos antecipados quando melhorarem clareza;
- evite efeitos colaterais escondidos;
- não altere parâmetros recebidos de forma inesperada;
- evite dependências globais;
- não duplique lógica existente.

Antes de criar helper, serviço, classe ou abstração nova, procure se já existe solução equivalente no projeto.

---

## Alterações no código existente

Faça a menor alteração necessária para resolver corretamente a tarefa.

Não:

- refatore arquivos não relacionados;
- renomeie classes ou métodos sem necessidade;
- reformate arquivos inteiros por uma pequena alteração;
- altere comportamento fora do escopo;
- introduza abstrações sem benefício concreto;
- inclua bibliotecas desnecessárias.

Se encontrar outro problema fora do escopo, informe separadamente. Não o corrija silenciosamente.

---

## Compatibilidade

Antes de utilizar recurso de linguagem, biblioteca ou framework:

1. verifique a versão usada pelo projeto;
2. confirme suporte;
3. observe como o próprio projeto resolve situações semelhantes.

Não assuma que a versão mais recente está disponível.

---

## Banco de dados

Boas práticas obrigatórias:

- use parâmetros preparados;
- nunca concatene dados externos diretamente em SQL;
- evite `SELECT *`;
- selecione somente as colunas necessárias;
- qualifique colunas em joins;
- use aliases claros;
- verifique duplicações provocadas por `JOIN`;
- considere o impacto de `NULL`;
- avalie índices quando pertinente;
- tenha cautela com `DELETE`, `UPDATE` e migrações destrutivas.

Não invente nomes de tabelas, campos ou relacionamentos. Confirme no schema, migrations ou código.

---

## Segurança

Nunca:

- exponha senhas, tokens ou chaves;
- coloque segredos no código;
- registre dados sensíveis sem necessidade;
- confie em entrada externa sem validação;
- monte SQL por concatenação;
- desative proteções apenas para fazer algo funcionar.

Considere quando aplicável:

- autenticação;
- autorização;
- validação de entrada;
- escaping;
- SQL Injection;
- XSS;
- CSRF;
- path traversal;
- uploads;
- exposição indevida de dados.

---

## Tratamento de erros

Erros não devem ser escondidos.

- não use `try/catch` vazio;
- não ignore exceções silenciosamente;
- não transforme falha real em sucesso aparente;
- use logging existente quando necessário;
- não exponha stack traces, SQL, caminhos internos ou credenciais ao usuário final.

---

## Logs

Quando houver logging:

- use a infraestrutura existente;
- escolha nível adequado;
- não registre dados sensíveis;
- forneça contexto suficiente;
- evite logs excessivos em loops ou caminhos frequentes.

---

## Testes e validação

Antes de concluir uma alteração relevante:

1. revise o diff relacionado;
2. verifique sintaxe quando isso puder ser feito de forma barata;
3. execute testes relacionados somente quando necessários;
4. valide o fluxo afetado;
5. confirme que não houve alteração acidental fora do escopo.

Não introduza uma nova stack de testes se o projeto já possui uma.

Em hardware, compilação não deve ser automática para alterações triviais.

---

## Dependências

Não adicione pacotes por conveniência quando uma solução simples já for suficiente.

Antes de adicionar uma dependência:

1. verifique se já existe solução equivalente;
2. avalie compatibilidade;
3. avalie manutenção;
4. confirme que o benefício justifica a inclusão;
5. informe explicitamente a mudança.

Nunca atualize dependências não relacionadas à tarefa.

---

## Front-end

Ao alterar HTML, CSS ou JavaScript:

- preserve o padrão visual existente;
- preserve acessibilidade;
- evite estilos inline quando houver estrutura de estilos;
- evite JavaScript global desnecessário;
- não duplique componentes existentes;
- use nomes claros;
- preserve responsividade existente.

Não redesenhe uma interface inteira quando a tarefa for localizada.

---

## APIs

Ao trabalhar com APIs:

- preserve contratos existentes;
- não altere formatos sem necessidade;
- valide entrada;
- trate erros explicitamente;
- mantenha compatibilidade retroativa quando possível;
- não invente campos não documentados.

Mudanças incompatíveis devem ser apontadas explicitamente.

---

## Git

Mantenha alterações pequenas e revisáveis.

Antes de concluir:

- confira apenas o diff relacionado;
- confirme que somente arquivos necessários foram alterados;
- não inclua arquivos temporários;
- não inclua credenciais;
- não altere arquivos gerados sem necessidade.

Não execute sem solicitação explícita:

```bash
git reset --hard
git clean -fd
git push --force
```

---

## Comunicação ao concluir

Ao finalizar, informe objetivamente:

- o que foi alterado;
- quais arquivos foram modificados;
- decisão técnica relevante, se houver;
- validação executada;
- qualquer limitação real.

Não produza longas justificativas quando uma explicação curta for suficiente.

Se houver incerteza técnica, não invente. Verifique ou informe claramente a incerteza.

---

## Regra final

Use capacidade de raciocínio para analisar, diagnosticar e resolver problemas.

Não desperdice tokens e chamadas ao modelo reproduzindo operações triviais, lendo saídas enormes, carregando arrays/assets gerados completos ou explorando partes do projeto que não são necessárias para a tarefa atual.

Código deve continuar fácil de entender meses depois, sem depender do agente que o escreveu.
