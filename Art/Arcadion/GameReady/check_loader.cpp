#include "ArcMeshLoader.hpp"
#include <iostream>
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    try {
        const auto mesh = arcadion::Load(argv[1]);
        std::cout << mesh.vertices.size() << " vertices, " << mesh.indices.size() / 3 << " triangles\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
