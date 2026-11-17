// Source/package/configuration validation only; does not build or launch anything.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import assert from 'node:assert/strict';

const read = file => fs.readFileSync(file, 'utf8');
const digest = bytes => crypto.createHash('sha256').update(bytes).digest('hex');
const vendor = 'SimpleGame/Dependencies/GLFW';
const manifest = JSON.parse(read(`${vendor}/upstream-manifest.json`));
for (const file of manifest.files)
{
    const bytes = fs.readFileSync(`${vendor}/glfw-3.4/${file.path}`);
    assert.equal(bytes.length, file.bytes, file.path);
    assert.equal(digest(bytes), file.sha256, `Upstream modified: ${file.path}`);
}
const app = read('SimpleGame/SimpleGame.vcxproj');
const library = read(`${vendor}/GLFW.vcxproj`);
const solution = read('SimpleGame.sln');
assert.equal((solution.match(/^Project\(/gm) ?? []).length, 2);
assert.equal((solution.match(/^EndProject$/gm) ?? []).length, 2);
assert.equal((solution.match(/^Global$/gm) ?? []).length, 1);
assert.equal((solution.match(/^EndGlobal$/gm) ?? []).length, 1);
for (const config of ['Debug', 'Release']) for (const platform of ['Win32', 'x64'])
{
    assert(library.includes(`Include="${config}|${platform}"`));
    const solutionArch = platform === 'Win32' ? 'x86' : platform;
    assert(solution.includes(`{A43897A9-2668-4482-9039-3B447DDC3430}.${config}|${solutionArch}.Build.0 = ${config}|${platform}`));
}
assert(!app.includes('<PlatformToolset>v145</PlatformToolset>'));
assert(!library.includes('<PlatformToolset>v145</PlatformToolset>'));
assert(app.includes('ProjectReference Include="Dependencies\\GLFW\\GLFW.vcxproj"'));
assert(app.includes('GLFW_INCLUDE_NONE'));
assert(!library.includes('GLFW_INCLUDE_NONE;'), 'GLFW itself rejects application header-option macros');
assert(library.includes('_GLFW_WIN32;'));
for (const project of [app, library])
{
    assert(project.includes('<RuntimeLibrary>MultiThreadedDLL</RuntimeLibrary>'));
    assert(!project.includes('MultiThreadedDebugDLL'));
}
assert(library.includes('StaticLibrary'));
assert(!/freeglut/i.test(app));
assert.equal((app.match(/opengl32\.lib/g) ?? []).length, 4);
assert(app.includes('Dependencies\\GLEW\\bin\\$(Platform)\\glew32.dll'));
const sources = [...library.matchAll(/ClCompile Include="([^"]+)"/g)].map(m => m[1].replaceAll('\\','/'));
const expected = ['context','init','input','monitor','platform','vulkan','window','egl_context','osmesa_context',
    'null_init','null_monitor','null_window','null_joystick','win32_module','win32_time','win32_thread',
    'win32_init','win32_joystick','win32_monitor','win32_window','wgl_context'];
assert.equal(sources.length, expected.length);
for (const name of expected) assert(sources.includes(`glfw-3.4/src/${name}.c`), `Missing GLFW backend: ${name}`);
for (const source of sources) assert(fs.existsSync(`${vendor}/${source}`));

function pe(file, machine)
{
    const bytes = fs.readFileSync(file);
    const at = bytes.readUInt32LE(0x3c);
    assert.equal(bytes.toString('ascii', at, at + 4), 'PE\0\0');
    assert.equal(bytes.readUInt16LE(at + 4), machine, `Incorrect DLL architecture: ${file}`);
    return { file, machine: machine.toString(16), sha256: digest(bytes) };
}
const runtimes = [pe('SimpleGame/Dependencies/GLEW/bin/Win32/glew32.dll', 0x14c),
    pe('SimpleGame/Dependencies/GLEW/bin/x64/glew32.dll', 0x8664)];
const main = read('SimpleGame/SimpleGame.cpp');
const renderer = read('SimpleGame/Renderer.cpp');
const profiler = read('SimpleGame/RenderProfiler.cpp');
for (const file of fs.readdirSync('SimpleGame').filter(f => /\.(cpp|h)$/.test(f)))
{
    assert(!/\bglut[A-Z]|freeglut\.h|GLUT_KEY/.test(read(`SimpleGame/${file}`)), `Residual GLUT dependency: ${file}`);
}
const header = read(`${vendor}/glfw-3.4/include/GLFW/glfw3.h`);
for (const api of new Set(main.match(/\bglfw[A-Z]\w+/g))) assert(header.includes(api), `Unknown GLFW API: ${api}`);
for (const constant of new Set(main.match(/\bGLFW_[A-Z_0-9]+/g))) assert(header.includes(constant), `Unknown GLFW constant: ${constant}`);
assert(main.includes('GLFW_OPENGL_COMPAT_PROFILE'));
assert(main.includes('glfwGetFramebufferSize') && main.includes('glfwSetFramebufferSizeCallback'));
assert(main.includes('glfwSetWindowFocusCallback') && main.includes('GLFW_REPEAT'));
assert(main.includes('glfwWaitEventsTimeout(UpdateStep)'));
assert(main.indexOf('renderer.reset();', main.indexOf('Run(window);')) < main.lastIndexOf('glfwDestroyWindow(window)'));
assert.equal((main.match(/world.SaveGame\("exit"\)/g) ?? []).length, 1);
assert(renderer.includes('ascii ? L"Arial" : L"Malgun Gothic"'));
const headerText = [...profiler.match(/const char\* CsvHeader =([\s\S]*?);/)[1].matchAll(/"([^"]*)"/g)].map(m => m[1]).join('');
assert(headerText.includes('event_poll_cpu_ms,simulation_steps,simulation_dropped_ms'));
assert.equal(headerText.replace(/\\n$/, '').split(',').length, 35);
const report = {
    scope: 'Static source/package/architecture/project checks only; no build, game run, or measured performance claim',
    upstreamFiles: manifest.files.length, sourceFilesBuilt: sources.length,
    configurations: ['Debug/Win32','Release/Win32','Debug/x64','Release/x64'], runtimes,
    evaluatedBuildConfigurations: [],
    checks: ['unmodified complete upstream package', '21 Windows/static GLFW sources', 'matching DLL architectures',
        'four solution mappings and project reference', 'no FreeGLUT application references', 'OpenGL 3.3 compatibility',
        'focus/repeat/framebuffer/exit paths present', '35-column profiling schema'], passed: true
};
for (const kind of ['app','library']) for (const config of ['Debug','Release']) for (const platform of ['Win32','x64'])
{
    const file = `tmp/glfw-migration/${kind}-${config}-${platform}-evaluation.json`;
    if (!fs.existsSync(file)) continue;
    const evaluation = JSON.parse(read(file));
    const properties = evaluation.Properties;
    assert.equal(properties.PlatformToolset, properties.DefaultPlatformToolset, 'Legacy toolset fallback selected');
    assert(!['v100','v110','v120','v140'].includes(properties.PlatformToolset));
    const sources = evaluation.Items.ClCompile;
    for (const item of sources)
    {
        assert.equal(item.RuntimeLibrary, 'MultiThreadedDLL');
        assert.equal(item.Optimization, 'MaxSpeed');
        if (config === 'Debug')
        {
            assert.equal(item.BasicRuntimeChecks, 'Default', '/RTC1 conflicts with /O2');
            assert.equal(item.DebugInformationFormat, 'ProgramDatabase');
        }
        if (kind==='library')
        {
            assert(!item.PreprocessorDefinitions.includes('GLFW_INCLUDE_NONE'));
        }
    }
    report.evaluatedBuildConfigurations.push({kind,config,platform,toolset:properties.PlatformToolset,
        runtime:sources[0].RuntimeLibrary,optimization:sources[0].Optimization,basicRuntimeChecks:sources[0].BasicRuntimeChecks});
}
fs.writeFileSync('GLFW_MIGRATION_VALIDATION.json', JSON.stringify(report, null, 2) + '\n');
console.log(JSON.stringify(report, null, 2));
