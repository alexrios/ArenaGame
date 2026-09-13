"""Independently decode exported glTF and check serialized skinning against source MD3 frames."""
import os,sys,json,numpy as np
from md3_lib import read_md3
ROOT=sys.argv[1];OUT=os.path.join(ROOT,'Saved/ModernizationRoster')
def matrix(q,t):
    x,y,z,w=q;M=np.eye(4)
    M[:3,:3]=[[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]]
    M[:3,3]=t;return M

def verify(key):
    folder=os.path.join(OUT,key.capitalize());g=json.load(open(os.path.join(folder,key+'_rig.gltf')));report=json.load(open(os.path.join(folder,key+'_rig_report.json')))
    binary=open(os.path.join(folder,key+'_rig.bin'),'rb').read()
    def acc(index):
        a=g['accessors'][index];v=g['bufferViews'][a['bufferView']]
        return np.frombuffer(binary,dtype={5126:'<f4',5123:'<u2',5125:'<u4'}[a['componentType']],count=a['count']*{'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']],offset=v.get('byteOffset',0)+a.get('byteOffset',0)).reshape(a['count'],-1)
    nodes=g['nodes'];joints=g['skins'][0]['joints'];inv=acc(g['skins'][0]['inverseBindMatrices']).reshape(-1,4,4).transpose(0,2,1)
    parent={child:i for i,n in enumerate(nodes) for child in n.get('children',[])}
    primitives=g['meshes'][0]['primitives'];parts={p:read_md3(os.path.join(ROOT,'Saved/OpenArena/assets/models/players',key,p+'.md3')) for p in ('lower','upper','head')}
    C=np.array([[1,0,0],[0,0,1],[0,-1,0]])
    def tag(t):
        M=np.eye(4);u,_,vh=np.linalg.svd(np.asarray(t['axis']).T);M[:3,:3]=u@vh;M[:3,3]=t['origin'];return M
    tracks={}
    for part,anim in zip(('lower','upper'),g['animations']):
        tracks[part]={}
        for channel in anim['channels']:
            sampler=anim['samplers'][channel['sampler']];values=acc(sampler['output'])
            if channel['target']['path']=='rotation':assert np.max(abs(np.linalg.norm(values,axis=1)-1))<1e-5
            tracks[part][channel['target']['node'],channel['target']['path']]=values
    decoded=[]
    for primitive in primitives:
        a=primitive['attributes'];pos=acc(a['POSITION']);weights=acc(a['WEIGHTS_0']);ids=acc(a['JOINTS_0'])
        assert np.isfinite(pos).all() and np.min(weights)>=0 and np.max(abs(weights.sum(1)-1))<1e-5
        assert np.max(ids)<len(joints) and 'targets' not in primitive
        decoded.append((np.c_[pos,np.ones(len(pos))],weights,ids))
    rows={}
    for active in ('lower','upper'):
        errors=[]
        for frame in range(parts[active]['num_frames']):
            frames=dict(report['rest_frames']);frames[active]=frame;local=[matrix(n.get('rotation',[0,0,0,1]),n.get('translation',[0,0,0])) for n in nodes]
            for part in ('lower','upper'):
                data={}
                for (node,path),values in tracks[part].items():data.setdefault(node,{})[path]=values[frames[part]]
                for node,values in data.items():local[node]=matrix(values.get('rotation',nodes[node].get('rotation',[0,0,0,1])),values.get('translation',nodes[node].get('translation',[0,0,0])))
            world={}
            def global_matrix(node):
                if node not in world:world[node]=(global_matrix(parent[node]) if node in parent else np.eye(4))@local[node]
                return world[node]
            skin=np.array([global_matrix(node)@ib for node,ib in zip(joints,inv)])
            torso=tag(parts['lower']['tags_by_frame'][frames['lower']]['tag_torso']);head=torso@tag(parts['upper']['tags_by_frame'][frames['upper']]['tag_head'])
            index=0
            for part in ('lower','upper','head'):
                transform=np.eye(4) if part=='lower' else torso if part=='upper' else head
                for surface in parts[part]['surfaces']:
                    pos,weights,ids=decoded[index];index+=1
                    got=np.einsum('vb,vbij,vj->vi',weights,skin[ids],pos)[:,:3]
                    expected=np.asarray(surface['frame_verts'][frames[part]])*(report['head_scale'] if part=='head' else 1)
                    expected=(expected@transform[:3,:3].T+transform[:3,3])@C.T*.03125
                    error=np.linalg.norm(got-expected,axis=1)*100
                    if part==active:errors.extend(error)
                    if part=='head':assert error.max()<.002,(key,active,frame,'head',error.max())
        if errors:
            p95=float(np.percentile(errors,95));peak=float(max(errors))
            assert p95<=1.001 and peak<=8.001,(key,active,p95,peak)
            assert abs(p95-report['parts'][active]['p95_cm'])<.005,(key,active,p95)
            rows[active]={'p95_cm':p95,'max_cm':peak}
    return {'model':key,'bones':len(joints),'parts':rows,'head_attachment_exact':True,'unit_weights':True}
rows=[verify(key) for key in ['angelyss','major','gargoyle','kyonshi','liz','neko','beret','assassin','smarine','sorceress']]
json.dump(rows,open(os.path.join(OUT,'export_validation.json'),'w'),indent=2)
print('EXPORTED_SKINNING_VERIFIED',len(rows),flush=True)
