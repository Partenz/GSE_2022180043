// Data validation only. Does not compile or launch the game, Blender, or a renderer.
import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import crypto from 'node:crypto';

const root = path.resolve(process.argv[2] ?? 'Art');
const packaged = path.resolve(process.argv[3] ?? 'tmp/art-loader-validation/Assets');
const resultPath = path.resolve('ART_ASSET_VALIDATION.json');
const errors = [];
const files = [];
const models = new Map();
function walk(dir)
{
    for (const entry of fs.readdirSync(dir, { withFileTypes: true }))
    {
        const full = path.join(dir, entry.name);
        if (entry.isDirectory()) walk(full);
        else if (entry.name.endsWith('.glb')) files.push(full);
    }
}
function readGlb(file)
{
    const data = fs.readFileSync(file);
    assert.equal(data.readUInt32LE(0), 0x46546c67, 'GLB magic');
    assert.equal(data.readUInt32LE(4), 2, 'GLB version');
    assert.equal(data.readUInt32LE(8), data.length, 'GLB length');
    let json, binary;
    for (let offset = 12; offset < data.length;)
    {
        const length = data.readUInt32LE(offset);
        const type = data.readUInt32LE(offset + 4);
        assert(offset + 8 + length <= data.length, 'Chunk bounds');
        if (type === 0x4e4f534a) json = JSON.parse(data.toString('utf8', offset + 8, offset + 8 + length));
        if (type === 0x004e4942) binary = data.subarray(offset + 8, offset + 8 + length);
        offset += 8 + length;
    }
    assert(json && binary, 'Self contained JSON+BIN required');
    return { json, binary };
}
const widths = { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4, MAT4: 16 };
const components = { 5120: [1, 'readInt8'], 5121: [1, 'readUInt8'], 5122: [2, 'readInt16LE'], 5123: [2, 'readUInt16LE'], 5125: [4, 'readUInt32LE'], 5126: [4, 'readFloatLE'] };
function accessor(model, index)
{
    const item = model.json.accessors[index];
    assert(item && !item.sparse, 'Current fixture accessor must be dense');
    const view = model.json.bufferViews[item.bufferView];
    const [size, read] = components[item.componentType];
    const width = widths[item.type];
    assert(width, 'Accessor type');
    const step = view.byteStride ?? width * size;
    const base = (view.byteOffset ?? 0) + (item.byteOffset ?? 0);
    assert(base + Math.max(0, item.count - 1) * step + width * size <= (view.byteOffset ?? 0) + view.byteLength, 'Accessor bounds');
    const result = [];
    for (let i = 0; i < item.count; ++i)
    {
        const row = [];
        for (let c = 0; c < width; ++c)
        {
            let value = model.binary[read](base + i * step + c * size);
            if (item.normalized && item.componentType !== 5126)
            {
                const signed = item.componentType === 5120 || item.componentType === 5122;
                value = signed ? Math.max(-1, value / (2 ** (size * 8 - 1) - 1)) : value / (2 ** (size * 8) - 1);
            }
            assert(Number.isFinite(value), 'Finite accessor');
            row.push(value);
        }
        result.push(row);
    }
    return result;
}
walk(root);
let skins = 0, clips = 0, triangles = 0;
for (const file of files)
{
    try
    {
        const model = readGlb(file);
        models.set(path.relative(root, file).replaceAll('\\', '/'), model);
        const g = model.json;
        assert.equal(g.buffers.length, 1);
        assert(!g.buffers[0].uri);
        assert.equal((g.textures ?? []).length, 0, 'Texture backend not implemented');
        assert.equal((g.extensionsRequired ?? []).length, 0);
        assert(g.nodes.length <= 4096);
        assert.equal(new Set(g.nodes.map((n, i) => n.name ?? `#node_${i}`)).size, g.nodes.length, 'Unique node names');
        for (const skin of g.skins ?? [])
        {
            ++skins;
            assert(skin.joints.length <= 1024);
            if (skin.inverseBindMatrices !== undefined) assert.equal(accessor(model, skin.inverseBindMatrices).length, skin.joints.length);
        }
        for (const node of g.nodes)
        {
            if (node.mesh === undefined) continue;
            for (const primitive of g.meshes[node.mesh].primitives)
            {
                assert.equal(primitive.mode ?? 4, 4, 'Triangle topology');
                assert(!primitive.targets);
                const positions = accessor(model, primitive.attributes.POSITION);
                assert.equal(accessor(model, primitive.attributes.NORMAL).length, positions.length);
                const indices = primitive.indices === undefined ? positions.map((_, i) => [i]) : accessor(model, primitive.indices);
                assert.equal(indices.length % 3, 0);
                for (const [i] of indices) assert(i >= 0 && i < positions.length, 'Index range');
                triangles += indices.length / 3;
                if (node.skin !== undefined)
                {
                    assert.equal(primitive.attributes.JOINTS_1, undefined);
                    const joints = accessor(model, primitive.attributes.JOINTS_0);
                    const weights = accessor(model, primitive.attributes.WEIGHTS_0);
                    assert.equal(joints.length, positions.length);
                    assert.equal(weights.length, positions.length);
                    for (let i = 0; i < joints.length; ++i)
                    {
                        assert(joints[i].every(j => Number.isInteger(j) && j >= 0 && j < g.skins[node.skin].joints.length));
                        assert(weights[i].every(w => w >= 0));
                        assert(Math.abs(weights[i].reduce((a, b) => a + b, 0) - 1) < 0.002, 'Normalized influences');
                    }
                }
            }
        }
        for (const animation of g.animations ?? [])
        {
            ++clips;
            for (const channel of animation.channels)
            {
                assert(['translation', 'rotation', 'scale'].includes(channel.target.path));
                assert(!g.nodes[channel.target.node].matrix);
                const sampler = animation.samplers[channel.sampler];
                const times = accessor(model, sampler.input).flat();
                assert(times.length && times[0] >= 0);
                assert(times.every((t, i) => i === 0 || t > times[i - 1]));
                assert.equal(accessor(model, sampler.output).length, times.length * (sampler.interpolation === 'CUBICSPLINE' ? 3 : 1));
            }
        }
        const target = path.join(packaged, path.relative(root, file));
        assert(fs.readFileSync(target).equals(fs.readFileSync(file)), 'Packaged bytes must preserve source');
    }
    catch (error) { errors.push(`${path.relative(root, file)}: ${error.message}`); }
}
let retargetedParts = 0;
try
{
    const donor = models.get('AnimatedCharacters/NPC/NPC_CommonRig.glb').json;
    const names = new Set(donor.animations.flatMap(a => a.channels.map(c => donor.nodes[c.target.node].name)));
    const parent = (g, index) => g.nodes.find(n => n.children?.includes(index))?.name ?? '';
    const near = (a, b) => a.length === b.length && a.every((v, i) => Math.abs(v - b[i]) < 0.001);
    for (const [file, model] of models)
    {
        if (!file.startsWith('AnimatedCharacters/NPC/Parts_GLB/')) continue;
        for (const name of names)
        {
            const source = donor.nodes.findIndex(n => n.name === name);
            const target = model.json.nodes.findIndex(n => n.name === name);
            assert(target >= 0, `Donor bone ${name} missing in ${file}`);
            const a = donor.nodes[source], b = model.json.nodes[target];
            assert.equal(parent(donor, source), parent(model.json, target), `Bone hierarchy ${name}`);
            assert(near(a.translation ?? [0,0,0], b.translation ?? [0,0,0]), `Rest translation ${name}`);
            assert(near(a.scale ?? [1,1,1], b.scale ?? [1,1,1]), `Rest scale ${name}`);
            const qa = a.rotation ?? [0,0,0,1], qb = b.rotation ?? [0,0,0,1];
            assert(near(qa,qb) || near(qa,qb.map(v => -v)), `Rest rotation ${name}`);
        }
        ++retargetedParts;
    }
    const catalog = fs.readFileSync(path.join(packaged, 'art_catalog.tsv'), 'utf8').trimEnd().split(/\r?\n/);
    assert.equal(catalog.shift(), 'GSE_ART_CATALOG\t1');
    const assets = new Map(), recipes = new Map();
    for (const line of catalog)
    {
        const [kind, id, value, extra] = line.split('\t');
        if (kind === 'A') { assert(!assets.has(id)); assets.set(id, { value, extra }); }
        else { assert.equal(kind, 'R'); assert(!recipes.has(id)); recipes.set(id, { value, extra }); }
    }
    for (const { value, extra } of assets.values())
    {
        assert(models.has(value), `Catalog file missing: ${value}`);
        if (extra) assert(assets.has(extra), `Animation donor missing: ${extra}`);
    }
    for (const { value, extra } of recipes.values())
    {
        assert(value.split(';').every(id => assets.has(id)));
        const palette = extra.split(',').map(Number);
        assert.equal(palette.length, 16);
        assert(palette.every(v => Number.isFinite(v) && v >= 0 && v <= 1));
    }
    assert.equal(recipes.size, 60);
}
catch (error) { errors.push(`Catalog/retargeting: ${error.message}`); }

const dependency = fs.readFileSync('SimpleGame/Dependencies/cgltf.h');
const report = {
    validation: 'Source GLB data, packaged bytes, catalog and donor rest-skeleton checks; no C++ build or rendering',
    glbFiles: files.length, skins, clips, triangles, retargetedParts,
    cgltfSha256: crypto.createHash('sha256').update(dependency).digest('hex'),
    errors, passed: errors.length === 0
};
fs.writeFileSync(resultPath, JSON.stringify(report, null, 2) + '\n');
console.log(JSON.stringify(report, null, 2));
if (errors.length) process.exitCode = 1;
