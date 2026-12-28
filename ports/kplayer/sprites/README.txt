KPlayer sprites / imagens do usuario

Arquivos gerados a partir de assets/sprites_originais, sem mudanca no audio.
Sprites vetoriais redesenhados em 2x HD (SDF anti-aliased): controles.png, categorias.png e botoes.png.
Gerados por tools/generate_vector_sprites.c, com transparencia e tamanho uniforme.
Grade base: controles=48 (2x HD: 96), categorias=76 (2x HD: 152), botoes=64 (2x HD: 128); o loader aceita 1x a 4x.
Linhas (do topo): branco, preto, verde escuro, verde claro, azul, roxo, vermelho.
Colunas de controles: play, pausa, faixa anterior, retroceder, avancar, proxima,
shuffle, repeat, coracao contorno, coracao cheio, volume, volume baixo, volume alto,
mudo, lista, tela, tela cheia.
Colunas de categorias: musicas, videos, pastas, radio, IPTV, futebol.
Colunas de botoes: direcional, A, B, X, Y, FN, SELECT, START, L3, R3, L1, L2, R1, R2, analogico.
Se os atlases faltarem, o aplicativo continua usando icones nativos.
