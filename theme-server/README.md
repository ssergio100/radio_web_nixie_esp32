# Suíte de Temas do Estúdio TFT

## Instalação

É necessário ter Docker com Compose e acesso à internet na primeira instalação.
Extraia o pacote, abra um terminal na pasta `theme-server` e execute:

```sh
docker compose up -d
```

Confira a instalação abrindo `http://localhost:8081/api/themes` no servidor.
Uma instalação vazia responde com `[]`. Em outro equipamento use o endereço
IP do servidor no lugar de localhost. A porta pode ser alterada com a variável
`PORTA` em um arquivo `.env` nessa pasta.

## Estúdio

1. Use a versão atualizada de `editor_tft_autonomo.html`, localmente ou pelo
   menu Arquivos do rádio. Atualize a página do Estúdio.
2. Clique em **Temas**, ao lado de **Rádio Web**. Digite o endereço do servidor,
   por exemplo `http://192.168.1.100:8081`, e clique em **Testar e salvar**.
   O endereço é guardado pelo navegador. Use **Servidor** para alterá-lo.
3. Clique em **Enviar tema atual**, informe um nome de até 80 caracteres e
   confirme. Nomes repetidos criam novos registros. A galeria mostra os mais
   recentes primeiro. O envio completo tem limite de 4 MiB.
4. **Aplicar** pede confirmação e envia as duas telas diretamente ao rádio,
   preservando a edição atual. Use o Estúdio hospedado pelo rádio para essa ação.
   **Abrir no Estúdio** carrega as telas para edição, sem enviar ao aparelho.
   É possível desfazer a abertura.
5. A lixeira exclui o tema e as miniaturas da galeria para todos os usuários
   após confirmação. A exclusão é permanente e preserva as telas já aplicadas
   no rádio e a edição aberta no Estúdio.

A suíte armazena a composição, os recursos e duas miniaturas WebP de 428 × 142.
As prévias retratam os dados visíveis no momento do envio. Confira se há
informações privadas na tela. O catálogo de variáveis permanece no Estúdio.
O servidor não precisa de acesso ao ESP32.

## Rede e persistência

Use apenas em rede local confiável. O serviço não exige autenticação.
Qualquer cliente com acesso à porta pode ler, cadastrar e excluir temas. Não publique
a porta na internet. Por padrão o CORS permite todas as origens. Para limitar
os navegadores à página do rádio, defina, por exemplo, a seguinte linha em
`.env` e execute novamente `docker compose up -d`.

```ini
ORIGENS=http://192.168.1.50,http://radio.local
```

A lista é separada por vírgulas. A página aberta como arquivo local usa
origem `null`. CORS não substitui controle de acesso. Um Estúdio em HTTPS
pode exigir que a suíte também seja publicada em HTTPS.

O volume nomeado `estudio-temas_temas` guarda os arquivos em `/data`.
Use `docker compose down` para parar e `docker compose up -d --build` para
atualizar. Evite a opção `-v` ao parar, pois ela remove o volume.
Faça backup do volume antes de migrar o servidor.

## API

| Método | Caminho | Resultado |
| --- | --- | --- |
| POST | `/api/themes` | Recebe JSON com `name`, `theme` e as miniaturas `clock` e `radio` em Base64 puro. Retorna ID e nome. |
| GET | `/api/themes` | Lista apenas IDs e nomes. |
| GET | `/api/themes/{id}` | Retorna o projeto `studio-2`. |
| DELETE | `/api/themes/{id}` | Exclui o tema e as duas miniaturas. |

As imagens ficam em `/previews/{id}/clock.webp` e `/previews/{id}/radio.webp`.
O servidor valida a estrutura básica e o limite do envio. O Estúdio valida as
camadas, fontes e ícones antes de substituir a composição em edição.
