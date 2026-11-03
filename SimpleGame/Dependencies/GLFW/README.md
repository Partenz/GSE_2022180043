# GLFW for GSE

GLFW **3.4** is pinned, not fetched at build time. `glfw-3.4/` contains the complete, unmodified official source archive, including public/private headers, Windows/WGL/null/EGL/OSMesa backends, upstream CMake files, documentation, examples, dependencies and license. It is a normal directory tracked by Git, not a submodule.

- Upstream: https://github.com/glfw/glfw/tree/3.4
- Archive: https://codeload.github.com/glfw/glfw/zip/refs/tags/3.4
- Archive SHA-256: `a133ddc3d3c66143eba9035621db8e0bcf34dba1ee9514a9e23e96afd39fd57a`
- License: zlib/libpng, see `glfw-3.4/LICENSE.md`.
- `upstream-manifest.json`: SHA-256 and size of every unmodified upstream file.

`GLFW.vcxproj` is the GSE integration, outside the upstream source tree. It builds the same 21 C files selected by upstream's `src/CMakeLists.txt` for Windows, into a static `glfw3.lib`. The game's ProjectReference builds and links it automatically for Win32/x64 and Debug/Release. No `glfw3.dll`, CMake, vcpkg, network, absolute developer-machine path, or separately downloaded precompiled GLFW library is needed.

Both projects use the installed Visual Studio default toolset, unless the caller supplies `PlatformToolset`. Debug uses /MDd and Release /MD. GLFW code is optimized in both modes. Generated outputs are isolated in `build/<Platform>/<Configuration>/` and ignored by Git. Source + project files are the portable library deliverable; generated compiler-specific .lib files are not committed.

The game remains Windows-only because its font, save, monitoring and OpenGL-loader paths use Windows APIs/MSVC libraries. Requirements are Visual Studio 2022 or 2026 with Desktop development with C++, Windows 10/11 SDK, and a driver supporting OpenGL 3.3 compatibility. Other operating systems/toolchains are not validated by this integration.

See the repository's `GLFW_MIGRATION.md` for frame pacing, performance checks and build instructions.
