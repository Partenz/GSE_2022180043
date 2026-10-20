"""Read back the saved blend, validate geometry, optionally render previews."""
import bpy, os, json, math, sys
from mathutils import Vector
from mathutils.bvhtree import BVHTree
root=os.path.dirname(os.path.abspath(__file__))
bpy.ops.wm.open_mainfile(filepath=os.path.join(root,'Arcadion_HighPoly.blend'))
objects=[o for c in bpy.data.collections if c.name[:2] in ['01','02','03','04','05'] for o in c.objects if o.type=='MESH']
points=[o.matrix_world@Vector(c) for o in objects for c in o.bound_box]
mins=[min(p[i] for p in points) for i in range(3)]
maxs=[max(p[i] for p in points) for i in range(3)]
triangles=0
for o in objects:
    o.data.calc_loop_triangles();triangles+=len(o.data.loop_triangles)
result={'saved_blend_reopened':True,'character_mesh_objects':len(objects),'character_vertices':sum(len(o.data.vertices) for o in objects),'character_polygons':sum(len(o.data.polygons) for o in objects),'character_triangles':triangles,'character_bounds_m':{'min':mins,'max':maxs,'size':[maxs[i]-mins[i] for i in range(3)]},'cranial_horn_objects':len([o for o in objects if o.name.startswith('Cranial horn')]),'all_vertices_finite':all(math.isfinite(c) for o in objects for v in o.data.vertices for c in v.co),'missing_external_images':[i.filepath for i in bpy.data.images if i.source=='FILE' and not i.packed_file and not os.path.exists(bpy.path.abspath(i.filepath))]}
assert result['cranial_horn_objects']==4
assert result['all_vertices_finite']
assert not result['missing_external_images']
assert len(objects)==len(bpy.data.objects)
assert all(o.type=='MESH' for o in bpy.data.objects)
assert not bpy.data.cameras and not bpy.data.lights
assert not any(o.name.startswith('Mouth crease') for o in bpy.data.objects)
body=next(o for o in objects if o.name.startswith('Arcadion • unified'))
bvh=BVHTree.FromPolygons([body.matrix_world@v.co for v in body.data.vertices],[list(p.vertices) for p in body.data.polygons])
attachments=[]
for o in objects:
    if 'attachment_root' not in o:continue
    root_point=o.matrix_world@Vector(o['attachment_root']);closest,normal,_,distance=bvh.find_nearest(root_point)
    signed=(root_point-closest).dot(normal);assert signed<0
    attachments.append({'name':o.name,'signed_distance_m':signed})
assert len(attachments)==25
result['body_only']=True;result['mouth_crease_removed']=True;result['spine_attachments']=attachments
with open(os.path.join(root,'validation.json'),'w',encoding='utf-8') as f:json.dump(result,f,indent=2)
print('VALIDATION',json.dumps(result))
if '--render' in sys.argv:
    sys.path.insert(0,root)
    from arcadion_geometry import render_reviews
    render_reviews(root,[('Arcadion_Beauty.png',(48,-61,36),(0,4,8),62,(1500,1100)),('Arcadion_Head_Detail.png',(22,-29,19),(0,-10,11.5),13,(1200,900))])
