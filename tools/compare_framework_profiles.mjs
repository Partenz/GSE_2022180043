// Compare actual profiler CSVs; no game launch or build. Use matching Release scenes/settings.
import fs from 'node:fs';
import assert from 'node:assert/strict';

const [baselinePath, candidatePath, outputPath = 'FRAMEWORK_PERFORMANCE_COMPARISON.json'] = process.argv.slice(2);
if (!baselinePath || !candidatePath)
{
    console.error('Usage: node tools/compare_framework_profiles.mjs BEFORE.csv AFTER.csv [REPORT.json]');
    process.exit(2);
}
function readCsv(file)
{
    const lines = fs.readFileSync(file,'utf8').trim().split(/\r?\n/);
    const columns = lines.shift().replace(/^\uFEFF/,'').split(',');
    const rows = lines.filter(Boolean).map((line, index) =>
    {
        const values = line.split(',');
        assert.equal(values.length, columns.length, `${file}: row ${index+2} column count`);
        return Object.fromEntries(columns.map((key,i) => [key, Number(values[i])]));
    });
    // Skip cold shader/model/font loading. This is not an engine performance test by itself.
    const warm = rows.filter(row => row.elapsed_s >= 10 && row.frame_interval_ms > 0);
    assert(warm.length >= 30, `${file}: need 30+ frames after the first 10 seconds`);
    for (const key of ['frame_interval_ms','draw_cpu_ms','update_cpu_ms','swap_cpu_ms','draw_calls'])
        assert(warm.every(r => Number.isFinite(r[key]) && r[key] >= 0), `${file}: invalid ${key}`);
    const metrics = {};
    for (const key of ['frame_interval_ms','draw_cpu_ms','update_cpu_ms','swap_cpu_ms','draw_calls',
        'event_poll_cpu_ms','simulation_steps','simulation_dropped_ms','instance_upload_bytes','glyph_misses'])
    {
        const values = warm.map(row=>row[key]).filter(Number.isFinite).sort((a,b)=>a-b);
        if (!values.length) { metrics[key] = null; continue; }
        const percentile = fraction => values[Math.max(0, Math.ceil(values.length*fraction)-1)];
        metrics[key] = {mean:values.reduce((a,b)=>a+b,0)/values.length, p50:percentile(.5), p95:percentile(.95), p99:percentile(.99)};
    }
    const elapsedMs = warm.reduce((sum,row)=>sum+row.frame_interval_ms,0);
    return {file, frames:warm.length, fps:warm.length*1000/elapsedMs, metrics,
        context:Object.fromEntries(['width','height','fx_mask','batching'].map(key=>[key,[...new Set(warm.map(row=>row[key]))]]))};
}
const baseline = readCsv(baselinePath), candidate = readCsv(candidatePath);
const contextMatches = JSON.stringify(baseline.context) === JSON.stringify(candidate.context);
const percent = (a,b) => a > 0 ? (b/a-1)*100 : b === 0 ? 0 : null;
const changes = {};
for (const key of ['frame_interval_ms','draw_cpu_ms','update_cpu_ms','swap_cpu_ms','draw_calls'])
{
    changes[key] = {meanPercent:percent(baseline.metrics[key].mean,candidate.metrics[key].mean),
        p95Percent:percent(baseline.metrics[key].p95,candidate.metrics[key].p95)};
}
const report = {
    scope:'Measured CSV comparison only. Same route/camera/seed/VSync/driver/settings are required; CPU time is not GPU time.',
    warmupSeconds:10, contextMatches, baseline, candidate, changes,
    reviewRequired: !contextMatches || changes.draw_cpu_ms.p95Percent === null || changes.draw_cpu_ms.p95Percent > 10 ||
        changes.frame_interval_ms.p95Percent === null || changes.frame_interval_ms.p95Percent > 10 ||
        Math.abs(changes.draw_calls.meanPercent ?? Infinity) > 5,
    caveats:['Mean update cost per rendered frame falls on high-refresh displays because simulation stays at 60 Hz.',
        'VSync wait belongs to swap_cpu_ms; do not compare VSync-on with VSync-off as framework overhead.',
        'Different geometry/streaming/active NPCs can change draw counts and timings independently of GLFW.']
};
fs.writeFileSync(outputPath,JSON.stringify(report,null,2)+'\n');
console.log(JSON.stringify({outputPath,contextMatches,baselineFps:baseline.fps,candidateFps:candidate.fps,reviewRequired:report.reviewRequired,changes},null,2));
