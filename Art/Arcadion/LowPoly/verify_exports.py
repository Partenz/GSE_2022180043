"""Independent verification of runtime binary, GLB accessors and OBJ face counts."""
import json, math, os, struct, subprocess
from collections import Counter, defaultdict
from pathlib import Path
root=Path(__file__).resolve().parent
os.chdir(root)
report={}
def accessor_values(doc,blob,index):
    a=doc['accessors'][index];v=doc['bufferViews'][a['bufferView']]
    types={5123:'H',5125:'I',5126:'f'};sizes={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}
    fmt='<'+types[a['componentType']]*sizes[a['type']];width=struct.calcsize(fmt)
    offset=v.get('byteOffset',0)+a.get('byteOffset',0);stride=v.get('byteStride',width)
    return [struct.unpack_from(fmt,blob,offset+i*stride) for i in range(a['count'])]
def check_wing_disks(doc,blob):
    positions=[];faces=[];weld={}
    for m in doc['meshes']:
        for p in m['primitives']:
            if not doc['materials'][p['material']].get('name','').startswith('Wing membrane'):continue
            assert doc['materials'][p['material']].get('doubleSided',False)
            coords=accessor_values(doc,blob,p['attributes']['POSITION'])
            local=[]
            for xyz in coords:
                key=tuple(round(x,5) for x in xyz)
                if key not in weld:weld[key]=len(positions);positions.append(key)
                local.append(weld[key])
            indices=[i[0] for i in accessor_values(doc,blob,p['indices'])]
            faces.extend(tuple(local[i] for i in indices[j:j+3]) for j in range(0,len(indices),3))
    adjacency=defaultdict(set);edges=Counter()
    for f in faces:
        for a,b in zip(f,f[1:]+f[:1]):
            adjacency[a].add(b);adjacency[b].add(a);edges[tuple(sorted((a,b)))]+=1
    assert all(n in [1,2] for n in edges.values())
    pending=set(adjacency);components=[]
    while pending:
        stack=[next(iter(pending))];group=set()
        while stack:
            i=stack.pop()
            if i in group:continue
            group.add(i);stack.extend(adjacency[i]-group)
        pending-=group;components.append(group)
    assert len(components)==2,('Disconnected wing sections',len(components))
    result=[]
    for group in components:
        es=[e for e in edges if e[0] in group];fs=[f for f in faces if f[0] in group]
        boundary=[e for e in es if edges[e]==1]
        assert len(group)-len(es)+len(fs)==1
        assert len(fs)>0 and len(boundary)>0
        degrees=Counter(i for e in boundary for i in e);assert all(d==2 for d in degrees.values())
        result.append({'vertices':len(group),'triangles':len(fs),'boundary_edges':len(boundary),'continuous_disk':True})
    return result
for name in ['Arcadion_LowPoly']:
    data=(root/(name+'.arcmesh')).read_bytes()
    magic,version,nv,ni,stride=struct.unpack_from('<8s4I',data)
    assert magic==b'ARCADM01' and version==1 and stride==52 and ni%3==0
    assert len(data)==24+nv*stride+ni*4
    vertices=list(struct.iter_unpack('<13f',data[24:24+nv*stride]))
    indices=struct.unpack_from('<%dI'%ni,data,24+nv*stride)
    assert max(indices)<nv
    assert all(math.isfinite(v) for row in vertices for v in row)
    assert all(.99<sum(n*n for n in row[3:6])<1.01 for row in vertices)
    assert all(row[12]>=0 for row in vertices)
    obj_faces=sum(line.startswith('f ') for line in (root/(name+'.obj')).read_text().splitlines())
    assert obj_faces==ni//3
    glb=(root/(name+'.glb')).read_bytes()
    assert struct.unpack_from('<3I',glb)==(0x46546c67,2,len(glb))
    jsonlen,kind=struct.unpack_from('<2I',glb,12);assert kind==0x4e4f534a
    doc=json.loads(glb[20:20+jsonlen]);binstart=20+jsonlen
    assert not doc.get('cameras') and len(doc['nodes'])==1 and len(doc['meshes'])==1
    assert not doc.get('extensions',{}).get('KHR_lights_punctual')
    binlen,binkind=struct.unpack_from('<2I',glb,binstart);assert binkind==0x004e4942
    blob=glb[binstart+8:binstart+8+binlen]
    normal_count=0;glb_triangles=0
    for mesh in doc['meshes']:
        for primitive in mesh['primitives']:
            assert primitive.get('mode',4)==4
            glb_triangles+=doc['accessors'][primitive['indices']]['count']//3
            accessor=doc['accessors'][primitive['attributes']['NORMAL']]
            assert accessor['componentType']==5126 and accessor['type']=='VEC3'
            view=doc['bufferViews'][accessor['bufferView']]
            offset=view.get('byteOffset',0)+accessor.get('byteOffset',0)
            step=view.get('byteStride',12)
            for i in range(accessor['count']):
                normal=struct.unpack_from('<3f',blob,offset+i*step)
                assert all(math.isfinite(x) for x in normal)
                assert .98<sum(x*x for x in normal)<1.02,(name,i,normal)
            normal_count+=accessor['count']
    assert glb_triangles==ni//3,(glb_triangles,ni//3)
    cpp=subprocess.run([str(root.parent/'GameReady'/'check_loader.exe'),name+'.arcmesh'],capture_output=True,text=True)
    assert cpp.returncode==0,cpp.stderr
    bad=subprocess.run([str(root.parent/'GameReady'/'check_loader.exe'),name+'.obj'],capture_output=True,text=True)
    assert bad.returncode==1 and 'Bad arcmesh magic' in bad.stderr
    wings=check_wing_disks(doc,blob)
    report[name]={'triangles':ni//3,'runtime_vertices':nv,'cpp_loader':cpp.stdout.strip(),'glb_triangles':glb_triangles,'glb_normals_checked':normal_count,'obj_faces':obj_faces,'invalid_format_rejected':True,'body_only':True,'wing_topology':wings,'all_checks_passed':True}
(root/'export_validation.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps(report,indent=2))
