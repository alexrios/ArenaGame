"""World-space PBR surfaces for the solo training center. Run through Unreal Python.
One parameterized master and four instances; no texture downloads or shared-material edits.
The procedural groove normal and fine machining fade with the pixel footprint.
"""
import unreal
from RepairVisualPresentation import expression, constant, vector, connect
EAL=unreal.EditorAssetLibrary
MEL=unreal.MaterialEditingLibrary
TOOLS=unreal.AssetToolsHelpers.get_asset_tools()
DEST='/Game/Arena/Training/Materials'

def materials():
    name='M_TrainingSurface';package=DEST+'/'+name
    mat=unreal.load_asset(package) if EAL.does_asset_exist(package) else TOOLS.create_asset(name,DEST,unreal.Material,unreal.MaterialFactoryNew())
    assert mat
    MEL.delete_all_material_expressions(mat)
    mat.set_editor_property('tangent_space_normal',False)
    MEL.set_material_usage(mat,unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    MEL.set_material_usage(mat,unreal.MaterialUsage.MATUSAGE_NANITE)
    def scalar(name,value):
        node=expression(mat,unreal.MaterialExpressionScalarParameter)
        node.set_editor_property('parameter_name',name);node.set_editor_property('default_value',value)
        return node
    tint=expression(mat,unreal.MaterialExpressionVectorParameter)
    tint.set_editor_property('parameter_name','Tint');tint.set_editor_property('default_value',unreal.LinearColor(.12,.16,.20,1))
    pos=expression(mat,unreal.MaterialExpressionWorldPosition)
    normal=expression(mat,unreal.MaterialExpressionVertexNormalWS)
    tile=scalar('TileSize',200);depth=scalar('GrooveDepth',.30);detail=scalar('DetailStrength',1)
    def custom(code,inputs,kind):
        node=expression(mat,unreal.MaterialExpressionCustom)
        entries=[]
        for name,source in inputs.items():
            entry=unreal.CustomInput();entry.set_editor_property('input_name',name);entries.append(entry)
        node.set_editor_property('inputs',entries);node.set_editor_property('output_type',kind);node.set_editor_property('code',code)
        for name,source in inputs.items():connect(source,'',node,name)
        return node
    surface=custom('''
float3 n=normalize(N), a=abs(n);
float3 u=a.z>=a.x && a.z>=a.y ? float3(1,0,0) : a.x>a.y ? float3(0,1,0) : float3(1,0,0);
float3 v=a.z>=a.x && a.z>=a.y ? float3(0,1,0) : float3(0,0,1);
float2 uv=float2(dot(P,u),dot(P,v));
float2 q=(frac(uv/max(Tile,10.0)+0.5)-0.5)*max(Tile,10.0);
float2 d=abs(q);
float footprint=max(length(ddx(uv)),length(ddy(uv)));
float aa=max(0.65,footprint);
float seam=smoothstep(1.4-aa,1.4+aa,min(d.x,d.y));
float t=saturate((min(d.x,d.y)-0.7)/3.5);
float slope=Depth*6.0*t*(1.0-t)/3.5*(1.0-smoothstep(1.0,6.0,footprint));
float3 groove=d.x<d.y ? u*sign(q.x) : v*sign(q.y);
float micro=sin(uv.y*3.14159265)*0.018*Detail*(1.0-smoothstep(0.35,1.5,footprint));
return float4(normalize(n-groove*slope-v*micro),seam);
''',{'P':pos,'N':normal,'Tile':tile,'Depth':depth,'Detail':detail},unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    norm=expression(mat,unreal.MaterialExpressionComponentMask)
    norm.set_editor_property('r',True);norm.set_editor_property('g',True);norm.set_editor_property('b',True);norm.set_editor_property('a',False)
    connect(surface,'',norm,'');MEL.connect_material_property(norm,'',unreal.MaterialProperty.MP_NORMAL)
    mask=expression(mat,unreal.MaterialExpressionComponentMask)
    for channel in ('r','g','b'):mask.set_editor_property(channel,False)
    mask.set_editor_property('a',True);connect(surface,'',mask,'')
    shade=custom('''
float3 a=abs(N);float2 uv=a.z>=a.x && a.z>=a.y ? P.xy : a.x>a.y ? P.yz : P.xz;
float2 cell=floor(uv/max(Tile,10.0));
float variation=frac(sin(dot(cell,float2(12.9898,78.233)))*43758.5453);
return lerp(0.24,0.94+variation*0.12,Seam);
''',{'P':pos,'N':normal,'Tile':tile,'Seam':mask},unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    base=expression(mat,unreal.MaterialExpressionMultiply);connect(tint,'',base,'A');connect(shade,'',base,'B')
    MEL.connect_material_property(base,'',unreal.MaterialProperty.MP_BASE_COLOR)
    rough=custom('''
float3 a=abs(N);float2 uv=a.z>=a.x && a.z>=a.y ? P.xy : a.x>a.y ? P.yz : P.xz;
float footprint=max(length(ddx(uv)),length(ddy(uv)));
float fine=sin(uv.y*3.14159265)*0.055*Detail*(1.0-smoothstep(0.35,1.5,footprint));
return clamp(Rough+fine+(1.0-Seam)*0.16,0.12,0.95);
''',{'P':pos,'N':normal,'Seam':mask,'Rough':scalar('Roughness',.5),'Detail':detail},unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    MEL.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(scalar('Metallic',.45),'',unreal.MaterialProperty.MP_METALLIC)
    MEL.layout_material_expressions(mat);MEL.recompile_material(mat);assert EAL.save_loaded_asset(mat)
    result={}
    specs={
        'Floor':((.16,.19,.22),.32,.52,200,.36,.7),
        'Dark':((.032,.049,.068),.5,.44,300,.26,.5),
        'Alloy':((.38,.43,.48),.72,.32,800,.10,1),
        'Rubber':((.022,.029,.035),0,.86,80,.08,.3)}
    for key,(color,metal,roughness,size,groove,strength) in specs.items():
        name='MI_Training'+key;package=DEST+'/'+name
        instance=unreal.load_asset(package) if EAL.does_asset_exist(package) else TOOLS.create_asset(name,DEST,unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
        assert instance
        MEL.set_material_instance_parent(instance,mat)
        MEL.set_material_instance_vector_parameter_value(instance,'Tint',unreal.LinearColor(*color,1))
        for parameter,value in [('Metallic',metal),('Roughness',roughness),('TileSize',size),('GrooveDepth',groove),('DetailStrength',strength)]:
            MEL.set_material_instance_scalar_parameter_value(instance,parameter,value)
            assert abs(MEL.get_material_instance_scalar_parameter_value(instance,parameter)-value)<.0001,parameter
        MEL.update_material_instance(instance);assert EAL.save_loaded_asset(instance)
        result[key]=instance
    result['Warm']=unreal.load_asset('/Game/Arena/Modern/Materials/M_WarmFixture');assert result['Warm']
    return result
