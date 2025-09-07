#ifndef SURFACEMESH_H
#define SURFACEMESH_H

#include <vector>

#include "vertex.h"

struct SurfaceMesh {
    std::vector<Vertex> vertices;
    std::vector<int> triangle;
};

#endif // SURFACEMESH_H