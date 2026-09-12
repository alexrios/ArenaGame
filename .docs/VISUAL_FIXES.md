# Correções da auditoria visual — 12/09/2026

Implementação dos achados de [VISUAL_AUDIT_STRICT.md](VISUAL_AUDIT_STRICT.md), sobre a branch codex/visual-polish. Os personagens originais reparados foram mantidos; não houve substituição por modelos genéricos.

| Achado | Correção | Verificação |
|---|---|---|
| F01 — lava com recortes pretos | Faces BSP sem lightmap usam o centro do bloco branco, ignorando UVs sentinela do compilador. Reimportadas somente as malhas visuais de oa_bases3 e Aggressor, preservando materiais e colisão. | Três testes de UV; duas vistas da lava em PIE. |
| F02 — cadáver suspenso | Queda calculada no servidor com varredura de cápsula, assentamento e inclinação pela normal do piso. A consulta ignora volumes de interação que apenas sobrepõem o canal Pawn. Corpos continuam sem bloquear jogadores/disparos. Mudanças de modelo não reiniciam a pose de cadáver. | Mortes reais com GameplayEffect no ar, no chão, sobre pickup e em rampa; posições equivalentes nos dois mundos; troca de modelo após morte preservou o cadáver. |
| F03 — mira remota plana | Inclinação suavizada do torso, herdada pela cabeça e arma, a partir da mira replicada. | 33 casos: onze modelos com mira 0°, +60° e −60°, medidos no servidor e cliente. |
| F04 — arma atravessa parede | Renderização nativa de primeira pessoa com profundidade reduzida, plano próximo de 0,5 uu e FOV da arma de 90°. A projeção do mundo continua configurável. | Oito armas em três FOVs do mundo (60/90/120), a 45 uu da parede; amostras adicionais de quina e teto. |
| F05 — placar desalinhado/cortado | Tabela UMG compartilhada, colunas fixas, retratos, truncamento, fundo e rolagem Page Up/Down. Prepass imediato evita sobreposição no primeiro quadro da atualização. | 2, 8 e 14 participantes; nomes largos/estreitos; estatísticas de três dígitos; cliente 640×480 e host 1280×720. |
| F06 — resultados sobrepostos | Vencedor, classificação rolável e ações em uma coluna responsiva; ações separadas para host e cliente. | Resultados com 14 participantes nos dois tamanhos e vencedor com nome longo. |
| F07 — feed fora da tela | Largura limitada, medição/truncamento dos textos, quatro linhas e espaço abaixo do estado CTF. Entrega confiável dos eventos. Anúncios de partida/bandeira não recebem sufixo de morte. | Quatro mensagens largas no cliente; eliminação feita pelo input real da Machinegun; anúncio CTF. |
| F08 — retrato ausente | Retrato padrão da Sorceress baseado no ícone da variante que usa a mesma skin; preview limpa imagem anterior quando falta textura. | 33 assets de retrato presentes; Sorceress visível na lista rolada. |

A ocorrência de asserção do morph buffer foi endereçada habilitando shaders do GPU Skin Cache, optando explicitamente as duas partes animadas por esse caminho, ordenando os ticks e limpando morphs/vetores de movimento na troca de modelo. O caminho legado de double buffer fica desabilitado quando o Skin Cache está ativo no código do UE 5.8. Não houve recorrência nas matrizes e reinicializações de PIE desta rodada. Isso é uma mitigação verificada nos cenários exercitados, não uma prova de ausência de qualquer crash futuro.

A iluminação dinâmica de Aggressor e oa_bases3 foi calibrada para os materiais com iluminação pré-calculada: luz ambiente menos azul e preenchimento local moderado. CTF_Face recebeu 79 elementos de apresentação, incluindo fundações, torres apoiadas, paredes de fundo, identificação de equipe e faixas nas bases. O snapshot dos atores de gameplay permaneceu idêntico. Luzes adicionais não projetam sombras; as decorações não alteram a colisão.

## Evidências locais

As capturas e medições estão em Saved/VisualFixes/ (ignorado pelo Git):

- weapon_matrix.json: **96 combinações** de modelo/arma, incluindo retorno ao primeiro modelo, aprovadas nos dois mundos; encaixe e escala preservados.
- aim_matrix.json: **33 combinações** de modelo e inclinação, aprovadas em servidor e cliente.
- deaths_final.json: quatro cenários aprovados na compilação final, incluindo pickup e troca de modelo; chão/ar assentados em z≈88; rampa em z≈169,12 e inclinação≈20°; diferença de posição entre servidor e cliente abaixo de 0,02 uu.
- wall_final.json e wall_final_contact.png: **24 casos** da câmera final; ceiling_railgun_00000.png e corner_machinegun_00000.png: verificações adicionais.
- scoreboard_2_00000.png, scoreboard_8_00000.png, scoreboard_final_client.png, scoreboard_bottom_client.png: colunas, atualização e rolagem.
- results_host_00000.png e results_client.png: tela de resultados.
- killfeed_layout_client.png e kill_by_input_client_verified.png: feed e entrega após eliminação real.
- oa_lava_spawn_00000.png e oa_lava_overhead_00000.png: lava contínua.
- aggressor_light_probe_00000.png e aggressor_upper_final_00000.png: iluminação calibrada.
- ctf_carrier_close_final_00000.png e ctf_blue_architecture_final_00000.png: leitura de equipe e arquitetura. A captura do portador antecede a correção textual do anúncio.
- announcements_final_client.png: anúncios de CTF e FIGHT sem sufixo indevido.
- assets.json: inventário das alterações de assets e verificações de preservação.
- build_corpse_verified.log: compilação final ArenaGameEditor / Win64 / Development.

Verificações automáticas: python -m unittest Tools/test_lightmap_uvs.py (**3/3**); compilação Python dos scripts alterados; **Arena.Visuals.HUDLayout aprovado**; git diff --check sem erros.

## Reaplicar assets locais

Content/ é ignorado pelo repositório. O commit contém as correções de código e os geradores; os assets foram também atualizados neste workspace pelo MCP do Unreal. A cópia de segurança opaca dos pacotes alterados fica em Saved/VisualFixes/backups/Content/.

Com os assets OpenArena e os reparos anteriores já importados:

1. Fora do editor, executar Tools/stage_oa_maps.py para oa_bases3 e aggressor (ou chamar stage_map para cada nome). A alteração em stage_oa_assets.py inclui o retrato padrão nas próximas importações.
2. No Unreal, com PIE encerrado, executar Tools/RepairStrictVisualAssets.py pelo MCP/Python. O script reimporta somente World.glb e reaplica retrato, iluminação e apresentação do CTF. Não importa os arquivos Collision.glb gerados durante o staging.

Os avisos preexistentes de winding de colisão durante o staging não foram introduzidos por esta correção. As malhas de colisão locais permaneceram intactas.

Cobertura: quatro mapas, multiplayer local e resoluções indicadas. Não foi validada uma build empacotada nem uma partida em rede externa. A medição de desempenho em PIE inclui múltiplas janelas e o editor; não constitui benchmark de 60 FPS. Alterações locais preexistentes fora deste trabalho foram preservadas.
