"""Fit sparse skeletal deformation to existing OpenArena MD3 animation, without replacing its mesh.
Requires numpy. Output glTF has one skin, no morphs, and independent lower/upper tracks.
"""
import sys, os, json, struct, argparse
import numpy as np
from md3_lib import read_md3, parse_animation_cfg, axis_to_quat
from md3_to_gltf import GltfBuilder, COMPONENT_FLOAT, TARGET_ARRAY_BUFFER
def nnls(A,b):
    best=np.zeros(A.shape[1]);score=float('inf')
    for mask in range(1,1<<A.shape[1]):
        ids=[i for i in range(A.shape[1]) if mask&(1<<i)]
        a=A[:,ids];count=len(ids)
        # Solve the simplex constraint exactly instead of renormalizing NNLS.
        gram=a.T@a;rhs=a.T@b
        system=np.block([[gram,np.ones((count,1))],[np.ones((1,count)),np.zeros((1,1))]])
        w=np.linalg.lstsq(system,np.r_[rhs,1.0],rcond=None)[0][:count]
        if np.any(w<0):continue
        error=np.sum((A[:,ids]@w-b)**2)
        if error<score:best[:]=0;best[ids]=w;score=error
    return best,score

def quat(M): return np.asarray(axis_to_quat(M.tolist()))

parser=argparse.ArgumentParser();parser.add_argument('project');parser.add_argument('--model',default='sarge');parser.add_argument('--output');parser.add_argument('--lower-bones',type=int,default=24);parser.add_argument('--upper-bones',type=int,default=28);parser.add_argument('--residual-bones',type=int,default=12)
args=parser.parse_args();ROOT=args.project;MODEL=args.model.lower();NAME=MODEL.capitalize()
assert MODEL.replace('_','').isalnum(),MODEL
OUT=args.output or os.path.join(ROOT,'Saved','ModernizationRoster',NAME);os.makedirs(OUT,exist_ok=True)
SRC=os.path.join(ROOT,'Saved','OpenArena','assets','models','players',MODEL)
parts={p:read_md3(os.path.join(SRC,p+'.md3')) for p in ['lower','upper','head']}
anims=parse_animation_cfg(os.path.join(SRC,'animation.cfg'))['anims']
rest_ids={'lower':anims['LEGS_IDLE']['first'],'upper':anims['TORSO_STAND']['first'],'head':0}
C=np.array([[1,0,0],[0,0,1],[0,-1,0]],dtype=float); S=.03125

def mat(tag,unit_scale=True):
    # Source tags contain bogus torso/weapon scale on several models. The
    # repaired runtime uses unit attachments; genuine chibi head scale is baked.
    M=np.eye(4);R=np.array(tag['axis']).T
    u,_,vh=np.linalg.svd(R);R=u@vh
    assert np.linalg.det(R)>0,'Reflected attachment frame'
    M[:3,:3]=R;M[:3,3]=tag['origin'];return M

head_vertices=np.concatenate([np.asarray(s['frame_verts'][0]) for s in parts['head']['surfaces']])
head_raw_scale=float(np.linalg.norm(np.asarray(parts['upper']['tags_by_frame'][rest_ids['upper']]['tag_head']['axis']),axis=1).mean())
head_diagonal=float(np.linalg.norm(np.ptp(head_vertices,axis=0))*3.125)
head_scale=head_raw_scale if head_diagonal*head_raw_scale<=90 else 1.0
single_body=not parts['upper']['surfaces']

def positions(part):
    return np.concatenate([np.asarray(s['frame_verts']) for s in parts[part]['surfaces']],axis=1)

def fit(part,k):
    if not parts[part]['surfaces']:
        return np.empty((0,3)),np.empty((0,3)),[],np.empty((0,4),dtype=int),np.empty((0,4)),{'bones':0,'vertices':0,'rms_cm':0,'p95_cm':0,'max_cm':0}
    target=positions(part);rest=target[rest_ids[part]];n=len(rest)
    k=min(k,n)
    assert k>=4 and args.residual_bones>=0,'Use at least four base bones for a non-empty part'
    centers=[rest[0]]
    for _ in range(1,k):
        d=np.min(np.sum((rest[:,None]-np.array(centers)[None])**2,axis=2),axis=1); centers.append(rest[np.argmax(d)])
    labels=np.argmin(np.sum((rest[:,None]-np.array(centers)[None])**2,axis=2),axis=1)
    for iteration in range(12):
        transforms=[];errors=[];centroids=[]
        for i in range(k):
            ids=np.flatnonzero(labels==i)
            if len(ids)==0: ids=np.argsort(np.sum((rest-np.array(centers)[i])**2,axis=1))[:3]
            a=rest[ids];q=target[:,ids];ac=a.mean(0);qc=q.mean(1)
            H=np.einsum('vi,fvj->fij',a-ac,q-qc[:,None])
            u,_,vh=np.linalg.svd(H);r=vh.transpose(0,2,1)@u.transpose(0,2,1)
            bad=np.linalg.det(r)<0;vh[bad,-1]*=-1;r=vh.transpose(0,2,1)@u.transpose(0,2,1)
            t=qc-np.einsum('fij,j->fi',r,ac)
            pred=np.einsum('fij,vj->fvi',r,rest)+t[:,None]
            transforms.append((r,t));errors.append(np.mean(np.sum((pred-target)**2,axis=2),axis=0)+0.05*np.max(np.sum((pred-target)**2,axis=2),axis=0));centroids.append(ac)
        err=np.array(errors).T
        labels=err.argmin(1);centers=centroids
    # Preserve the exact authored idle pose, including rank-deficient clusters.
    for r,t in transforms:r[rest_ids[part]]=np.eye(3);t[rest_ids[part]]=0
    pred=np.stack([np.einsum('fij,vj->fvi',r,rest)+t[:,None] for r,t in transforms],axis=2)
    # Small cloth/tail details may have independent translation that rigid clusters
    # cannot represent. Add a bounded set of residual tracks without adding vertices.
    for _ in range(args.residual_bones):
        sq=np.sum((pred-target[:,:,None])**2,axis=3)
        cost=np.mean(sq,axis=0)+.05*np.max(sq,axis=0)
        best=cost.argmin(1)
        worst=np.max(sq,axis=0)[np.arange(n),best]
        v=int(np.argmax(worst))
        if worst[v]<(2/3.125)**2:break
        r=np.repeat(np.eye(3)[None],len(target),axis=0);t=target[:,v]-rest[v]
        transforms.append((r,t));centers.append(rest[v])
        extra=rest[None]+t[:,None]
        pred=np.concatenate([pred,extra[:,:,None]],axis=2)
    k=len(transforms)
    sq=np.sum((pred-target[:,:,None])**2,axis=3)
    err=np.mean(sq,axis=0)+.05*np.max(sq,axis=0)
    ids=np.argsort(err,axis=1)[:,:4];weights=np.zeros((n,4))
    reconstructed=np.zeros_like(target)
    for v in range(n):
        A=pred[:,v,ids[v],:].transpose(0,2,1).reshape(-1,4)
        # A convex combination limits each vertex to four influences.
        w,_=nnls(A,target[:,v].reshape(-1))
        assert np.isfinite(w).all() and abs(w.sum()-1)<1e-6
        weights[v]=w;reconstructed[:,v]=np.einsum('fbi,b->fi',pred[:,v,ids[v]],w)
    error=np.linalg.norm(reconstructed-target,axis=2)*3.125
    report={'bones':k,'vertices':n,'rms_cm':float(np.sqrt(np.mean(error**2))),'p95_cm':float(np.percentile(error,95)),'max_cm':float(error.max())}
    peak=np.unravel_index(np.argmax(error),error.shape)
    report['worst_frame']=int(peak[0]);report['worst_vertex']=int(peak[1])
    report['animations']={}
    for name,a in anims.items():
        if not (name.startswith('BOTH_') or name.startswith('LEGS_' if part=='lower' else 'TORSO_')):continue
        clip=error[a['first']:a['first']+abs(a['num'])]
        if clip.size:report['animations'][name]={'rms_cm':float(np.sqrt(np.mean(clip**2))),'p95_cm':float(np.percentile(clip,95)),'max_cm':float(clip.max())}
    print(part,json.dumps(report),flush=True)
    return rest,np.asarray(centers),transforms,ids,weights,report

fits={p:fit(p,args.lower_bones if p=='lower' else args.upper_bones) for p in ['lower','upper']}
b=GltfBuilder();nodes=[{'name':NAME+'Mesh','mesh':0,'skin':0},{'name':'root','children':[]}];joint_nodes=[1];binds=[np.eye(4)];bone_info=[]

def add_bone(name,parent,bind,track=None,kind=None):
    node_index=len(nodes);parent_index=joint_nodes[parent]
    local=np.linalg.inv(binds[parent])@bind
    node={'name':name,'translation':(C@local[:3,3]*S).tolist(),'rotation':quat(C@local[:3,:3]@C.T).tolist(),'children':[]}
    nodes.append(node);nodes[parent_index].setdefault('children',[]).append(node_index)
    joint_nodes.append(node_index);binds.append(bind);bone_info.append({'name':name,'parent':parent,'track':track,'kind':kind})
    return len(joint_nodes)-1

LT=mat(parts['lower']['tags_by_frame'][rest_ids['lower']]['tag_torso'])
spine=add_bone('spine_01',0,LT,kind='torso')
part_bones={};lower_aim_bones=[]
for part in ['lower','upper']:
    rest,centers,transforms,ids,weights,_=fits[part];parent=0 if part=='lower' else spine
    part_bones[part]=[]
    for i,c in enumerate(centers):
        local=np.eye(4);local[:3,3]=c;bind=local if part=='lower' else LT@local
        aim_parent=single_body and part=='lower' and c[2]>LT[2,3]-2.0
        if aim_parent:lower_aim_bones.append(i)
        part_bones[part].append(add_bone(('leg_' if part=='lower' else 'body_')+str(i).zfill(2),spine if aim_parent else parent,bind,track=(part,i),kind='deform'))
head_bind=LT@mat(parts['upper']['tags_by_frame'][rest_ids['upper']]['tag_head'])
head=add_bone('head',spine,head_bind,kind='head')
weapon_bind=LT@mat(parts['upper']['tags_by_frame'][rest_ids['upper']]['tag_weapon'],True)
weapon=add_bone('hand_r',spine,weapon_bind,kind='weapon')
primitives=[];materials=[];material_indices={};offsets={}
for part in ['lower','upper','head']:
    local_to_global=np.eye(4) if part=='lower' else LT if part=='upper' else head_bind
    offset=0
    for surf in parts[part]['surfaces']:
        points=np.asarray(surf['frame_verts'][rest_ids[part]])*(head_scale if part=='head' else 1.0)
        global_points=points@local_to_global[:3,:3].T+local_to_global[:3,3]
        pos=(global_points@C.T*S).tolist()
        normals=np.asarray(surf['frame_normals'][rest_ids[part]])@local_to_global[:3,:3].T@C.T
        normals/=np.maximum(np.linalg.norm(normals,axis=1,keepdims=True),1e-8)
        n=len(points)
        if part=='head':joints=[(head,0,0,0)]*n;ws=[(1,0,0,0)]*n
        else:
            ids=fits[part][3][offset:offset+n];ws=fits[part][4][offset:offset+n].tolist();joints=[[part_bones[part][j] for j in row] for row in ids]
        attributes={'POSITION':b.add_vec3f(pos,TARGET_ARRAY_BUFFER,True),'NORMAL':b.add_vec3f(normals.tolist(),TARGET_ARRAY_BUFFER),'TEXCOORD_0':b.add_vec2f(surf['st'],TARGET_ARRAY_BUFFER),'JOINTS_0':b.add_vec4us(joints,TARGET_ARRAY_BUFFER),'WEIGHTS_0':b.add_vec4f(ws,TARGET_ARRAY_BUFFER)}
        key=part+'_'+surf['name']
        if key not in material_indices:
            material_indices[key]=len(materials);materials.append({'name':key})
        primitives.append({'attributes':attributes,'indices':b.add_indices([(a,c,b_) for a,b_,c in surf['tris']]),'material':material_indices[key]})
        offset+=n
# Transform inverse bind matrices into glTF coordinates.
ib=[]
for M in binds:
    G=np.eye(4);G[:3,:3]=C@M[:3,:3]@C.T;G[:3,3]=C@M[:3,3]*S;ib.extend(np.linalg.inv(G).T.reshape(-1).tolist())
ibacc=b.add_accessor(struct.pack('<'+'f'*len(ib),*ib),COMPONENT_FLOAT,'MAT4',len(binds))
animations=[]
for part in ['lower','upper']:
    frames=parts[part]['num_frames'];times=[i/30 for i in range(frames)]
    tacc=b.add_accessor(struct.pack('<'+'f'*frames,*times),COMPONENT_FLOAT,'SCALAR',frames,minmax=([0],[times[-1]]))
    channels=[];samplers=[]
    for j,info in enumerate(bone_info,1):
        kind=info['kind'];track=info['track'];motion=None
        if kind=='torso' and part=='lower':motion=[mat(t['tag_torso']) for t in parts['lower']['tags_by_frame']]
        elif kind in ['head','weapon'] and part=='upper':motion=[mat(t['tag_head' if kind=='head' else 'tag_weapon'],kind=='weapon') for t in parts['upper']['tags_by_frame']]
        elif track and track[0]==part:
            i=track[1];r,t=fits[part][2][i];c=fits[part][1][i];motion=[]
            for f in range(frames):
                M=np.eye(4);M[:3,:3]=r[f];M[:3,3]=r[f]@c+t[f]
                if part=='lower' and i in lower_aim_bones:M=np.linalg.inv(mat(parts['lower']['tags_by_frame'][f]['tag_torso']))@M
                motion.append(M)
        if motion is None:continue
        translation=[];rotation=[]
        for M in motion:
            translation.append((C@M[:3,3]*S).tolist());q=quat(C@M[:3,:3]@C.T)
            if rotation and np.dot(q,rotation[-1])<0:q=-q
            rotation.append(q.tolist())
        for path,acc in [('translation',b.add_vec3f(translation)),('rotation',b.add_vec4f(rotation))]:
            channels.append({'sampler':len(samplers),'target':{'node':joint_nodes[j],'path':path}});samplers.append({'input':tacc,'output':acc,'interpolation':'LINEAR'})
    animations.append({'name':'A_'+NAME+'_'+part.capitalize(),'samplers':samplers,'channels':channels})
gltf={'asset':{'version':'2.0','generator':'ArenaGame skeletal fit'},'scene':0,'scenes':[{'nodes':[0,1]}],'nodes':nodes,'meshes':[{'name':'SK_'+NAME+'_Rig','primitives':primitives}],'materials':materials,'skins':[{'joints':joint_nodes,'skeleton':1,'inverseBindMatrices':ibacc}],'animations':animations,'accessors':b.accessors,'bufferViews':b.buffer_views,'buffers':[{'uri':MODEL+'_rig.bin','byteLength':len(b.bin)}]}
with open(os.path.join(OUT,MODEL+'_rig.gltf'),'w') as f:json.dump(gltf,f)
with open(os.path.join(OUT,MODEL+'_rig.bin'),'wb') as f:f.write(b.bin)
with open(os.path.join(OUT,MODEL+'_rig_report.json'),'w') as f:json.dump({'model':MODEL,'head_scale':head_scale,'single_body':single_body,'lower_aim_bones':lower_aim_bones,'surfaces':{p:[s['name'] for s in parts[p]['surfaces']] for p in parts},'rest_frames':rest_ids,'parts':{p:fits[p][-1] for p in fits},'bones':len(binds),'morphs':0,'bytes':len(b.bin),'anims':anims},f,indent=2)
print('EXPORTED',len(binds),'bones',len(b.bin),'bytes',flush=True)
