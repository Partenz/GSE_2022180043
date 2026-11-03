# Existing GLEW runtime deployment

The existing repository GLEW import libraries remain at `Dependencies/glew32.lib` and `Dependencies/x64/glew32.lib`; headers remain at `Dependencies/glew.h`, `wglew.h` and `eglew.h`.

The runtime DLLs previously stored only in output directories are also included here, so a clean checkout can deploy them even when the output folders have never existed:

- `bin/Win32/glew32.dll`: byte-for-byte copy of the original tracked `Debug/glew32.dll`.
- `bin/x64/glew32.dll`: byte-for-byte copy of the original tracked `x64/Debug/glew32.dll`.

The build's `CopyGraphicsRuntime` target selects `$(Platform)` and copies the DLL beside the executable for both Debug and Release. Existing license/copyright notices are retained in the repository's GLEW headers. GLFW itself is linked statically and adds no runtime DLL.
