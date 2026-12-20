# Site de Download do K Player (R36S)

Site estático independente em HTML, CSS e JavaScript puro (sem Node, sem npm e sem etapa de build), pronto para publicar diretamente no **GitHub Pages**.

## O que esta pasta contém

- `index.html` — página completa com download, verificação SHA-256, recursos, explorador de telas, instalação, controles e histórico de versões (com alternância **Português / English**).
- `styles.css` — tema escuro inspirado no Console Blade do K Player, responsivo para desktop e celular.
- `app.js` — consulta automaticamente `updates/latest.json` e `updates/history.json` do repositório `kaiaum01/KPlayer` para manter versão, tamanho e SHA-256 sempre atualizados (com fallback imediato para a release `v3.2.2` publicada).
- `favicon.svg` — ícone do site.
- `.nojekyll` — garante que o GitHub Pages sirva todos os arquivos sem processamento extra.
- `assets/` — imagens locais usadas na página (sem dependência de servidores externos).

## Como publicar no GitHub

### Opção 1: Repositório separado (recomendado)
1. Crie um repositório novo no GitHub (por exemplo, `kplayer-site`).
2. Envie **todo o conteúdo** de `site/` para a raiz desse repositório.
3. No GitHub, abra **Settings → Pages**.
4. Em **Source**, escolha **Deploy from a branch**, selecione `main` e a pasta `/ (root)`.
5. Salve. Em poucos instantes o site estará online em `https://SEU_USUARIO.github.io/kplayer-site/`.

### Opção 2: Pasta `/site` dentro do mesmo repositório
1. Suba esta pasta `site/` para a branch `main`.
2. Em **Settings → Pages**, configure **Build and deployment** como **GitHub Actions** ou copie o conteúdo para a branch `gh-pages`.

## Atualização automática da versão exibida

Sempre que uma nova release for publicada em `kaiaum01/KPlayer` atualizando `updates/latest.json` e `updates/history.json`, o site busca esses arquivos automaticamente e atualiza o botão de download, o tamanho do ZIP, o SHA-256 e as notas de versão.
