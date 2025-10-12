#ifndef VOLUMEMESH_H 
#define VOLUMEMESH_H

#include <vector>
#include <fstream>

#include "vertex.h"

struct VolumeMesh
{
    std::vector<Vertex> vertices{};
    std::vector<int> tetrahedra{}; // always a multiple of 4

    void to_csv(const std::string& filename);
    void to_obj(const std::string& filename);
    void to_vtu(const std::string& filename, const std::string& format);
};

#endif // VOLUME_MESH_H