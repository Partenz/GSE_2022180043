"""Run with Blender 5.2: blender --background --python create_arcadion.py.
Creates an editable high-poly Arcadion presentation asset; no external dependencies.
"""
import bpy, math, random, os, json, sys
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from math import sin, cos, pi

random.seed(1403)
OUT = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,OUT)
from arcadion_geometry import wing_surface, disk_report, body_only_view, render_reviews
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
for c in list(bpy.data.collections):
    if c.name != 'Collection': bpy.data.collections.remove(c)
base = bpy.data.collections.get('Collection'); base.name = '01 • Organic body'
def collection(name):
    c = bpy.data.collections.new(name); bpy.context.scene.collection.children.link(c); return c
armor = collection('02 • Individually modeled scales')
wings = collection('03 • Wing anatomy and membranes')
face = collection('04 • Four horns, eyes and teeth')
heat = collection('05 • Thermal seams and scars')
stage = collection('06 • Volcanic presentation stage')
rig = collection('07 • Cameras and lighting')
def move(obj, coll):
    for c in list(obj.users_collection): c.objects.unlink(obj)
    coll.objects.link(obj)
def material(name, color, rough=.5, metal=0, emission=0, noise=False):
    m = bpy.data.materials.new(name); m.diffuse_color=(*color,1); m.use_nodes=True
    n=m.node_tree.nodes; l=m.node_tree.links; p=n.get('Principled BSDF')
    p.inputs['Base Color'].default_value=(*color,1); p.inputs['Roughness'].default_value=rough
    p.inputs['Metallic'].default_value=metal
    if emission:
        p.inputs['Emission Color'].default_value=(*color,1); p.inputs['Emission Strength'].default_value=emission
    if noise:
        tex=n.new('ShaderNodeTexNoise'); tex.inputs['Scale'].default_value=7
        tex.inputs['Detail'].default_value=5; tex.inputs['Roughness'].default_value=.72
        bump=n.new('ShaderNodeBump'); bump.inputs['Strength'].default_value=.27; bump.inputs['Distance'].default_value=.07
        l.new(tex.outputs['Fac'],bump.inputs['Height']); l.new(bump.outputs['Normal'],p.inputs['Normal'])
        ramp=n.new('ShaderNodeValToRGB'); ramp.color_ramp.elements[0].position=.18
        ramp.color_ramp.elements[0].color=(*[x*.35 for x in color],1)
        ramp.color_ramp.elements[1].position=.83; ramp.color_ramp.elements[1].color=(*color,1)
        l.new(tex.outputs['Fac'],ramp.inputs[0]); l.new(ramp.outputs[0],p.inputs['Base Color'])
    return m
skin=material('Obsidian crimson / pebbled living skin',(.115,.018,.012),.63,noise=True)
scales=[material('Dragon scale / crimson '+str(i),c,.38,.16,noise=True) for i,c in enumerate([(.23,.025,.016),(.13,.012,.009),(.32,.047,.027),(.09,.012,.009)])]
hornmat=material('Ancient horn / charred ivory',(.19,.135,.085),.42,noise=True)
ivory=material('Fang and talon / aged bone',(.57,.40,.20),.3)
mem=material('Wing membrane / dark oxblood',(.16,.018,.015),.7,noise=True)
mem.node_tree.nodes.get('Principled BSDF').inputs['Subsurface Weight'].default_value=.08
amber=material('Amber iris',(.64,.19,.006),.3,.1,.35)
black=material('Vertical pupil and nostril',(.003,.002,.001),.28)
mouthmat=material('Mouth interior',(.025,.001,.003),.65)
glow=material('Faint heat below the scales',(1,.075,.006),.3,0,2)
hot=material('Breath preparation / chest heat',(1,.27,.025),.3,0,4)
scar=material('Healed scar tissue',(.31,.12,.07),.7)
rock=material('Basalt',(.048,.058,.064),.8,noise=True)

def mesh(name, verts, faces, mat, coll=base):
    me=bpy.data.meshes.new(name); me.from_pydata(verts,[],faces); me.update()
    o=bpy.data.objects.new(name,me); coll.objects.link(o)
    if isinstance(mat,list):
        for m in mat: me.materials.append(m)
    else: me.materials.append(mat)
    for p in me.polygons: p.use_smooth=True
    return o
def sphere(name,loc,scale,mat,coll=base):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=48,ring_count=32,location=loc)
    o=bpy.context.object; o.name=name; o.scale=scale; o.data.materials.append(mat); move(o,coll)
    for p in o.data.polygons:p.use_smooth=True
    return o
def cat(points,t):
    q=t*(len(points)-1); i=min(int(q),len(points)-2); u=q-i
    a=Vector(points[max(0,i-1)]); b=Vector(points[i]); c=Vector(points[i+1]); d=Vector(points[min(len(points)-1,i+2)])
    return .5*((2*b)+(-a+c)*u+(2*a-5*b+4*c-d)*u*u+(-a+3*b-3*c+d)*u*u*u)
def frame(points,t):
    tangent=(cat(points,min(1,t+.001))-cat(points,max(0,t-.001))).normalized()
    ref=Vector((1,0,0))
    if abs(tangent.dot(ref))>.94: ref=Vector((0,1,0))
    u=(ref-tangent*ref.dot(tangent)).normalized(); v=tangent.cross(u).normalized()
    return u,v,tangent
def radius(rads,t):
    f=t*(len(rads)-1); i=min(int(f),len(rads)-2); u=f-i
    return (rads[i][0]*(1-u)+rads[i+1][0]*u,rads[i][1]*(1-u)+rads[i+1][1]*u)
def tube(name,points,rads,mat,coll=base,steps=80,sides=40,ridged=False):
    vv=[]; ff=[]
    for i in range(steps+1):
        t=i/steps; p=cat(points,t); u,v,_=frame(points,t); a,b=radius(rads,t)
        ridge=(1+.035*sin(t*180)) if ridged else 1
        for j in range(sides):
            angle=2*pi*j/sides; vv.append(p+u*(a*cos(angle)*ridge)+v*(b*sin(angle)*ridge))
    for i in range(steps):
        for j in range(sides):
            a=i*sides+j; b=i*sides+(j+1)%sides; ff.append((a,b,b+sides,a+sides))
    ff.append(tuple(reversed(range(sides)))); ff.append(tuple(steps*sides+j for j in range(sides)))
    return mesh(name,vv,ff,mat,coll)
def line(name,points,r,mat,coll=heat):
    return tube(name,points,[(r,r)]*len(points),mat,coll,steps=max(20,len(points)*8),sides=10)

# A single remeshed skin shell gives continuous musculature at all limb junctions.
parts=[]
parts.append(sphere('Rib cage',(0,1,6.6),(3.4,6.3,3.4),skin))
parts.append(sphere('Heavy shoulder mantle',(0,-2.4,7.1),(3.8,3,3.3),skin))
parts.append(sphere('Pelvis',(0,5.2,5.9),(3.2,3,2.7),skin))
neckpts=[(0,-3.2,7),(0,-5.2,8),(0,-6.8,10.4),(0,-8.9,11.3)]
neckr=[(2.5,2.7),(2.05,2.15),(1.65,1.75),(1.45,1.5)]
parts.append(tube('Raised muscular neck',neckpts,neckr,skin))
tailpts=[(0,6.5,6),(0,10,5.4),(1.3,14,4),(3.2,18,2.4),(3.8,22,1.6),(2.8,25,2.2)]
tailr=[(2.2,2),(1.7,1.5),(1.1,1),(.65,.6),(.3,.3),(.035,.035)]
parts.append(tube('Long sweeping tail',tailpts,tailr,skin,steps=150))
limbs=[]
for s in [-1,1]:
    front=[(s*2.6,-2.8,7),(s*4,-3.1,5.5),(s*4.7,-2.4,3.6),(s*4.6,-4.4,1.1)]
    fr=[(1.5,1.6),(1.35,1.45),(.8,.85),(.65,.7)]
    back=[(s*2.3,4.8,6),(s*4.2,5.8,4.6),(s*4.6,3.7,2.7),(s*4.5,5.2,1.1)]
    br=[(1.8,2),(1.5,1.6),(.75,.8),(.65,.7)]
    for label,pts,rs in [('foreleg',front,fr),('hindleg',back,br)]:
        parts.append(tube(label+str(s),pts,rs,skin)); limbs.append((pts,rs))
        foot=Vector(pts[-1]); parts.append(sphere('Broad weight-bearing foot',foot+Vector((0,-.65,-.15)),(1.3,1.8,.7),skin))
        for j in range(4):
            x=foot.x+(j-1.5)*.58
            parts.append(sphere('Digit',(x,foot.y-1.45,.65),(.38,.85,.4),skin))
            tube('Curved talon',[(x,foot.y-1.8,.75),(x,foot.y-2.4,.65),(x,foot.y-2.85,.22)],[(.3,.27),(.19,.18),(.012,.012)],ivory,face,steps=30,sides=24)
parts.append(sphere('Cranium',(0,-9.3,11.5),(1.85,2.1,1.7),skin))
parts.append(sphere('Angular muzzle',(0,-11,11.2),(1.35,2.1,.85),skin))
parts.append(sphere('Lower jaw',(0,-10.8,10.15),(1.2,2.05,.48),skin))
bpy.ops.object.select_all(action='DESELECT')
for p in parts:p.select_set(True)
bpy.context.view_layer.objects.active=parts[0]; bpy.ops.object.join()
body=bpy.context.object; body.name='Arcadion • unified sculpted skin'
bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
mod=body.modifiers.new('Continuous organic fusion','REMESH'); mod.mode='VOXEL'; mod.voxel_size=.145
bpy.ops.object.modifier_apply(modifier=mod.name)
mod=body.modifiers.new('Relax fused anatomy','SMOOTH'); mod.factor=1.1; mod.iterations=5
bpy.ops.object.modifier_apply(modifier=mod.name)
mod=body.modifiers.new('High resolution skin','SUBSURF'); mod.levels=1
bpy.ops.object.modifier_apply(modifier=mod.name)
for p in body.data.polygons:p.use_smooth=True
surface=BVHTree.FromPolygons([body.matrix_world@v.co for v in body.data.vertices],[list(p.vertices) for p in body.data.polygons])

# Shield scales are separate closed pieces, batched into editable region meshes.
def scale_patch(name,samples,conform=True):
    vv=[]; ff=[]; mi=[]
    for p,u,v,n,w,h in samples:
        p=Vector(p); u=Vector(u); v=Vector(v); n=Vector(n)
        if conform:
            closest,normal,_,distance=surface.find_nearest(p)
            if closest is not None and distance<2.5:
                p=closest+normal*.012;n=normal
                v=(v-n*v.dot(n)).normalized()
                u=v.cross(n).normalized()
        k=len(vv)
        # Five nested rings give a raised keel and beveled, pointed perimeter.
        outline=[(-.42,-.38),(.42,-.38),(.55,.02),(.33,.36),(0,.65),(-.33,.36),(-.55,.02)]
        for factor,z in [(1,0),(.92,.055),(.64,.12),(.23,.20)]:
            for x,y in outline:vv.append(p+u*x*w*factor+v*y*h*factor+n*z*w)
        for ring in range(3):
            for j in range(7):ff.append((k+ring*7+j,k+ring*7+(j+1)%7,k+(ring+1)*7+(j+1)%7,k+(ring+1)*7+j)); mi.append(random.randrange(4))
        vv.append(p+v*.04*h+n*.24*w)
        for j in range(7):ff.append((k+21+j,k+21+(j+1)%7,k+28));mi.append(random.randrange(4))
        ff.append(tuple(k+j for j in reversed(range(7)))); mi.append(1)
    o=mesh(name,vv,ff,scales,armor)
    for poly,index in zip(o.data.polygons,mi):poly.material_index=index
    return o
def tube_scales(name,pts,rs,rows,columns,start=0,end=1):
    samples=[]
    for i in range(rows):
        t=start+(end-start)*(i+.5)/rows; c=cat(pts,t); u,v,tan=frame(pts,t); a,b=radius(rs,t)
        for j in range(columns):
            ang=2*pi*(j+(i%2)*.5)/columns
            normal=(u*cos(ang)/max(a,.1)+v*sin(ang)/max(b,.1)).normalized()
            p=c+u*a*cos(ang)+v*b*sin(ang)
            circum=(-u*a*sin(ang)+v*b*cos(ang)).normalized()
            width=2*pi*min(a,b)/columns*1.18; height=(cat(pts,min(1,t+(end-start)/rows))-c).length*1.22
            if random.random()<.025:continue # chipped/missing scales reveal the skin
            samples.append((p,circum,tan,normal,width,height))
    return scale_patch(name,samples,conform=not name.startswith('Wing arm'))
# Torso scales on a longitudinal ellipsoid; overlapping shoulder scales read as armor.
samples=[]
for i in range(40):
    t=(i+.5)/40; y=-4.7+t*12.2
    radiusx=3.25*math.sqrt(max(.12,1-((y-1)/7)**2))
    radiusz=3.28*math.sqrt(max(.15,1-((y-1)/7)**2))
    for j in range(48):
        a=2*pi*(j+(i%2)*.5)/48
        n=Vector((cos(a)/radiusx,0,sin(a)/radiusz)).normalized()
        p=Vector((radiusx*cos(a),y,6.6+radiusz*sin(a)))
        # Hide underside scales above the ground; random chipping breaks regularity.
        if random.random()<.035:continue
        samples.append((p,(-sin(a),0,cos(a)),(0,1,0),n,2*pi*min(radiusx,radiusz)/48*1.22,.46))
scale_patch('Overlapping rib-cage armor • 1900 scales',samples)
tube_scales('Neck armor',neckpts,neckr,34,32,.02,.97)
tube_scales('Tail armor',tailpts,tailr,100,24,.02,.96)
for i,(pts,rs) in enumerate(limbs):tube_scales('Leg armor '+str(i+1),pts,rs,24,22,.03,.93)

# Anchor every dorsal spine to the actual skin, including the laterally curved tail.
spine_attachments=[]
for i in range(25):
    t=i/24; y=-6.4+t*29
    x=0.;tangent=Vector((0,1,0))
    if y>8:
        lo,hi=0.,1.
        for _ in range(35):
            mid=(lo+hi)/2
            if cat(tailpts,mid).y<y:lo=mid
            else:hi=mid
        tail_t=(lo+hi)/2;center=cat(tailpts,tail_t);x=center.x
        tangent=(cat(tailpts,min(1,tail_t+.01))-cat(tailpts,max(0,tail_t-.01))).normalized()
    hit,normal,_,_=surface.ray_cast(Vector((x,y,30)),Vector((0,0,-1)))
    assert hit is not None,('Missing spine attachment',i)
    root=hit-normal*.24
    h=1.45*(1-t)+.35
    spine=tube('Dorsal osteoderm %02d'%i,[root,hit+normal*h*.65+tangent*.23,hit+normal*h+tangent*.65],[(.42*(1-t)+.1,.45*(1-t)+.12),(.17,.17),(.009,.009)],hornmat,armor,steps=28,sides=24,ridged=True)
    spine['attachment_root']=list(root);spine['attachment_surface']=list(hit)
    spine_attachments.append({'name':spine.name,'root':list(root),'surface':list(hit),'embedded_depth_m':.24})

# Four backward-swept horns, orbital armor, readable amber slit eyes.
for s in [-1,1]:
    for i,(x,y,z,length) in enumerate([(1.25,-8.55,12.6,4.4),(1.45,-9.6,12.25,2.6)]):
        tube('Cranial horn %s %s'%(s,i),[(s*x,y,z),(s*(x+.65),y+1.1,z+1.3),(s*(x+.8),y+length*.72,z+1.6),(s*(x+.45),y+length,z+1.5)],[(.55,.55),(.41,.4),(.2,.2),(.008,.008)],hornmat,face,steps=90,sides=48,ridged=True)
    sphere('Recessed eye socket',(s*1.6,-10.05,11.8),(.36,.69,.5),mouthmat,face)
    sphere('Bright amber eye',(s*1.84,-10.12,11.82),(.22,.43,.3),amber,face)
    sphere('Vertical slit pupil',(s*2.062,-10.15,11.83),(.04,.08,.255),black,face)
    tube('Heavy ancient brow',[(s*1.2,-10.9,12),(s*1.75,-10.35,12.22),(s*1.87,-9.55,12.2)],[(.18,.22),(.3,.28),(.18,.2)],scales[1],face,steps=40)
    sphere('Nostril',(s*.81,-12.62,11.46),(.24,.13,.16),black,face)
    line('Nostril rim',[(s*.61,-12.6,11.44),(s*.74,-12.67,11.65),(s*.99,-12.55,11.49)],.065,scales[2],face)
    # Tooth row stays unobstructed: no external black mouth-crease tube.
    for j in range(10):
        y=-12.4+j*.25; x=s*(.64+.55*sin(j/10*pi*.8)); z=10.65
        tube('Upper fang',[(x,y,z),(x*.95,y-.04,z-.35),(x*.93,y-.13,z-.65)],[(.11,.12),(.07,.08),(.005,.005)],ivory,face,steps=20,sides=20)
    cheek=[]
    for j in range(7):
        y=-10.2+j*.34
        cheek.append(((s*(1.65-.06*j),y,11.1),(0,1,0),(0,0,-1),(s,0,.15),.65,.8))
    scale_patch('Cheek shields '+str(s),cheek)
    # Branching healed wound, crossed with raised tissue stitches.
    wound=[(s*1.86,-9.95,12.15),(s*1.89,-9.77,11.94),(s*1.83,-9.58,11.5),(s*1.74,-9.37,11.13)]
    line('Old facial scar',wound,.065,scar)
    for j in range(5):
        c=cat(wound,j/5); line('Scar ridge',[c+Vector((0,-.14,.04)),c,c+Vector((0,.12,-.04))],.028,scar)

# Smaller cranial plates and muzzle scales keep the face ancient and armored.
samples=[]
for iy in range(16):
    y=-10.65+iy*.23
    for ix in range(13):
        x=(ix-6)*.23
        if (x/1.8)**2+((y+9.3)/2.15)**2>.9:continue
        z=11.5+1.7*math.sqrt(max(.05,1-(x/1.85)**2-((y+9.3)/2.1)**2))
        samples.append(((x,y,z),(1,0,0),(0,1,0),(0,0,1),.34,.38))
scale_patch('Cranial mosaic armor',samples)
samples=[]
for iy in range(12):
    y=-12.65+iy*.19
    for ix in range(11):
        x=(ix-5)*.19
        f=1-(x/1.35)**2-((y+11)/2.1)**2
        if f<.08:continue
        z=11.2+.85*math.sqrt(f)
        samples.append(((x,y,z),(1,0,0),(0,1,0),(0,0,1),.25,.28))
scale_patch('Muzzle fine armor',samples)

# Belly scutes with luminous seams concentrated on the vulnerable throat.
for i in range(22):
    t=(i+.5)/22; c=cat(neckpts,t); u,v,tan=frame(neckpts,t); a,b=radius(neckr,t)
    # frame v points toward the back for this rising neck; front is -v.
    p=c-v*b
    scale_patch('Throat vent plate %02d'%i,[(p,u,tan,-v,a*1.35,.48)])
    line('Throat heat seam',[p-u*a*.55-tan*.17,p-tan*.19,p+u*a*.55-tan*.17],.042,hot)
for s in [-1,1]:
    line('Jaw heat seam',[(s*.5,-12.1,10.13),(s*.75,-11.4,9.98),(s*.85,-10.6,9.96)],.03,glow)
    for j in range(3):
        line('Shoulder old healed slash',[(s*(2.9+j*.13),-2,8.5),(s*(3.18+j*.13),-.8,8.15),(s*(3.21+j*.13),.6,7.7)],.055,scar)

# Bat-like five-finger wings. Adjacent patches share the same radial bones.
for s in [-1,1]:
    root=Vector((s*2.7,-2.3,8.7)); elbow=Vector((s*9,-3,13.7)); wrist=Vector((s*15.8,-4.1,17))
    tube('Wing upper arm '+str(s),[root,elbow,wrist],[(.95,.9),(.65,.65),(.44,.44)],skin,wings,steps=100,sides=48)
    sphere('Exposed wing-root joint '+str(s),root,(1.15,1.15,1.15),skin,wings)
    tips=[Vector((s*27.5,-1,15.7)),Vector((s*25,6.5,12.5)),Vector((s*20.5,12,9.4)),Vector((s*13.5,13.7,7.9)),Vector((s*4.4,7.1,7.2))]
    curves=[]
    for j,tip in enumerate(tips):
        mid=wrist.lerp(tip,.54)+Vector((0,.2,1 if j<3 else .5))
        pts=[wrist,mid,tip]; curves.append(pts)
        tube('Wing finger %s.%s'%(s,j),pts,[(.35,.35),(.23,.23),(.065,.065)],skin,wings,steps=90,sides=32)
        if j<4:tube('Wing tip claw', [tip,tip+Vector((s*.4,.25,.25)),tip+Vector((s*.65,.5,.08))],[(.13,.13),(.09,.09),(.004,.004)],ivory,wings,steps=24,sides=24)
    vv,ff=wing_surface(s,rings=64,divisions=32)
    topology=disk_report(vv,ff)
    o=mesh('Continuous wing membrane '+str(s),vv,ff,mem,wings)
    o['wing_side']=s;o['surface_topology']=json.dumps(topology)
    m=o.modifiers.new('Living membrane thickness','SOLIDIFY');m.thickness=.055;m.offset=0
    bpy.context.view_layer.objects.active=o;bpy.ops.object.modifier_apply(modifier=m.name)
    for j in range(4):
        edge=[]
        for k in range(30):
            v=k/29; p=tips[j].lerp(tips[j+1],v).lerp(wrist,.16*sin(pi*v)**1.2);edge.append(p)
        line('Thickened scalloped edge',edge,.075,skin,wings)
        for vein in [.23,.49,.74]:
            pts=[]
            for k in range(12):
                u=.16+k/11*.78; p=cat(curves[j],u).lerp(cat(curves[j+1],u),vein)
                p=p.lerp(wrist,.16*sin(pi*vein)**1.2*u**5);p.z-=1.05*sin(pi*vein)*sin(pi*u);p.z+=.04
                pts.append(p)
            line('Fine membrane vein',pts,.027,skin,wings)
    # Shoulder and flank sectors are part of the same shared-vertex membrane.
    tube_scales('Wing arm scales '+str(s),[root,elbow,wrist],[(.95,.9),(.65,.65),(.44,.44)],38,18,.01,.96)

# Include curved wing-tip claws in the specified overall 55-metre span.
character=[o for c in [base,armor,wings,face,heat] for o in c.objects if o.type=='MESH']
points=[o.matrix_world@Vector(p) for o in character for p in o.bound_box]
span=max(p.x for p in points)-min(p.x for p in points)
for o in character:
    o.location.x*=55/span;o.scale.x*=55/span

# The saved master contains the character only. Review lights/cameras are temporary.
for c in [stage,rig]:bpy.data.collections.remove(c)
scene=bpy.context.scene;scene.unit_settings.system='METRIC'
scene.unit_settings.scale_length=1
brief=bpy.data.texts.new('READ ME • Arcadion')
brief.write('ARCADION / character-only high-poly master\nNo cameras, lights, plinth, scenery or helper objects are saved.\nSpines follow the actual curved tail skin; wings are welded continuous surfaces.\nThe external black mouth tube has been removed.\nGameReady contains portable low-poly exports.\n')
body['Character']='아르카디온 / Arcadion';body['Intended wingspan metres']=55
body['Asset purpose']='Character-only high-poly master'
body_only_view()
bpy.ops.object.select_all(action='DESELECT');body.select_set(True);bpy.context.view_layer.objects.active=body
stats={'blender':bpy.app.version_string,'objects':len(bpy.data.objects),'mesh_vertices':sum(len(o.data.vertices) for o in bpy.data.objects if o.type=='MESH'),'mesh_polygons':sum(len(o.data.polygons) for o in bpy.data.objects if o.type=='MESH'),'cranial_horns':4,'wingspan_m':55}
stats['triangles']=0
for o in bpy.data.objects:
    if o.type=='MESH':o.data.calc_loop_triangles();stats['triangles']+=len(o.data.loop_triangles)
with open(os.path.join(OUT,'model_stats.json'),'w',encoding='utf-8') as f:json.dump(stats,f,indent=2)
assert all(o.type=='MESH' for o in bpy.data.objects)
assert not any(o.name.startswith('Mouth crease') for o in bpy.data.objects)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT,'Arcadion_HighPoly.blend'))
with open(os.path.join(OUT,'source_repair_report.json'),'w',encoding='utf-8') as f:json.dump({'spine_attachments':spine_attachments,'body_only':True,'mouth_crease_removed':True,'wing_surfaces':2},f,indent=2)
render_reviews(OUT,[('Arcadion_Beauty.png',(48,-61,36),(0,4,8),62,(1500,1100)),('Arcadion_Head_Detail.png',(22,-29,19),(0,-10,11.5),13,(1200,900))])
print('ARCADION_COMPLETE',json.dumps(stats))
