import json, zipfile
from pathlib import Path
root=Path(__file__).resolve().parent
stats=json.loads((root/'asset_stats.json').read_text(encoding='utf-8'))
validation=json.loads((root/'export_validation.json').read_text(encoding='utf-8'))
blend=json.loads((root/'blend_validation.json').read_text(encoding='utf-8'))
for name in stats['lods']:
    assert stats['lods'][name]['triangles']==validation[name]['triangles']
    assert validation[name]['all_checks_passed']
assert stats['lods']['Arcadion_LOD0']['triangles']==blend['Arcadion_LOD0']['saved_triangles']
assert blend['scene']['body_only']
target=root.parent/'Arcadion_OpenGL_Package.zip'
with zipfile.ZipFile(target,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as archive:
    for file in sorted(root.iterdir()):
        if file.is_file() and file.suffix in {'.blend','.glb','.obj','.mtl','.arcmesh','.hpp','.vs','.fs','.cpp','.md','.json','.py','.png'}:
            archive.write(file,'GameReady/'+file.name)
print(target.name,target.stat().st_size,'bytes')
