# Controles do K Player no R36S

[English](#english) · [Voltar ao README](../README.md) · [Primeiros passos](../README.pt-BR.md)

## Português

Em **Início → Opções → Trocar A e B**, use **←/→** para inverter confirmar e voltar. O ajuste fica salvo e vale também para o miniplayer do sistema. A tabela abaixo mostra o padrão.

**Direcional** navega, **B** abre ou confirma, **A** volta e **SELECT** abre as opções da tela *(no Início, também abre **Organizar blocos do menu**)*. **START** pausa ou retoma a mídia quando o player está ativo. Use os botões físicos do console para ajustar o volume.

| Tela | Comandos |
| --- | --- |
| **Início** | **B** abre o atalho selecionado *(banner em foco troca o destaque; miniplayer em foco abre o player completo)*. **X** abre Clima. **SELECT** abre **Organizar blocos do menu** (mover/ocultar atalhos) e Opções. |
| **Música** | **X** alterna os painéis da biblioteca. **B** toca a seleção ou pausa na tela de letras. **←/→** avança/volta 10 s. **L1/R1** troca de faixa. **L2** marca **Loop A–B rápido** *(A → B → Limpar)* ou executa a função remapeada. **R2** avança `+30 s` ou executa a função remapeada. **FN** (`F12`) abre/fecha os **10 visualizadores MilkDrop / WMP**. **Y** em Letras seleciona os controles rápidos. |
| **Visualizadores (FN)** | **L1/R1** troca entre os 10 efeitos (e modo Auto). **X** mostra/oculta as letras sincronizadas. **Y** mostra/oculta relógio e clima. **Qualquer outro botão** (ou **FN**) sai do visualizador. |
| **Vídeo** | **B** pausa ou retoma. **←/→** muda a posição em 10 segundos. **SELECT** abre velocidade, proporção e opções. |
| **Rádio Online** | **↑/↓** seleciona estações, **←/→** troca a categoria, **B** sintoniza, **X** favorita, **L1** abre busca e **L2** abre Podcasts. **Y** atualiza a lista ou inicia/encerra gravação. |
| **IPTV** | **←/→** muda de aba na lista de categorias. **↑/↓** seleciona o item e **B** abre ou reproduz. **A** retorna um nível. |
| **Arquivos** | **B** abre o item, **X** mostra ações, **Y** alterna seleção, **L1** abre atalhos e **R1** cola. No PDF, **L1/R1** troca página. No editor de texto, **START** salva. |
| **Transferir via Wi-Fi / QR** | **X** alterna entre o **QR de Arquivos** e o **QR do Controle Remoto** (`:8088/remote?p=PIN`). Confirme o PIN no navegador. |
| **Atualização** | **SELECT → Verificar atualizações → Baixar e atualizar**. |

### Remapeamento de botões e energia

Em **Opções → Controles**, você pode personalizar as ações dos botões **X**, **Y**, **L2** e **R2**, além do modo do atalho do miniplayer (`mini_combo_mode`). Em **Opções → Bateria / Economia**, ative **Economia automática abaixo de 20%** para reduzir automaticamente o consumo e o brilho quando a carga ficar baixa.

### Clima

Pressione **X** no início. Para escolher a cidade sem usar localização por IP, selecione **Pesquisar cidade manualmente** e confirme com **B**. Para alterar depois, abra **SELECT → Clima e Localização**.

![Configuração do clima por IP ou por pesquisa manual](images/v3.3.0/weather.png)

### Bluetooth

Abra **SELECT → Bluetooth**, coloque o fone em modo de pareamento e pressione **X** para buscar. Selecione o dispositivo e pressione **B** para parear ou reconectar. O KPlayer usa o Bluetooth e o servidor de áudio do sistema. Se o player estiver usando ALSA, reabra-o depois de selecionar a saída Bluetooth.

### Playlists inteligentes

Abra **Músicas** na tela inicial. Use o direcional para escolher **Favoritas**, **Mix do dia**, **Músicas** ou **Playlists salvas**. Pressione **B** para abrir a seleção. O Mix do dia reúne até 25 faixas da biblioteca local e muda a cada dia.

### Podcasts

1. Abra **Podcasts** pelo início ou pressione **L2** no Rádio Online.
2. Selecione um programa com **↑/↓** e pressione **B** para listar os episódios. Use **X** no catálogo para pesquisar ou informar um feed RSS.
3. Na lista de episódios, **B** reproduz, **X** baixa o episódio manualmente e **Y** atualiza o feed. **R2** liga ou desliga o download automático para o programa aberto. Quando ativado, o player baixa o episódio mais recente listado pelo feed ao abrir o programa salvo ou atualizar a lista. Use **Y** no catálogo para alternar entre feeds salvos e episódios baixados.
4. No player de episódios, **B/START** pausa/retoma, **←/→** volta/avança 10 s, **L1/R1** volta/avança 30 s e **↑/↓** troca de episódio. **A** volta à lista.

### Miniplayers

O miniplayer do início mostra a mídia atual e abre o player completo com **B**. Para sair mantendo a música, escolha **Minimizar (manter música)** nas opções. Em **Diagnóstico do sistema → Atualizar status**, confira o estado do serviço, **RAM livre/total**, **voltagem da bateria** e o resultado da última atualização.

Para ports iniciados com o miniplayer ativado pelo gerenciador de arquivos, use **L3 + R3** para mostrar ou esconder o painel sobre o jogo. A integração experimental com o sistema inteiro fica disponível nas Opções quando suportada pelo firmware.

---

## English

In **Home → Settings → Swap A and B**, press **←/→** to swap confirm and back. The setting is saved and also applies to the system mini-player. Defaults are shown below.

| Screen | Controls |
| --- | --- |
| **Home** | **D-pad** navigates. **B** opens a tile, advances the banner or opens the player from the mini-player. **X** opens Weather. **SELECT** opens **Organize menu blocks** (move/hide) and Settings. |
| **Music** | **X** switches panes, **B** plays/pauses, **←/→** seeks 10 s, **L1/R1** changes track, **L2** toggles quick **A–B Loop** (or remapped action), **R2** seeks `+30 s` (or remapped action), **FN** (`F12`) toggles the **10 MilkDrop / WMP visualizers**. |
| **Visualizers (FN)** | **L1/R1** switches effect, **X** toggles lyrics overlay, **Y** toggles clock & weather, any other key exits. |
| **Radio** | **↑/↓** selects stations, **←/→** changes category, **B** tunes in, **X** favorites, **L1** searches, **L2** opens Podcasts. |
| **Podcasts** | **B** opens a show/episode. **X** searches or downloads. In player: **B/START** play/pause, **←/→** ±10 s, **L1/R1** ±30 s, **↑/↓** change episode. |
| **Wi-Fi / Remote** | **X** switches between **Files QR** and **Web Remote QR** (`:8088/remote?p=PIN`). |
| **General** | **A** goes back. **SELECT** opens settings. Use physical volume buttons. **X / Y / L2 / R2** can be remapped in Settings. |

---

## Mapeamento de teclado / Keyboard mapping

| R36S | Teclado / Keyboard |
| --- | --- |
| Direcional / D-pad | Setas / Arrow keys |
| A / B | Backspace / Enter |
| X / Y | Space / M |
| SELECT / START | F1 / Tab |
| L1 / R1 | Q / E |
| L2 / R2 | Page Up / Page Down |
| FN (Visualizadores) | F12 |

O mapeamento nativo está em [`ports/kplayer/kplayer.gptk`](../ports/kplayer/kplayer.gptk).
