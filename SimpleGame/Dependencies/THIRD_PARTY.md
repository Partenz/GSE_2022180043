# Third-party notices

## cgltf 1.15

- Upstream: https://github.com/jkuhlmann/cgltf
- Pinned source: https://raw.githubusercontent.com/jkuhlmann/cgltf/v1.15/cgltf.h
- Local file: `cgltf.h`
- SHA-256: `e378a21c084bf1f288bb799de827bb26906efb024255f1ecf1705ea13f11c6ec`
- License: MIT. The full upstream copyright and license notice is retained at the end of the unmodified header.
- Use: glTF 2.0/GLB parsing and accessor decoding. `ArtAsset.cpp` is the only translation unit defining `CGLTF_IMPLEMENTATION`.
- No runtime DLL, package manager, or network access is required.

Other dependencies already in this directory retain their existing notices.

## GLFW 3.4

Complete unmodified upstream source and zlib/libpng license: `GLFW/glfw-3.4/`.
Source provenance, archive hash and build instructions: `GLFW/README.md`.
Per-file SHA-256: `GLFW/upstream-manifest.json`. The application statically links the bundled Windows source project; no GLFW runtime DLL is required.

## GLEW runtime copies

Existing repository DLLs are also packaged at `GLEW/bin/Win32` and `GLEW/bin/x64` for reproducible deployment. See `GLEW/README.md`. Existing header copyright/license notices remain intact.
