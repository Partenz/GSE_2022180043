// Source/data integration check only: does not compile or launch the game.
import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';

const root = path.resolve(import.meta.dirname, '..');
const read = relative => fs.readFileSync(path.join(root, relative), 'utf8');
const catalog = JSON.parse(read('Art/LowPolyWorld/Metadata/environment_catalog.json')).assets;
const entries = new Map(catalog.map(asset => [asset.mesh, asset]));
const sources = ['World.cpp', 'CityActors.cpp', 'VillageActors.cpp', 'VillageFacilities.cpp'];
const references = new Map();
for (const file of sources)
{
    for (const match of read(`SimpleGame/${file}`).matchAll(/"(ENV_[A-Za-z0-9_]+)"/g))
    {
        const files = references.get(match[1]) ?? new Set();
        files.add(file);
        references.set(match[1], files);
    }
}
const assets = [];
for (const [id, files] of references)
{
    const entry = entries.get(id);
    assert(entry, `Missing environment catalog ID: ${id}`);
    const relative = `Art/LowPolyWorld/${entry.glb}`;
    const data = fs.readFileSync(path.join(root, relative));
    assert.equal(data.readUInt32LE(0), 0x46546c67, `${id}: GLB magic`);
    assert.equal(data.readUInt32LE(8), data.length, `${id}: complete GLB`);
    const model = JSON.parse(data.toString('utf8', 20, 20 + data.readUInt32LE(12)));
    assert(!model.animations?.length && !model.skins?.length, `${id}: static shared pose expected`);
    assert(model.nodes.every(n => !n.matrix && !n.translation && !n.rotation && !n.scale),
        `${id}: changed authored transforms require placement review`);
    const minimum = [Infinity, Infinity, Infinity];
    const maximum = [-Infinity, -Infinity, -Infinity];
    let triangles = 0;
    for (const mesh of model.meshes)
    {
        for (const primitive of mesh.primitives)
        {
            assert.equal(primitive.mode ?? 4, 4, `${id}: triangles`);
            const positions = model.accessors[primitive.attributes.POSITION];
            triangles += (primitive.indices === undefined ? positions.count : model.accessors[primitive.indices].count) / 3;
            for (let axis = 0; axis < 3; ++axis)
            {
                minimum[axis] = Math.min(minimum[axis], positions.min[axis]);
                maximum[axis] = Math.max(maximum[axis], positions.max[axis]);
            }
        }
    }
    assert.equal(triangles, entry.triangles, `${id}: catalog triangle count`);
    assert(minimum.every((value, axis) => Number.isFinite(value) && maximum[axis] > value), `${id}: nondegenerate bounds`);
    for (const material of model.materials)
    {
        assert.equal(material.alphaMode ?? 'OPAQUE', 'OPAQUE', `${id}: supported material`);
        assert(!material.pbrMetallicRoughness?.baseColorTexture && !material.normalTexture && !material.emissiveTexture,
            `${id}: flat-color loader compatibility`);
    }
    // Modular wall body is 4m; its 4.1m cap must not determine endpoint spacing.
    if (id === 'ENV_VAL_Wall_4m')
    {
        const stone = model.meshes[0].primitives.find(p => model.materials[p.material].name === 'LP_stone');
        const bounds = model.accessors[stone.attributes.POSITION];
        assert(Math.abs(bounds.max[0] - bounds.min[0] - 4) < 1e-5, 'Wall body changed: revisit span fitting');
        assert(Math.abs(maximum[0] - minimum[0] - 4.1) < 1e-5, 'Wall cap changed: revisit span fitting');
    }
    assets.push({ id, sources: [...files], glb: relative, triangles, minimum, maximum });
}
const project = read('SimpleGame/SimpleGame.vcxproj');
assert(project.includes('Prepare-ArtAssets.ps1') && project.includes('CopyPrototypeShaders'), 'Build must package models and changed shader');
const report = {
    scope: 'Source references, authored GLB bounds/materials and packaging hooks; no C++/GLSL compilation or runtime verification',
    referencedAssets: assets.length,
    catalogAssets: catalog.length,
    assets,
    buildRun: false,
    gameRun: false,
    fpsMeasured: false,
    errors: []
};
fs.writeFileSync(path.join(root, 'ENVIRONMENT_ART_VALIDATION.json'), JSON.stringify(report, null, 2) + '\n');
console.log(`[EnvironmentArt] ${assets.length} linked assets validated; no build/runtime performed`);
