# KPlayer Windows x64 • Global 1.0.0

Extraia o ZIP inteiro em uma pasta nova antes de executar KPlayer.exe. Se estiver atualizando, feche a versão anterior e copie sua pasta portátil de mídias, se houver. As preferências da conta são compartilhadas com versões anteriores. A barra superior própria do KPlayer permite arrastar, minimizar, maximizar, restaurar e fechar a janela. Arraste as bordas para ajustar o tamanho. F11 oculta a barra e alterna a tela cheia. O menu **Som e vídeo** está na barra lateral e em Configurações. Abra também com F4 no início.

## Segundo plano

Abra **Configurações → Segundo plano** ou pressione **F6** na biblioteca.

- **Bandeja** — Pressione **Ctrl + B** para ocultar a janela sem interromper a música. Clique no K da área de notificação para voltar ou use o botão direito para controlar a reprodução e sair. O Windows pode colocar o K entre os ícones ocultos. Minimizar e fechar continuam com as funções normais.
- **Teclas multimídia** — Com a janela ativa, use tocar/pausar, anterior, próxima e parar. Ative as teclas globais para usá-las em outros aplicativos durante esta sessão. Se outro programa já estiver usando uma tecla, o KPlayer cancela o registro do conjunto.
- **Temporizador** — Escolha 15, 30, 45, 60, 90 ou 120 minutos. A contagem começa ao clicar. Para cancelar, selecione **Off**. A redução gradual opcional atua nos últimos 30 segundos. O temporizador do Windows pausa a mídia e não desliga o PC. A contagem termina ao fechar o KPlayer.

## Fila de reprodução

Para montar uma fila sem começar a tocar, clique em **+** nas listas de arquivos. A fila aceita músicas ou vídeos, um tipo por vez. Abrir um arquivo diretamente pela biblioteca monta uma nova fila com a lista exibida.

- Clique em **Fila** no rodapé ou pressione **Ctrl + J**. Use as setas para selecionar e **Enter** para tocar. **Espaço** pausa ou retoma.
- Use as setas na linha ou **Ctrl + ↑ / ↓** para mover o item selecionado. A ordem muda sem interromper a reprodução.
- **×** ou **Delete** remove o item da fila e preserva o arquivo. A faixa atual fica protegida. **Manter só atual** remove os demais itens.
- **Aleatório** vale para músicas. **Repetir** alterna entre desligado, item atual e fila inteira.
- Ao fechar normalmente, o KPlayer salva a ordem e o item atual em `%LOCALAPPDATA%\KPlayer\desktop-queue.m3u8`. Ao reabrir, pressione **Espaço** para tocar. A reprodução não começa sozinha.
- Na fila, use **Salvar lista** ou **Ctrl + S** para exportar os caminhos locais em M3U8. A lista não inclui os arquivos de mídia.
- Use **Abrir lista** ou **Ctrl + O** para carregar M3U ou M3U8 em UTF-8. Uma lista válida substitui a fila e interrompe a reprodução. Caminhos relativos são resolvidos a partir da pasta da lista. Links, arquivos ausentes e itens de tipo diferente do primeiro arquivo válido são ignorados. Uma lista sem itens válidos preserva a fila atual.

## Listas inteligentes

Em **Músicas** ou **Vídeos**, use os botões ou as teclas **1 a 5** fora da busca.

1. **Todas / Todos** mostra a biblioteca da categoria.
2. **Recentes** ordena pelo último início de reprodução.
3. **Mais tocadas / Mais vistos** ordena pela contagem e desempata pela reprodução mais recente.
4. **Não tocadas / Não vistos** mostra arquivos sem registro nesta versão.
5. **Possíveis cópias** agrupa arquivos do mesmo tamanho com amostras iguais no início, no meio e no fim. Confira o caminho antes de tomar qualquer decisão. O app não exclui arquivos.

Use **Ctrl + F** para refinar uma lista. Clique numa faixa para montar a fila na ordem exibida. A fila mantém essa ordem mesmo quando o histórico muda.

A contagem começa na Alpha 5.1 quando o VLC confirma a reprodução de um arquivo local. Pausar e continuar preserva a contagem. O arquivo local `%LOCALAPPDATA%\KPlayer\desktop-history.tsv` guarda identificadores dos caminhos, datas e contagens para até 8192 itens. Renomear ou mover um arquivo inicia uma nova contagem. Para zerar o histórico, feche o app e remova esse arquivo.

## Biblioteca

- Abra **Configurações → Pastas da biblioteca** ou pressione **Ctrl + L**. Adicione até 16 pastas locais ou arraste uma pasta para a janela. Remover uma pasta da lista preserva os arquivos. Pastas padrão e outras pastas que incluam os mesmos arquivos continuam sendo indexadas.
- A biblioteca acompanha inclusões, alterações e remoções enquanto o app está aberto. Aguarde o fim da cópia e da leitura. Se o disco não enviar notificações, pressione **F5**.
- Pressione **Ctrl + F** para buscar por nome de arquivo, título, artista, álbum, gênero ou ano. Clique em **Ordenar** para alternar entre os campos. A fila acompanha a ordem escolhida quando você abre uma faixa.
- O app usa as tags disponíveis no Windows. Sem tags, mostra o nome do arquivo. As pastas ficam em %LOCALAPPDATA%\KPlayer\folders.txt e o cache de metadados em library.sqlite no mesmo diretório. Para reconstruir o cache, feche o app e renomeie esse arquivo.

## Reprodução

- Em Som e vídeo, arraste os controles das dez bandas e do pré-amplificador. Use Restaurar para zerar as bandas ou desligue o equalizador. Reduza o pré-amplificador se aumentos de ganho causarem distorção.
- A saída de áudio alterna entre os dispositivos informados pelo VLC. A opção padrão acompanha a configuração do Windows. A disponibilidade varia conforme o driver.
- As transições de músicas podem ser de 0, 2, 3 ou 5 segundos. A fila continua na ordem da lista. O espectro na tela de áudio analisa o arquivo local MP3, WAV ou FLAC antes dos efeitos. Não usa microfone.
- A opção de GPU permite ao VLC escolher a aceleração disponível no próximo vídeo. O player aceita vídeos até 3840 × 2160 sem redução prévia para a janela. O desempenho depende do computador e do formato.
- Solte uma legenda SRT, ASS ou SSA sobre o vídeo ou use o botão Legenda. Para evitar falhas de composição de texto no VLC 3 com Direct3D, o vídeo atual passa para a CPU ao carregar a legenda externa e retoma a posição anterior. A preferência de GPU continua valendo para o próximo arquivo. Voltar mantém a reprodução em segundo plano. Clique no título no rodapé para voltar à imagem.
- A janela flutuante usa a janela do próprio player. Ela fica acima das demais até ser restaurada. Configurações permite retomar a última mídia. Vídeos com mais de cinco segundos assistidos também retomam ao abrir novamente, salvo quando marcados como concluídos.

| No vídeo | Ação |
| --- | --- |
| P | Alternar janela flutuante |
| F ou F11 | Tela cheia |
| L | Selecionar legenda |
| Seta esquerda ou direita | Voltar ou avançar dez segundos |
| Espaço ou clique no vídeo | Pausar ou continuar |
| Roda do mouse | Ajustar volume |
| Esc | Restaurar a janela flutuante ou voltar à biblioteca |

## Modo Desktop

Extraia o ZIP inteiro e abra KPlayer.exe. Use a barra lateral ou os cartões para navegar entre músicas, vídeos e favoritos. Clique na lista para reproduzir, use a roda para rolar e clique no título no rodapé para abrir o player. O botão direito volta. A página Arquivos abre as pastas no Explorador do Windows.

| Tecla | Ação no modo Desktop |
| --- | --- |
| Ctrl F | Buscar por nome, ignorando acentos e maiúsculas |
| Ctrl O | Abrir playlist na fila ou arquivo nas outras telas |
| Ctrl J | Abrir a fila |
| Ctrl S | Salvar playlist na fila |
| F5 | Atualizar biblioteca |
| F6 | Segundo plano e temporizador |
| Ctrl B | Enviar à bandeja |
| F9 | Alternar entre Desktop e Console na tela inicial |
| F11 | Tela cheia |
| ← e → | Trocar de página |
| ↑ e ↓ | Selecionar arquivo |
| Enter | Reproduzir |
| Espaço | Tocar ou pausar |
| Esc | Limpar busca ou voltar ao início |

O aplicativo lembra o modo escolhido. Abaixo de 900 pixels de largura a barra lateral fica compacta. As telas internas do console ainda usam os controles originais.

Extraia o ZIP inteiro em uma pasta e abra **KPlayer.exe**. Mantenha as DLLs, fontes, imagens e a pasta plugins ao lado dele. O programa roda nativamente no Windows 10 (1903 ou posterior) e Windows 11 x64.

## Biblioteca

O KPlayer consulta as pastas conhecidas do Windows a cada inicialização. Música e Vídeos entram no índice automático junto com a pasta opcional `midias` ao lado do executável. Quem usou a Alpha 1 pode extrair em uma nova pasta e copiar a antiga pasta `midias` para ela. Não é preciso mover os arquivos das bibliotecas do Windows.

A indexação considera até 4.096 mídias, oito níveis de subpastas e arquivos de pelo menos 50 KiB. Arquivos disponíveis apenas na nuvem precisam ser baixados pelo Windows antes da indexação. Use F5 para refazer a leitura. Também é possível arrastar um arquivo de áudio ou vídeo para a janela.

Em Arquivos, abra os atalhos para Música, Vídeos, Downloads, Documentos, Imagens, perfil, mídias portáteis e dados do KPlayer. O aplicativo salva configurações e histórico em `%LOCALAPPDATA%\KPlayer`. As edições Desktop a partir da Alpha 2 compartilham as configurações da conta.

## Teclado no modo Console

| Tecla | Função |
| --- | --- |
| Setas | Navegar |
| Enter ou X | Confirmar |
| Esc, Backspace ou Z | Voltar |
| A ou Espaço | X do console |
| S ou M | Y do console e opções no início |
| Q e E | L1 e R1 |
| Page Up e Page Down | L2 e R2 |
| Tab e F1 | Start e Select |
| F11 | Tela cheia |
| Alt + F4 | Fechar |

Esta edição estável prioriza a interface e o player local. Controle XInput é experimental. Alguns menus do console permanecem visíveis. Serviços que exigem scripts Linux, controle de hardware, operações avançadas de arquivos e atualização automática do R36S não estão disponíveis. As versões Windows são distribuídas separadamente.

## Compilação

Use Python 3.11+, Zig 0.14.1, SDL2.dll x64 do pacote pysdl2-dll 2.32.10 e o [ZIP oficial do VLC 3.0.23 x64](https://download.videolan.org/pub/videolan/vlc/3.0.23/win64/vlc-3.0.23-win64.zip). O script confere os hashes dos binários externos. A partir da raiz do repositório, execute no PowerShell com Zig no PATH.

```powershell
python -m pip install --target build/deps pysdl2-dll==2.32.10
python windows/build.py --sdl build/deps/sdl2dll/dll/SDL2.dll --vlc build/vlc-3.0.23-win64.zip
```

Extraia o arquivo de build para validar. O argumento `--desktop-test` simula cliques, busca, rolagem e troca de modo, abre e fecha as opções e verifica o carregamento do VLC. O argumento `--check-folders` escreve os caminhos pessoais na saída padrão para diagnóstico local. Evite publicar essa saída.

Código da interface sob GPL-2.0 ou posterior. Consulte LICENSE e a pasta licencas para os componentes de terceiros.
