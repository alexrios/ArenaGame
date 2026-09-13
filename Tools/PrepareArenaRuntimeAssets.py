"""Run inside Unreal. Generates explicit runtime cook ownership and preload sets.
No source assets are deleted. Legacy bodies remain cookable while fallback is supported.
"""
import json, os, unreal
ROOT='/Game/Arena'
MANIFEST=ROOT+'/Runtime/DA_RuntimePresentation'
MAPS=['L_MainMenu','L_TrainingCenter','CTF_Face','DM_Crossfire','L_MovementGym','L_TestRange','OA/aggressor','OA/oa_bases3']

def build():
    registry=unreal.AssetRegistryHelpers.get_asset_registry()
    common=[];native=[];legacy=[]
    for data in registry.get_assets_by_path(ROOT,recursive=True):
        p=str(data.package_name);c=str(data.asset_class_path.asset_name)
        if c=='ArenaPlayerModelData' or (c=='SoundWave' and p.startswith(ROOT+'/OA/')):
            common.append(data.get_asset())
            if c=='SoundWave':
                wave=common[-1]
                behavior=unreal.SoundWaveLoadingBehavior.PRIME_ON_LOAD if '/Music/' in p else unreal.SoundWaveLoadingBehavior.RETAIN_ON_LOAD
                if wave.get_editor_property('LoadingBehavior')!=behavior:
                    wave.set_editor_property('LoadingBehavior',behavior)
                    assert unreal.EditorAssetLibrary.save_loaded_asset(wave)
        elif p.startswith(ROOT+'/Modern/Characters/') and c in ['SkeletalMesh','AnimSequence']:
            native.append(data.get_asset())
        elif p.startswith(ROOT+'/OA/Players/') and c in ['SkeletalMesh','StaticMesh']:
            legacy.append(data.get_asset())
        elif p.startswith(ROOT+'/OA/') and c=='StaticMesh' and '/Players/' not in p:
            common.append(data.get_asset())
        elif p.startswith(ROOT+'/OA/UI/') and '/Levelshots/' not in p and c=='Texture2D':
            common.append(data.get_asset())
        elif p.startswith(ROOT+'/OA/Players/') and c=='Texture2D' and str(data.asset_name).startswith('T_Icon'):
            common.append(data.get_asset())
    for p in ['/Game/Arena/Materials/M_CombatFX','/Engine/BasicShapes/Sphere','/Engine/BasicShapes/Cube']:
        a=unreal.load_asset(p);assert a,p
        common.append(a)
    for m in MAPS:assert unreal.EditorAssetLibrary.does_asset_exist(ROOT+'/Maps/'+m),m
    assert len([a for a in common if isinstance(a,unreal.ArenaPlayerModelData)])==11
    assert len([a for a in native if isinstance(a,unreal.SkeletalMesh)])==11
    assert len([a for a in native if isinstance(a,unreal.AnimSequence)])==22
    asset=unreal.load_asset(MANIFEST) if unreal.EditorAssetLibrary.does_asset_exist(MANIFEST) else None
    if not asset:
        factory=unreal.DataAssetFactory();factory.set_editor_property('data_asset_class',unreal.ArenaRuntimeAssetManifest)
        asset=unreal.AssetToolsHelpers.get_asset_tools().create_asset('DA_RuntimePresentation',ROOT+'/Runtime',unreal.ArenaRuntimeAssetManifest,factory)
    assert asset
    def ordered(values):return sorted(set(values),key=lambda a:a.get_path_name())
    groups={'CommonAssets':ordered(common),'NativeAssets':ordered(native),'LegacyAssets':ordered(legacy)}
    for key,values in groups.items():asset.set_editor_property(key,values)
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset)
    # Runtime manifest is an AlwaysCook primary asset. Explicit soft references
    # own the sounds found through formatted C++ paths as well as both body paths.
    report={k:[a.get_path_name() for a in v] for k,v in groups.items()}
    report['maps']=[ROOT+'/Maps/'+m for m in MAPS]
    out=os.path.join(unreal.Paths.project_saved_dir(),'PerformanceOptimization')
    os.makedirs(out,exist_ok=True)
    with open(os.path.join(out,'runtime_manifest.json'),'w') as f:json.dump(report,f,indent=2)
    print('ARENA_RUNTIME_MANIFEST',json.dumps({k:len(v) for k,v in groups.items()}))
    return report
if __name__=='__main__':build()
