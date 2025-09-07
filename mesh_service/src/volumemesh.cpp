#include "volumemesh.h"

std::vector<Vertex>& VolumeMesh::vertices() {
    return m_vertices;
}

std::vector<int>& VolumeMesh::tetrahedra() {
    return m_tetrahedra;
}