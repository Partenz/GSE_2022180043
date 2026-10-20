import bpy, os, json
root=os.path.dirname(os.path.abspath(__file__))
bpy.ops.wm.open_mainfile(filepath=os.path.join(root,'Arcadion_LowPoly.blend'))
report={}
with open(os.path.join(root,'asset_stats.json'),encoding='utf-8') as f:stats=json.load(f)
for name in ['Arcadion_LowPoly']:
    expected=stats['lods'][name]['triangles']
    obj=bpy.data.objects[name];obj.data.calc_loop_triangles()
    assert len(obj.data.loop_triangles)==expected
    assert not obj.data.validate()
    assert len(obj.data.uv_layers)==1
    report[name]={'saved_triangles':expected,'mesh_valid':True,'hidden_in_render':obj.hide_render}
assert not bpy.data.objects['Arcadion_LowPoly'].hide_render
assert len(bpy.data.objects)==1
assert len(bpy.context.scene.objects)==1
assert not bpy.data.cameras and not bpy.data.lights
assert not any(o.name.startswith('Arcadion • unified') for o in bpy.data.objects)
report['scene']={'objects':1,'mesh_objects':1,'camera_objects':0,'light_objects':0,'hidden_duplicate_bodies':0,'body_only':True}
with open(os.path.join(root,'blend_validation.json'),'w',encoding='utf-8') as f:json.dump(report,f,indent=2)
print('BLEND_READBACK_VALID',json.dumps(report))
