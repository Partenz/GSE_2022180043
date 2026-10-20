"""Export the supplied .blend as a game OBJ/MTL without modifying its source."""
import bpy
import hashlib
import json
import sys
from pathlib import Path

args = sys.argv[sys.argv.index('--') + 1:]
output = Path(args[0]).resolve()
output.mkdir(parents=True, exist_ok=True)
materials = list(bpy.data.materials)
material_names = {m.name: 'material_' + str(i) for i, m in enumerate(materials)}
mtl = ['# Linear RGB; no external texture dependencies']
for material in materials:
    color = list(material.diffuse_color[:3])
    emission = [0.0, 0.0, 0.0]
    if material.use_nodes:
        node = next((n for n in material.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'), None)
        if node:
            color = list(node.inputs['Base Color'].default_value[:3])
            socket = node.inputs.get('Emission Color') or node.inputs.get('Emission')
            strength = node.inputs.get('Emission Strength')
            if socket:
                emission = [float(v) * (float(strength.default_value) if strength else 1.0)
                            for v in socket.default_value[:3]]
    mtl.extend(['newmtl ' + material_names[material.name],
                'Kd ' + ' '.join(format(v, '.9g') for v in color),
                'Ke ' + ' '.join(format(v, '.9g') for v in emission), 'd 1', ''])
obj_lines = ['# Y-up; front +Z; metres; linear material colors', 'mtllib Arcadion.mtl']
vertex_offset = 0
normal_offset = 0
triangles = 0
bounds_min = [float('inf')] * 3
bounds_max = [float('-inf')] * 3
depsgraph = bpy.context.evaluated_depsgraph_get()
for source in bpy.context.scene.objects:
    if source.type != 'MESH' or source.hide_render:
        continue
    evaluated = source.evaluated_get(depsgraph)
    mesh = evaluated.to_mesh()
    try:
        mesh.calc_loop_triangles()
        matrix = evaluated.matrix_world
        normal_matrix = matrix.to_3x3().inverted().transposed()
        for vertex in mesh.vertices:
            p = matrix @ vertex.co
            values = (p.x, p.z, -p.y)
            for i, v in enumerate(values):
                bounds_min[i] = min(bounds_min[i], v)
                bounds_max[i] = max(bounds_max[i], v)
            obj_lines.append('v ' + ' '.join(format(v, '.9g') for v in values))
        for normal in mesh.corner_normals:
            n = (normal_matrix @ normal.vector).normalized()
            obj_lines.append('vn ' + ' '.join(format(v, '.9g') for v in (n.x, n.z, -n.y)))
        current = None
        for triangle in mesh.loop_triangles:
            material = mesh.materials[triangle.material_index] if len(mesh.materials) else None
            name = material_names[material.name] if material else 'default'
            if name != current:
                obj_lines.append('usemtl ' + name)
                current = name
            references = [str(vertex_offset + v + 1) + '//' + str(normal_offset + loop + 1)
                          for v, loop in zip(triangle.vertices, triangle.loops)]
            obj_lines.append('f ' + ' '.join(references))
            triangles += 1
        vertex_offset += len(mesh.vertices)
        normal_offset += len(mesh.loops)
    finally:
        evaluated.to_mesh_clear()
if not triangles:
    raise RuntimeError('No renderable mesh found in supplied Blender file')
(output / 'Arcadion.obj').write_text('\n'.join(obj_lines) + '\n', encoding='utf-8')
(output / 'Arcadion.mtl').write_text('\n'.join(mtl), encoding='utf-8')
report = {'source': bpy.data.filepath,
          'source_sha256': hashlib.sha256(Path(bpy.data.filepath).read_bytes()).hexdigest(),
          'triangles': triangles, 'vertices': vertex_offset, 'normals': normal_offset,
          'materials': {material_names[m.name]: m.name for m in materials},
          'bounds_min': bounds_min, 'bounds_max': bounds_max,
          'axes': 'Y-up, front +Z', 'animations': False}
(output / 'export_manifest.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
print('GSE_OBJ_EXPORT ' + json.dumps(report, ensure_ascii=False))