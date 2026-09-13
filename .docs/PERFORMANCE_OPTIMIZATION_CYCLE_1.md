# Otimização de distribuição, preparação e PSOs — ciclo 1

Data: 13/09/2026. Engine instalada: Unreal 5.8.2. Referência: investigação em PERFORMANCE_INVESTIGATION.md. Este ciclo trata os achados de maior confiança: CookAll, dependências carregadas no primeiro uso e cobertura de shaders. “World class” é uma meta de validação contínua, ainda não uma certificação deste jogo.

## Mudanças de produção

- Cook seletivo com oito mapas explícitos, Asset Manager e um manifesto de dependências. As miras, sons e partes de armas encontrados por caminhos montados em C++ agora têm propriedade de cook explícita. O NNEDenoiser permanece disponível no Editor e fica fora do alvo de jogo. Mapas de revisão não entram no pacote.
- Um subsistema por GameInstance prepara recursos em duas etapas assíncronas no menu e mantém os handles durante a sessão. Ao abrir diretamente uma partida, a espera fica dentro do carregamento do mapa. Os caminhos existentes de fallback continuam válidos. Desligamento remove delegates e libera handles. Servidores dedicados e commandlets dispensam a preparação visual.
- O conjunto padrão mantém 448 recursos diretamente declarados: 415 comuns e 33 de rigs/animações nativos. Os 33 recursos de corpos legados continuam disponíveis no cook, mas só são preparados por esse grupo quando NativeRig=0 na inicialização. Referências transitivas também permanecem carregadas conforme necessário.
- Sons de efeitos retêm o primeiro bloco de streaming; músicas usam PrimeOnLoad. Não houve redução de taxa, compressão ou qualidade sonora. Essa preparação tem custo de memória e não significa carregar toda a música em RAM.
- Marcadores Arena.Presentation.Ready e Arena.Map.WorldReady, log de PSOs pendentes e comando de validação de residência. WorldReady significa que LoadMap terminou; não mede o primeiro frame apresentado nem o primeiro input processado.
- Chaves estáveis e coleta reproduzível de PSOs DX12/SM6, usando os três presets, oito mapas, os 22 corpos de revisão e disparos reais das oito armas no treino. O comando de disparo só existe fora de Shipping e só atua em treinamento standalone.

Nenhum preset gráfico, resolução, Lumen, VSM, qualidade de textura, taxa de movimento ou replicação foi reduzido.

## Resultados verificados

| Critério | Antes | Pacote otimizado |
|---|---:|---:|
| Container principal IoStore | 282,50 MiB | 163,84 MiB (−42,0%) |
| Mapas jogáveis incluídos | 8 | 8 |
| PSOs gráficos do bundle | sem cobertura coletada | 227, com 0 rejeições |
| Frame médio, mediana de 3 rodadas | 4,406 ms | 4,478 ms |
| Frame p99, mediana de 3 rodadas | 6,546 ms | 6,333 ms |
| RAM física média, mediana de 3 rodadas | 1.729,2 MB | 1.762,4 MB |

Os intervalos entre rodadas se sobrepõem. A média do frame variou +1,6%, enquanto o p99 variou −3,2%: **não há evidência suficiente de aumento sustentado de FPS**. O pacote novo entregou cerca de 218–232 FPS médios nessas rodadas, preservando 1080p nativo, Quality/Lumen/VSM. A retenção de recursos elevou a RAM média observada em cerca de 33 MB na comparação dos pacotes; não é uma medida de VRAM nem uma atribuição isolada ao subsistema.

Compilaram Editor Development, Game Development e Game Shipping. Os 24 testes de automação passaram, sem warnings. Passaram 20 cenários de cobertura (44 verificações de residência), seguidos de quatro regressões com o cache empacotado (nove verificações). O cook incorporou 234 PSOs de runtime, 227 gráficos e sete compute. O log confirma abertura do cache, 234 tarefas elegíveis, zero shaders ausentes e conclusão dessa fila antes da arena. As contagens de validação automática ainda registram Too Late/Missed; não foram apresentadas como zero.

O primeiro pacote seletivo falhou no smoke por ausência da mira T_Crosshair_A. O manifesto foi corrigido para todas as miras, o teste passou a cobri-las e o pacote final passou pelo smoke. Essa versão intermediária não foi tratada como aprovada.

## Smoke final com a configuração adotada

O pacote Development atualizado passou novamente nos três presets, a 1920 × 1080 nativo, com sete bots e a câmera padronizada:

| Preset | FPS médio | Frame p99 | RAM física média do processo |
|---|---:|---:|---:|
| Quality (Lumen/VSM) | 219,46 | 6,190 ms | 1.826,9 MB |
| Balanced | 296,49 | 4,559 ms | 1.763,8 MB |
| Competitive | 334,09 | 4,583 ms | 1.738,5 MB |

O teste final de transições, usando a configuração do pacote sem override de retenção, passou pelos cinco mundos e pelas dez verificações de residência. Depois do frame 200, não registrou criação de PSO acima de 2 ms. As trocas com recursos já preparados mediram 53–70 ms no marcador de WorldReady, nesta sessão aquecida; isso não mede primeira interação nem instalação fria. Development e Shipping passaram pelo cook e auditoria IoStore; a execução detalhada foi feita em Development, e o pacote Shipping ainda requer uma sessão jogada de homologação.

Essas são três verificações finais, uma por preset, não uma nova estimativa de ganho percentual. Saídas 0, resolução confirmada por PNG e manifesto pronto antes da partida.

A regressão final no Editor usou três GameInstances em listen server: três controladores no servidor e um em cada cliente, com sete personagens por mundo no momento da amostra. As três instâncias prepararam 448 recursos, passaram por seis verificações de residência antes/depois de GC e encerraram com zero mundos PIE restantes. O Editor foi restaurado em L_MainMenu, sem mapas/conteúdo sujos, mantendo três clientes, listen server e processo único. Isso é um smoke local de ciclo de vida; não substitui testes de rede com latência/perda.

## Reproduzir

1. Compilar ArenaGameEditor Development com a Unreal instalada. Neste host, passar UBARootDir apontando para Saved/UnrealBuildAccelerator evita a falha de resolução do diretório comum do Windows pelo UBA.
2. Com os mapas e assets importados, executar Tools/PrepareArenaRuntimeAssets.py **dentro da Unreal**, via Python/MCP ou commandlet. O script salva o manifesto e as políticas de streaming de áudio. Content é gerado e ignorado pelo Git neste projeto; esse passo faz parte da reprodução.
3. Executar Tools/package_arena.py --output <diretório novo>. O script compila Development por padrão, faz cook seletivo e lista o IoStore com a própria Unreal. Falha se mapas/manifesto estiverem ausentes, ou se conteúdo NNEDenoiser/revisão vazar. --configuration Shipping seleciona o alvo de distribuição; --skip-build exige um binário atualizado.
4. Executar Tools/collect_arena_pso.py <exe Development> --output <diretório novo> --expand. As execuções usam áudio, captura offscreen a 1080p, limite de 120 FPS, screenshots e GC deliberado. **Não são benchmarks de FPS/loading.** As chaves precisam corresponder ao cook do executável; o script copia e registra hashes das chaves disponíveis e do executável para auditoria.
5. Empacotar novamente para incluir Build/Windows/PipelineCaches/ArenaCoverage_ArenaGame_PCD3D_SM6.spc. Conferir PSOs gráficos no log de cook e abertura do cache no executável.
6. Com Editor/PIE e demais cargas de GPU fechados, executar Tools/compare_arena_performance.py <exe antes> <exe depois> --output <diretório novo>. A sequência ABBAAB verifica 1080p nativo, Quality, sete bots, câmera fixa, 4.800 frames e 1.200 de warmup por rodada.

O cache segue o fluxo nativo de chaves estáveis e é específico de RHI/feature level. D3D11 não usa esse formato; recursos de compute têm tratamento automático no cook e ray tracing não é coberto por esse bundle. [Epic: bundled PSO caches](https://dev.epicgames.com/documentation/unreal-engine/manually-creating-bundled-pso-caches-in-unreal-engine). A validação de precaching automático deve ser lida junto à execução do cache e aos tempos de frame; contagens de estados não provam isoladamente travadas. [Epic: PSO precaching](https://dev.epicgames.com/documentation/unreal-engine/pso-precaching-for-unreal-engine).

## Retenção de compute PSOs adotada após A/B

A instrumentação com limiar de 2 ms revelou recriações de PSOs que já tinham sido preparados, especialmente em compute de Nanite/VSM/Lumen. O código instalado de 5.8 permite reter os compute PSOs globais enquanto os shaders estão ativos, usando a mesma contagem de referências que o Windows já habilita para materiais. Foi aplicado **r.PSOPrecache.KeepGlobalComputePSOsInMemory=1** em Config/Windows/WindowsEngine.ini. O caminho de retenção da engine se aplica a NVIDIA/Qualcomm; outros vendors precisam de sua própria verificação.

A sequência controlada 1, 0, 0, 1 usou o **mesmo executável**, cinco carregamentos (menu → CTF → treino → Crossfire → menu), áudio ativo, Quality nativo a 1080p, limite 120 FPS, screenshots e GC deliberado. Cada rodada passou em dez verificações de residência e um disparo real após trocar de mapa. Após o frame 200, o modo 0 registrou 10 e 14 criações de PSO acima de 2 ms; o modo 1 registrou **0 e 0**. Os máximos após a inicialização foram 3,06 e 4,17 ms no modo 0. Esses tempos são de criação de PSO, **não equivalem automaticamente à duração de uma travada de frame**. Ainda houve custos na inicialização: o modo 1 registrou 41 e seis eventos acima do limiar nesse período.

O consumo físico médio do processo ficou em 1.793,5–1.803,7 MB com retenção, contra 1.598,2–1.729,1 MB sem ela; os picos foram 1.837,8–1.847,7 MB contra 1.642,8–1.770,7 MB. Existe variação de residência entre processos, mas o custo de memória é claro e deve entrar no orçamento de hardware. Não se trata de VRAM medida pelo driver. A retenção é ligada ao conjunto de shaders carregados, não a um cache de tamanho ilimitado alimentado a cada frame.

Os benchmarks ABBAAB da tabela anterior são do pacote com manifesto/cache, **antes desta última política de retenção**. Não extrapolar seus FPS para outras GPUs ou atribuir diferença de média à retenção. A validação final do pacote atualizado é registrada separadamente no JSON. O teste reproduzível está em Tools/test_arena_travel.py; --keep-global-compute 0 ou 1 seleciona as variantes na inicialização, e a ausência da opção verifica a configuração do projeto. Tools/compare_arena_pso.py automatiza a sequência 1, 0, 0, 1 com memória e contagens separadas do período inicial.

## Experimento de retenção descartado

O modo r.PSOPrecache.KeepInMemoryUntilUsed=2 foi testado exclusivamente por linha de comando e abortou na inicialização (saída 3, assert PipelineStateCache.cpp:2799). O stack aponta ReleasePrecachedPSO/ClearMaterialPSORequests durante aplicação das opções gráficas. O código da engine informa que a política de contagem de referências e a política de limite global não podem coexistir. A configuração padrão deste jogo já usa KeepInMemoryForActiveMaterials=1. Esse experimento não foi aplicado ao projeto.

## Limites e próximos critérios

- Medir primeira instalação com cache de driver/OS frio e tempo até interação/apresentação. Novos processos com caches aquecidos não representam esse cenário.
- Repetir em hardware de entrada e intermediário, em Shipping, sessões longas e partidas multiplayer sob latência/perda de pacotes. A máquina local é i9-14900K, RTX 4090 e 64 GB. A comparação de pacotes usa como referência o executável da auditoria anterior. O pacote novo também compila alterações locais que já existiam antes deste ciclo e foram preservadas; portanto a comparação não isola causalmente um único patch.
- Ampliar a cobertura de PSOs em navegação real, mortes/gibs, interfaces, combinações de materiais e mudanças de presets durante uma sessão. Cache coletado não garante cobertura total.
- Fazer A/B de instancing, atualização de transforms, captura de céu, navegação preparada, HUD e fase dos timers de IA. São candidatos, não ganhos comprovados.
- Avaliar p99 e frequência de frames acima do orçamento: 6,94 ms para 144 FPS; 4,17 ms para 240 FPS. Médias altas não bastam.
- Investigar separadamente a falha 777003 observada em traces amplos na auditoria. Não apareceu nos benchmarks sem trace daquela auditoria; não foi corrigida nem explicada neste ciclo.

As evidências brutas deste ciclo ficam em Saved/PerformanceOptimization. Compilações, logs, JSON, CSV e PNG devem ser lidos por cenário; não misturar coletas de shaders, GC deliberado e benchmarks limpos.
