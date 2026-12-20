# K Player para R36S

**[Baixar a versão 3.3.0 para R36S · ZIP](https://github.com/kaiaum01/KPlayer/releases/download/v3.3.0/KPlayer-v3.3.0-R36S.zip)** · [Primeiros passos](README.pt-BR.md) · [Controles](docs/CONTROLS.md#português) · [English](README.en.md)

Ouça músicas do cartão, assista a vídeos e baixe podcasts para ouvir offline no **dArkOS** ou **Arch R**. Com Wi-Fi, você também pode abrir o YouTube, ouvir rádio, acessar IPTV e enviar arquivos pelo celular.

| Início · Console Blade | Música · Letras, fila e pasta |
| --- | --- |
| [![Início com banner, miniplayer e atalhos para músicas, vídeos, rádio e podcasts](docs/images/v3.3.0/home.png)](docs/images/v3.3.0/home.png) | [![Player com capa, visualizador, progresso e botões de reprodução](docs/images/v3.3.0/audio.png)](docs/images/v3.3.0/audio.png) |
| Selecione **Músicas** e pressione **B**. Use **↓** para ver mais atalhos. | Use **X** para trocar de painel e **L1/R1** para trocar de faixa. |

*Capturas da interface nativa da 3.3.0 em 640 × 480, com dados de demonstração. Toque nas imagens para ampliar.*

## Instalar no cartão

1. [Baixe o ZIP para R36S](https://github.com/kaiaum01/KPlayer/releases/download/v3.3.0/KPlayer-v3.3.0-R36S.zip). Escolha o arquivo que termina em **R36S.zip** na página da versão.
2. Extraia **KPlayer.sh** e a pasta **kplayer/** lado a lado dentro de **ports/**. Use a linha correspondente ao seu cartão na tabela.
3. Recoloque o cartão no console e abra **Ports → KPlayer**. Se o atalho ainda não aparecer, atualize a lista de jogos do EmulationStation.

| Sistema | Instalação | Músicas | Vídeos |
| --- | --- | --- | --- |
| dArkOS · SD1 | `/roms/ports/` | `/roms/bgmusic/` | `/roms/videos/` |
| dArkOS · SD2 | `/roms2/ports/` | `/roms2/bgmusic/` | `/roms2/videos/` |
| Arch R | `/storage/roms/ports/` | `/storage/roms/music/` | `/storage/roms/videos/` |

**Já tem o K Player?** No início, conecte o console ao Wi-Fi e use **SELECT → Verificar atualizações → Baixar e atualizar**. A versão 3.2.7 pode ir direto para a 3.3.0. [Instalação manual e recuperação](docs/INSTALL.md#português).

## Conheça as telas

| Biblioteca | Opções |
| --- | --- |
| [![Biblioteca com pastas, arquivos de áudio e vídeo e filtros](docs/images/v3.3.0/library.png)](docs/images/v3.3.0/library.png) | [![Opções da versão 3.3.0 com backup, brilho, clima e diagnóstico](docs/images/v3.3.0/options.png)](docs/images/v3.3.0/options.png) |
| **B** abre o item e **A** volta. [Organize capas, letras e playlists](docs/MEDIA.md#português). | **SELECT** abre as opções da tela. Em **Diagnóstico do sistema**, teste o som e confira a última atualização. |
| **Rádio Online** | **IPTV** |
| [![Estações de exemplo, categorias e controles de rádio](docs/images/v3.3.0/radio.png)](docs/images/v3.3.0/radio.png) | [![IPTV com abas separadas para Saimo TV, IPTV-Org, filmes, séries e listas próprias](docs/images/v3.3.0/iptv.png)](docs/images/v3.3.0/iptv.png) |
| **L1** abre a busca. Pressione **B** para ouvir uma estação ou **X** para favoritar. | Na lista de categorias, use **←/→** para trocar de fonte. Pressione **B** para abrir a categoria e escolher um canal. |

## O que você quer fazer?

- [Tocar a primeira música e configurar capa e letra](README.pt-BR.md#tocar-a-primeira-música)
- [Transferir arquivos pelo celular, sem retirar o cartão](README.pt-BR.md#enviar-arquivos-pelo-celular)
- [Baixar um episódio para ouvir sem internet](README.pt-BR.md#ouvir-um-podcast-sem-internet)
- [Entrar no YouTube pelo QR Code](docs/YOUTUBE.md#entrar-no-youtube)
- [Continuar ouvindo música enquanto joga](docs/CONTROLS.md#miniplayers)
- [Resolver problemas de instalação, áudio e conexão](README.pt-BR.md#resolver-problemas)

## Sobre o projeto

[Como contribuir](CONTRIBUTING.md) · [Código de conduta](CODE_OF_CONDUCT.md) · [Relatar uma vulnerabilidade em privado](SECURITY.md)

[Notas da 3.3.0](https://github.com/kaiaum01/KPlayer/releases/tag/v3.3.0) · [Histórico](CHANGELOG.md) · [Compilação e prévia web](docs/BUILD.md) · [Android](docs/ANDROID.md#português) · [Auto-update](updates/README.md)

A disponibilidade das transmissões depende dos serviços de origem. Consulte os [termos de uso](TERMS.md), a [licença GPL](LICENSE) e os [avisos de terceiros](THIRD_PARTY.md).
