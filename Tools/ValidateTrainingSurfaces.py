"""Inspect the generated training finish through Unreal APIs, with PIE stopped.
Checks the original actors against this pass's saved baseline, when available.
Run after CreateTrainingCenter.py and the reflection-capture build commandlet.
"""
import json,os,re,sys
import unreal
P=unreal.Paths.project_dir()
sys.path.insert(0,os.path.join(P,'Tools'))
from RepairStrictVisualAssets import require_editor_idle
OUT=os.path.join(P,'Saved/TrainingSurfacePolish')

def validate():
    require_editor_idle()
    world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    assert world.get_name()=='L_TrainingCenter',world.get_path_name()
    actors=list(unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors())
    owned=[a for a in actors if a.get_actor_label().startswith('TC_')]
    labels=[a.get_actor_label() for a in owned];assert len(labels)==len(set(labels))
    batches=[a for a in owned if isinstance(a,unreal.ArenaDecorationBatch)]
    counts={}
    for a in batches:
        c=a.get_editor_property('instances')
        assert c.get_collision_enabled()==unreal.CollisionEnabled.NO_COLLISION,a.get_actor_label()
        assert not a.is_actor_tick_enabled() and not a.get_editor_property('replicates')
        counts[a.get_actor_label()]=c.get_instance_count()
    lights=[a.get_component_by_class(unreal.RectLightComponent) for a in owned if isinstance(a,unreal.RectLight)]
    assert len(lights)==6
    for c in lights:
        assert not c.get_editor_property('cast_shadows')
        assert c.get_editor_property('attenuation_radius')<=1200
        assert c.get_editor_property('max_draw_distance')>0
    probes=[a for a in owned if isinstance(a,unreal.BoxReflectionCapture)]
    assert len(probes)==1 and not probes[0].capture_component.get_editor_property('runtime_capture')
    build_data=unreal.load_asset('/Game/Arena/Maps/L_TrainingCenter_BuiltData')
    assert build_data,'Build Reflection Captures in the editor and save before validation'
    mel=unreal.MaterialEditingLibrary
    master=unreal.load_asset('/Game/Arena/Training/Materials/M_TrainingSurface')
    assert master and not master.get_editor_property('tangent_space_normal')
    for prop in (unreal.MaterialProperty.MP_BASE_COLOR,unreal.MaterialProperty.MP_NORMAL,unreal.MaterialProperty.MP_ROUGHNESS,unreal.MaterialProperty.MP_METALLIC):
        assert mel.get_material_property_input_node(master,prop),str(prop)
    instances={}
    for key in ('Floor','Dark','Alloy','Rubber'):
        mat=unreal.load_asset('/Game/Arena/Training/Materials/MI_Training'+key)
        assert mat and mat.get_editor_property('parent')==master
        instances[key]={str(k):mel.get_material_instance_scalar_parameter_value(mat,k) for k in mel.get_scalar_parameter_names(master)}
    # Transform strings from the older baseline include an allocation address.
    # Strip only that address; preserve every coordinate and collision value.
    baseline_path=os.path.join(OUT,'gameplay_before.json')
    preserved=None
    if os.path.isfile(baseline_path):
        baseline=json.load(open(baseline_path));current={a.get_actor_label():a for a in owned}
        for label,entry in baseline.items():
            a=current[label]
            assert a.get_class().get_name()==entry['class'],label
            assert re.sub(r'0x[0-9A-Fa-f]+','ADDRESS',str(a.get_actor_transform()))==re.sub(r'0x[0-9A-Fa-f]+','ADDRESS',entry['transform']),label
            collision=[[c.get_name(),str(c.get_collision_enabled()),str(c.get_collision_profile_name()),c.get_editor_property('generate_overlap_events')] for c in a.get_components_by_class(unreal.PrimitiveComponent)]
            assert collision==entry['collision'],label
        preserved=len(baseline)
    report={'owned_actors':len(owned),'instances':counts,'total_instances':sum(counts.values()),'bounded_unshadowed_lights':len(lights),'static_reflection_captures':len(probes),'reflection_build_data':build_data.get_path_name(),'original_actors_preserved':preserved,'material_parameters':instances}
    os.makedirs(OUT,exist_ok=True)
    json.dump(report,open(os.path.join(OUT,'surface_assets.json'),'w'),indent=2)
    print('TRAINING_SURFACES_VERIFIED',report)
    return report
if __name__=='__main__':validate()
