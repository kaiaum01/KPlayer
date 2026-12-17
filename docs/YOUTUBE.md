# YouTube no R36S

Abra **YouTube** no início ou em **Opções**. A pesquisa e a reprodução de vídeos públicos usam Wi-Fi. O PilasTube e o login são opcionais.

## Controles

| Tecla | Ação |
| --- | --- |
| Direcional | Escolher cartões e acessar a barra superior |
| B e A | Confirmar e cancelar, conforme a opção de inverter A e B |
| L1 e R1 | Trocar de aba no catálogo ou de faixa no player |
| X | Alternar entre músicas e vídeos |
| Y | Buscar ou trocar de seção na Biblioteca |
| START | Abrir as ações do item e as preferências |

Na **Biblioteca**, use **Y** para acessar Recentes, Favoritos e Inscrições. As inscrições locais usam os feeds RSS dos canais. Favoritar, inscrever-se e bloquear afetam somente o console. Para desfazer um bloqueio, use **START → Desbloquear canal** e atualize a lista.

## Buscar com IA

Conecte o R36S ao Wi-Fi, abra **K IA** na tela inicial do Console Blade e envie sua pergunta com **Y**. A versão 3.2.4 inclui um teste sem código com Llama 3.1 no Workers AI. O limite é de seis pedidos por minuto por IP e até 200 pedidos de teste por dia UTC no total. A Cloudflare recebe a pergunta e até duas trocas anteriores. O console consulta Bing e Wikipédia ou Google Notícias com a pergunta atual e envia trechos dos resultados ao servidor. Confira as fontes e evite incluir dados pessoais.

Para testar o Nemotron em privado, pressione **START** com o chat vazio. No computador usado para configurar o servidor, execute `tools/Codigo-K-IA.ps1`. Digite os 20 caracteres no console com o direcional e **B** e confirme com **Y**. Guarde o código em segredo. O pareamento também habilita a busca com IA no YouTube.

Use **Y** para enviar, **L1/R1** para ler as páginas, **START** para limpar e **SELECT** para fechar. No modo privado, o chat envia a pergunta e até quatro trocas anteriores à NVIDIA pelo Worker privado `server/ai-device.mjs`. Fechar o chat limpa a conversa no console. O código fica em uma pasta privada do sistema e pode ser solicitado novamente após reiniciar se o sistema só permitir armazenamento temporário.

No R36S, abra o teclado com **Y** no início do YouTube, digite um pedido como “rock brasileiro para correr” e selecione **Buscar com IA** na primeira linha. Na web, use **IA** ao lado da lupa. O botão **Buscar** e o atalho **Y** dentro do teclado continuam fazendo a busca normal.

A opção de IA envia o texto e o modo escolhido (música ou vídeo) ao serviço do K Player. O NVIDIA Nemotron 3 Ultra sugere termos para a busca no YouTube. O aplicativo não envia a sessão Google, as playlists nem o histórico a essa rota. Evite colocar dados pessoais no pedido. Se a IA falhar ou estiver indisponível, o player pesquisa o texto original.

Para testar no Windows, execute `./tools/preview-ai.ps1` no PowerShell e abra `http://127.0.0.1:3000`. O script espera uma SecureString do PowerShell salva em `%LOCALAPPDATA%\KPlayer\nvidia-dev.xml` pelo mesmo usuário do Windows. A prévia aceita até seis consultas por minuto e só atende o navegador local.

Os [termos de teste da NVIDIA, seção 1.2](https://assets.ngc.nvidia.com/products/api-catalog/legal/NVIDIA%20API%20Trial%20Terms%20of%20Service.pdf) restringem esse acesso ao desenvolvimento. A ativação pública no R36S exige uma oferta que permita produção. Mantenha as credenciais fora do ZIP, do código web e do GitHub.

## Reprodução e preferências

O pacote inclui o mesmo executável oficial de yt-dlp ARM64 de 2026.08.19 que acompanha a cópia do PilasTube usada como referência. O K Player lê os formatos, escolhe H.264 até 480p ou VP9 até 360p, com AAC ou Opus, e entrega as faixas ao FFmpeg integrado. A saída é SDL2. Conteúdo privado, transmissões ao vivo e vídeos com restrições podem falhar.

**START → Preferências** permite alterar qualidade, avanço automático de músicas, retomada, filtros e SponsorBlock. Também é possível editar `ports/kplayer/u_preferences.txt` com o aplicativo fechado. Atualize a lista após alterar filtros. O SponsorBlock começa desativado. Ao ativar, o aplicativo consulta o serviço externo com o identificador do vídeo e as categorias configuradas em `sb_categories`.

Em `ports/kplayer`, os arquivos `yt_subs.json`, `yt_favorites.json`, `yt_history.json`, `yt_positions.json`, `yt_seen.json`, `yt_searches.json` e `yt_blocked.json` guardam os dados locais. As posições são salvas durante a reprodução e ao sair. Aos 95% de vídeos com mais de dez segundos, a posição é removida e o vídeo é marcado como visto.

## Entrar no YouTube

O login direto dispensa servidor. O K Player usa o [fluxo de autorização do Google para TVs](https://developers.google.com/identity/protocols/oauth2/limited-input-device) com acesso somente de leitura. A conta permite consultar curtidas, playlists e inscrições. A reprodução pública continua independente do login.

### Ativação compartilhada

A partir da versão 3.2.2, o serviço do K Player já vem configurado. Selecione **Entrar no YouTube**, leia o QR no celular e confirme o código com sua conta. O serviço recebe os códigos de autorização e os tokens de sessão em trânsito para fazer a troca com o Google. Ele não grava esses dados. O console consulta as playlists diretamente na API do YouTube. Use **START → Trocar de conta** antes de compartilhar o console.

Para hospedar seu próprio serviço, publique `server/youtube-device.mjs` como Cloudflare Worker com os segredos `GOOGLE_YOUTUBE_CLIENT_ID` e `GOOGLE_YOUTUBE_CLIENT_SECRET` do cliente de TV. Desative os logs de requisição, configure limites de uso e defina a variável de repositório `KPLAYER_YOUTUBE_ORIGIN` no GitHub Actions antes de empacotar a versão com a origem HTTPS do serviço, sem barra final. Teste a ativação e a renovação antes de distribuir. Confira o público e a verificação do aplicativo no Google Auth Platform. A configuração local de servidor ou cliente continua tendo prioridade.

### Opcional — cliente próprio sem servidor

1. No [Google Cloud](https://console.cloud.google.com/), crie ou selecione um projeto. Ative a [YouTube Data API v3](https://console.cloud.google.com/apis/library/youtube.googleapis.com).
2. Configure a tela de consentimento em Google Auth Platform e permita o escopo `https://www.googleapis.com/auth/youtube.readonly`. Se o aplicativo estiver em teste, inclua sua conta entre os usuários de teste.
3. Abra [Clientes](https://console.cloud.google.com/auth/clients) e crie um cliente OAuth do tipo **TVs e dispositivos de entrada limitada**. Baixe o JSON desse cliente.
4. Com o cartão no PC, copie o arquivo como `ports/kplayer/youtube-client.json`. Mantenha esse arquivo privado. Não o envie pelo chat nem o publique. O gerenciador Wi-Fi do K Player bloqueia o acesso a esse nome. Em sistemas com uma pasta pessoal privada, também é possível usar `~/.kplayer-youtube/client.json`.
5. Se já configurou `youtube-server.txt`, renomeie esse arquivo para usar o login direto. Um servidor configurado tem prioridade.

### Ativar a conta

Abra **YouTube → Entrar no YouTube** ou **START → Entrar no YouTube**. Leia o QR com o celular ou abra o endereço exibido no console. Digite o código, confira a conta e o aplicativo e autorize a leitura. Deixe a tela do console aberta até que a biblioteca apareça. O endereço vem do Google e pode variar.

### Playlists da conta

Após o login, **Suas playlists** mostra as listas criadas pela pessoa que autorizou o console. A [API oficial](https://developers.google.com/youtube/v3/docs/playlists/list) limita a consulta com `mine=true` às playlists da própria conta. Mixes automáticos e playlists de terceiros salvas na biblioteca do YouTube Music podem não aparecer. O login direto carrega até 96 itens por seção e até 96 faixas por playlist. Mídias privadas ou restritas podem constar na lista, mas o reprodutor usa somente streams públicos.

Pressione **B** para abrir uma lista e **A** para retornar à capa selecionada. **Y** alterna entre playlists, curtidas, canais e listas locais. Use **START → Atualizar lista** para sincronizar. Para mudar de usuário, escolha **START → Trocar de conta** e autorize a outra conta pelo celular. O histórico e os favoritos locais pertencem ao aparelho, independentemente do login.

A versão pública não inclui um cliente OAuth ou sessão pessoal. Em projetos do Google no modo de teste, cada pessoa precisa estar na lista de usuários de teste do projeto, ou configurar seu próprio cliente de TV. Nunca distribua o JSON do cliente com o ZIP do app.

Para remover a sessão do console, abra **START → Sair da conta**. Para revogar a autorização no Google, use [Conexões da Conta Google](https://myaccount.google.com/connections).

O K Player guarda a sessão em uma pasta privada do usuário ou em uma pasta temporária privada quando o sistema não permite persistência. Na segunda situação, pode ser preciso entrar novamente após reiniciar o R36S. O código de ativação expira e pode ser gerado novamente.

### Opção com K Player Web

Se já utiliza um servidor K Player Web próprio, mantenha as credenciais OAuth no servidor e informe a origem HTTPS em `ports/kplayer/youtube-server.txt`. O mesmo botão usa o pareamento desse servidor. Uma sessão expirada pode exigir novo login.

## Diagnóstico

Após uma falha, abra **Transferir via Wi-Fi** e acesse o endereço pelo celular ou PC. Digite o PIN e escolha **Diagnóstico do YouTube → Baixar relatório**. O envio de `KPlayer-YouTube.txt` é manual.

`ARM` indica o extrator principal. Em sistemas com Python 3.11 ou superior e os dois extratores disponíveis, cada um tem até 60 segundos por tentativa. `PYZ` indica a alternativa. `INTERRUPTED` registra uma interrupção, inclusive ao abrir opções durante o carregamento. `SINGLE` ou `SEPARATE` indicam que as faixas foram encontradas e `READY` registra o início da decodificação.

## English

Open **Options → YouTube**. Press X to switch music/video, Y to search or cycle library sections and START for item actions and preferences. Since 3.2.2 the bundled activation service handles codes and tokens in transit for sign-in and renewal. No client file is required. To use a personal client instead, enable YouTube Data API v3 and save your own Google TV OAuth client JSON as `ports/kplayer/youtube-client.json`. Choose **Entrar no YouTube**, scan the QR and enter the code on your phone. A configured K Player Web HTTPS origin in `youtube-server.txt` takes precedence.
