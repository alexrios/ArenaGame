# Revisão visual complementar — 12/09/2026

**Resolvida:** os itens abaixo foram corrigidos e verificados na etapa documentada em [VISUAL_POLISH.md](VISUAL_POLISH.md). O texto abaixo registra o diagnóstico anterior às correções.

Revisão após as correções descritas em VISUAL_REPAIR.md. Inspecionadas a tela de configurações em PIE (1280×720 e 640×480), sua construção em C++, o desenho do HUD e as capturas finais das arenas. Esta etapa não alterou código nem assets do jogo. PIE foi encerrado e as preferências de tamanho da janela foram restauradas.

## Defeitos confirmados

1. Configurações: nomes localizados de teclas como “Botão esquerdo do mouse” e “Roda do mouse para cima” excedem os botões. A coluna chega às bordas superior/inferior em 1280×720, sem margem de segurança. ArenaSettingsWidget.cpp usa colunas de largura automática, textos sem quebra e não tem área de rolagem; o ajuste de tamanho adicionado ao menu principal não se aplica a esta tela.
2. Configurações: o menu principal permanece desenhado sob a sobreposição. Seus títulos e botões aparecem atrás da lista de controles, confundindo a leitura. A camada escurece o fundo, mas não oculta o painel anterior nem fornece um painel opaco para as opções.

Evidências: Saved/VisualAuditFollowup/settings_loaded00000.png (1280×720) e settings_64000000.png. O quadrado quadriculado do retrato visto na primeira captura era transitório durante a preparação da textura; o retrato de Sarge carregou corretamente e não é classificado como asset quebrado.

## Acabamento recomendado

- HUD: barra de armas ocupa a região do modelo em primeira pessoa e usa texto pequeno; informações de velocidade de depuração permanecem no centro inferior. As posições usam deslocamentos fixos em pixels. Recomenda-se área dedicada, tamanho configurável e controle para ocultar métricas de depuração. Evidência: Saved/VisualRepair/lightning00000.png e ArenaDebugHUD.cpp:98–102, 183–185, 213–233.
- Arenas: a transição do céu para o horizonte continua com uma linha horizontal marcada. As faixas finas das bordas aparecem serrilhadas/descontínuas à distância. São pontos de acabamento observados nas capturas Crossfire/CTF, não evidência de corrupção da geometria ou prova de cintilação temporal.
- Consistência: a tela de pausa e a de configurações ainda usam o estilo antigo, enquanto o menu principal usa o novo painel. A pausa foi verificada pelo código; não foi executada nesta rodada.

Prioridade proposta: layout e sobreposição das configurações; legibilidade do HUD; acabamento do horizonte e das bordas.
