# Investigação de performance — ArenaGame / Unreal Engine 5.8.2

Data: 13 de setembro de 2026. Base: commit `e24e334`, branch `codex/visual-polish`, com alterações locais preexistentes preservadas.

## Decisão principal

O melhor caminho é preparar recursos antes de seu primeiro uso, controlar o conteúdo distribuído e reduzir trabalho repetido de renderização. As medições não justificam reconstruir personagens em low poly, desligar Lumen ou reduzir a resolução para atender ao pedido.

O jogo já abre rapidamente nesta máquina, com caches aquecidos. A principal lacuna demonstrada no cenário de alto FPS é a regularidade dos frames: CTF com sete bots, em Quality e 1080p nativo, ficou entre **221 e 235 FPS médios**, mas com p99 de aproximadamente **6,36–6,55 ms**. Isso não equivale a 240 FPS estáveis, que exigiriam um orçamento de 4,17 ms por frame.

Esta entrega é uma investigação, com testes de hipóteses e plano executável. Não altera código de gameplay, presets nem assets de produção. Não há promessa de porcentagem de ganho antes de implementar e comparar cada candidato.

## O que foi medido

| Item | Condição |
|---|---|
| Hardware | Core i9-14900K, RTX 4090, 64 GB RAM |
| Executável | Pacote Windows Development da última validação visual |
| Renderização | D3D12/SM6, Quality do projeto, Lumen, TSR a 100%, sombras virtuais |
| Resolução dos benchmarks válidos | 1920 × 1080, conferida no PNG gerado pela própria Unreal |
| Limites | VSync desligado, FPS sem limite, resolução dinâmica desligada |
| Ambiente | Editor fechado, renderização offscreen, áudio desligado |
| Cache | Cache do sistema operacional e do driver preservado; não é teste de cache frio |
| Cenários | CTF: sete bots; Crossfire: sete bots e câmera elevada; treino: solo |
| Amostragem de FPS | 4.800 frames por rodada; 1.200 iniciais descartados; 3.600 analisados |
| Repetições | CTF: três rodadas de referência e três da variante VRS; demais mapas: uma rodada cada |
| Carregamento | Três processos novos por mapa, quatro mapas, sem CSV/trace |
| Instrumentos | CSV Profiler, Unreal Insights, Asset Registry via MCP/Python da Unreal e commandlet IoStore |

Quality significa o preset existente, não todos os controles no máximo: iluminação global e reflexos usam nível 2; texturas e sombras, nível 3. Isso mantém a aparência que foi aprovada no trabalho anterior.

Os bots não seguem uma reprodução determinística. Não foram fixados clocks/temperatura, nem capturada uma distribuição de sessões longas. As repetições permitem observar variância, mas não estabelecem requisitos mínimos de hardware. A meta final por faixa de PC permanece em aberto.

### FPS: referência de imagem preservada

| Cenário / rodada | FPS médio | Frame médio | p95 | p99 | GPU média |
|---|---:|---:|---:|---:|---:|
| CTF referência 1 | 235,3 | 4,251 ms | 5,391 ms | 6,452 ms | 3,428 ms |
| CTF referência 2 | 233,0 | 4,292 ms | 5,306 ms | 6,359 ms | 3,424 ms |
| CTF referência 3 | 220,6 | 4,533 ms | 5,735 ms | 6,545 ms | 3,423 ms |
| Crossfire, câmera elevada | 225,3 | 4,438 ms | 5,305 ms | 5,935 ms | 3,372 ms |
| Centro de treinamento | 217,1 | 4,607 ms | 6,089 ms | 6,892 ms | 3,348 ms |

As oito rodadas desta tabela e do A/B descrito adiante terminaram com código 0, sem os erros de assets, ensures e overflow de sombras procurados pelo harness. FPS médio é 1000 dividido pelo tempo médio de frame. p99 é percentil do tempo de frame; seu inverso não é uma medição de “1% low médio”.

O treino não é automaticamente o cenário mais barato: ainda renderiza cenário, iluminação, materiais, placas, armas e alvos. Câmeras diferentes impedem concluir que um mapa é estruturalmente mais lento apenas pela comparação desta tabela.

No CTF, o CSV registra GameThread médio de 1,64–1,71 ms nas referências, contra RenderThread de 4,25–4,53 ms e GPU perto de 3,42 ms. Há indícios de limitação na preparação/submissão/sincronização da renderização nessa máquina; não se deve somar essas colunas, pois as threads trabalham sobrepostas.

### O que o trace detalhado ajuda a localizar

Na janela de 8 a 20 segundos do trace **1920 × 1080**, foram identificados 2.874 ticks completos de engine. Os valores abaixo são médias aproximadas por esses frames, calculadas a partir dos eventos exportados por thread. São diagnósticos instrumentados, sujeitos à falha de encerramento descrita adiante.

| Escopo | Média por frame | Interpretação |
|---|---:|---|
| GameThread: espera/idle | 2,397 ms | Tempo aguardando; não é lógica de jogo útil |
| GameThread: UpdateCoreCsvStats_BeginFrame | 0,335 ms | Custo da própria medição |
| GameThread: UWorld_Tick, inclusivo | 0,757 ms | Conjunto de trabalho do mundo, não somar com seus filhos |
| GameThread: HUD Time, inclusivo | 0,121 ms | Otimização secundária nesta cena |
| GameThread: UpdateChildTransforms | 0,243 ms inclusivo / 0,024 ms exclusivo | Cerca de 145 chamadas por frame, incluindo hierarquias |
| GameThread: Calc SkelMesh Bounds | 0,024 ms | Não demonstra gargalo dominante de personagens |
| GameThread: Recast TickAsyncBuild, inclusivo | 0,0024 ms | Navegação não domina o FPS estacionário observado |
| RenderThread: AllocateTransientResources, exclusivo | 0,279 ms | Preparação do render graph merece investigação |
| GPU compute: LumenScreenProbeGather, inclusivo | 0,790 ms | Contém subpasses e pode sobrepor graphics |
| GPU graphics: LumenReflections | 0,275 ms | Parte do custo gráfico preservado |
| GPU graphics: passe principal de TSR | 0,533 ms | Há também trabalho de TSR em compute |

Não somar os escopos, nem subtrair o custo do profiler mecanicamente da média de FPS: a instrumentação pode alterar o escalonamento. A evidência favorece investigar a renderização antes de reduzir a fidelidade de personagens ou a frequência de IA.

Na janela inicial do mesmo trace, RHIInit levou 263,9 ms inclusivos e as esperas do GameThread pelo carregador assíncrono somaram 152,7 ms, com maior espera individual de 17,8 ms. São pistas sobre a inicialização, não parcelas independentes que possam ser somadas ao LoadMap.

### Carregamento: definição correta das métricas

A primeira medida abaixo começa imediatamente antes de criar o processo e termina no timestamp de conclusão de `LoadMap`. A segunda é a duração que a própria engine atribui a `LoadMap`.

| Mapa | Processo → mapa pronto, mediana | Faixa observada | LoadMap, mediana |
|---|---:|---:|---:|
| Menu | 1,375 s | 1,352–1,411 s | 88,8 ms |
| Treinamento | 1,371 s | 1,340–1,528 s | 86,0 ms |
| CTF, sete bots | 1,428 s | 1,404–1,454 s | 149,9 ms |
| Crossfire, sete bots | 1,420 s | 1,411–1,445 s | 112,8 ms |

Essas 12 execuções terminaram normalmente. Foram feitas no viewport inicial offscreen de **888 × 500**, antes da correção explícita da resolução do harness. São dados de inicialização nessa condição, separados dos benchmarks de FPS em 1080p. Não são números de abertura fria em 1080p nem de um PC intermediário.

“Mapa pronto” não significa primeiro frame apresentado, controle respondendo ao jogador, texturas estabilizadas ou PSOs concluídos. O tempo total do processo inclui alguns segundos de execução e desligamento e não foi usado como tempo de loading.

**Implicação:** nesta máquina, a maior parte da abertura antecede ou fica fora do carregamento do mapa. Enxugar somente o mapa dificilmente eliminará a maior parte do tempo total. Ainda falta instrumentar explicitamente “jogador pode interagir” e medir transições menu → partida, retorno e primeira execução após atualização de driver.

## Achados e ações prioritárias

### 1. Preparar armas, personagens e sons antes de iniciar a ação

**Confirmado no código:** há pontos de carregamento síncrono em caminhos acionados durante jogo.

| Caminho | Evidência | Consequência possível |
|---|---|---|
| Seleção de personagem | `ArenaPlayerModelData.cpp:23–36`: caminho montado e `TryLoad` | Primeiro uso de modelo pode bloquear |
| Aplicação do corpo | `ArenaMD3BodyComponent.cpp:130–155`: meshes e animações síncronas | Spawn/troca de modelo pode esperar recursos |
| Equipar arma | `ArenaCharacter.cpp:199–207`: world/view/flash/barrel | Troca pode provocar carga no momento da animação |
| Disparo | `ArenaCharacter.cpp:266,294`: som síncrono | Primeiro disparo de recurso não residente |
| Passos, dor e morte | `ArenaMD3BodyComponent.cpp:251,467,493`: caminhos de sons e `TryLoad` | Recursos descobertos apenas quando o evento acontece |
| Projéteis e pickups | `ArenaProjectile.cpp`, `ArenaPickupSpawner.cpp` | Primeiro efeito, explosão ou coleta |

Uma chamada síncrona pode retornar imediatamente quando o asset já está residente. A auditoria confirma os pontos de risco; não atribui a cada chamada uma travada medida. O teste sem áudio tampouco mede o custo real de mixagem, streaming ou decodificação sonora.

O [AssetManager atual](X:/ue5-projects/ArenaGame/Plugins/ArenaFramework/Source/ArenaCore/Private/System/ArenaAssetManager.cpp:15) apenas inicia os dados globais do GAS. A configuração de scan de mapas aponta para `/Game/Maps`, enquanto os mapas usados estão em `/Game/Arena/Maps`. Isso não prova falha no cook atual, feito com CookAll, mas precisa ser corrigido ao introduzir gestão explícita de dependências.

**Implementação recomendada:** registrar tipos primários e bundles para mapa, armas e roster; solicitar async load assim que a seleção da partida for conhecida; manter handles e referências fortes durante a partida. No treino, preparar as oito armas, seus projéteis, sons e efeitos. Na partida, preparar o conjunto selecionado e prever jogadores que entram depois. O carregamento assíncrono e o Asset Manager fornecem esses mecanismos. [Epic: carregamento assíncrono](https://dev.epicgames.com/documentation/en-us/unreal-engine/asynchronous-asset-loading-in-unreal-engine), [Epic: Asset Management](https://dev.epicgames.com/documentation/en-us/unreal-engine/asset-management-in-unreal-engine).

Também convém representar explicitamente os sons hoje encontrados por strings. Isso permite validar dependências no cook e evitar construir/resolver o mesmo caminho a cada evento. Recursos devem ser liberados em limites claros de sessão, sem invalidar atores que ainda os utilizam.

**Aceitação:** primeiro e segundo disparos de todas as armas; todos os personagens; passos por superfície, dano, morte, gibs, pickup e respawn; nenhuma carga bloqueante inesperada depois de liberar o controle; sem arma invisível, mudança de escala ou áudio ausente. Registrar pico de RAM/VRAM e tempo total até interação, pois deslocar todo o trabalho para uma tela de loading pode apenas trocar uma espera por outra.

### 2. Completar a preparação de PSOs, sem duplicar mecanismos já ativos

**Confirmado no pacote:** `r.PSOPrecaching=1`, `r.PSOPrecache.Components=1`, `r.PSOPrecache.Resources=0` e `r.ShaderPipelineCache.Enabled=1`. A consulta do Editor dava cache de pipeline desligado; não era correto generalizar essa resposta para o executável.

Com validação detalhada no trace de CTF em 1080p, apareceram **nove ocorrências Too Late e uma Missed** nos primeiros frames:

- Duas Too Late de `DefaultTextMaterialOpaque`, nos passes BasePass e DepthPass.
- Sete Too Late de `WorldGridMaterial`, em variantes de NaniteRaster.
- Uma Missed de `DefaultLightFunctionMaterial`, em TranslucentLightingMaterialPSOCollector.

A mesma classificação foi reproduzida na coleta MemoryPSO1080, sem trace e com encerramento normal. São resultados da validação detalhada, não uma contagem ingênua das mensagens genéricas “Encountered a new graphics PSO”. Não foi demonstrada uma pausa perceptível causada por cada ocorrência: os caches estavam aquecidos. O log também não encontrou o bundle `ArenaGame_PCD3D_SM6.stable.upipelinecache`; isso não significa ausência de todo cache.

**Implementação recomendada:** fazer o preload de assets cedo o bastante para alimentar a precache; observar tarefas pendentes e limitar a liberação do conteúdo visual à sua prontidão. Usar bundle complementar apenas para cobertura que continuar faltando. A documentação distingue recursos atrasados de não cobertos e descreve validação, precache e acompanhamento de tarefas pendentes. [Epic: PSO Precaching](https://dev.epicgames.com/documentation/en-us/unreal-engine/pso-precaching-for-unreal-engine).

**Aceitação:** primeiro lançamento, mudança de preset, todos os mapas e armas, caminhos SM6 e SM5 suportados, inclusive com cache de driver novo em ambiente de teste. Medir duração e memória da compilação. Evitar aumentar indiscriminadamente threads de compilação ou esperar uma condição global que nunca estabiliza. O ganho esperado é menor risco de travadas de primeiro uso; o FPS médio estacionário pode mudar pouco.

### 3. Corrigir o escopo do pacote de produção

O pacote foi criado com `BuildCookRun ... -cook -CookAll`. O inventário foi obtido pelo **commandlet IoStore da própria Unreal**, não por leitura manual de binários de assets.

O container principal tem **282,50 MiB físicos** segundo o empacotador, com 3.853 chunks. O container global acrescenta 3,32 MiB. A soma de `CompressedSize` das entradas é menor que o tamanho físico por diferenças de alinhamento e estrutura. Esses números não incluem todo o executável, DLLs, símbolos e arquivos de uma instalação.

| Grupo no manifesto | Tamanho comprimido das entradas | Leitura correta |
|---|---:|---|
| Conteúdo de NNEDenoiser | **98,38 MiB**, 24 packages | Maior candidato específico a exclusão |
| Malhas legadas de personagens e assets associados | **20,38 MiB**, 66 packages | Dependem do contrato de fallback |
| Personagens modernos, rigs e animações associados | **1,60 MiB**, 55 packages | Preservar o caminho já modernizado |
| Quatro mapas de revisão/apoio explícitos | **17,1 KiB** diretamente | O peso relevante pode estar nas dependências |
| Blocos compartilhados de shaders | **87,29 MiB** | Já processados/comprimidos; não atribuídos individualmente a cada RHI |

A finalidade do plugin NNEDenoiser é denoising do **Path Tracer**. Seu código local só ativa o trabalho quando a view usa Path Tracing e as condições de ray tracing são satisfeitas. Não foi encontrado uso explícito desse plugin no código de ArenaFramework. Isso torna a separação de seu conteúdo do pacote de jogo um candidato forte; ainda é necessário validar dependências transitivas e qualquer uso de captura offline. Fontes locais: `Engine/Plugins/NNE/NNEDenoiser/NNEDenoiser.uplugin` e `NNEDenoiserViewExtension.cpp:360–381`.

Os 98,38 MiB são conteúdo presente, **não economia final comprovada**. Excluí-lo não implica recuperar a mesma quantidade de VRAM nem ganhar FPS, pois pode nem estar residente durante a partida.

**Implementação recomendada:** criar receita de produção sem CookAll, com mapas e dependências explícitos, labels/regras para modelos e sons encontrados dinamicamente, e exclusão validada de conteúdo de ferramentas. Manter mapas de revisão no ambiente de desenvolvimento. A engine fornece regras de cook, MapsToCook e exclusão de conteúdo; MapsToCook sozinho não corrige uma invocação que continua cozinhando tudo. [Epic: UProjectPackagingSettings](https://dev.epicgames.com/documentation/unreal-engine/API/Developer/DeveloperToolSettings/UProjectPackagingSettings).

O fallback legado continua presente no código e é selecionável. Não remover seus assets enquanto essa opção for suportada. Depois de confirmar a política de produção, testar todos os 11 personagens e os caminhos de erro antes de limitar o cook.

Oodle/Kraken e IoStore **já estão em uso**. Recomendá-los como se estivessem ausentes não resolveria o problema. Desativar SM5 ou plugins em massa também não é um ajuste gratuito: o projeto conserva fallback DX11. Um pacote Shipping precisa de validação própria, separado do Development usado aqui. [Epic: packaging](https://dev.epicgames.com/documentation/unreal-engine/packaging-your-project).

O inventário nativo também mostra meshes importados de cenário com poucos milhares de triângulos; por exemplo, Aggressor Collision tem 7.879 e Aggressor World, 2.128. Esse recorte não caracteriza toda a cena, mas não sustenta a hipótese de que reconstruir esses assets em low poly seja a primeira solução. O conjunto moderno de personagens já é muito menor no pacote que o legado.

### 4. Reduzir trabalho repetido sem alterar o que o jogador vê

Os scripts dos mapas criam várias peças como `StaticMeshActor`. Existe espaço para experimentar agrupamento de elementos que compartilham mesh, material e comportamento de colisão. A engine já possui cache e mecanismos de agrupamento de draw commands, portanto quantidade de atores não corresponde diretamente a draw calls evitáveis. [Epic: Mesh Drawing Pipeline](https://dev.epicgames.com/documentation/en-us/unreal-engine/mesh-drawing-pipeline-in-unreal-engine).

**Candidatos:** ISM para peças repetidas compatíveis; compartilhar material instances equivalentes; evitar marcar transforms como alterados quando permanecem idênticos; reduzir componentes auxiliares permanentemente inativos. Agrupar por região preserva a possibilidade de culling. Juntar todo o mapa em um único mesh pode aumentar o que continua sendo renderizado.

Em personagens, o rig nativo já usa `OnlyTickPoseWhenRendered`. O componente de corpo ainda atualiza estado, offsets e hierarquias em tick. Congelar o que ficou inativo após concluir morte/transição e evitar setters redundantes merece um A/B; não se deve reduzir atualização de personagens visíveis sem examinar a animação.

O ViewModel também controla flashes e rotação de canos de outros jogadores **antes** de retornar por não ser local. Desligar todo o tick de terceiros quebraria esses efeitos. Uma alteração segura precisaria acordar o componente em disparos/trocas e adormecer somente quando não houver animação pendente.

**Aceitação:** medir GameThread, RenderThread, RHI, número efetivo de draws e invalidações de sombras; comparar mesma câmera e ação. Preservar colisão, navegação, culling, sombras, mira e attachment de armas. Não há ganho percentual confirmado para essas mudanças.

### 5. Pré-calcular navegação onde o mundo realmente é estático

`Config/DefaultEngine.ini:20` configura Recast como `RuntimeGeneration=Dynamic`. Isso permite construir/atualizar tiles em runtime; não demonstra que uma grande reconstrução ocorre a cada frame.

Para arenas cuja geometria navegável não muda, vale construir e salvar a navegação no processo de preparação do mapa. Para obstáculos móveis, avaliar DynamicModifiersOnly ou manter Dynamic onde houver criação de superfícies. Esses modos possuem semânticas diferentes. [Epic: modos de navegação](https://dev.epicgames.com/documentation/unreal-engine/overview-of-how-to-modify-the-navigation-mesh-in-unreal-engine).

**Aceitação:** mapas recém-cozidos, sete bots, rotas CTF, pickups, rampas, jump pads e respawns, sem dependência de rebuild no primeiro uso. Medir o escopo de geração de tiles antes/depois. A economia de loading ainda não foi isolada neste estudo.

### 6. Revisar iluminação estática sem enfraquecer Lumen ou sombras

CTF e Crossfire configuram Skylight com `real_time_capture=True` nos scripts de criação. Se céu, sol e atmosfera permanecem constantes, testar uma captura preparada uma vez pode evitar atualizações redundantes. A captura em tempo real já distribui trabalho entre frames; desligá-la pode mudar a aparência se não houver uma alternativa equivalente. [Epic: Sky Lights](https://dev.epicgames.com/documentation/unreal-engine/sky-lights-in-unreal-engine).

Manter Lumen e Virtual Shadow Maps como referência visual. Para sombras, priorizar verificar invalidações desnecessárias, bounds, movimentos e materiais, antes de reduzir resolução ou distância. Para Lumen, investigar o caminho crítico das filas da GPU: compute e graphics podem se sobrepor, tornando incorreto somar a duração de passes e prometê-la como ganho no frame. [Epic: guia de performance do Lumen](https://dev.epicgames.com/documentation/unreal-engine/lumen-performance-guide-for-unreal-engine).

**Aceitação:** mesmas exposições, luz indireta, reflexos, sombras de personagens e superfícies vistas de perto; testar mudança de presets e entrada na partida. Só substituir captura contínua quando o resultado equivalente estiver demonstrado.

### 7. Tratar memória e streaming com orçamento por hardware

A referência CTF registrou aproximadamente 1.594–1.757 MB em `PhysicalUsedMB` do processo. Isso não mede VRAM. A consulta de `r.Streaming.PoolSize` retornou 1000 MB; esse valor é um orçamento do streamer, não a ocupação total da placa.

Uma coleta separada com `rhi.DumpResourceMemory summary` registrou **2.174,07 MB de recursos RHI não transitórios**. O streamer indicou 0,922 MB de Required/Wanted e 13,781 MB de NonStreaming Mips naquele instante. Não apareceu pressão do pool de texturas nessa cena.

O dump geral também totalizou 11.903,822 MB, mas incluiu **9.695,688 MB de buffers reservados não comprometidos**. Interpretar esse total como VRAM consumida seria incorreto. Recursos RHI contabilizados também não substituem residência física medida pelo driver. Não há justificativa para cortar texturas com base nesses números.

O `memreport -full` forçou GC e custou aproximadamente 80 ms; essa pausa foi causada pelo diagnóstico e não entrou na referência de FPS. A coleta terminou com código 0, e repetiu as nove ocorrências PSO Too Late e uma Missed sem habilitar trace.

A próxima etapa deve acompanhar Wanted/Required/Resident mips, orçamento e residência DXGI/RHI ao longo de sessões e transições. A documentação distingue pool reservado, mips efetivamente usados e necessidade ideal de texturas. [Epic: Texture Streaming Metrics](https://dev.epicgames.com/documentation/en-us/unreal-engine/texture-streaming-metrics-in-unreal-engine).

Aumentar o pool sem evidência pode piorar placas com menos memória. Desligar streaming faz carregar mips desnecessários. Melhor corrigir dados de streaming, dependências, referências mantidas depois de sair do mapa e prestreaming pontual de recursos próximos. [Epic: configuração de streaming](https://dev.epicgames.com/documentation/unreal-engine/texture-streaming-configuration-in-unreal-engine).

Não foi demonstrado vazamento em sessão longa, pressão de VRAM em hardware de entrada ou necessidade de reduzir texturas. Não há base para sacrificar nitidez.

### 8. Otimizações menores: HUD, IA e eventos

O HUD Canvas já mantém cache de texturas. Ainda recompõe texto/layout por frame; separar conteúdo estável do conteúdo alterado por eventos é uma hipótese. Invalidation de UMG não se aplica automaticamente ao Canvas atual: uma migração precisaria justificar custo e benefício. As diretrizes de UI da Epic favorecem atualizações por evento e cache de conteúdo estável. [Epic: otimização de UMG](https://dev.epicgames.com/documentation/unreal-engine/optimization-guidelines-for-umg-in-unreal-engine).

A IA já pensa a cada 0,2 s. O início comum em 0,5 s pode alinhar trabalho entre bots; há loops procurando personagens, bandeiras e pickups. Avaliar registros de atores e escalonar a fase dos timers mantendo o intervalo de reação. A mira suave por frame tem função de gameplay e deve continuar correta. Código de IA tinha alterações locais anteriores à auditoria e foi preservado.

A utilidade de áudio já compartilha atenuação, limita concorrência a 32 vozes e evita traces de oclusão contínuos. Essas otimizações estão presentes; preload dos sons é um problema separado.

Não reduzir tick de movimentação, precisão de colisão, frequência do histórico de rewind ou fidelidade de replicação para atingir uma média de FPS. Em arena competitiva, alterações de latência e consistência de acerto precisam de critérios próprios.

## Hipótese testada e descartada: desligar software VRS

Um passe de ContrastAdaptiveShading parecia caro no trace. Foi testado `r.VRS.EnableSoftware 1` contra `0`, mantendo resolução e preset, na ordem **1, 0, 0, 1, 1, 0**.

| Variante | Frame médio, agregado das três rodadas | GPU média |
|---|---:|---:|
| Software VRS ligado | 4,359 ms | 3,425 ms |
| Software VRS desligado | 4,361 ms | 3,394 ms |

A GPU mudou cerca de 0,031 ms; o tempo total de frame praticamente não mudou. A variação entre rodadas foi maior que a diferença agregada. Não há evidência para alterar o default. Desligar software VRS não reduziria a taxa de shading, mas isso não é razão suficiente para adotar uma mudança sem benefício demonstrado.

Esse resultado também ilustra por que a duração isolada de um passe, sobreposta a outros trabalhos, não se converte diretamente em FPS.

## Limites da instrumentação e resultados excluídos

- O parâmetro de linha de comando de resolução não garantiu o viewport esperado. Os primeiros probes renderizaram 888 × 500. Foram excluídos da tabela de FPS de referência. O harness válido executa `r.SetRes 1920x1080w`, aguarda frames e confere as dimensões do PNG.
- Um screenshot imediato ao iniciar a mudança de resolução ainda capturou o tamanho anterior. A tentativa de “Loading1080” falhou nessa verificação e não foi usada como resultado válido.
- Quatro capturas com trace registraram a execução, mas terminaram com **777003**. No código da engine, esse número corresponde a `CrashReporterCrashed`. Não foi obtido stack que explique a causa original; os logs alcançaram a rotina de desligamento. Também ocorreu sem CSV, e parar o trace antes de sair não resolveu.
- Unreal Insights abriu/exportou os traces normalmente. Seus dados ajudam a localizar custos, mas essas execuções não são consideradas passadas nem usadas como benchmark de FPS limpo.
- O CSV e os eventos detalhados introduzem trabalho adicional. A análise deve identificar esse custo, não otimizá-lo como se fosse gameplay.
- No exportador local de timer statistics, a seleção de CPU não exclui automaticamente todas as tracks GPU antigas/novas. A análise detalhada usa eventos filtrados por thread para evitar duplicação e soma de filas.
- Offscreen e áudio desativado não medem a cadeia completa de apresentação, latência de entrada ou custo sonoro. São necessárias sessões reais, multiplayer e hardware menos potente.
- Não houve comparação antes/depois de uma alteração de produção. Os ganhos de preload, cook seletivo, instancing e navegação continuam como hipóteses, com graus diferentes de evidência.

## Plano de execução e critérios de sucesso

| Ordem | Entrega concreta | Confiança no achado / esforço | Como aprovar |
|---|---|---|---|
| 1 | Captura padronizada, marcadores de interação e cenário de primeiro uso | Alta / baixo a médio | Resolução, presets e saídas validados; comparar p95/p99 e carga fria |
| 2 | Receita de produção com dependências explícitas; investigar NNEDenoiser | Alta para presença no pacote / médio | Manifesto antes/depois; todos os mapas, personagens e sons resolvidos |
| 3 | Bundles e preload de armas/modelos/sons | Alta para caminhos síncronos / médio a alto | Nenhuma carga imprevista após prontidão; RAM e tempo até jogar aceitáveis |
| 4 | Fechar cobertura e atraso de PSOs | Alta para 9 Too Late + 1 Missed / médio | Primeira execução e troca de presets sem travadas de compilação |
| 5 | A/B de instancing, transforms e componentes inativos | Média / médio | Redução de custo real fora da variância, sem mudança visual ou de colisão |
| 6 | Navegação pré-construída por mapa | Média / médio | Rotas/bots corretos no pacote e menor custo de preparação |
| 7 | A/B de captura do céu e invalidações de sombras | Média / baixo a médio | Mesma iluminação e menor custo confirmado |
| 8 | Streaming, HUD e escalonamento de IA | Variável / médio | Resolver custos medidos, preservando nitidez e resposta |

O primeiro ciclo de implementação deve atacar **cook/preload/PSOs**, enquanto uma cena determinística permite avaliar renderização. São frentes diferentes: pacote menor ajuda distribuição; preload/PSO reduz risco de travadas; reduzir trabalho por frame pode elevar FPS contínuo.

Para validar “alto FPS”, escolher explicitamente o orçamento: 144 FPS corresponde a 6,94 ms; 240 FPS, a 4,17 ms. Avaliar p99, frequência de frames acima do orçamento e latência, além da média. São metas de avaliação sugeridas, não desempenho garantido em hardware ainda não testado.

Cada candidato deve passar por capturas com mesma resolução, câmera, exposição e recursos ativos; vídeo em movimento para shimmer, ghosting, pop-in e animações; gameplay de armas, modelos, bots e rede; RAM/VRAM; primeira execução e transições. Uma melhoria que só desloca a espera ou omite conteúdo não atende ao pedido.

## Evidências e reprodução

Os números consolidados estão no [JSON da investigação](X:/ue5-projects/ArenaGame/.docs/PERFORMANCE_INVESTIGATION.json). As evidências brutas permanecem em [Saved/PerformanceInvestigation](X:/ue5-projects/ArenaGame/Saved/PerformanceInvestigation), fora do versionamento por seu volume.

| Artefato local | Conteúdo |
|---|---|
| `vrs_1080_ab_results.json` e `VRS_1080_AB_*/` | Seis rodadas, comandos completos, logs, CSV e PNG |
| `Quality1080_L_TrainingCenter/`, `Quality1080_DM_Crossfire/` | Benchmarks válidos dos demais mapas |
| `Loading/results.json` | 12 processos novos e seus logs de LoadMap |
| `Trace1080CTF/` | Trace 1080p, exportações nativas, eventos e validação PSO |
| `MemoryPSO1080/` | Memreport, memória RHI e PSOs com saída normal |
| `cooked_manifest.csv`, `cook_groups.json` | Manifesto nativo e agregação de bytes |
| `asset_registry.json` | Metadados obtidos por MCP dentro da Unreal |
| `git-before.patch`, `packaged-settings.before.ini` | Baseline local e configuração para restauração |

Para repetir a referência, fechar Editor/PIE e outros trabalhos de GPU e executar [benchmark_arena.py](X:/ue5-projects/ArenaGame/Tools/benchmark_arena.py) com o executável empacotado, `--profiles Quality --map CTF_Face --camera 900 -1700 90 -5 30 0`, diretório de saída novo, 4.800 frames e 1.200 de warmup. O próprio script verifica resolução, bots, preset de sombras e saída do processo.

Para listar conteúdo IoStore, usar `UnrealEditor-Cmd.exe <uproject> -run=IoStore -List=<container.utoc> -CSV=<manifesto.csv> -NullRHI -unattended`. A exportação do trace usa UnrealInsights com `-OpenTraceFile`, `-NoUI`, `-AutoQuit` e `-ExecOnAnalysisCompleteCmd=@=<arquivo.rsp>`; a referência oficial documenta a exportação por CLI. [Epic: Timers and Counters](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-the-timers-and-counters-tabs-in-unreal-insights-for-unreal-engine).

As fontes externas citadas são documentação primária da Epic, consultada nesta data. Comportamentos específicos de 5.8 foram confrontados com código e ferramentas instalados. Em particular, características do cache no Editor não foram tomadas como estado do jogo empacotado.
