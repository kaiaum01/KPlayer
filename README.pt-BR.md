<div align="center">

![K Player para R36S — Primeiros Passos](docs/images/banner.svg)

# Primeiros passos no K Player

[← Voltar ao Início](README.md) · [Instalação](docs/INSTALL.md#português) · [Controles](docs/CONTROLS.md#português) · [Mídias](docs/MEDIA.md#português) · [English](README.en.md)

</div>

---

## 1. Tocar a primeira música (com capa e letra offline)

1. Com o console desligado, conecte o cartão ao computador. No **dArkOS**, abra `bgmusic`. No **Arch R**, use `bgmusic` ou `music`.
2. Copie suas músicas (MP3, FLAC, OGG, WAV, M4A, AAC ou OPUS). Você tem duas formas de ter capa e letra:
   - **Automático (Wi-Fi):** com a opção de busca automática ativa, o K Player consulta **iTunes**, **Cover Art Archive** e **LRCLIB**, salva os arquivos `.jpg`/`.lrc` **e embute tudo dentro do MP3/FLAC** para continuar funcionando sem internet.
   - **Manual:** coloque os arquivos com o mesmo nome na pasta (ou `cover.jpg` para todo o álbum).
3. Recoloque o cartão, abra **Ports → KPlayer → Músicas** e confirme com **B**. Use **START** para pausar, **L1/R1** para trocar de faixa, **L2** para Loop A–B rápido e **FN** para abrir os **10 visualizadores MilkDrop / WMP**.

```text
bgmusic/
└── Meu álbum/
    ├── Horizonte.mp3
    ├── Horizonte.jpg   # opcional (ou embutido no MP3/FLAC)
    └── Horizonte.lrc   # opcional (ou embutido no MP3/FLAC)
```

Para vídeos, copie os arquivos para a pasta `videos`. Veja [todos os formatos e caminhos](docs/MEDIA.md#português).

---

## 2. Enviar arquivos e usar o Controle Remoto pelo celular

1. Conecte o celular e o R36S à mesma rede Wi-Fi de confiança.
2. No início do K Player, abra **Transferir via Wi-Fi** *(ou **Controle Remoto Web** nas Opções)* e deixe a tela aberta.
3. Escaneie o **QR Code** com a câmera do celular:
   - **QR de Arquivos:** envie/baixe músicas, vídeos e listas com PIN de proteção (até 512 MiB por arquivo).
   - **QR do Controle Remoto:** abra direto em `:8088/remote?p=PIN` para controlar reprodução e volume pelo navegador.
   - Pressione **X** na tela Wi-Fi para alternar entre o QR de Arquivos e o QR do Controle Remoto.

---

## 3. Organizar o menu principal

1. Na tela **Início (Console Blade)**, pressione **SELECT**.
2. A opção **Organizar blocos do menu** aparece no topo: mova os atalhos na ordem que preferir ou oculte os que você não usa (os blocos ocultos ficam marcados como `OCULTO` caso queira reativar).

---

## 4. Ouvir um podcast sem internet

1. Abra **Podcasts**, escolha um programa com **B** e entre na lista de episódios.
2. Pressione **X** no episódio desejado para baixar.
3. Aguarde concluir. No catálogo, pressione **Y** até chegar à aba **Baixados** e pressione **B** para ouvir offline.

---

## 5. Resolver problemas comuns

| O que aconteceu | O que conferir |
| --- | --- |
| K Player não aparece em Ports | Confira se `KPlayer.sh` e `kplayer/` estão lado a lado em `ports/`. Atualize a lista de jogos. |
| Os botões parecem invertidos | Em **Início → Opções → Trocar A e B**, ajuste com **←/→**. |
| Quero mudar a função de X, Y, L2 ou R2 | Em **Opções → Controles**, personalize os atalhos conforme sua preferência. |
| A música está sem som | Confira o volume físico. Em **Opções → Diagnóstico do sistema**, execute **Testar som** e **Atualizar status** (você também vê RAM livre/total e voltagem da bateria). |
| Bateria caindo rápido | Ative **Economia automática abaixo de 20%** nas opções de energia/bateria. |
| O YouTube não abre um vídeo | Confira o Wi-Fi e siga o [diagnóstico do YouTube](docs/YOUTUBE.md#diagnóstico). |
| A atualização parou no meio | Reabra o aplicativo e siga o [guia de recuperação](docs/INSTALL.md#recuperar-uma-atualização-interrompida). |

Se o problema continuar, [abra uma ocorrência no GitHub](https://github.com/kaiaum01/KPlayer/issues/new) informando o firmware, a versão do K Player e os passos para reproduzir. Se o app fechar sozinho, consulte `ports/kplayer/log.txt` (sem compartilhar PIN, tokens ou dados pessoais).
