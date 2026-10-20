"""Blender 5.2 offline geometry conversion and OpenGL asset export."""
import bpy, bmesh, math, os, json, struct, random, sys
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
from math import pi, sin, cos
ROOT=os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,ROOT)
from arcadion_geometry import wing_surface, disk_report, body_only_view, render_reviews
OUT=os.path.join(ROOT,'GameReady');os.makedirs(OUT,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=os.path.join(ROOT,'Arcadion_HighPoly.blend'))
random.seed(23)
game=bpy.data.collections.new('08 • Game-ready LOD0');bpy.context.scene.collection.children.link(game)
lodcoll=bpy.data.collections.new('09 • Game-ready LOD1 (hidden)');bpy.context.scene.collection.children.link(lodcoll)
source=[o for c in bpy.data.collections if c.name[:2] in ['01','02','03','04','05'] for o in c.objects if o.type=='MESH']
original_tris=0
for o in source:o.data.calc_loop_triangles();original_tris+=len(o.data.loop_triangles)
def activate(o):
    bpy.ops.object.select_all(action='DESELECT');o.hide_set(False);o.select_set(True);bpy.context.view_layer.objects.active=o
def mesh(name,verts,faces,mat,coll=game):
    d=bpy.data.meshes.new(name);d.from_pydata(verts,[],faces);d.update()
    o=bpy.data.objects.new(name,d);coll.objects.link(o)
    mats=mat if isinstance(mat,list) else [mat]
    for m in mats:d.materials.append(m)
    for p in d.polygons:p.use_smooth=True
    return o
def foot_region(v):
    return 2.3<abs(v.co.x)<6.9 and (-7.5<v.co.y<-1.6 or 2.2<v.co.y<8.1)

def count(o):o.data.calc_loop_triangles();return len(o.data.loop_triangles)
def simplify(o,target):
    t=count(o)
    if t<=target:return
    activate(o);m=o.modifiers.new('Offline reduction','DECIMATE');m.ratio=target/t;m.use_collapse_triangulate=True
    bpy.ops.object.modifier_apply(modifier=m.name)
def triangulate(o):
    activate(o);m=o.modifiers.new('Explicit game triangles','TRIANGULATE');bpy.ops.object.modifier_apply(modifier=m.name)
def cat(points,t):
    f=t*(len(points)-1);i=min(int(f),len(points)-2);u=f-i
    a=Vector(points[max(0,i-1)]);b=Vector(points[i]);c=Vector(points[i+1]);d=Vector(points[min(len(points)-1,i+2)])
    return .5*(2*b+(-a+c)*u+(2*a-5*b+4*c-d)*u*u+(-a+3*b-3*c+d)*u*u*u)
def tube(name,points,radii,mat,steps=20,sides=12):
    vv=[];ff=[]
    for i in range(steps+1):
        t=i/steps;p=cat(points,t);direction=(cat(points,min(1,t+.001))-cat(points,max(0,t-.001))).normalized()
        ref=Vector((1,0,0))
        if abs(ref.dot(direction))>.9:ref=Vector((0,1,0))
        u=(ref-direction*ref.dot(direction)).normalized();v=direction.cross(u)
        f=t*(len(radii)-1);k=min(int(f),len(radii)-2);q=f-k
        rx=radii[k][0]*(1-q)+radii[k+1][0]*q;rz=radii[k][1]*(1-q)+radii[k+1][1]*q
        for j in range(sides):vv.append(p+u*rx*cos(2*pi*j/sides)+v*rz*sin(2*pi*j/sides))
    for i in range(steps):
        for j in range(sides):a=i*sides+j;b=i*sides+(j+1)%sides;ff.append((a,b,b+sides,a+sides))
    ff.append(tuple(reversed(range(sides))));ff.append(tuple(steps*sides+j for j in range(sides)))
    return mesh(name,vv,ff,mat)
def sphere(name,pos,scale,mat):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=20,ring_count=12,location=pos)
    o=bpy.context.object;o.name=name;o.scale=scale;o.data.materials.append(mat)
    for c in list(o.users_collection):c.objects.unlink(o)
    game.objects.link(o)
    for p in o.data.polygons:p.use_smooth=True
    return o
skin=bpy.data.materials['Obsidian crimson / pebbled living skin']
bone=bpy.data.materials['Fang and talon / aged bone']
horn=bpy.data.materials['Ancient horn / charred ivory']
plates=[bpy.data.materials['Dragon scale / crimson '+str(i)] for i in range(4)]
objects=[];detail_objects=[]
source_roots=[(o.name,o.matrix_world@Vector(o['attachment_root'])) for o in source if 'attachment_root' in o]
for old in source:
    # Original mitten-shaped feet are cut off, and original claws are replaced.
    if old.name.startswith(('Curved talon','Mouth crease')):continue
    name=old.name
    if name.startswith('Continuous wing membrane'):
        vv,ff=wing_surface(int(old['wing_side']),rings=20,divisions=10,wrinkles=False)
        disk_report(vv,ff)
        o=mesh('LOD0 / '+name,[old.matrix_world@p for p in vv],ff,list(old.data.materials))
        detail_objects.append(o) # Keep the shared seams intact in both LODs.
    elif len(old.data.vertices)%29==0 and len(old.data.polygons)==len(old.data.vertices)//29*29:
        vv=[];ff=[];material_indices=[]
        for k in range(0,len(old.data.vertices),29):
            start=len(vv)
            for j in range(7):vv.append(old.matrix_world@old.data.vertices[k+j].co)
            vv.append(old.matrix_world@old.data.vertices[k+28].co)
            matid=random.choice([0,0,1,2,3])
            for j in range(7):ff.append((start+j,start+(j+1)%7,start+7));material_indices.append(matid)
        o=mesh('LOD0 / '+name,vv,ff,list(old.data.materials))
        for p,idx in zip(o.data.polygons,material_indices):p.material_index=idx
    else:
        o=old.copy();o.data=old.data.copy();game.objects.link(o);o.name='LOD0 / '+name
        activate(o);bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
        if name.startswith('Arcadion • unified'):
            bm=bmesh.new();bm.from_mesh(o.data)
            bmesh.ops.bisect_plane(bm,geom=[v for v in bm.verts if foot_region(v)]+[e for e in bm.edges if all(foot_region(v) for v in e.verts)]+[f for f in bm.faces if all(foot_region(v) for v in f.verts)],dist=.00001,plane_co=(0,0,2.15),plane_no=(0,0,1),clear_inner=True,clear_outer=False)
            boundary=[e for e in bm.edges if e.is_boundary]
            bmesh.ops.holes_fill(bm,edges=boundary,sides=0)
            bm.to_mesh(o.data);bm.free();simplify(o,12500)
        elif name.startswith('Scalloped wing membrane'):simplify(o,500)
        elif name.startswith('Cranial horn'):simplify(o,300)
        elif name.startswith('Dorsal osteoderm'):simplify(o,72)
        elif name.startswith('Wing upper arm'):simplify(o,360)
        elif name.startswith('Wing finger'):simplify(o,160)
        elif name.startswith('Upper fang'):simplify(o,60)
        elif 'eye' in name.lower() or 'pupil' in name.lower():simplify(o,200)
        else:simplify(o,96)
    # Face accents are kept; armor that would extend into the replacement feet is removed.
    if name.startswith('Leg armor'):
        bm=bmesh.new();bm.from_mesh(o.data)
        bmesh.ops.delete(bm,geom=[v for v in bm.verts if v.co.z<3.15],context='VERTS')
        bm.to_mesh(o.data);bm.free()
    objects.append(o)

foot_records=[];foot_layouts=[]
for s in [-1,1]:
    for kind,x,y in [('Fore',s*4.6*55/56.306175231933594,-4.4),('Hind',s*4.5*55/56.306175231933594,5.2)]:
        label=kind+('Left' if s<0 else 'Right');pieces=[];toe_data=[]
        ankle_offset=.85 if kind=='Fore' else -.85
        middle_offset=.15 if kind=='Fore' else -.3
        pieces.append(tube(label+' ankle',[(x,y+(1.55 if kind=='Fore' else -1.4),2.9),(x,y+ankle_offset,2.15),(x,y+middle_offset,1.45),(x,y-.52,.86)],[(.72,.76),(.68,.68),(.72,.64),(.9,.6)],skin))
        pieces.append(sphere(label+' metatarsal pad',(x,y-.5,.81),(1.12,1.08,.55),skin))
        # Three visibly separated, slightly splayed, articulated front digits.
        for j in range(3):
            offset=(j-1)*.82;spread=(j-1)*.45
            start=Vector((x+offset,y-.82,.72))
            knuckle=Vector((x+offset+spread*.4,y-1.48-(.2 if j==1 else 0),.78))
            distal=Vector((x+offset+spread,y-2.27-(.28 if j==1 else 0),.48))
            pts=[start,knuckle,distal]
            pieces.append(tube(label+' toe %d'%j,pts,[(.40,.39),(.35,.34),(.23,.23)],skin,steps=22,sides=14))
            pieces.append(sphere(label+' toe knuckle',knuckle,(.38,.4,.33),skin))
            toe_data.append((pts,distal))
        # Medial hallux is angled inward and forward, rather than another parallel spike.
        pts=[(x-s*.72,y-.32,.77),(x-s*1.35,y-.75,.65),(x-s*1.72,y-1.3,.43)]
        pieces.append(tube(label+' medial hallux',pts,[(.4,.36),(.33,.29),(.22,.2)],skin))
        toe_data.append((pts,Vector(pts[-1])))
        bpy.ops.object.select_all(action='DESELECT')
        for p in pieces:p.select_set(True)
        bpy.context.view_layer.objects.active=pieces[0];bpy.ops.object.join();foot=bpy.context.object
        foot.name=label+' • separated toes and palm';bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
        m=foot.modifiers.new('Fuse foot anatomy','REMESH');m.mode='VOXEL';m.voxel_size=.075;bpy.ops.object.modifier_apply(modifier=m.name)
        m=foot.modifiers.new('Smooth knuckles','SMOOTH');m.factor=.65;m.iterations=3;bpy.ops.object.modifier_apply(modifier=m.name)
        simplify(foot,1050)
        for p in foot.data.polygons:p.use_smooth=True
        objects.append(foot);detail_objects.append(foot)
        for j,(pts,distal) in enumerate(toe_data):
            tangent=(distal-Vector(pts[-2]));tangent.z=0;tangent.normalize()
            # Keratin sheath begins inside the last phalanx, then curves down to the ground.
            clawpts=[distal-tangent*.12+Vector((0,0,.13)),distal+tangent*.26+Vector((0,0,.16)),distal+tangent*.63+Vector((0,0,.04)),distal+tangent*.87+Vector((0,0,-.24))]
            claw=tube(label+' talon %d'%j,clawpts,[(.255,.255),(.22,.25),(.11,.15),(.005,.005)],[horn,bone],steps=16,sides=12)
            for p in claw.data.polygons:p.material_index=0 if p.index//12<11 else 1
            simplify(claw,210);objects.append(claw);detail_objects.append(claw)
        foot_layouts.append((label,kind,x,y,toe_data))
        foot_records.append({'foot':label,'front_digits':3,'medial_digit':1,'claws':4})

# Fuse the replacement ankles into the cut leg ends, removing intersecting caps.
# Merely overlapping them leaves a visible cuff and dark internal surfaces at close range.
body_object=next(o for o in objects if o.name.startswith('LOD0 / Arcadion • unified'))
for foot in [o for o in list(objects) if '• separated toes and palm' in o.name]:
    activate(body_object)
    m=body_object.modifiers.new('Anatomical ankle union','BOOLEAN');m.operation='UNION';m.solver='EXACT';m.object=foot
    bpy.ops.object.modifier_apply(modifier=m.name)
    objects.remove(foot);detail_objects.remove(foot);bpy.data.objects.remove(foot,do_unlink=True)
# Resample and relax only the lower-leg union. Upper-body geometry stays unchanged.
bm=bmesh.new();bm.from_mesh(body_object.data)
edges=[e for e in bm.edges if all(v.co.z<3.25 and foot_region(v) for v in e.verts)]
bmesh.ops.subdivide_edges(bm,edges=edges,cuts=2,use_grid_fill=True)
for iteration in range(18):
    lower=[v for v in bm.verts if 1.28<v.co.z<2.85 and foot_region(v)]
    bmesh.ops.smooth_vert(bm,verts=lower,factor=.42,use_axis_x=True,use_axis_y=True,use_axis_z=True)
bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
bm.to_mesh(body_object.data);bm.free();body_object.data.update()
for p in body_object.data.polygons:p.use_smooth=True

# Low-profile shield scales follow the actual fused skin, including their perimeter.
skin_tree=BVHTree.FromObject(body_object,bpy.context.evaluated_depsgraph_get())
for label,kind,x,y,toe_data in foot_layouts:
    vv=[];ff=[];mids=[];scale_count=0
    def shield(c,n,width,length,forward):
        global scale_count
        n=n.normalized();v=Vector(forward);v=(v-n*v.dot(n)).normalized()
        if v.length<.5:return
        u=v.cross(n).normalized();start=len(vv)
        outline=[(-.65,-.75),(.65,-.75),(1,-.1),(.7,.65),(0,1),(-.7,.65),(-1,-.1)]
        for a,b in outline:
            q=c+u*a*width+v*b*length
            hit,normal,_,distance=skin_tree.find_nearest(q)
            vv.append(hit+normal*.006)
        vv.append(c+n*.065)
        mi=random.choice([0,0,1,2])
        for j in range(7):ff.append((start+j,start+(j+1)%7,start+7));mids.append(mi)
        scale_count+=1
    # Staggered small scales over the metatarsus / instep.
    for row in range(7):
        for col in range(7):
            px=x+(col-3)*.27+(.135 if row%2 else 0)
            py=y-1.15+row*.24
            hit,n,_,d=skin_tree.ray_cast(Vector((px,py,1.65)),Vector((0,0,-1)),3.5)
            if hit is not None and hit.z<1.65 and n.z>.4:shield(hit,n,.17,.17,(0,-1,0))
    # Articulated transverse scutes on each digit; roots stay embedded in skin.
    for pts,distal in toe_data:
        for k in range(6):
            c=cat(pts,.18+k*.135)
            hit,n,_,d=skin_tree.ray_cast(c+Vector((0,0,.6)),Vector((0,0,-1)),2.5)
            if hit is not None:shield(hit,n,.25-k*.018,.145,Vector(pts[-1])-Vector(pts[0]))
    # Rings wrap the ankle and bridge into the existing upper-leg armor.
    for row in range(8):
        z=1.45+row*.23
        center_y=y+((z-1.45)/1.45)*(1.55 if kind=='Fore' else -1.4)
        for col in range(13):
            a=2*pi*(col+.5*(row%2))/13
            radial=Vector((cos(a),sin(a),0));origin=Vector((x,center_y,z))+radial*2.4
            hit,n,_,d=skin_tree.ray_cast(origin,-radial,2.6)
            if hit is not None and abs(hit.x-x)<1.25 and abs(hit.y-center_y)<1.4:
                shield(hit,n,.19,.17,(0,0,-1))
    scutes=mesh(label+' fitted foot scales',vv,ff,plates)
    for face,mi in zip(scutes.data.polygons,mids):face.material_index=mi
    objects.append(scutes);detail_objects.append(scutes)
    next(r for r in foot_records if r['foot']==label).update({'fitted_scales':scale_count,'old_foot_cut_height_m':2.15,'ankle_relax_iterations':18})


# Replace Blender-only procedural graphs with portable constant PBR materials.
# Geometric scales survive export; fine procedural bump does not require a texture dependency.
material_names=[]
for o in objects:
    for m in o.data.materials:
        if m.name in material_names:continue
        material_names.append(m.name)
        p=m.node_tree.nodes.get('Principled BSDF')
        color=tuple(m.diffuse_color);rough=p.inputs['Roughness'].default_value;metal=p.inputs['Metallic'].default_value
        emission=p.inputs['Emission Strength'].default_value if max(p.inputs['Emission Color'].default_value[:3])>0 else 0
        m.node_tree.nodes.clear();out=m.node_tree.nodes.new('ShaderNodeOutputMaterial');p=m.node_tree.nodes.new('ShaderNodeBsdfPrincipled')
        p.inputs['Base Color'].default_value=color;p.inputs['Roughness'].default_value=rough;p.inputs['Metallic'].default_value=metal
        p.inputs['Emission Color'].default_value=color;p.inputs['Emission Strength'].default_value=emission
        m.node_tree.links.new(p.outputs['BSDF'],out.inputs['Surface'])
        m.use_backface_culling=False

# Foot/armor detail is budgeted independently so global reduction cannot erase the toes.
total=sum(count(o) for o in objects)
if total>78000:
    candidates=[o for o in objects if o not in detail_objects]
    remaining=78000-sum(count(o) for o in detail_objects);ratio=remaining/sum(count(o) for o in candidates)
    for o in candidates:simplify(o,max(12,int(count(o)*ratio)))
for o in objects:triangulate(o)
body_surface=BVHTree.FromObject(body_object,bpy.context.evaluated_depsgraph_get())
attachment_checks=[]
for name,root in source_roots:
    closest,normal,_,distance=body_surface.find_nearest(root)
    signed=(root-closest).dot(normal)
    attachment_checks.append({'name':name,'root_world':list(root),'signed_distance_to_skin_m':signed})
    assert signed<.02,('Detached dorsal spine',name,signed)
for o in source:bpy.data.objects.remove(o,do_unlink=True)

# Merge only at export time: one indexed runtime mesh with material colors per vertex.
def join_copy(items,name,coll):
    copies=[]
    for old in items:
        o=old.copy();o.data=old.data.copy();coll.objects.link(o);o.hide_set(False);o.hide_render=False;copies.append(o)
    bpy.ops.object.select_all(action='DESELECT')
    for o in copies:o.select_set(True)
    bpy.context.view_layer.objects.active=copies[0];bpy.ops.object.join();o=bpy.context.object;o.name=name
    bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    return o
lod0=join_copy(objects,'Arcadion_LOD0',game)
wing_parts=[o for o in objects if 'Continuous wing membrane' in o.name]
lod1_core=join_copy([o for o in objects if o not in wing_parts],'LOD1 core',lodcoll)
simplify(lod1_core,28000-sum(count(o) for o in wing_parts));triangulate(lod1_core)
lod1=join_copy([lod1_core]+wing_parts,'Arcadion_LOD1',lodcoll)
bpy.data.objects.remove(lod1_core,do_unlink=True)
for o in objects:bpy.data.objects.remove(o,do_unlink=True)
def clean_degenerate(o):
    bm=bmesh.new();bm.from_mesh(o.data)
    bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=1e-5)
    bmesh.ops.dissolve_degenerate(bm,edges=list(bm.edges),dist=1e-6)
    bad=[f for f in bm.faces if f.calc_area()<1e-6]
    removed=len(bad)
    bmesh.ops.delete(bm,geom=bad,context='FACES_ONLY')
    bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS')
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bm.to_mesh(o.data);bm.free();o.data.validate(verbose=True,clean_customdata=True);o.data.update()
    # At very thin wing seams, opposite adjacent faces can cancel smooth normals.
    # Use the face normal at those corners, then serialize the corrected split normals.
    normals=[n.vector.copy() for n in o.data.corner_normals]
    repaired=0
    for p in o.data.polygons:
        if any(normals[i].length_squared<.5 for i in p.loop_indices):
            p.use_smooth=False;repaired+=1
    o.data.update()
    print('CLEAN',o.name,'removed',removed,'repaired corner normals',repaired,flush=True)
    return removed
removed_degenerate={'Arcadion_LOD0':clean_degenerate(lod0),'Arcadion_LOD1':clean_degenerate(lod1)}
def prepare_uv(o):
    # Explicit overlapping planar coordinates; supplied shaders use vertex colors, not textures.
    for layer in list(o.data.uv_layers):o.data.uv_layers.remove(layer)
    uv=o.data.uv_layers.new(name='PlanarPreviewUV')
    uv.active_render=True;o.data.uv_layers.active_index=0
    for loop in o.data.loops:
        p=o.data.vertices[loop.vertex_index].co;uv.data[loop.index].uv=((p.x+27.5)/55,(p.y+14)/40)
prepare_uv(lod0);prepare_uv(lod1)
stats={'original_character_triangles':original_tris,'feet':foot_records,'coordinate_system':'Right-handed Y-up, front +Z, metre units','removed_degenerate_faces':removed_degenerate,'repairs':{'spine_attachments':attachment_checks,'mouth_crease_removed':True,'saved_scene_body_only':True},'lods':{}}
def export_asset(o,label):
    activate(o);o.data.calc_loop_triangles()
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT,label+'.glb'),export_format='GLB',use_selection=True,export_yup=True,export_apply=True,export_normals=True,export_texcoords=True,export_materials='EXPORT')
    vertices=[];indices=[];cache={};mat_indices=[]
    for tri in o.data.loop_triangles:
        m=o.data.materials[tri.material_index];p=m.node_tree.nodes.get('Principled BSDF');color=tuple(p.inputs['Base Color'].default_value)
        emission=p.inputs['Emission Strength'].default_value
        mat_indices.append(tri.material_index)
        for loopindex in tri.loops:
            loop=o.data.loops[loopindex];pos=o.data.vertices[loop.vertex_index].co;n=o.data.corner_normals[loopindex].vector.normalized();uv=o.data.uv_layers.active.data[loopindex].uv
            if n.length_squared<.5:n=tri.normal.normalized()
            vertex=(pos.x,pos.z,-pos.y,n.x,n.z,-n.y,uv.x,uv.y,*color,emission)
            assert .8<sum(x*x for x in vertex[3:6])<1.2,('Invalid exported normal',vertex)
            key=tuple(round(v,7) for v in vertex)
            if key not in cache:cache[key]=len(vertices);vertices.append(vertex)
            indices.append(cache[key])
    assert all(math.isfinite(v) for vertex in vertices for v in vertex)
    assert len(indices)%3==0 and max(indices)<len(vertices)
    minarea=math.inf;degenerate=0
    for i in range(0,len(indices),3):
        a,b,c=[Vector(vertices[indices[i+j]][:3]) for j in range(3)]
        area=(b-a).cross(c-a).length*.5;minarea=min(minarea,area)
        if area<1e-10:degenerate+=1
    assert degenerate==0,('Degenerate triangles',degenerate)
    path=os.path.join(OUT,label+'.arcmesh')
    with open(path,'wb') as f:
        f.write(struct.pack('<8s4I',b'ARCADM01',1,len(vertices),len(indices),52))
        for vertex in vertices:f.write(struct.pack('<13f',*vertex))
        f.write(struct.pack('<%dI'%len(indices),*indices))
    # Standard OBJ with explicit normals, UVs and constant material definitions.
    with open(os.path.join(OUT,label+'.mtl'),'w',encoding='ascii') as f:
        for i,m in enumerate(o.data.materials):
            p=m.node_tree.nodes.get('Principled BSDF');c=p.inputs['Base Color'].default_value;em=p.inputs['Emission Strength'].default_value
            f.write('newmtl mat_%d\nKd %.6f %.6f %.6f\nKe %.6f %.6f %.6f\nKs 0.15 0.15 0.15\nNs 24\nd 1\n\n'%(i,*c[:3],*[em*v for v in c[:3]]))
    with open(os.path.join(OUT,label+'.obj'),'w',encoding='ascii') as f:
        f.write('# Arcadion; metres; Y-up; front +Z; CCW triangles\nmtllib '+label+'.mtl\n')
        for v in vertices:f.write('v %.7f %.7f %.7f\n'%v[:3])
        for v in vertices:f.write('vt %.7f %.7f\n'%v[6:8])
        for v in vertices:f.write('vn %.7f %.7f %.7f\n'%v[3:6])
        last=-1
        for i in range(0,len(indices),3):
            mat=mat_indices[i//3]
            if mat!=last:f.write('usemtl mat_%d\n'%mat);last=mat
            f.write('f '+' '.join('%d/%d/%d'%(idx+1,idx+1,idx+1) for idx in indices[i:i+3])+'\n')
    # Read back the binary, independent of the Blender mesh representation.
    with open(path,'rb') as f:
        magic,version,nv,ni,stride=struct.unpack('<8s4I',f.read(24));payload=f.read()
    assert magic==b'ARCADM01' and version==1 and stride==52
    assert len(payload)==nv*stride+ni*4
    stats['lods'][label]={'triangles':len(indices)//3,'gpu_vertices_with_normal_material_splits':len(vertices),'indices':len(indices),'binary_bytes':os.path.getsize(path),'reduction_percent':round(100*(1-len(indices)/3/original_tris),2),'degenerate_triangles':degenerate,'minimum_triangle_area_m2':minarea,'binary_readback_valid':True,'material_count':len(o.data.materials)}
export_asset(lod0,'Arcadion_LOD0');export_asset(lod1,'Arcadion_LOD1')
# Exactly one character object in the editable deliverable; LOD1 has separate exports.
for obj in list(bpy.data.objects):
    if obj!=lod0:bpy.data.objects.remove(obj,do_unlink=True)
for c in list(bpy.data.collections):
    if not c.objects and not c.children:bpy.data.collections.remove(c)
for data in list(bpy.data.cameras):bpy.data.cameras.remove(data)
for data in list(bpy.data.lights):bpy.data.lights.remove(data)
activate(lod0);body_only_view()
for text in list(bpy.data.texts):bpy.data.texts.remove(text)
info=bpy.data.texts.new('GAME ASSET • Read me');info.write('Character only: exactly one Arcadion_LOD0 mesh object.\nNo cameras, lights, plinth, scenery, empties or hidden duplicate body.\nLOD1 is delivered separately as GLB, OBJ and arcmesh.\nWelded continuous wings, attached curved-tail spines, unobstructed tooth row.\nNo skeleton or animation; planar UVs overlap.\n')
assert len(bpy.data.objects)==1 and lod0.type=='MESH'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT,'Arcadion_GameReady.blend'))
with open(os.path.join(OUT,'asset_stats.json'),'w',encoding='utf-8') as f:json.dump(stats,f,indent=2)
render_reviews(OUT,[
    ('Arcadion_GameReady_Beauty.png',(48,-61,36),(0,4,8),62,(1500,1100)),
    ('Arcadion_Feet_Detail.png',(14,-19,8),(4.45,-5.8,1.1),8.7,(1100,850)),
    ('Arcadion_Feet_Front.png',(4.5,-20,9),(4.45,-5.1,1.8),6.6,(1100,1000)),
    ('Arcadion_Hind_Feet.png',(14,-7,8),(4.4,4.2,1.8),7.5,(1100,1000)),
    ('Arcadion_Tail_Fixed.png',(18,23,15),(2.6,16,4),22,(1200,900)),
    ('Arcadion_Wing_Fixed.png',(40,15,31),(16,3,13),31,(1200,900)),
    ('Arcadion_Mouth_Fixed.png',(17,-26,14),(0,-10.6,11),11,(1200,850))])
print('GAME_ASSET_COMPLETE',json.dumps(stats))
