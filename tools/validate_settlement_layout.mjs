// Source/layout analysis only: does not build or launch the game.
import fs from 'node:fs';
import assert from 'node:assert/strict';
import vm from 'node:vm';

const read = name => fs.readFileSync(`SimpleGame/${name}`, 'utf8');
const config = {};
function arithmetic(expression, values = config) {
    const numeric = expression.replace(/LevelOne::/g, '').replace(/\b[A-Za-z_]\w*\b/g, name => {
        assert.ok(Object.hasOwn(values, name), `Unknown coordinate: ${name}`);
        return `(${values[name]})`;
    });
    assert.match(numeric, /^[\d\s.+*/()-]+$/);
    return Function(`return (${numeric});`)();
}
for (const [, name, expression] of read('LevelOne.h').matchAll(/static constexpr (?:double|int) (\w+)\s*=\s*([^;]+);/g)) {
    config[name] = arithmetic(expression);
}
const village = read('WorldScene.cpp');
const city = read('CityActors.cpp');
const stringsIn = (source, pattern) => [...source.match(pattern)[1].matchAll(/L"/g)].length;
const erdinResidents = stringsIn(read('VillageActors.cpp'), /const wchar_t\* Names\[\] = ([\s\S]*?);/)
    + [...village.match(/const Neighbor neighbors\[\] = ([\s\S]*?);/)[1].matchAll(/L"[^"\n]+ \/ [^"\n]+"/g)].length
    + stringsIn(village, /const wchar_t\* additionalNames\[\] = ([\s\S]*?);/);
const capitalResidents = stringsIn(city, /const wchar_t\* names\[\] = ([\s\S]*?);/)
    + stringsIn(city, /const wchar_t\* residents\[\] = ([\s\S]*?);/);
assert.equal(erdinResidents, config.ResidentsPerTown);
assert.equal(capitalResidents, config.ResidentsPerTown);
const erdinBlock = village.match(/const Position2D homes\[\] = ([\s\S]*?);/)[1];
const pairPattern = /\{\s*(-?[\d.]+),\s*(-?[\d.]+)\s*\}/g;
const erdinHomes = [...erdinBlock.matchAll(pairPattern)].map(m => [+m[1], +m[2]]);
const cityBlock = city.slice(city.indexOf('    homes[0]'), city.indexOf('    const Color roofs[]'));
const cityHomes = [...cityBlock.matchAll(/homes\[\d+\] = \{([^,]+),([^}]+)\}/g)].map(m => [+m[1], +m[2]]);
const loops = [...cityBlock.matchAll(/for \(double (\w+) : \{([^}]+)\}\)/g)].map(m => ({axis: m[1], values: m[2].split(',').map(Number)}));
assert.equal(loops.length, 4);
for (let i = 0; i < loops.length; i += 2) {
    for (const a of loops[i].values) for (const b of loops[i + 1].values) {
        const p = {[loops[i].axis]: a, [loops[i + 1].axis]: b};
        cityHomes.push([p.x, p.y]);
    }
}
// The count and Edwin share the keep; their separate house plots are omitted.
cityHomes.splice(4, 2);
const houseBox = ([x, y]) => ({x, y, w: 2.7, d: 2.3});
const erdinSolids = erdinHomes.map(houseBox);
erdinSolids.push({x: -8, y: 2, w: 2.3, d: 2.3}); // bell tower
const stalls = [];
for (const side of [-1, 1]) {
    for (let row = 0; row < config.MarketSideStallRows; ++row) {
        const x = config.MarketX + side * config.MarketStallOffsetX;
        const y = config.MarketY + (row - (config.MarketSideStallRows - 1) / 2) * config.MarketStallPitch;
        stalls.push({x, y, w: 1.3, d: 2.3, roofW: 1.8, roofD: 2.7, roofOffsetX: -side * .05, roofOffsetY: 0, facing: [-side, 0]});
    }
    for (let end = 0; end < 2; ++end) {
        const x = config.MarketX + (end === 0 ? -1 : 1) * config.MarketEndOffsetX;
        const y = config.MarketY + side * config.MarketEndOffsetY;
        stalls.push({x, y, w: 2.3, d: 1.3, roofW: 2.7, roofD: 1.8, roofOffsetX: 0, roofOffsetY: -side * .05, facing: [0, -side]});
    }
}
assert.equal(stalls.length, config.MarketStallCount);
for (let i = 0; i < stalls.length; ++i) {
    const a = stalls[i];
    assert.ok(a.facing[0] * (config.MarketX - a.x) + a.facing[1] * (config.MarketY - a.y) > 0, 'Stall faces away from square');
    for (let j = i + 1; j < stalls.length; ++j) {
        const b = stalls[j];
        assert.ok(Math.abs(a.x + a.roofOffsetX - b.x - b.roofOffsetX) >= (a.roofW + b.roofW) / 2 || Math.abs(a.y + a.roofOffsetY - b.y - b.roofOffsetY) >= (a.roofD + b.roofD) / 2, 'Stall canopies overlap');
    }
}
erdinSolids.push(...stalls);
for (const [x, y] of [[2, 2], [2, -2], [-3, -6]]) erdinSolids.push({x, y, w: 1, d: 1});
erdinSolids.push({x: 1, y: 3, radius: .65});
const capitalSolids = cityHomes.map(houseBox);
for (const x of [-4,4]) for (const y of [-2.6,2.6]) capitalSolids.push({x,y,w:1.3,d:2.3});
capitalSolids.push({x:-7,y:14,w:2.3,d:2.3});
const keep = city.match(/auto& castle = m_Scene.Spawn<CityStructureActor>\(\s*m_CityRoot,\s*\*this,\s*cx,\s*([^,]+),\s*([^,]+),\s*([^,]+),\s*([^,]+),/);
assert.ok(keep, 'Residential keep missing');
const keepY = arithmetic(keep[1], {...config, cy: 0});
capitalSolids.push({x: 0, y: keepY, w: +keep[2], d: +keep[3]});
const coordinates = {...config};
const wallBlock = city.slice(city.indexOf('    structure(0, 0,'), city.indexOf('    const wchar_t* names[]'));
for (const [, name, expression] of wallBlock.matchAll(/constexpr double (\w+) = ([^;]+);/g)) coordinates[name] = arithmetic(expression, coordinates);
for (const [, expressions, kind] of wallBlock.matchAll(/\bstructure\(([\s\S]*?),\s*CityStructureKind::(\w+)\);/g)) {
    if (kind === 'Sign' || kind === 'Square') continue;
    const args = expressions.split(',');
    assert.equal(args.length, 5);
    for (const side of /\bside\b/.test(expressions) ? [-1, 1] : [0]) {
        for (const y of /\by\b/.test(expressions) ? [-24, 24] : [0]) {
            const [x, py, w, d] = args.map(a => arithmetic(a, {...coordinates, side, y}));
            capitalSolids.push({x, y: py, w, d});
        }
    }
}
function walkable(solids, x, y) {
    for (const dx of [-.18, .18]) for (const dy of [-.18, .18]) {
        if (solids.some(s => s.radius ? Math.hypot(x + dx - s.x, y + dy - s.y) < s.radius
            : Math.abs(x + dx - s.x) < s.w / 2 && Math.abs(y + dy - s.y) < s.d / 2)) return false;
    }
    return true;
}
function flood(solids, start, inside) {
    const queue = [start], seen = new Set([start.join(',')]);
    for (let i = 0; i < queue.length; ++i) {
        const [x, y] = queue[i];
        for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
            const nx = x + dx, ny = y + dy, key = `${nx},${ny}`;
            if (!seen.has(key) && inside(nx, ny) && walkable(solids, nx, ny)) {
                seen.add(key); queue.push([nx, ny]);
            }
        }
    }
    return seen;
}
const erdinReachable = flood(erdinSolids, [0, 1], (x, y) => Math.hypot(x, y) < config.SafeRadius);
const capitalReachable = flood(capitalSolids, [0, 0], (x, y) => Math.abs(x) < config.CapitalWallExtent && Math.abs(y) < config.CapitalWallExtent);
for (const [town, homes, solids, reachable] of [['erdin', erdinHomes, erdinSolids, erdinReachable], ['valtern', cityHomes, capitalSolids, capitalReachable]]) {
    assert.equal(homes.length, config.ResidentsPerTown - (town === 'valtern' ? 2 : 0));
    assert.equal(new Set(homes.map(p => p.join(','))).size, homes.length);
    for (const [i, [x, y]] of homes.entries()) {
        for (const dx of [-1.38, 1.38]) for (const dy of [-1.2, 1.2]) {
            assert.ok(town === 'erdin' ? Math.hypot(x + dx, y + dy) < config.SafeRadius
                : Math.max(Math.abs(x + dx), Math.abs(y + dy)) < config.CapitalWallExtent - .4, `${town} house ${i + 1} outside town`);
        }
        assert.ok(walkable(solids, x + .5, y + 1.65), `${town} house ${i + 1} door blocked`);
        assert.ok(reachable.has(`${x},${y + 2}`), `${town} house ${i + 1} unreachable`);
        for (let j = i + 1; j < homes.length; ++j) {
            assert.ok(Math.abs(x - homes[j][0]) >= 2.7 || Math.abs(y - homes[j][1]) >= 2.3, `${town} houses overlap`);
        }
    }
}
for (const [x, y] of [[-25, 0], [25, 0], [0, 25], [0, -4]]) assert.ok(walkable(capitalSolids, x, y), 'Capital gate/court blocked');
for (let x = config.SafeRadius; x <= config.CapitalX - config.CapitalWallExtent; x += .25) {
    assert.ok(walkable(erdinSolids, x, 0) && walkable(capitalSolids, x - config.CapitalX, 0), 'Intertown road obstructed');
}
for (const [x, y] of erdinHomes) {
    assert.ok(Math.abs(x - config.MarketX) >= config.MarketWidth / 2 + 1.38 ||
              Math.abs(y - config.MarketY) >= config.MarketDepth / 2 + 1.2, 'House overlaps expanded market');
    assert.ok(Math.abs(x - config.GardenX) >= config.GardenWidth / 2 + 1.38 ||
              Math.abs(y - config.GardenY) >= config.GardenDepth / 2 + 1.2, 'House overlaps expanded garden');
}
assert.ok(Math.hypot(config.GardenWidth / 2, config.GardenDepth / 2) < config.GardenClearRadius);
for (let y = -7; y <= 0; y += .25) assert.ok(walkable(capitalSolids, 0, y), 'Castle entrance blocked');
const courtPeople = [...city.match(/const Position2D positions\[\] = ([\s\S]*?);/)[1].matchAll(pairPattern)].map(m => [+m[1], +m[2]]);
assert.equal(courtPeople.length, 6);
for (const [x, y] of courtPeople) assert.ok(walkable(capitalSolids, x, y), 'Capital NPC starts inside structure');
// Daily-life destinations must be connected across town, not merely clear at their endpoints.
const routineVillageReachable = flood(erdinSolids, [0,1], (x,y) => Math.abs(x) <= config.CitizenNavigationExtent && Math.abs(y) <= config.CitizenNavigationExtent);
const routineDestinations = {
    erdin: [[config.MarketX,config.MarketY],[0,-20],[-20,0],[-20,-3],[config.HuntingX,0],
        [config.GardenX,config.GardenY],[-3,4],[-8,4],[0,5],[20,0],[0,20]],
    valtern: [[0,.5],[0,16],[-7,16],[-6,6],[-22,0],[22,0],[0,22],[0,-22],[21,-17],[0,6],[0,-4],[1.4,-6],[-1.4,-6]],
};
for (const [town, points] of Object.entries(routineDestinations)) {
    const reachable = town === 'erdin' ? routineVillageReachable : capitalReachable;
    const solids = town === 'erdin' ? erdinSolids : capitalSolids;
    for (const [x,y] of points) {
        assert(walkable(solids,x,y), `${town} daily-life destination is blocked: ${x},${y}`);
        assert([...reachable].some(key => { const [px,py] = key.split(',').map(Number); return Math.hypot(px-x,py-y) < 1; }),
            `${town} daily-life destination is disconnected: ${x},${y}`);
    }
}
assert.ok(city.includes('npc.AssignCastleResidence(castle, resident)'), 'Nobles must reside in the keep');
for (let x = 0; x <= config.SafeRadius; x += .25) assert.ok(walkable(erdinSolids, x, 0), 'Village east road blocked');
for (let y = config.MarketY - config.MarketDepth / 2; y <= config.MarketY + config.MarketDepth / 2; y += .25) assert.ok(walkable(erdinSolids, config.MarketX, y), 'Market central aisle blocked');
const html = read('Monitoring/index.html');
new vm.Script(html.match(/<script>([\s\S]*?)<\/script>/)[1]);
const report = {
    scope: 'Source coordinates and collider/grid analysis; no game build, engine test, or rendering',
    towns: {erdin: {homes: erdinHomes.length, residents: erdinResidents, radius: config.SafeRadius, areaRatio: (config.SafeRadius / 14.5) ** 2}, valtern: {homes: cityHomes.length, residents: capitalResidents, castleResidents: 2, centerX: config.CapitalX, wallExtent: config.CapitalWallExtent, areaRatio: (config.CapitalWallExtent / 16) ** 2}},
    facilities: {scale: config.FacilityScale, areaRatio: config.FacilityScale ** 2,
        garden: {width: config.GardenWidth, depth: config.GardenDepth, beds: config.GardenRows * 2, plants: config.GardenRows * 2 * config.GardenPlantsPerBed},
        market: {width: config.MarketWidth, depth: config.MarketDepth, stalls: config.MarketStallCount},
        keep: {width: +keep[2], depth: +keep[3], height: +keep[4]}},
    travel: {fromX: config.SafeRadius, toX: config.CapitalX - config.CapitalWallExtent, walkingSeconds: (config.CapitalX - config.CapitalWallExtent - config.SafeRadius) / config.WalkSpeed, runningSeconds: config.WalkSpeed * config.TownTravelSeconds / config.RunSpeed},
    dailyLifeDestinations: routineDestinations,
    checks: ['58 house plots inside town boundaries and 2 residents in the keep', 'no house overlap', 'all 58 house door interaction points clear', 'all 58 house approaches connected to square', 'capital gates and courtyard clear', 'expanded market and garden do not overlap houses', 'castle entrance clear', 'capital NPC positions clear', 'intertown road clear', '10 Erdin rotated stalls face the square with no canopy overlap', '4 Valtern stalls and bell tower included in collision graph', 'daily-life workplaces/markets/gates/social destinations clear and connected in static layout', 'market central aisle and village east road clear', 'dashboard JavaScript syntax'],
};
assert.equal(report.travel.walkingSeconds, config.TownTravelSeconds);
fs.writeFileSync('SETTLEMENT_LAYOUT_VALIDATION.json', JSON.stringify(report, null, 2) + '\n');
console.log(JSON.stringify(report, null, 2));
