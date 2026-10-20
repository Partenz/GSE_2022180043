"""Shared, welded wing surfaces and temporary review rendering for Arcadion."""
import math
from collections import Counter
from mathutils import Vector

def cat(points, t):
    f=t*(len(points)-1);i=min(int(f),len(points)-2);u=f-i
    a=Vector(points[max(0,i-1)]);b=Vector(points[i]);c=Vector(points[i+1]);d=Vector(points[min(len(points)-1,i+2)])
    return .5*(2*b+(-a+c)*u+(2*a-5*b+4*c-d)*u*u+(-a+3*b-3*c+d)*u*u*u)

def wing_surface(side, rings=48, divisions=24, wrinkles=True):
    """One disk per wing; adjacent sectors reference identical boundary vertices.

    Last radial edge follows wrist/elbow/shoulder exactly. The penultimate edge
    ends inside the flank. No straight auxiliary triangles cut across curved bones.
    """
    s=side;root=Vector((s*2.7,-2.3,8.7));elbow=Vector((s*9,-3,13.7));wrist=Vector((s*15.8,-4.1,17))
    tips=[Vector((s*27.5,-1,15.7)),Vector((s*25,6.5,12.5)),Vector((s*20.5,12,9.4)),Vector((s*13.5,13.7,7.9)),Vector((s*4.4,7.1,7.2))]
    curves=[]
    for j,tip in enumerate(tips):
        curves.append([wrist,wrist.lerp(tip,.54)+Vector((0,.2,1 if j<3 else .5)),tip])
    flank=Vector((s*2.6,5.6,7.5))
    curves.append([wrist,wrist.lerp(flank,.5),flank])
    curves.append([wrist,elbow,root])
    columns=6*divisions+1
    verts=[wrist];faces=[]
    for r in range(1,rings+1):
        u=r/rings
        for k in range(columns):
            j=min(k//divisions,5);v=(k-j*divisions)/divisions
            p=cat(curves[j],u).lerp(cat(curves[j+1],u),v)
            if j<4:
                p=p.lerp(wrist,.16*math.sin(math.pi*v)**1.2*u**5)
            p.z-=(1.05 if j<4 else .3)*math.sin(math.pi*v)*math.sin(math.pi*u)
            if wrinkles and j<4:p.z+=.035*math.sin(v*24*math.pi)*math.sin(math.pi*v)*math.sin(math.pi*u)
            verts.append(p)
    for k in range(columns-1):faces.append((0,1+k,2+k))
    for r in range(rings-1):
        for k in range(columns-1):
            a=1+r*columns+k;faces.append((a,a+columns,a+columns+1,a+1))
    if side<0:faces=[tuple(reversed(f)) for f in faces]
    return verts,faces

def disk_report(verts, faces):
    edges=Counter()
    neighbours={i:set() for i in range(len(verts))}
    for f in faces:
        for a,b in zip(f,f[1:]+f[:1]):
            edges[tuple(sorted((a,b)))]+=1;neighbours[a].add(b);neighbours[b].add(a)
    visited=set();stack=[0]
    while stack:
        v=stack.pop()
        if v in visited:continue
        visited.add(v);stack.extend(neighbours[v]-visited)
    boundary=[e for e,n in edges.items() if n==1]
    degrees=Counter(v for e in boundary for v in e)
    report={'connected':len(visited)==len(verts),'euler':len(verts)-len(edges)+len(faces),'boundary_edges':len(boundary),'nonmanifold_edges':sum(n>2 for n in edges.values()),'boundary_is_closed_loop':all(n==2 for n in degrees.values())}
    assert report['connected'] and report['euler']==1 and report['nonmanifold_edges']==0 and report['boundary_is_closed_loop']
    return report

def body_only_view():
    import bpy
    q=(Vector((0,4,8))-Vector((48,-61,36))).to_track_quat('-Z','Y')
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                region=area.spaces.active.region_3d
                region.view_perspective='PERSP';region.view_location=(0,4,8);region.view_distance=66;region.view_rotation=q
                area.spaces.active.shading.type='MATERIAL'
    bpy.context.scene.camera=None

def render_reviews(directory, jobs):
    """Render with an ephemeral rig; never save preview objects into the asset."""
    import bpy, os
    scene=bpy.context.scene;coll=bpy.data.collections.new('TEMP_RENDER_ONLY');scene.collection.children.link(coll)
    scene.render.engine='CYCLES';scene.cycles.samples=24;scene.cycles.use_denoising=True
    scene.render.resolution_percentage=100;scene.render.image_settings.file_format='PNG'
    scene.view_settings.view_transform='AgX';scene.view_settings.look='AgX - Medium High Contrast';scene.view_settings.exposure=-1
    scene.world.use_nodes=True
    scene.world.node_tree.nodes.get('Background').inputs[0].default_value=(.028,.038,.055,1)
    scene.world.node_tree.nodes.get('Background').inputs[1].default_value=.4
    for name,pos,color,power,size in [
        ('Key',(8,-22,38),(1,.77,.6),75000,22),
        ('Fill',(-28,-8,24),(.45,.65,1),65000,25),
        ('Rim',(12,28,30),(1,.24,.07),110000,18),
        ('Front',(0,-30,14),(1,.85,.65),18000,10)]:
        data=bpy.data.lights.new(name,'AREA');data.energy=power;data.color=color;data.shape='DISK';data.size=size
        obj=bpy.data.objects.new(name,data);coll.objects.link(obj);obj.location=pos
        obj.rotation_euler=(Vector((0,2,8))-obj.location).to_track_quat('-Z','Y').to_euler()
    camera_data=bpy.data.cameras.new('Review');camera=bpy.data.objects.new('Review',camera_data);coll.objects.link(camera);camera_data.type='ORTHO'
    scene.camera=camera
    try:
        for filename,pos,target,width,resolution in jobs:
            camera.location=pos;camera.rotation_euler=(Vector(target)-camera.location).to_track_quat('-Z','Y').to_euler();camera_data.ortho_scale=width
            scene.render.resolution_x,scene.render.resolution_y=resolution
            scene.render.filepath=os.path.join(directory,filename);bpy.ops.render.render(write_still=True)
    finally:
        scene.camera=None
        for obj in list(coll.objects):
            data=obj.data;kind=obj.type;bpy.data.objects.remove(obj,do_unlink=True)
            if kind=='LIGHT':bpy.data.lights.remove(data)
            elif kind=='CAMERA':bpy.data.cameras.remove(data)
        bpy.data.collections.remove(coll)
