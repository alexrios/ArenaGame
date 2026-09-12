# Revisão visual — 12/09/2026

Atualização: as correções posteriores estão documentadas em [VISUAL_REPAIR.md](VISUAL_REPAIR.md). Os achados abaixo registram o estado anterior à correção.

Escopo: inspeção via MCP do Unreal, partida local em DM_Crossfire, prévia do menu principal, materiais de CTF_Face e inspeção de Aggressor. Não é uma auditoria completa de todos os mapas, resoluções ou clientes multiplayer. Esta revisão não aplicou correções ao jogo. A sessão de teste foi encerrada e a galeria de personagens foi reaberta.

## Problemas confirmados

1. **Alta — armas, projéteis e itens sem recursos visuais.** O registro de assets retorna zero entradas em /Game/Arena/OA/Weapons, Projectiles, Health, Armor, Ammo e Powerups. Na partida em Crossfire, os 15 ArenaPickupSpawner tinham ItemMesh sem StaticMesh após BeginPlay. Os componentes FirstPersonWeaponMesh, ThirdPersonWeaponMesh e Flash estavam sem mesh nos personagens inspecionados. O código tenta carregar esses endereços sem modelo substituto: ArenaCharacter.cpp:128, ArenaPickupSpawner.cpp:49, ArenaWeaponDefaults.cpp:31. Isso torna os itens e as armas invisíveis. A ausência de projéteis foi confirmada no registro e nos caminhos usados pelo código; não houve disparo visual de cada arma nesta revisão.

2. **Alta — rotações incorretas de nascimento e teleporte em Aggressor.** Tools/ImportOAMaps.py:339 e :398 usam unreal.Rotator(0, yaw, 0). Nesta versão do Unreal, a construção posicional usa roll, pitch, yaw: Rotator(0,90,0) retorna pitch=90 e yaw=0. O nível salvo contém Start_0 com pitch=-90/yaw=0; TeleportDest_t133 com pitch=90/yaw=0; t134 e t135 com pitch=-90/yaw=0. ArenaTeleporter.cpp:82 usa o Yaw do destino para orientar a câmera e a velocidade, portanto a saída horizontal fica incorreta. Conferir também os demais mapas importados ao corrigir.

3. **Média — HUD sem ícones e sem as miras configuráveis.** UI/Icons, UI/Crosshairs e UI/HUD estão vazios. As referências de saúde, armadura e seleção não existem. ArenaDebugHUD.cpp:71 usa apenas um ponto branco quando a textura da mira está ausente; :213 e :217 omitem ícones não encontrados. A prévia da partida confirma HUD textual sem esses recursos.

4. **Média — efeitos de combate incompletos.** ArenaProjectile.cpp:199 implementa MulticastExplodeFX somente com áudio. ArenaGA_Fire.cpp:110 executa os acertos hitscan sem criar rastros, feixes ou efeitos de impacto. Reimportar modelos e clarões não implementará as explosões ou o feixe contínuo da lightning gun. Este achado é de código, não uma comparação visual de todas as armas.

5. **Acabamento pendente — arenas autorais ainda são protótipos.** Crossfire usa WorldGridMaterial nos cinco blocos principais, na plataforma móvel e nos quatro jump pads. CTF_Face tem 12 slots com WorldGridMaterial e dois com DefaultMaterial na inspeção do editor. Falta uma etapa de materiais e arte de cenário. Isso é conteúdo provisório, não evidência de corrupção desses meshes.

## Observação que precisa de teste adicional

Na prévia pequena do menu principal, o personagem do fundo ficou cortado no topo, com iluminação forte e fundo preto. Confirmar enquadramento na resolução final e em outras proporções antes de classificar como defeito universal. Não confundir os gizmos visíveis nas capturas do editor com problemas presentes no jogo.

## Evidências locais

Saved/VisualAudit/playing.png — captura do editor com partida local e HUD.
Saved/VisualAudit/menu.png — prévia pequena do menu.
Saved/VisualAudit/aggressor_hall.png — acabamento da arena importada, com gizmos do editor.

Ordem proposta: recuperar assets de armas/itens/HUD; corrigir rotações de mapas; completar efeitos de combate; revisar menu e arte das arenas.
