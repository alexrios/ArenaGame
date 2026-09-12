# Recuperação dos personagens OpenArena — 2026-09-12

Os 11 modelos existentes foram recuperados, sem substituição por novos modelos:
Sarge, Angelyss, Major, Gargoyle, Kyonshi, Liz, Neko, Beret, Assassin, Smarine e Sorceress.
Os MD3 originais e as skins default/red/blue foram preservados.

## Causas corrigidas

- `md3_to_gltf.py` exportava triângulos clockwise do MD3 diretamente para glTF.
  A conversão de eixos é uma rotação, portanto não corrige o winding. Isso fazia
  o Unreal descartar a superfície externa dos corpos. No tronco do Sarge,
  737/742 triângulos tinham winding contrário às normais originais.
- `tag_to_ue()` entregava os vetores de base MD3 como linhas a uma conversão de
  quaternion que espera uma matriz para vetores coluna. A transposição corrige
  a rotação de tronco, cabeça e ponto de encaixe da arma.
- Um deslocamento artificial de `0.05` para preservar quadros repetidos era
  aplicado em metros: resultava em uma ponta de 5 cm. Quadros repetidos agora
  permanecem exatos. O runtime usa nomes absolutos `frame_0001`, etc., e aceita
  a ausência de um morph de delta zero sem deslocar os demais índices.
- Os nomes estão em `mesh.extras.targetNames`, reconhecido por Blender e Unreal.
  O runtime mantém compatibilidade com os assets antigos ainda não reimportados.

Referência de formato: [especificação glTF 2.0](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html)
(winding e `mesh.extras.targetNames`).

## Arquivos locais entregues

- Assets existentes em `/Game/Arena/OA/Players` reimportados no mesmo endereço;
  materiais, skins e referências dos PMDs preservados.
- `/Game/Arena/Maps/L_CharacterRepairReview`: galeria separada com os 11 personagens,
  utilizável em Simulate. Armas aparecem somente se o pacote opcional de armas
  estiver instalado. Esse pacote não estava presente nesta sessão.
- `Saved/CharacterRepair/OA_Characters_Repaired.blend`: reconstrução editável no
  Blender 5.2, texturas empacotadas, quadros como shape keys e poses de repouso.
  As trilhas de encaixe e definições de animação estão nas propriedades dos objetos;
  a timeline do Blender não foi convertida em actions de animação.
- `Saved/CharacterRepair/blender_repaired_lineup.png`: render da galeria no Blender.
- `Saved/CharacterRepair/unreal_repaired_idle.png`: captura da galeria no Unreal.
- Backup anterior à reimportação: `Saved/CharacterRepair/backups/20260912_104103/Players`.

`Content/` e `Saved/` são ignorados pelo Git neste projeto. O código de conversão,
reimportação, reconstrução Blender e testes é reproduzível a partir dos MD3 locais.

## Repetir o conserto seletivo

1. Compilar o código C++ atualizado antes de utilizar assets com os nomes novos.
2. Executar `python Tools/stage_character_repair.py` fora do Unreal. Cria um novo
   backup e restageia somente os personagens, sem limpar outras pastas de OA.
3. Em Unreal Python (também disponível pelo MCP):

   ```python
   exec(open(r'X:/ue5-projects/ArenaGame/Tools/RepairOACharacters.py', encoding='utf-8').read())
   repair_all_characters()
   ```

   Para importação em lote, preferir `UnrealEditor-Cmd.exe` com `-nullrhi`,
   `-unattended` e um script que carregue o módulo e chame a função acima.
   A sessão gráfica sofreu timeout de GPU durante reimportação; o lote sem
   renderização concluiu com código 0. Cada mesh é salvo antes do próximo.

4. Carregar `Tools/ValidateCharacterRepair.py` no Unreal e chamar `validate_assets()`.
   `Tools/CreateCharacterReview.py` recria somente a galeria de revisão.

O importador completo `ImportOAAssets.py` também foi atualizado para a nova
validação por nomes. Seu comportamento preexistente de limpar toda a pasta OA
continua sendo exclusivo do fluxo completo; não usá-lo para reparo seletivo.

## Verificação executada

- Build completo `ArenaGameEditor Win64 Development`: sucesso, 102 ações.
  Foi necessário `-NoUBA -UBARootDir=X:/ue5-projects/ArenaGame/Saved/CharacterRepair/UBA`
  porque a inicialização do UBA instalado falhava ao resolver sua pasta padrão.
- `python Tools/test_character_conversion.py`: dois testes passam, cobrindo
  winding/normais, escala, quadros repetidos e transformações nos três eixos,
  em quatro ângulos e três escalas.
- Reimportação dos 11 modelos: sucesso; nenhum quadro com deslocamento real
  ausente. Partes upper de Angelyss/Neko são rigs sem geometria e ficam vazias.
- Conferência de materiais, três skins e todas as trilhas de encaixe: passa.
- Simulação no Unreal com 11 `ArenaCharacter`: repouso, corrida, salto e morte
  passam com quadros dentro do clip, no máximo dois morphs ativos e pesos válidos.
- Inspeção visual no Blender e na galeria Unreal.

Evidências: `Saved/CharacterRepair/build.log`, `import.log`, `asset_validation.json`
e `runtime_{idle,run,jump,death}.json`. A validação foi da geometria e do runtime
cosmético em uma galeria; não foi um teste completo de partida multiplayer.
