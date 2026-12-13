![K Player — Central de mídia portátil para R36S](docs/images/banner.svg)

# K Player para R36S

[English](README.md) · [Baixar a versão mais recente](https://github.com/kaiaum01/KPlayer/releases/latest) · [Instalação](docs/INSTALL.md#português) · [Controles](docs/CONTROLS.md#português)

> **[K Player 3.0.10](https://github.com/kaiaum01/KPlayer/releases/tag/v3.0.10) · [Baixar o ZIP para R36S](https://github.com/kaiaum01/KPlayer/releases/download/v3.0.10/KPlayer-v3.0.10-R36S.zip)**
>
> Está na **3.0.9**? Abra **SELECT → Verificar atualizações** para instalar a **3.0.10**. Quando o app reiniciar, verifique de novo para receber a **3.1.0**. Se já usa a 3.1.0, pule este download.

O K Player é uma central de mídia nativa para o R36S com dArkOS ou Arch R. O player usa C, SDL2 e libVLC em ARM64. A versão estável atual para R36S é a **3.1.0**.

| Tela | O que você pode fazer |
| --- | --- |
| Músicas e Vídeos | Reproduza arquivos locais, acompanhe letras `.lrc`, organize a fila de música e volte ao player pelo miniplayer do início. |
| Podcasts e Rádio | Explore 18 podcasts em destaque, abra as listas de episódios, baixe episódios para ouvir offline no R36S e sintonize rádios online ou personalizadas. |
| IPTV | Navegue pelas abas separadas de Saimo TV e IPTV-Org, consulte a programação quando houver EPG e adicione suas listas M3U. |
| Arquivos | Navegue, edite texto, leia PDFs e extraia compactados. Em **Transferir via Wi-Fi**, use o PIN do console para navegar pelos cartões SD e transferir arquivos no navegador. |
| Início | Navegue pelo Console Blade, troque o destaque do banner, abra o player ativo e consulte notícias, clima e Placar da Bola. |

## Instalar ou atualizar

1. Baixe o **ZIP para R36S** na [release mais recente](https://github.com/kaiaum01/KPlayer/releases/latest).
2. Extraia `KPlayer.sh` e a pasta `kplayer/` no diretório `ports/` do seu firmware.
3. Abra **Ports → KPlayer**. Para as próximas versões, use **SELECT → Verificar atualizações**.

Consulte o [guia de instalação](docs/INSTALL.md#português) para ver os caminhos por firmware, a atualização manual e como identificar falhas.

## Documentação

| Guia | Conteúdo |
| --- | --- |
| [Controles](docs/CONTROLS.md#português) | Botões, teclado e reprodução de episódios |
| [Mídias](docs/MEDIA.md#português) | Pastas, formatos, capas, letras e playlists |
| [Build e prévia web](docs/BUILD.md) | Compilação ARM64, testes, empacotamento e prévia local |
| [Android](docs/ANDROID.md#português) | Aplicativo separado e instruções de compilação |
| [Auto-update estável](updates/README.md) | Manifesto, SHA-256 e fluxo de publicação |
| [Changelog](CHANGELOG.md) e [notas da versão](releases/RELEASE_NOTES.md) | Mudanças por versão |

O K Player reproduz arquivos locais e transmissões de serviços externos, sujeitas à disponibilidade de cada fonte. Consulte os [termos de uso](TERMS.md), a [licença GPL](LICENSE) e os [avisos de terceiros](THIRD_PARTY.md).
