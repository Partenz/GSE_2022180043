"""Build a separate ~15k triangle Arcadion from the repaired game asset."""
import bpy,bmesh,os,sys,ast,math,struct,json,random
from mathutils import Vector
ROOT=os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,ROOT)
from arcadion_geometry import render_reviews,body_only_view,disk_report
OUT=os.path.join(ROOT,'LowPoly');os.makedirs(OUT,exist_ok=True)
# Reuse only the audited export/cleanup function definitions, without running its generator.
source=open(os.path.join(ROOT,'create_game_asset.py'),encoding='utf-8').read()
module=ast.parse(source)
needed={'activate','count','simplify','triangulate','clean_degenerate','prepare_uv','export_asset'}
exec(compile(ast.Module(body=[n for n in module.body if isinstance(n,ast.FunctionDef) and n.name in needed],type_ignores=[]),'<shared asset helpers>','exec'))
bpy.ops.wm.open_mainfile(filepath=os.path.join(ROOT,'GameReady','Arcadion_GameReady.blend'))
original=bpy.data.objects['Arcadion_LOD0'];original_tris=count(original)
activate(original)
bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.mesh.separate(type='MATERIAL');bpy.ops.object.mode_set(mode='OBJECT')
parts=[o for o in bpy.context.scene.objects if o.type=='MESH'];report=[]
for o in parts:
    mat=o.data.materials[0].name
    before=count(o)
    if mat.startswith('Dragon scale'):
        bm=bmesh.new();bm.from_mesh(o.data)
        pending=set(bm.verts);groups=[]
        while pending:
            stack=[next(iter(pending))];group=set()
            while stack:
                v=stack.pop()
                if v in group:continue
                group.add(v);stack.extend(e.other_vert(v) for e in v.link_edges if e.other_vert(v) not in group)
            pending-=group;groups.append(group)
        groups.sort(key=lambda g:tuple(sum(v.co[i] for v in g)/len(g) for i in range(3)))
        remove=[]
        for i,g in enumerate(groups):
            c=sum((v.co for v in g),Vector())/len(g)
            foot=abs(c.x)>2.3 and c.z<3.3
            if i%(3 if foot else 7)!=0:remove.extend(g)
        bmesh.ops.delete(bm,geom=remove,context='VERTS');bm.to_mesh(o.data);bm.free()
        # Keep retained scales intact; avoid collapsing them into narrow shards.
    elif mat.startswith('Wing membrane'):simplify(o,1100)
    elif mat.startswith('Obsidian crimson'):simplify(o,4800)
    else:simplify(o,max(120,int(before*.42)))
    triangulate(o)
    report.append({'material':mat,'before':before,'after':count(o)})
# Fit the overall budget without reducing wing topology a second time.
total=sum(count(o) for o in parts)
if total>15000:
    core=[o for o in parts if not o.data.materials[0].name.startswith(('Wing membrane','Dragon scale'))]
    wings=total-sum(count(o) for o in core)
    ratio=(15000-wings)/sum(count(o) for o in core)
    for o in core:simplify(o,int(count(o)*ratio));triangulate(o)
# Fit intact scales to the simplified skin so surface movement cannot bury them.
from mathutils.bvhtree import BVHTree
skin=next(o for o in parts if o.data.materials[0].name.startswith('Obsidian crimson'))
tree=BVHTree.FromObject(skin,bpy.context.evaluated_depsgraph_get())
for part in parts:
    if not part.data.materials[0].name.startswith('Dragon scale'):continue
    bm=bmesh.new();bm.from_mesh(part.data)
    for v in bm.verts:
        hit,n,_,distance=tree.find_nearest(v.co)
        if distance<.38:v.co=hit+n*(.065 if len(v.link_edges)>4 else .012)
    bm.to_mesh(part.data);bm.free();part.data.update()
# Verify each simplified wing remains a connected disk with one closed perimeter.
wing=next(o for o in parts if o.data.materials[0].name.startswith('Wing membrane'))
bm=bmesh.new();bm.from_mesh(wing.data);pending=set(bm.verts);wing_reports=[]
while pending:
    stack=[next(iter(pending))];group=set()
    while stack:
        v=stack.pop()
        if v in group:continue
        group.add(v);stack.extend(e.other_vert(v) for e in v.link_edges if e.other_vert(v) not in group)
    pending-=group;vertices=list(group);index={v:i for i,v in enumerate(vertices)}
    faces={f for v in group for f in v.link_faces}
    wing_reports.append(disk_report([v.co for v in vertices],[[index[v] for v in f.verts] for f in faces]))
bm.free();assert len(wing_reports)==2
bpy.ops.object.select_all(action='SELECT');bpy.context.view_layer.objects.active=original;bpy.ops.object.join();o=bpy.context.object;o.name='Arcadion_LowPoly'
clean_degenerate(o);prepare_uv(o)
stats={'source_triangles':original_tris,'coordinate_system':'Right-handed Y-up, front +Z, metres','wing_topology':wing_reports,'material_reduction':report,'lods':{}}
export_asset(o,'Arcadion_LowPoly')
assert len(bpy.data.objects)==1 and not bpy.data.cameras and not bpy.data.lights
body_only_view();bpy.context.preferences.filepaths.save_version=0
for t in list(bpy.data.texts):bpy.data.texts.remove(t)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT,'Arcadion_LowPoly.blend'))
with open(os.path.join(OUT,'asset_stats.json'),'w',encoding='utf-8') as f:json.dump(stats,f,indent=2)
render_reviews(OUT,[('Arcadion_LowPoly_Preview.png',(48,-61,36),(0,4,8),62,(1500,1100)),('Arcadion_LowPoly_Feet.png',(14,-19,8),(4.45,-5.8,1.1),8.7,(1000,800)),('Arcadion_LowPoly_Head.png',(17,-26,14),(0,-10.6,11),11,(1000,800))])
print('LOW_POLY_COMPLETE',json.dumps(stats))
