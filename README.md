# KPlayer para Windows • Global 1.0.0

[Baixar para Windows x64](https://github.com/kaiaum01/KPlayer/releases/download/windows-v1.0.0/KPlayer-Global-1.0.0-Windows-x64.zip) · [Como usar e compilar](windows/README.md)

Edição portátil para **Windows 10 (1903+) e 11 x64**. Feche a versão anterior, extraia o ZIP em uma pasta nova e abra **KPlayer.exe**. A biblioteca usa as pastas Música e Vídeos da sua conta.

| Atalho | Recurso |
| --- | --- |
| Ctrl + L | Adicionar pastas à biblioteca |
| Ctrl + J | Editar a fila e abrir ou salvar playlists locais |
| F4 | Ajustar equalizador, transições e saída de áudio |
| F6 | Configurar teclas multimídia e temporizador |
| Ctrl + B | Reproduzir na bandeja do Windows |

A Global 1.0.0 é voltada a arquivos locais. O controle XInput é experimental. Serviços que dependem de Linux e o atualizador do console ficam fora desta edição.

## Instalação e atualização

Baixe o ZIP da [versão estável 1.0.0](https://github.com/kaiaum01/KPlayer/releases/tag/windows-v1.0.0). Mantenha as DLLs, fontes e a pasta de plugins junto do executável. Se você usava a Beta, copie a pasta de mídias portáteis para a nova instalação. As configurações e a biblioteca continuam no perfil do Windows.

O arquivo .sha256 da release permite conferir o download. No PowerShell, execute o comando abaixo na pasta do ZIP e compare o resultado com o hash publicado.

~~~powershell
Get-FileHash .\KPlayer-Global-1.0.0-Windows-x64.zip -Algorithm SHA256
~~~

Para usar o KPlayer no console, consulte a [edição do R36S](https://github.com/kaiaum01/KPlayer/tree/main).
