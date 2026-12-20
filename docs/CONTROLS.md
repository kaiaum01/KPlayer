# Controles do K Player no R36S

[English](#english) · [Voltar ao README](../README.md)

## Português

Em **Início → Opções → Trocar A e B**, use ←/→ para inverter os botões. O ajuste fica salvo e vale também para o miniplayer do sistema. A tabela mostra o padrão.

**Direcional** navega, **B** abre ou confirma, **A** volta e **SELECT** abre as opções da tela. **START** pausa ou retoma a mídia quando o player está ativo. Use os botões físicos do console para ajustar o volume.

| Tela | Comandos |
| --- | --- |
| Início | **B** abre o atalho selecionado. Com o banner em foco, **B** troca o destaque. Com o miniplayer em foco, **B** abre o player completo. **X** abre Clima. |
| Música | **X** alterna os painéis da biblioteca de reprodução. **B** toca a seleção ou pausa na tela de letras. **←/→** muda a posição em 10 segundos. **L1/R1** troca de faixa. **Y** em Letras seleciona os controles rápidos. |
| Vídeo | **B** pausa ou retoma. **←/→** muda a posição em 10 segundos. **SELECT** abre opções como velocidade e proporção. |
| Rádio Online | **↑/↓** seleciona estações, **←/→** troca a categoria, **B** sintoniza, **X** favorita, **L1** abre a busca e **L2** abre Podcasts. **Y** atualiza a lista ou inicia/encerra a gravação quando uma estação está tocando. |
| IPTV | **←/→** muda de aba na lista de categorias. **↑/↓** seleciona o item e **B** abre ou reproduz. **A** retorna um nível. |
| Arquivos | **B** abre o item, **X** mostra ações, **Y** alterna a seleção, **L1** abre atalhos e **R1** cola. No PDF, **L1/R1** troca a página. No editor de texto, **START** salva. |
| Transferir via Wi-Fi | Abra pelo menu inicial e use o endereço ou QR Code mostrado no console. Confirme o PIN no navegador. |
| Atualização | **SELECT → Verificar atualizações → Baixar e atualizar**. |

### Clima

Pressione **X** no início. Para escolher a cidade sem usar a localização por IP, selecione **Pesquisar cidade manualmente** e confirme com **B**. Para mudar a escolha depois, abra **SELECT → Clima e Localização**.

![Configuração do clima por IP ou por pesquisa manual](images/v3.3.0/weather.png)

### Podcasts

1. Abra **Podcasts** pelo início ou pressione **L2** no Rádio Online.
2. Selecione um programa com **↑/↓** e pressione **B** para listar os episódios. Use **X** no catálogo para pesquisar ou informar um feed RSS.
3. Na lista de episódios, **B** inicia a reprodução, **X** baixa o episódio e **Y** atualiza o feed. Use **Y** no catálogo para passar pelos feeds salvos e pela lista de baixados.
4. No player de episódios, **B/START** pausa ou retoma, **←/→** volta ou avança 10 segundos, **L1/R1** volta ou avança 30 segundos e **↑/↓** troca de episódio. **A** volta à lista.

### Miniplayers

O miniplayer do início mostra a mídia atual e abre o player completo com **B**. Para sair mantendo a música, procure **Minimizar (manter música)** nas opções. Em **Diagnóstico do sistema → Atualizar status**, confira se o serviço está ativo e se o player está reproduzindo, em pausa ou aguardando áudio.

Para ports iniciados com o miniplayer ativado pelo gerenciador de arquivos, use **L3 + R3** para mostrar ou esconder o painel sobre o jogo. A opção experimental de integração com o sistema inteiro está nas Opções quando o firmware oferece suporte.

## English

In **Home → Settings → Swap A and B**, press ←/→ to switch confirm and back. The setting is saved and also applies to the system mini-player. The table shows the defaults.

| Screen | Controls |
| --- | --- |
| Home | **D-pad** moves focus. **B** opens a tile, advances the focused banner or opens the active player from the mini-player. **X** opens Weather. |
| Music | **X** switches panes, **B** plays or pauses, **←/→** seeks 10 seconds, **L1/R1** changes track. On Lyrics, **Y** focuses the quick controls. |
| Radio | **↑/↓** selects stations, **←/→** changes category, **B** tunes in, **X** toggles a favorite, **L1** opens search and **L2** opens Podcasts. |
| Podcasts | **B** opens a show and plays the selected episode. **X** searches from the catalog or downloads from the episode list. In the player, **B/START** toggles playback, **←/→** seeks 10 seconds, **L1/R1** seeks 30 seconds and **↑/↓** changes episode. |
| General | **A** goes back. **SELECT** opens settings. Use the physical volume buttons on the console. |

## Mapeamento de teclado / Keyboard mapping

| R36S | Teclado / Keyboard |
| --- | --- |
| Direcional / D-pad | Setas / Arrow keys |
| A / B | Backspace / Enter |
| X / Y | Space / M |
| SELECT / START | F1 / Tab |
| L1 / R1 | Q / E |
| L2 / R2 | Page Up / Page Down |

O mapeamento nativo está em [`kplayer.gptk`](../ports/kplayer/kplayer.gptk).
