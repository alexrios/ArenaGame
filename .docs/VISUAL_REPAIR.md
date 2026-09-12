# Correções visuais — 12/09/2026

O acabamento posterior de configurações, pausa, HUD, horizonte e colisão das decorações está em [VISUAL_POLISH.md](VISUAL_POLISH.md).

A auditoria inicial está em VISUAL_AUDIT.md. As correções preservam os 11 personagens originais já recuperados; não foi necessário substituí-los por personagens low poly.

## Recursos recuperados

O extrator de PK3 estava limitado a personagens e mapas, deixando de fora armas, itens, HUD e áudio. A extração agora inclui essas pastas e os pacotes complementares de OpenArena. Foram restaurados 50 modelos estáticos (incluindo flashes e partes móveis), 161 texturas de interface e 31 sons. Os assets existentes dos personagens não foram reimportados.

Tools/stage_visual_repair.py prepara somente o conjunto ausente. Tools/RestoreOAVisualAssets.py importa sem apagar pastas e recupera os materiais padrão/incompletos sob sua responsabilidade. Os sockets tag_flash/tag_barrel usam as transformações originais. O parser reconhece animmap para evitar usar a textura da arma no clarão; preserva máscaras, superfícies de duas faces e materiais aditivos. Nanite fica desativado nesses pequenos modelos MD3, pois não suporta seus materiais aditivos. A primeira imagem de animmap é usada como textura estática; não há reprodução integral dos shaders multicamadas de Quake 3.

## Mapas e menu

Foram corrigidas 50 rotações em oa_bases3 (37) e aggressor (13), recuperando os ângulos dos BSPs originais. O importador agora constrói Rotator com parâmetros nomeados, preservando yaw sem inclinar os pontos de nascimento/teleporte.

Crossfire e CTF_Face receberam materiais metálicos, identificação de equipes, faixas de borda sem colisão, jump pads destacados, exposição fixa e névoa no horizonte. Geometria e posições de jogabilidade foram preservadas. Esses mapas continuam com seus layouts simples de arena; o campo de tiro e a academia de movimento permanecem ambientes de teste.

O menu usa uma câmera própria, dois personagens completos, plataformas e painel que se reduz para caber na tela. As antigas peças soltas ficam ocultas durante o jogo e continuam disponíveis no nível. O foco de teclado do painel, o contraste dos campos e o espaçamento dos rótulos na criação de partida foram corrigidos.

## Combate

ArenaCombatEffect implementa rastros, impactos, feixe de lightning, rail e explosões com materiais emissivos e instâncias de geometria sem colisão. Efeitos expiram e o lightning desaparece ao parar de atirar, morrer ou trocar de arma. Plasma usa uma esfera emissiva porque o pacote original não fornece um MD3 de projétil para essa arma. O slot visual replica junto ao projétil. O multicast de explosão usa entrega confiável, pois o projétil é destruído imediatamente; o aviso sem garantia era descartado ao fechar o canal e omitia a explosão no cliente. A escala de primeira pessoa foi reduzida para 0,55 e fica configurável no personagem; modelos de terceira pessoa mantêm sua escala original.

O código mantém as regras de dano e alcance. Os efeitos são cosméticos e não criam atores em servidores dedicados.

## Reprodução e evidências

- Build: Saved/VisualRepair/build.log.
- Recursos: Saved/VisualRepair/asset_restore.json.
- Rotações: Saved/VisualRepair/map_rotations.json.
- Teste de armas: Tools/ValidateVisualRepair.py, executado em PIE com dois mundos em L_TestRange, após o aquecimento e com o loadout inicial. Produz Saved/VisualRepair/combat_runtime.json. Injeta Enhanced Input para disparar no tick normal; chamadas diretas de GAS via Python do editor suprimem multicast e não servem para testar rede.
- Regressões Python: Tools/test_character_conversion.py e Tools/test_visual_shaders.py.
- Backups antes desta etapa: Saved/VisualRepair/backups/20260912T141705 (Tools, fontes do framework e mapas).

A regeneração completa chama RepairVisualPresentation.py depois de gerar os mapas. Para reparar o projeto existente, usar as rotinas incrementais; não é necessário executar o importador completo, que apaga e recria /Game/Arena/OA.

## Resultado da validação

Build ArenaGameEditor Win64 Development aprovado. Os dois testes de conversão de personagens e os dois testes de shaders passaram. A checagem de sintaxe Python e git diff --check também passaram.

Em PIE com servidor de escuta e cliente no mesmo processo, Machinegun, Shotgun, GrenadeLauncher, RocketLauncher, LightningGun, Railgun e PlasmaGun equiparam o modelo esperado. Os sete produziram efeitos nos dois mundos; granada, rocket e plasma mostraram seus projéteis nos dois lados. Cinco segundos depois, não restava nenhum ator de efeito em cada caso. Um disparo de Machinegun iniciado pelo cliente também foi recebido no servidor e observado nos dois mundos (client_fire.json).

Crossfire: os 15 pickups possuem malhas no jogo. CTF_Face: as duas bandeiras usam SM_F_RedFlag e SM_F_BlueFlag em execução. As verificações de rede foram locais, sem simulação de perda de pacotes; não houve teste de build empacotado nem cobertura integral de todos os mapas e armas opcionais.

O menu e o formulário de criação foram inspecionados em 640×480; o menu também em 1280×720. Capturas: Saved/VisualRepair/menu_final00000.png, create_64000000.png, crossfire00000.png, ctf00000.png e lightning00000.png. Preferências do editor e de gameplay foram restauradas e PIE foi encerrado.
