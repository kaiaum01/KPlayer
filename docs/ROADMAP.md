# Planejamento do K Player para R36S

## 3.2.8 — Recuperação automática, desempenho e estabilidade

- Ampliar a recuperação iniciada na 3.2.7. Simular falhas de gravação, falta de espaço e reinício durante a instalação e durante a restauração.
- Confirmar que a versão anterior volta a abrir com mídias, preferências, favoritos e posição de reprodução intactos.
- Medir no R36S o tempo até o menu aceitar comandos, o pico de memória e o consumo de CPU com o player em segundo plano. Usar a 3.2.7 como referência, com o mesmo cartão e a mesma biblioteca.
- Otimizar os pontos mais lentos e testar sessões prolongadas com música, rádio, mudanças de saída de áudio e perda de Wi-Fi.

## 3.2.9 — Refinamento visual e diagnóstico

- Revisar alinhamento, contraste, tamanhos de fonte e foco do controle em 640 × 480. Conferir também as proporções 1:1 e 16:9.
- Diferenciar, no diagnóstico, serviço ativo, reprodução em andamento e falha de saída de áudio.
- Mostrar o resultado da última atualização e orientar a recuperação em caso de erro.

## 3.3.0 — Reorganização estrutural

- Separar gradualmente reprodução, interface, integração com o sistema e atualização.
- Definir qual módulo controla a fila, o volume e a retomada. Eliminar duplicações sem mudar os controles do usuário.
- Validar cada etapa com testes de regressão e uma atualização a partir da 3.2.9, preservando as configurações existentes.

### Organização do código na 3.3.0

O projeto continua compilando a partir de `source/kplayer.c`. Os módulos C compartilham a mesma unidade de compilação. O ponto de entrada coordena eventos, inicialização e encerramento.

| Módulo em `source/` | Responsabilidade |
| --- | --- |
| `playback_queue.h` | Alocar e liberar os caminhos locais, avançar a fila e manter o histórico aleatório. |
| `playback_engine.h` | Abrir a mídia, controlar as transições e obter o volume para o miniplayer. |
| `playback_resume.h` | Ler e salvar `resume.cfg`, aplicar a posição quando a mídia aceitar busca e controlar o intervalo de gravação. |
| `system_handoff.h` | Exportar a fila para o miniplayer e chamar a integração com o sistema. Os caminhos da fila são emprestados até o fim da gravação do JSON. |
| `ui_options.h` e `app_settings.h` | Apresentar as opções e persistir as preferências, respectivamente. |
| `updater.h` | Exibir o progresso da atualização. A instalação e a recuperação ficam em `ports/kplayer/updater.py`. |
