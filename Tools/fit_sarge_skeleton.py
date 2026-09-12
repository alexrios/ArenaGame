"""Fit sparse skeletal deformation to existing Sarge MD3 animation, without replacing its mesh.
Requires numpy. Output glTF has one skin, no morphs, and independent lower/upper tracks.
"""
import sys, os, json, struct
import numpy as np
from md3_lib import read_md3, parse_animation_cfg, axis_to_quat
from md3_to_gltf import GltfBuilder, COMPONENT_FLOAT, TARGET_ARRAY_BUFFER
def nnls(A,b):
    best=np.zeros(A.shape[1]);score=float('inf')
    for mask in range(1,1<<A.shape[1]):
        ids=[i for i in range(A.shape[1]) if mask&(1<<i)]
        w=np.linalg.lstsq(A[:,ids],b,rcond=None)[0]
        if np.any(w<0):continue
        error=np.sum((A[:,ids]@w-b)**2)
        if error<score:best[:]=0;best[ids]=w;score=error
    return best,score

def quat(M): return np.asarray(axis_to_quat(M.tolist()))

ROOT=sys.argv[1]; OUT=os.path.join(ROOT,'Saved','Modernization');os.makedirs(OUT,exist_ok=True)
SRC=os.path.join(ROOT,'Saved','OpenArena','assets','models','players','sarge')
parts={p:read_md3(os.path.join(SRC,p+'.md3')) for p in ['lower','upper','head']}
anims=parse_animation_cfg(os.path.join(SRC,'animation.cfg'))['anims']
rest_ids={'lower':anims['LEGS_IDLE']['first'],'upper':anims['TORSO_STAND']['first'],'head':0}
C=np.array([[1,0,0],[0,0,1],[0,-1,0]],dtype=float); S=.03125

def mat(tag,unit_scale=False):
    M=np.eye(4); R=np.array(tag['axis']).T
    if unit_scale:
        u,_,vh=np.linalg.svd(R);R=u@vh
    M[:3,:3]=R;M[:3,3]=tag['origin'];return M

def positions(part):
    return np.concatenate([np.asarray(s['frame_verts']) for s in parts[part]['surfaces']],axis=1)

def fit(part,k):
    target=positions(part);rest=target[rest_ids[part]];n=len(rest)
    centers=[rest[0]]
    for _ in range(1,k):
        d=np.min(np.sum((rest[:,None]-np.array(centers)[None])**2,axis=2),axis=1); centers.append(rest[np.argmax(d)])
    labels=np.argmin(np.sum((rest[:,None]-np.array(centers)[None])**2,axis=2),axis=1)
    for iteration in range(8):
        transforms=[];errors=[];centroids=[]
        for i in range(k):
            ids=np.flatnonzero(labels==i)
            if len(ids)<3: ids=np.argsort(np.sum((rest-np.array(centers)[i])**2,axis=1))[:6]
            a=rest[ids];q=target[:,ids];ac=a.mean(0);qc=q.mean(1)
            H=np.einsum('vi,fvj->fij',a-ac,q-qc[:,None])
            u,_,vh=np.linalg.svd(H);r=vh.transpose(0,2,1)@u.transpose(0,2,1)
            bad=np.linalg.det(r)<0;vh[bad,-1]*=-1;r=vh.transpose(0,2,1)@u.transpose(0,2,1)
            t=qc-np.einsum('fij,j->fi',r,ac)
            pred=np.einsum('fij,vj->fvi',r,rest)+t[:,None]
            transforms.append((r,t));errors.append(np.mean(np.sum((pred-target)**2,axis=2),axis=0));centroids.append(ac)
        err=np.array(errors).T
        labels=err.argmin(1);centers=centroids
    pred=np.stack([np.einsum('fij,vj->fvi',r,rest)+t[:,None] for r,t in transforms],axis=2)
    ids=np.argsort(err,axis=1)[:,:4];weights=np.zeros((n,4))
    reconstructed=np.zeros_like(target)
    for v in range(n):
        A=pred[:,v,ids[v],:].transpose(0,2,1).reshape(-1,4)
        # Strong unit-sum constraint; NNLS limits each vertex to four influences.
        w,_=nnls(np.vstack([A,np.ones((1,4))*1000]),np.r_[target[:,v].reshape(-1),1000]); w/=w.sum()
        weights[v]=w;reconstructed[:,v]=np.einsum('fbi,b->fi',pred[:,v,ids[v]],w)
    error=np.linalg.norm(reconstructed-target,axis=2)*3.125
    report={'bones':k,'vertices':n,'rms_cm':float(np.sqrt(np.mean(error**2))),'p95_cm':float(np.percentile(error,95)),'max_cm':float(error.max())}
    print(part,json.dumps(report),flush=True)
    return rest,np.asarray(centers),transforms,ids,weights,report

fits={p:fit(p,24 if p=='lower' else 28) for p in ['lower','upper']}
b=GltfBuilder();nodes=[{'name':'SargeMesh','mesh':0,'skin':0},{'name':'root','children':[]}];joint_nodes=[1];binds=[np.eye(4)];bone_info=[]

def add_bone(name,parent,bind,track=None,kind=None):
    node_index=len(nodes);parent_index=joint_nodes[parent]
    local=np.linalg.inv(binds[parent])@bind
    node={'name':name,'translation':(C@local[:3,3]*S).tolist(),'rotation':quat(C@local[:3,:3]@C.T).tolist(),'children':[]}
    nodes.append(node);nodes[parent_index].setdefault('children',[]).append(node_index)
    joint_nodes.append(node_index);binds.append(bind);bone_info.append({'name':name,'parent':parent,'track':track,'kind':kind})
    return len(joint_nodes)-1

LT=mat(parts['lower']['tags_by_frame'][rest_ids['lower']]['tag_torso'])
spine=add_bone('spine_01',0,LT,kind='torso')
part_bones={}
for part in ['lower','upper']:
    rest,centers,transforms,ids,weights,_=fits[part];parent=0 if part=='lower' else spine
    part_bones[part]=[]
    for i,c in enumerate(centers):
        local=np.eye(4);local[:3,3]=c;bind=local if part=='lower' else LT@local
        part_bones[part].append(add_bone(('leg_' if part=='lower' else 'body_')+str(i).zfill(2),parent,bind,track=(part,i),kind='deform'))
head_bind=LT@mat(parts['upper']['tags_by_frame'][rest_ids['upper']]['tag_head'])
head=add_bone('head',spine,head_bind,kind='head')
weapon_bind=LT@mat(parts['upper']['tags_by_frame'][rest_ids['upper']]['tag_weapon'],True)
weapon=add_bone('hand_r',spine,weapon_bind,kind='weapon')
primitives=[];materials=[];offsets={}
for part in ['lower','upper','head']:
    local_to_global=np.eye(4) if part=='lower' else LT if part=='upper' else head_bind
    offset=0
    for surf in parts[part]['surfaces']:
        points=np.asarray(surf['frame_verts'][rest_ids[part]])
        global_points=points@local_to_global[:3,:3].T+local_to_global[:3,3]
        pos=(global_points@C.T*S).tolist()
        normals=np.asarray(surf['frame_normals'][rest_ids[part]])@local_to_global[:3,:3].T@C.T
        normals/=np.linalg.norm(normals,axis=1,keepdims=True)
        n=len(points)
        if part=='head':joints=[(head,0,0,0)]*n;ws=[(1,0,0,0)]*n
        else:
            ids=fits[part][3][offset:offset+n];ws=fits[part][4][offset:offset+n].tolist();joints=[[part_bones[part][j] for j in row] for row in ids]
        attributes={'POSITION':b.add_vec3f(pos,TARGET_ARRAY_BUFFER,True),'NORMAL':b.add_vec3f(normals.tolist(),TARGET_ARRAY_BUFFER),'TEXCOORD_0':b.add_vec2f(surf['st'],TARGET_ARRAY_BUFFER),'JOINTS_0':b.add_vec4us(joints,TARGET_ARRAY_BUFFER),'WEIGHTS_0':b.add_vec4f(ws,TARGET_ARRAY_BUFFER)}
        primitives.append({'attributes':attributes,'indices':b.add_indices([(a,c,b_) for a,b_,c in surf['tris']]),'material':len(materials)})
        materials.append({'name':surf['name']});offset+=n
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
                M=np.eye(4);M[:3,:3]=r[f];M[:3,3]=r[f]@c+t[f];motion.append(M)
        if motion is None:continue
        translation=[];rotation=[]
        for M in motion:
            translation.append((C@M[:3,3]*S).tolist());q=quat(C@M[:3,:3]@C.T)
            if rotation and np.dot(q,rotation[-1])<0:q=-q
            rotation.append(q.tolist())
        for path,acc in [('translation',b.add_vec3f(translation)),('rotation',b.add_vec4f(rotation))]:
            channels.append({'sampler':len(samplers),'target':{'node':joint_nodes[j],'path':path}});samplers.append({'input':tacc,'output':acc,'interpolation':'LINEAR'})
    animations.append({'name':'A_Sarge_'+part.capitalize(),'samplers':samplers,'channels':channels})
gltf={'asset':{'version':'2.0','generator':'ArenaGame skeletal fit'},'scene':0,'scenes':[{'nodes':[0,1]}],'nodes':nodes,'meshes':[{'name':'SK_Sarge_Rig','primitives':primitives}],'materials':materials,'skins':[{'joints':joint_nodes,'skeleton':1,'inverseBindMatrices':ibacc}],'animations':animations,'accessors':b.accessors,'bufferViews':b.buffer_views,'buffers':[{'uri':'sarge_rig.bin','byteLength':len(b.bin)}]}
with open(os.path.join(OUT,'sarge_rig.gltf'),'w') as f:json.dump(gltf,f)
with open(os.path.join(OUT,'sarge_rig.bin'),'wb') as f:f.write(b.bin)
with open(os.path.join(OUT,'sarge_rig_report.json'),'w') as f:json.dump({'parts':{p:fits[p][-1] for p in fits},'bones':len(binds),'morphs':0,'bytes':len(b.bin),'anims':anims},f,indent=2)
print('EXPORTED',len(binds),'bones',len(b.bin),'bytes',flush=True)
