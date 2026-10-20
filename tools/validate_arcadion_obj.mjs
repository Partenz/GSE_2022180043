import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {createHash} from 'node:crypto';
import assert from 'node:assert/strict';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'..');
const dir=path.join(root,'SimpleGame','Models','Arcadion');
const manifest=JSON.parse(fs.readFileSync(path.join(dir,'export_manifest.json'),'utf8'));
const mtl=fs.readFileSync(path.join(dir,'Arcadion.mtl'),'utf8');
const known=new Set([...mtl.matchAll(/^newmtl (.+)$/gm)].map(m=>m[1].trim()));
assert(known.size>0);
let vertices=0,normals=0,triangles=0;
const used=new Set();
for(const line of fs.readFileSync(path.join(dir,'Arcadion.obj'),'utf8').split(/\r?\n/)){
 const tokens=line.trim().split(/\s+/);
 if(tokens[0]==='v'||tokens[0]==='vn'){
  assert.equal(tokens.length,4);
  const values=tokens.slice(1).map(Number);
  assert(values.every(Number.isFinite));
  if(tokens[0]==='v')vertices++;
  else{assert(Math.hypot(...values)>0.1);normals++;}
 }else if(tokens[0]==='usemtl'){
  assert(known.has(tokens[1]),'Missing MTL material '+tokens[1]);used.add(tokens[1]);
 }else if(tokens[0]==='f'){
  assert.equal(tokens.length,4,'Export must contain triangles');
  for(const ref of tokens.slice(1)){
   const [vertex,,normal]=ref.split('/').map(Number);
   assert(Number.isInteger(vertex)&&vertex>0&&vertex<=vertices);
   assert(Number.isInteger(normal)&&normal>0&&normal<=normals);
  }
  triangles++;
 }
}
assert.equal(vertices,manifest.vertices);
assert.equal(normals,manifest.normals);
assert.equal(triangles,manifest.triangles);
const source=path.join(root,'Art','Arcadion','GameReady','Arcadion_GameReady.blend');
const sourceHash=createHash('sha256').update(fs.readFileSync(source)).digest('hex');
assert.equal(sourceHash,manifest.source_sha256,'Source blend has changed since export');
const report={vertices,normals,triangles,used_materials:used.size,source_sha256:sourceHash,
 structural_checks_passed:true,game_build_performed:false,render_validation_performed:false};
fs.writeFileSync(path.join(dir,'validation.json'),JSON.stringify(report,null,2)+'\n');
console.log(JSON.stringify(report));