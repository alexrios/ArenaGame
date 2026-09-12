# Auditoria visual criteriosa — 12/09/2026

Revisão do estado local em **e434c68**, após o conserto da escala das armas. Foram confirmados **oito defeitos visuais**, além de uma ocorrência de crash de renderização e dois pontos de acabamento. Esta rodada documentou os achados. As correções posteriores e suas verificações estão em [VISUAL_FIXES.md](VISUAL_FIXES.md).

As modificações locais preexistentes foram preservadas. Testes pelo MCP do Unreal, com inspeção de capturas reais de PIE. As preferências temporárias foram restauradas, o PIE encerrado e o editor devolvido a L_MainMenu.

**Critério de prioridade:** P1 = investigar/corrigir primeiro pelo impacto na leitura do jogo ou estabilidade; P2 = defeito funcional de apresentação; P3 = acabamento ou lacuna menor de asset. Não tratei a baixa resolução original do OpenArena, o estilo low poly ou as texturas de L_TestRange como defeitos por si só.

| ID | Prioridade | Achado | Evidência |
|---|---|---|---|
| F01 | P1 | Lava com grandes regiões pretas e cortes diagonais em oa_bases3 | Duas vistas em PIE |
| F02 | P2 | Corpo fica suspenso após morte no ar | Imagem e posição medida após 3 s |
| F03 | P2 | Arma/torso remoto não acompanham a mira vertical | Controle ±60°, arma em aproximadamente 4° |
| F04 | P2 | Arma em primeira pessoa atravessa paredes | Comparação a 350 e 45 unidades da parede |
| F05 | P2 | Placar desalinhado e sem acomodação vertical | Nomes de larguras diferentes; cliente 640×480 |
| F06 | P2 | Tela de resultados cobre o próprio placar | Servidor e cliente com 14 participantes |
| F07 | P2 | Notificações de eliminação saem pela borda direita | Dois nomes de 20 caracteres |
| F08 | P3 | Retrato padrão da Sorceress ausente | Asset Registry, log e linha sem retrato |

## F01 — Superfície da lava quebrada

Em **oa_bases3**, olhando da região do Start_0, o poço apresenta grandes regiões quase pretas entre faixas luminosas diagonais. O defeito permanece em uma segunda vista, de cima, depois do carregamento. A superfície deixa de comunicar um líquido perigoso de forma contínua.

O material da lava foi identificado no slot 21 de oa_bases3_World: MI_Translucent_textures_liquids_lavahell2_tga. A causa exata ainda precisa ser isolada entre a conversão da superfície, os dados de UV/lightmap e o material translúcido. Não há evidência suficiente para atribuir tudo a uma textura ausente.

- [Vista a partir do spawn](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/oa_bases3_spawn0.png)
- [Segunda vista](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/oa_bases3_lava_overhead.png)
- [Materiais identificados](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/liquid_materials.json)
- [Construção do material importado](X:/ue5-projects/ArenaGame/Tools/ImportOAMaps.py:119)

**Aceitação da correção:** superfície contínua e legível nos dois lados do mapa, sem recortes pretos, observada ao caminhar e de cima. Revisar também slime e água que compartilham o material-base.

## F02 — Cadáver suspenso

Teste controlado com Sarge em MOVE_FALLING, z=420, recebendo 125 de dano pelo GameplayEffect real ArenaGE_Damage. A morte troca o movimento para MOVE_NONE. Após três segundos, o ator permanece em z=420 e a animação mostra um cadáver horizontal suspenso.

A causa está no fluxo de morte: ele desliga colisão e movimento; o caminho MD3 retorna depois de iniciar a animação e não mantém uma simulação de queda. Não é necessário substituir o modelo para resolver isso.

- [Imagem do corpo suspenso](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/corpse_airborne00000.png)
- [Medições antes/depois](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/corpse_airborne.json)
- [PlayDeathEffects](X:/ue5-projects/ArenaGame/Plugins/ArenaFramework/Source/ArenaGameplay/Private/Player/ArenaCharacter.cpp:384)

**Aceitação:** mortes durante salto/queda devem terminar apoiadas no chão, inclusive em rampas, mantendo a animação MD3 e a replicação. A reprodução desta rodada foi com Sarge; o código é compartilhado pelos modelos MD3.

## F03 — Mira vertical ausente na apresentação remota

Em duas instâncias PIE, o cliente recebeu pitch de +60° e depois −60°. O servidor recebeu corretamente a orientação do controle, mas a arma permaneceu em aproximadamente +3,98°. A imagem do outro jogador mantém a pose horizontal.

O tick MD3 aplica as animações e tags de montagem, mas não compõe a inclinação da mira no torso/cabeça/arma. A escala medida da arma continua 1,1,1: este é um problema diferente da arma gigante corrigida anteriormente.

- [Jogador observado](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/aim_up_remote_correct00000.png)
- [Rotações medidas](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/aim_pitch.json)
- [Aplicação dos transforms MD3](X:/ue5-projects/ArenaGame/Plugins/ArenaFramework/Source/ArenaGameplay/Private/Player/ArenaMD3BodyComponent.cpp:479)

**Aceitação:** comparar a direção visual da arma com disparos para cima/baixo, em servidor e cliente, preservando a posição das mãos e a escala em todos os modelos suportados.

## F04 — Clipping da arma em paredes

Com a câmera mirando horizontalmente para o Backstop de L_TestRange, a Machinegun aparece inteira a 350 unidades da parede. A 45 unidades, com o centro da cápsula ainda fora da parede, parte frontal e canos são cortados pela geometria.

- [Antes de encostar](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/weapon_350_from_wall00000.png)
- [Próximo da parede](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/weapon_45_from_wall00000.png)
- [Montagem da arma na câmera](X:/ue5-projects/ArenaGame/Plugins/ArenaFramework/Source/ArenaGameplay/Private/Player/ArenaCharacter.cpp:60)

**Aceitação:** impedir a interseção visual em paredes, quinas e tetos, verificando as oito armas e diferentes FOVs. A solução deve ser específica da apresentação em primeira pessoa.

## F05 — Placar sem colunas estáveis

Nomes de 20 letras estreitas e de 20 letras largas deslocam os números para posições diferentes. Cada linha é centralizada como uma string única, com espaços e fonte proporcional. Os retratos ficam afastados do texto. Não há fundo que estabilize o contraste.

A lista também usa avanço fixo de 26 pixels e não tem rolagem nem ajuste ao número de participantes. No cliente de 640×480 com 14 participantes, o último retrato chega cortado à borda inferior.

- [Comparação de nomes](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/scoreboard_names00000.png)
- [Cliente em resolução menor](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/results_client_actual.png)
- [DrawScoreboard](X:/ue5-projects/ArenaGame/Plugins/ArenaFramework/Source/ArenaGameplay/Private/Player/ArenaDebugHUD.cpp:360)

**Aceitação:** colunas fixas, nomes truncados com indicação, retratos alinhados e todos os participantes acessíveis. Conferir 2, 8 e 14 participantes em 640×480 e 1280×720, com nomes largos/estreitos e placares de vários dígitos.

## F06 — Resultados sobrepostos

Ao entrar em WaitingPostMatch com 14 participantes, o título do vencedor e os botões Rematch/Main Menu/Quit cobrem linhas do placar. O cliente reproduz a sobreposição com seus dois botões. Os controles ainda usam o estilo cinza padrão, destoando dos menus já trabalhados.

O teste acionou EndMatch e definiu o vencedor no estado transitório da partida; usou a mesma tela e o mesmo placar do encerramento normal.

- [Servidor 1280×720](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/results_14_players_72000000.png)
- [Cliente 640×480](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/results_client_actual.png)
- [Composição do painel](X:/ue5-projects/ArenaGame/Plugins/ArenaFramework/Source/ArenaUI/Private/Menu/ArenaEndGameWidget.cpp:19)

**Aceitação:** vencedor, classificação e ações em áreas distintas; nenhuma linha coberta, com variações de host/cliente e nome longo. Corrigir junto de F05.

## F07 — Kill feed fora da tela

O início de cada notificação é fixado a 420 pixels da borda direita, mas o texto não tem largura máxima nem truncamento. Um evento com dois nomes de 20 letras largas ultrapassa a janela de 1280×720.

Foi um teste explícito de layout: a entrada foi injetada pelo método do kill feed, usando tag vazia, que aparece como ponto de interrogação. Esse símbolo na captura não é um achado de arma sem identificação.

- [Notificação cortada](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/killfeed_long_names00000.png)
- [Construção e posicionamento da linha](X:/ue5-projects/ArenaGame/Plugins/ArenaFramework/Source/ArenaGameplay/Private/Player/ArenaDebugHUD.cpp:312)

**Aceitação:** manter nomes/arma dentro de um painel com largura limitada; testar quatro eventos simultâneos e nomes longos na menor resolução suportada.

## F08 — Retrato da Sorceress

T_Portrait_Sorceress não existe no Asset Registry; existem apenas as variantes Red e Blue. A linha da Sorceress no placar FFA aparece sem retrato, e o log confirma a falha de carregamento.

A tela de configurações usa o mesmo nome de asset. Pelo código, quando o carregamento falha, ela também não limpa o retrato anterior; esse efeito secundário precisa ser reproduzido na UI antes de ser considerado confirmado.

- [Inventário dos retratos](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/portrait_assets.json)
- [Linha da Sorceress sem retrato](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/results_14_players_72000000.png)
- [Carregamento do preview](X:/ue5-projects/ArenaGame/Plugins/ArenaFramework/Source/ArenaUI/Private/Menu/ArenaSettingsWidget.cpp:482)

**Aceitação:** fornecer um retrato padrão correto e fallback explícito para falhas; validar as variantes padrão/vermelha/azul de todos os modelos.

## Ocorrência de estabilidade — investigar primeiro

Houve **um crash** ao iniciar o primeiro teste multiplayer desta rodada, na sessão do editor que já estava aberta. O log registra a asserção Index == 1 em SkeletalRenderGPUSkin.cpp:336, ligada ao buffer de morph targets. O código já contém uma mitigação específica para essa asserção.

Após reabrir o editor, o multiplayer e as sessões seguintes funcionaram. Portanto: **crash observado e preservado; frequência, gatilho exato e eficácia de uma eventual correção ainda não estabelecidos**. Não atribuir o problema a um personagem específico sem isolá-lo.

- [Log do crash](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/morph_crash.log)
- [Mitigação existente](X:/ue5-projects/ArenaGame/Plugins/ArenaFramework/Source/ArenaGameplay/Private/Player/ArenaMD3BodyComponent.cpp:42)

## Acabamento, separado dos defeitos

**Integração da iluminação:** em Aggressor e oa_bases3, armas dinâmicas ficam claras/azuladas contra iluminação ambiental predominantemente amarela/vermelha. A geometria importada usa materiais Unlit com lightmaps, enquanto armas/personagens respondem à iluminação do Unreal. No CTF_Face, a bandeira vermelha e o portador ficam muito escuros por determinados ângulos. Uma passagem de iluminação deve buscar coerência e reconhecimento de equipe sem simplesmente aumentar o brilho global.

Evidências: [Aggressor](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/aggressor_spawn0.png), [área superior](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/aggressor_upper.png), [bandeira carregada](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/ctf_flag_carried00000.png).

**Acabamento de CTF_Face:** plataformas expostas, repetição de materiais e cenário externo pouco desenvolvido ainda comunicam uma arena de protótipo. Isso pede direção de arte e referências espaciais mais fortes, preservando a legibilidade competitiva. Não é justificativa para recriar os personagens. A flutuação dos itens/bandeiras não foi classificada isoladamente como bug, pois pode fazer parte da apresentação arcade.

Evidência: [base do CTF](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/ctf_flag_home_height00000.png).

## Limites e sequência recomendada

Cobertura desta rodada: L_TestRange, CTF_Face, Aggressor e oa_bases3; servidor/cliente local; 1280×720 e cliente 640×480; mira vertical, proximidade de parede, morte em queda, placar, resultados, nomes longos, bandeira e inventário de retratos. Capturas de preparação inadequadas foram descartadas.

Não foi uma varredura exaustiva de todos os caminhos dos mapas, todas as animações de cada modelo, todas as opções de UI ou de uma build empacotada. Os testes das oito armas em onze modelos executados na rodada anterior não foram repetidos integralmente. Não foram compiladas novas alterações nesta rodada.

Ordem proposta: investigar o crash e a lava; corrigir queda dos corpos e mira remota; tratar clipping da arma; refazer placar/resultados/kill feed em conjunto; completar retratos; então ajustar iluminação e acabamento de cenário.

[Log completo da sessão](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/session.log) · [Preferências restauradas](X:/ue5-projects/ArenaGame/Saved/VisualAuditStrict/restored_preferences.json)
