# KPlayer Windows x64 • Alpha 2

[Baixar o ZIP do Windows](https://github.com/kaiaum01/KPlayer/releases/download/windows-v3.5.8-alpha.2/KPlayer-3.5.8-Windows-x64-Alpha2.zip)

Extraia o ZIP inteiro em uma pasta e abra **KPlayer.exe**. Mantenha as DLLs, fontes, imagens e a pasta plugins ao lado dele. O programa roda nativamente no Windows 10 (1903 ou posterior) e Windows 11 x64.

## Biblioteca

O KPlayer consulta as pastas conhecidas do Windows a cada inicialização. Música e Vídeos entram no índice automático junto com a pasta opcional `midias` ao lado do executável. Quem usou a Alpha 1 pode extrair em uma nova pasta e copiar a antiga pasta `midias` para ela. Não é preciso mover os arquivos das bibliotecas do Windows.

A indexação considera até 4.096 mídias, oito níveis de subpastas e arquivos de pelo menos 50 KiB. Arquivos disponíveis apenas na nuvem precisam ser baixados pelo Windows antes da indexação. Reinicie o aplicativo para refazer a leitura. Também é possível arrastar um arquivo de áudio ou vídeo para a janela.

Em Arquivos, abra os atalhos para Música, Vídeos, Downloads, Documentos, Imagens, perfil, mídias portáteis e dados do KPlayer. O aplicativo salva configurações e histórico em `%LOCALAPPDATA%\KPlayer`. A Alpha 2 não importa automaticamente as configurações locais da Alpha 1.

## Teclado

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

Esta alpha prioriza a interface e o player local. Controle XInput é experimental. Alguns menus do console permanecem visíveis. Serviços que exigem scripts Linux, controle de hardware, operações avançadas de arquivos e atualização automática do R36S não estão disponíveis. As versões Windows são distribuídas separadamente.

## Compilação

Use Python 3.11+, Zig 0.14.1, SDL2.dll x64 do pacote pysdl2-dll 2.32.10 e o [ZIP oficial do VLC 3.0.23 x64](https://download.videolan.org/pub/videolan/vlc/3.0.23/win64/vlc-3.0.23-win64.zip). O script confere os hashes dos binários externos. A partir da raiz do repositório, execute no PowerShell com Zig no PATH.

```powershell
python -m pip install --target build/deps pysdl2-dll==2.32.10
python windows/build.py --sdl build/deps/sdl2dll/dll/SDL2.dll --vlc build/vlc-3.0.23-win64.zip
```

Extraia o arquivo de build para validar. O argumento `--desktop-test` abre e fecha as opções e verifica se o motor de mídia carregou. O argumento `--check-folders` escreve os caminhos pessoais na saída padrão para diagnóstico local. Evite publicar essa saída.

Código da interface sob GPL-2.0 ou posterior. Consulte LICENSE e a pasta licencas para os componentes de terceiros.
