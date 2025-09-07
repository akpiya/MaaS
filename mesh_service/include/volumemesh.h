#ifndef VOLUMEMESH_H 
#define VOLUMEMESH_H

#include <vector>

#include "vertex.h"

struct VolumeMesh
{
    std::vector<Vertex> vertices{};
    std::vector<int> tetrahedra{}; // always a multiple of 4

    std::expected<void, std::string> to_csv(const std::string filename);
    std::expected<void, std::string> to_obj(const std::string filename);
};

std::expected<void, std::string> VolumeMesh::to_csv(const std::string filename) {
    std::ofstream csv_file(filename);
    if (!csv_file.is_open()) {
        return std::unexpected("VolumeMesh::to_csv - Could not open file " + filename);
    }
    
    csv_file << "x,y,z,color\n";
    
    for (const auto& vertex : vertices) {
        csv_file << vertex.coords[0] << "," << vertex.coords[1] << "," << vertex.coords[2] << "," << vertex.color << "\n";
    }
    
    csv_file.close();
    return {};
}

std::expected<void, std::string> VolumeMesh::to_obj(const std::string filename) {
    std::ofstream obj_file(filename);
    if (!obj_file.is_open()) {
        return std::unexpected("VolumeMesh::to_obj - Could not open file " + filename);
    }
    for (const auto& vertex : vertices) {
        obj_file << std::showpoint << "v " << vertex.coords[0] << " " << vertex.coords[1] << " " << vertex.coords[2] << '\n';
    }

    for (std::size_t i { 0 }; i < tetrahedra.size(); i += 4) {
        for (std::size_t j { 0 }; j < 4; ++j) {
            obj_file << "f";
            for (std::size_t offset { 0 }; offset < 4; ++offset) {
                if (offset == j)
                    continue;
                obj_file << std::showpoint << " " << (tetrahedra[i + offset] + 1);
            }
            obj_file << "\n";
        }
    }
    return {};
}

#endif // VOLUME_MESH_H