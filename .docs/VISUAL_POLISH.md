# Fechamento da auditoria visual — 12/09/2026

Esta etapa resolve os cinco itens de VISUAL_AUDIT_FOLLOWUP.md e mantém os reparos de personagens e recursos descritos em CHARACTER_REPAIR.md e VISUAL_REPAIR.md.

## Correções

- Configurações em painel opaco, com margens, largura limitada e redução para caber na janela. Título, Reset e Back permanecem fora da área de rolagem. Rótulos de teclas permitem quebra e têm uma coluna com largura definida.
- O painel que abriu Settings fica oculto; sua visibilidade original e o foco são restaurados ao fechar a sobreposição. Pausa e Settings usam o mesmo estilo do menu principal.
- HUD com saúde, armadura e munição agrupadas à esquerda, inventário acima e espaço reservado ao modelo da arma. Tamanho entre 80% e 130%, salvo nas preferências. Velocidade de movimento opcional e desativada por padrão.
- Crossfire e CTF_Face usam céu com transição contínua no horizonte. Faixas de borda ampliadas de 4 para 16 unidades, sem colisão e sem alterar rotas ou posições de gameplay.
- O script de apresentação atualiza seus atores existentes; não limpa as arenas ao reaplicar o acabamento.
- Corrigido também o perfil persistente das decorações: definir apenas CollisionEnabled era insuficiente, pois BlockAll voltava ao recarregar o mapa. O perfil salvo agora é NoCollision.

## Verificação

- ArenaGameEditor Win64 Development: compilação completa aprovada (114 ações).
- Arena.Visuals.HUDLayout: aprovado, 60 combinações de resolução (640×480 a 4K, incluindo ultrawide), escala e inventário. Confere limites, separação dos painéis e área reservada à arma.
- Dois testes de conversão MD3 e dois de shaders Python: aprovados; sintaxe das ferramentas de reparo verificada.
- Assets dos 11 personagens: quadros, skins e trilhas de encaixe novamente aprovados no Unreal.
- Settings em PIE 1280×720 e 640×480: textos longos cabem, a rolagem alcança o último controle e as ações continuam acessíveis. Remapeamento da roda do mouse, retorno ao menu e salvar/recarregar as novas preferências aprovados.

- Sete armas novamente aprovadas em PIE com servidor de escuta e cliente: modelos, efeitos nos dois mundos, projéteis e remoção dos efeitos após cinco segundos.
- HUD com oito armas inspecionado em 1280×720 e 640×480, incluindo 80%/130% e velocidade visível/oculta. Pausa inspecionada nas duas resoluções; Settings retorna à pausa e Resume devolve o controle ao jogo.
- Crossfire e CTF_Face inspecionados em jogo. Perfis sem colisão confirmados após recarga: 21 decorações em Crossfire, 49 em CTF e seis no menu. A ausência de colisão foi conferida também em PIE nas duas arenas.
- Preferências do editor e do usuário restauradas; PIE encerrado.

Evidências em Saved/VisualPolish/: build.log, combat_runtime.json, collision_reload.json, settings_1280_final00000.png, settings_bindings_128000000.png, settings_bindings_64000000.png, menu_return_64000000.png, pause_128000000.png, hud_128000000.png, hud_130_metrics_128000000.png, hud_130_metrics_64000000.png, hud_80_64000000.png, crossfire00000.png e ctf00000.png. O resultado de Arena.Visuals.HUDLayout foi preservado em Saved/VisualPolish/automation.log; o primeiro ensaio foi interrompido por uma chamada de captura durante a execução, e o teste isolado subsequente passou.

A verificação de rede foi local, sem perda de pacotes simulada. Não foi executado build empacotado nem uma nova auditoria completa de todos os mapas. O teste de armas usa o L_TestRange já existente no workspace.

## Reprodução

No Unreal Python, carregar Tools/RepairVisualPresentation.py e chamar dress_arena('/Game/Arena/Maps/DM_Crossfire') e dress_arena('/Game/Arena/Maps/CTF_Face'). A regeneração completa já chama esse script. As mudanças C++ exigem recompilar o editor.

Content/ e Saved/ são ignorados pelo projeto: mapas, materiais, modelos recuperados e evidências permanecem locais. O commit inclui fontes, ferramentas reproduzíveis, testes e documentação. Backup desta etapa em Saved/VisualPolish/backups/20260912T154221.
