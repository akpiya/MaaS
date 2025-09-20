#include "volumemesh.h"

#include <expected>
#include <spdlog/spdlog.h>
#include <vtu11/vtu11.hpp>

std::expected<void, std::string> VolumeMesh::to_csv(const std::string& filename) {
    spdlog::info("start csv write");
    std::ofstream csv_file(filename);
    if (!csv_file.is_open()) {
        return std::unexpected("VolumeMesh::to_csv - Could not open file " + filename);
    }
    
    csv_file << "x,y,z,sign\n";
    
    for (const auto& vertex : vertices) {
        csv_file << vertex.coords[0] << "," << vertex.coords[1] << "," << vertex.coords[2] << "," << vertex.sign << "\n";
    }
    
    csv_file.close();
    spdlog::info("wrote csv to {}",filename);
    return {};
}

std::expected<void, std::string> VolumeMesh::to_obj(const std::string& filename) {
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

std::expected<void, std::string> VolumeMesh::to_vtu(const std::string& filename, const std::string& format) {

    spdlog::info("start vtu write");
 
    std::vector<double> points {};
    std::vector<vtu11::VtkIndexType> connectivity {};
    std::vector<vtu11::VtkIndexType> offsets {};
    std::vector<vtu11::VtkCellType> types {};
    

    for (std::size_t i { 0 }; i < vertices.size(); ++i) {
        points.push_back(vertices[i].coords[0]);
        points.push_back(vertices[i].coords[1]);
        points.push_back(vertices[i].coords[2]);
    }
    
    for (std::size_t i { 1 }; i <= tetrahedra.size() / 4; ++i) {
        offsets.push_back(4 * i);
        types.push_back(10);
        for (std::size_t j { 0 }; j < 4; ++j) {
            connectivity.push_back(tetrahedra[4 * (i - 1) + j]);
        }
    }

    vtu11::Vtu11UnstructuredMesh mesh { points, connectivity, offsets, types };

    vtu11::writeVtu(filename, mesh, std::vector<vtu11::DataSetInfo> {}, std::vector<vtu11::DataSetData> {}, format);
    spdlog::info("wrote vtu to {}",filename);
    return {};
}

