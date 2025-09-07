#ifndef VOLUMEMESH_H 
#define VOLUMEMESH_H

#include <vector>

#include "vertex.h"
#include "surfacemesh.h"

class VolumeMesh
{
public:
    bool create_uniform_mesh(const SurfaceMesh& surface_mesh, double grid_length);
    std::vector<Vertex>& vertices();
    std::vector<int>& tetrahedra();

private:
    std::vector<Vertex> m_vertices{};
    std::vector<int> m_tetrahedra{}; // always a multiple of 4
};

#endif // VOLUME_MESH_H