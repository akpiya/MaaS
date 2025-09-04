#ifndef VOLUMEMESH_H 
#define VOLUMEMESH_H

#include <vector>

#include "Vertex.h"
#include "surfacemesh.h"

class VolumeMesh
{
public:
    bool create_uniform_mesh(const SurfaceMesh& surface_mesh, double grid_length);
    
private:
    std::vector<Vertex> m_vertices{};
    std::vector<std::vector<int>> m_tetrahedra{};
};

#endif // VOLUME_MESH_H