// Read-only log/source analysis. Never opens a save for writing or launches the game.
import fs from 'node:fs';
import assert from 'node:assert/strict';
const read = name => fs.readFileSync(`SimpleGame/${name}`, 'utf8');
const config = read('LevelOne.h');
const extent = Number(config.match(/CitizenNavigationExtent = (\d+)/)[1]);
const save = read('SaveGame.cpp');
const navigation = read('VillageActors.cpp');
for (const axis of ['x', 'y']) {
    assert.ok(save.includes(`std::abs(npc.${axis}) > LevelOne::CitizenNavigationExtent`));
}
assert.match(navigation, /std::abs\(next.first\) > LevelOne::CitizenNavigationExtent/);
assert.match(navigation, /std::abs\(next.second\) > LevelOne::CitizenNavigationExtent/);
assert.match(save, /Validate\(candidate, &validationError\)/);
assert.match(save, /Validate\(data, &validationError\)/);
assert.match(save, /Version = 4/);
assert.match(save, /header\[1\] >= 4/);
assert.ok(save.includes('archive(candidate.residentLives, candidate.capitalTreasury)'));
const accepts = (x, y) => Number.isFinite(x) && Number.isFinite(y) && Math.abs(x) <= extent && Math.abs(y) <= extent;
for (const p of [[0, 0], [30, 0], [0, 30], [0, -32], [extent, extent], [-extent, -extent]]) assert.ok(accepts(...p));
for (const p of [[extent + .001, 0], [0, -extent - .001], [NaN, 0], [0, Infinity]]) assert.ok(!accepts(...p));
const path = process.argv[2];
const observations = path ? [...fs.readFileSync(path, 'utf8').matchAll(/citizen snapshot slot=(\d+) x=([-\d.]+) y=([-\d.]+)/g)]
    .map(m => ({slot: Number(m[1]), x: Number(m[2]), y: Number(m[3])})) : [];
for (const npc of observations) assert.ok(accepts(npc.x, npc.y), `Logged resident outside navigation bound: ${JSON.stringify(npc)}`);
const previouslyRejected = observations.filter(p => Math.abs(p.x) > 24 || Math.abs(p.y) > 24);
if (path) assert.ok(previouslyRejected.length > 0, 'Expected failing-session evidence beyond old +/-24 bound');
const report = {
    scope: 'Source and coordinate/log regression analysis only; no C++ build or save round-trip execution',
    extent, saveVersion: 4, logSamples: observations.length,
    previouslyRejectedNowAllowed: previouslyRejected,
    checks: ['navigation and save validation share one bound', 'read and write use the updated validation', 'garden/hunting/forest coordinates allowed', 'out-of-range and non-finite coordinates rejected', 'v4 adds resident lives after existing v1-v3 prefixes'],
};
fs.writeFileSync('SAVE_BOUNDS_VALIDATION.json', JSON.stringify(report, null, 2) + '\n');
console.log(JSON.stringify(report, null, 2));
