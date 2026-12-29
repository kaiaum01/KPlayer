# Podcasts no R36S

Na tela inicial de Podcasts, use **Y** para abrir Ferramentas. Durante a reprodução, use **L2** para acessar o mesmo menu. **B** abre o item e **A** volta. Se a opção de inverter A e B estiver ativa, siga os comandos na tela.

## Ouvir e organizar

- **X** na tela inicial pesquisa por programa ou adiciona um endereço RSS. Abrir um programa do catálogo salva o feed.
- Em um programa, **X** baixa o episódio, **Y** atualiza o feed e **R2** alterna o download do episódio mais recente quando o programa é atualizado manualmente.
- No player, **X** muda a velocidade e **Y** adiciona ou remove o episódio de **Ouvir depois**. A fila toca em ordem. **R2** interrompe a sequência ao terminar o episódio atual.
- Em **Continuar ouvindo**, escolha um episódio para retomar. A retomada depende de o áudio permitir avançar. A posição pertence ao endereço do episódio e vale também para sua cópia baixada.
- **Remover downloads concluídos** começa desligado. Ligue e confirme para excluir a cópia baixada pelo app quando a reprodução chegar ao fim. A opção não varre a biblioteca antiga.

## Descoberta

Ao abrir Podcasts, o aparelho confere em segundo plano até oito programas salvos por vez, em rodízio, com intervalo de seis horas entre verificações bem-sucedidas. Acesse **Novos episódios** para atualizar todos manualmente. A primeira verificação de um programa sem histórico traz o episódio mais recente.

**Para você** prioriza programas ainda não salvos de categorias que você acompanha ou escuta. **Estatísticas e ranking** mostra o tempo de reprodução no aparelho e ordena os programas salvos pelos minutos ouvidos nos episódios ainda presentes nos seus feeds. Saltos no áudio não contam como minutos ouvidos.

## Arquivos e sincronização

Use a pasta `ports/kplayer/midias/podcasts/` no cartão ou na transferência Wi-Fi. Cada exportação substitui o arquivo correspondente. Guarde esses arquivos em local privado, pois podem incluir endereços de feeds e de episódios.

- **Importar OPML** e **Exportar OPML** usam `programas.opml`. A importação adiciona programas sem duplicar endereços, até 120 no total. Depois, abra **Novos episódios**.
- **Enviar ao KPlayer Web** gera `kplayer-podcasts.json`. Copie para o computador ou celular e selecione **Importar do R36S** em Podcasts na Web.
- Na Web, escolha **Exportar para R36S**. Copie o JSON de volta à pasta e escolha **Receber do KPlayer Web** com a reprodução encerrada. Mantenha os relógios dos dois aparelhos ajustados. Para cada endereço, prevalece a posição gravada mais recentemente.
- A troca é manual e inclui histórico, posições e conclusão de até 120 episódios com endereço online conhecido. Não inclui áudio, credenciais do KPlayer, assinaturas OPML, estatísticas nem fila.

## Texto e IA

Abra um episódio e pressione **L2**. **Ler transcrição** procura primeiro o texto salvo e depois uma transcrição publicada no feed, se disponível. Use as setas para trocar de página.

**Transcrever no aparelho** requer o episódio baixado, os executáveis `whisper-cli` e `ffmpeg` no PATH e um modelo Whisper em `ports/kplayer/models/ggml-tiny.bin`. Esses componentes opcionais precisam ser instalados separadamente. Reserve espaço para áudio temporário e tempo de processamento. O áudio permanece no aparelho.

**Resumir com IA** pede confirmação e usa a conexão de IA do KPlayer. O serviço recebe trechos de texto da transcrição. O resumo pode omitir informações ou conter erros.
