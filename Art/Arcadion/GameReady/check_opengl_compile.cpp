#include "../../../SimpleGame/Dependencies/glew.h"
#include "ArcMeshOpenGL.hpp"
// Compile only: verifies compatibility with this repository's OpenGL declarations.
void CheckArcadionUploadAndDraw(const arcadion::Mesh& mesh) {
    auto gpu = arcadion::Upload(mesh);
    arcadion::Draw(gpu);
    arcadion::Destroy(gpu);
}
