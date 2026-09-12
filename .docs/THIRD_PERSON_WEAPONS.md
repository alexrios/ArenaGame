# Escala das armas em terceira pessoa — 12/09/2026

Corrigido o tamanho excessivo das armas nas mãos de outros jogadores. Alguns tags MD3 de encaixe carregam escala: cerca de 1,41 em Sarge e 4,61 em Angelyss, Neko e Sorceress. A captura anterior em PIE confirmou 4,606716 no encaixe e na malha da arma de Angelyss.

As armas já são importadas em unidades do jogo. ArenaMD3BodyComponent passa a usar somente posição e rotação do tag_weapon. A escala dos tags de cabeça e tronco continua preservada, pois faz parte da montagem desses personagens. Os PMDs e as malhas originais não precisam ser reimportados.

ArenaCharacter restaura escala relativa unitária da arma e usa SnapToTargetIncludingScale ao anexá-la, evitando compensações de escala durante trocas de modelo. A malha de terceira pessoa usa WorldMesh; ViewMesh permanece uma opção de primeira pessoa. A escala de primeira pessoa continua em 0,55. Os sockets próprios de canos e clarões mantêm suas escalas de montagem.

Os scripts de prévia do menu e da galeria adotam a mesma normalização. As 13 prévias existentes foram atualizadas no projeto local. As mudanças de Content/ permanecem ignoradas pelo Git, conforme a política do projeto.

## Verificação

- Build ArenaGameEditor Win64 Development aprovado, 12 ações.
- Tools/ValidateThirdPersonWeapons.py aprovado: 96 combinações (11 personagens × 8 armas e mais 8 ao retornar a Angelyss), verificadas no servidor e no cliente. Confere malha, escala, posição no encaixe, acessórios, escala da cabeça e preservação da primeira pessoa.
- Conferência visual em PIE de Angelyss segurando Machinegun após a correção. Verificado também pelo cliente observando o personagem do servidor, com escala 1,0.
- Sintaxe Python e git diff --check aprovados. Preferências do editor restauradas; PIE encerrado.

Para repetir o teste, iniciar PIE com servidor de escuta e cliente em L_TestRange, sem bots/aquecimento, com loadout inicial, e executar Tools/ValidateThirdPersonWeapons.py pelo Python do Unreal. O teste usa a galeria de assets em Saved/CharacterRepair e o campo de tiro existente no workspace. A última passagem retorna ao primeiro personagem para detectar acúmulo de escala.

Evidências locais: Saved/ThirdPersonWeapons/build.log, runtime.json, before_angelyss00000.png, after_angelyss00000.png e client_remote_angelyss00000.png. Os backups das fontes e das prévias estão nessa mesma pasta. Rede local sem perda de pacotes simulada; não foi executado build empacotado nesta etapa.
