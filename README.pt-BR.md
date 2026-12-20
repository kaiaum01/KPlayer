# Primeiros passos no K Player

[Início](README.md) · [Instalação](docs/INSTALL.md#português) · [Controles](docs/CONTROLS.md#português) · [English](README.en.md)

## Tocar a primeira música

1. Com o console desligado, conecte o cartão ao computador. No dArkOS, abra a pasta `bgmusic` no cartão de ROMs. No Arch R, use `bgmusic` ou `music`.
2. Copie sua música. Para exibir a capa e a letra, use o mesmo nome de arquivo para os três itens.
3. Recoloque o cartão, abra **Ports → KPlayer → Músicas** e confirme a faixa com **B**. Use **START** para pausar e **L1/R1** para trocar de faixa.

```text
bgmusic/
└── Meu álbum/
    ├── Horizonte.mp3
    ├── Horizonte.jpg
    └── Horizonte.lrc
```

A capa e a letra são opcionais. Para uma capa por álbum, use `cover.jpg` na pasta do álbum. Para vídeos, use a pasta `videos`. Consulte [formatos e caminhos completos](docs/MEDIA.md#português).

## Enviar arquivos pelo celular

1. Conecte o celular e o R36S à mesma rede Wi-Fi de confiança.
2. No início do K Player, abra **Transferir via Wi-Fi**. Deixe a tela aberta.
3. Leia o QR Code ou digite no navegador o endereço exibido no console. Informe o PIN.
4. Escolha o cartão e a pasta de destino antes de enviar o arquivo. Ao terminar, feche a transferência no console.

## Ouvir um podcast sem internet

Abra **Podcasts**, escolha um programa com **B** e selecione o episódio. Pressione **X** na lista de episódios para baixar. Aguarde o fim do download. No catálogo, pressione **Y** até chegar aos baixados e use **B** para ouvir.

## Resolver problemas

| O que aconteceu | O que conferir |
| --- | --- |
| K Player não aparece em Ports | Confira se `KPlayer.sh` e `kplayer/` estão lado a lado em `ports/`. Atualize a lista de jogos. |
| Os botões parecem invertidos | Em **Início → Opções → Trocar A e B**, ajuste com **←/→**. |
| A música está sem som | Confira o volume físico. Em **Opções → Diagnóstico do sistema**, selecione **Testar som** e depois **Atualizar status**. |
| O YouTube não abre um vídeo | Confira o Wi-Fi e siga o [diagnóstico do YouTube](docs/YOUTUBE.md#diagnóstico). |
| A instalação parou | Reabra o aplicativo e siga o [guia de recuperação](docs/INSTALL.md#recuperar-uma-atualização-interrompida). |

Se o problema continuar, [abra uma ocorrência](https://github.com/kaiaum01/KPlayer/issues/new). Informe o firmware, a versão do K Player, o que fez e o que apareceu. Se o aplicativo fechar sozinho, procure `ports/kplayer/log.txt`. Compartilhe apenas o trecho relevante, sem PIN, tokens ou dados pessoais.
