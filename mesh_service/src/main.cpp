#include <vector>
#include <iostream>
#include <fstream>

#include "constants.h"
#include "isosurfacemesher.h"
#include "mesher.h"

void write_vertices_to_csv(IsosurfaceMesher& isomesh, const std::string& filename) {
    std::ofstream csv_file(filename);
    if (!csv_file.is_open()) {
        std::cerr << "Error: Could not open file " << filename << " for writing" << std::endl;
        return;
    }
    
    csv_file << "x,y,z, color\n";
    
    for (const auto& vertex : isomesh.m_volume_mesh.vertices()) {
        csv_file << vertex.coords[0] << "," << vertex.coords[1] << "," << vertex.coords[2] << "," << vertex.color << "\n";
    }
    
    csv_file.close();
    std::cout << "Vertices written to " << filename << std::endl;
}

void write_vertices_to_obj(IsosurfaceMesher& isomesh, const std::string filename) {
    std::ofstream obj_file(filename);
    if (!obj_file.is_open()) {
        std::cerr << "Error: Could not open file " << filename << " for writing" << std::endl;
        return;
    }
    for (const auto& vertex : isomesh.m_volume_mesh.vertices()) {
        obj_file << std::showpoint << "v " << vertex.coords[0] << " " << vertex.coords[1] << " " << vertex.coords[2] << '\n';
    }

    for (std::size_t i { 0 }; i < isomesh.m_volume_mesh.tetrahedra().size(); i += 4) {
        auto& tet_array { isomesh.m_volume_mesh.tetrahedra() };
        for (std::size_t j { 0 }; j < 4; ++j) {
            obj_file << "f";
            for (std::size_t offset { 0 }; offset < 4; ++offset) {
                if (offset == j)
                    continue;
                obj_file << std::showpoint << " " << (tet_array[i + offset] + 1);
            }
            obj_file << "\n";
        }
    }
}

int main()
{
    MesherConfig config {};
    config.input_filename = "/Users/akash/Documents/Projects/MaaS/mesh_service/tests/data/cube.obj";
    config.border = 0;
    config.grid_length = 0.5;

    IsosurfaceMesher isomesh { config };    
    auto result = isomesh.obj_to_meshes();
    if (!result) {
        std::cout << result.error() << std::endl;
        return 1;
    }
    std::cout << isomesh.m_volume_mesh.vertices().size() << std::endl;
    write_vertices_to_obj(isomesh, "volume_mesh_vertices.obj");

    return 0;
}
