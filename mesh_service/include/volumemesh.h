#ifndef VOLUMEMESH_H 
#define VOLUMEMESH_H

#include <vector>
#include <fstream>
#include <expected>

#include "vertex.h"

struct VolumeMesh
{
    std::vector<Vertex> vertices{};
    std::vector<int> tetrahedra{}; // always a multiple of 4

    std::expected<void, std::string> to_csv(const std::string& filename);
    std::expected<void, std::string> to_obj(const std::string& filename);
    std::expected<void, std::string> to_vtu(const std::string& filename, const std::string& format);
};

#endif // VOLUME_MESH_H