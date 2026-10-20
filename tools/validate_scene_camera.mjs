// Source/math checks only. Does not compile shaders, build, launch, or capture the game.
import fs from 'node:fs';
import assert from 'node:assert/strict';
const read = path => fs.readFileSync(`SimpleGame/${path}`, 'utf8');
const map = read('WorldMiniMap.cpp');
const renderer = read('Renderer.cpp');
const primitiveShader = read('Shaders/SolidRect.vs');
const modelShader = read('Shaders/ObjModel.vs');
// Regression: HUDActor is already inside SceneGraph::Draw(UI). Calling the
// minimap there starts a second traversal and throws on the very first frame.
const world = read('World.cpp');
const orchestration = read('WorldScene.cpp');
const frame = orchestration.slice(orchestration.indexOf('void World::Draw(Renderer& r)'),
    orchestration.indexOf('void World::DrawWorldEffects'));
assert.doesNotMatch(world, /\bDrawMiniMap\s*\(/, 'HUD must not traverse the scene again');
assert.equal([...frame.matchAll(/\bDrawMiniMap\s*\(/g)].length, 1);
assert.ok(frame.indexOf('r.FinishWorld();') < frame.indexOf('DrawMiniMap(r);'));
assert.ok(frame.indexOf('DrawMiniMap(r);') < frame.indexOf('m_Scene.Draw(r, RenderLayer::UI)'));
const callSites = fs.readdirSync('SimpleGame').filter(f => f.endsWith('.cpp'))
    .flatMap(f => [...read(f).matchAll(/\bDrawMiniMap\s*\(/g)].map(() => f));
assert.deepEqual(callSites.sort(), ['WorldMiniMap.cpp', 'WorldScene.cpp']);
for (const layer of ['Terrain', 'GroundEffects', 'World']) {
    assert.match(map, new RegExp(`m_Scene.Draw\\(r, RenderLayer::${layer}, visible\\)`));
}
assert.doesNotMatch(map, /\bGenerate\s*\(|\bSpawn\s*<|\.Update\s*\(|\bStream\s*\(/);
assert.doesNotMatch(map, /FindAll<(HouseActor|NPCActor|Enemy|CityStructureActor)>/);
for (const name of ['m_CameraX = cameraX', 'm_CameraY = cameraY', 'm_Zoom = zoom', 'glScissor(scissor[0]', 'glDepthMask(depthMask)', 'glDepthFunc(depthFunc)', 'r.SetTopDownView(false)']) {
    assert.ok(map.includes(name), `Missing state restoration: ${name}`);
}
for (const [location, corner] of [[1, 0], [2, 1], [9, 2], [10, 3]]) {
    assert.match(primitiveShader, new RegExp(`layout\\(location = ${location}\\) in vec3 a_Corner${corner}`));
    assert.match(renderer, new RegExp(`attribute\\(${location}, 3,`));
}
for (const shader of [primitiveShader, modelShader]) {
    assert.match(shader, /uniform bool u_TopDown/);
    assert.match(shader, /2048\.0/);
}
assert.match(read('MeshCache.h'), /std::vector<Vertex> vertices/);
assert.match(read('MeshCache.cpp'), /static_assert\(sizeof\(MeshCache::Vertex\) == 8/);
assert.match(read('MeshCache.cpp'), /CacheVersion = 1/);
assert.match(renderer, /if \(!m_TopDownView\)[\s\S]*?glClear\(GL_DEPTH_BUFFER_BIT\)/);
const projection = (x, y, height, cameraX, cameraY) => [120 + (x - cameraX) * 8, 120 + (y - cameraY) * 8, -Math.max(-.95, Math.min(.95, height / 2048))];
for (const center of [[0, 0], [118, 0], [-400000, 700000]]) {
    const p = projection(...center, 0, ...center);
    assert.deepEqual(p.slice(0, 2), [120, 120]);
    assert.equal(projection(center[0] + 1, center[1], 0, ...center)[0], 128);
    assert.equal(projection(center[0], center[1] + 1, 0, ...center)[1], 128);
    const roof = projection(...center, 205, ...center);
    assert.deepEqual(roof.slice(0, 2), p.slice(0, 2));
    assert.ok(roof[2] < p[2], 'Roof must occlude the ground at the same XY');
}
const report = {
    scope: 'Source interfaces and orthographic projection mathematics only; no C++ build, shader compilation, or GPU/render test',
    sharedLayers: ['Terrain', 'GroundEffects', 'World'],
    checks: ['minimap runs outside HUD/SceneGraph traversal', 'single minimap call site between world completion and UI traversal', 'no map proxy geometry or simulation update', 'camera and GL clipping/depth restoration present', 'four vec3 instance corners match shader attributes', 'OBJ and primitives use matching elevation depth', 'packed disk mesh cache remains v1 and 8-byte vertices', 'orthographic XY independent of height', 'roof is nearer than ground'],
    limitations: ['Existing screen-facing 2.5D art remains billboard geometry; this does not create full 3D NPC meshes.', 'Main-view post-processing is not run a second time on the HUD camera panel.'],
};
fs.writeFileSync('SCENE_CAMERA_VALIDATION.json', JSON.stringify(report, null, 2) + '\n');
console.log(JSON.stringify(report, null, 2));
