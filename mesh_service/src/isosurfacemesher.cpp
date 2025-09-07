#include "isosurfacemesher.h"

#define TINYOBJLOADER_IMPLEMENTATION
#include <tiny_obj_loader.h>
#include <expected>
#include <string>
#include <vector>
#include <algorithm>
#include <limits>
#include <cmath>
#include <utility>

#include "vertex.h"
#include "mesher.h"
#include "constants.h"

namespace {
    /// @brief Finds min value and number of grid points along each dimension
    /// @return Mesh min and length along each dimension ((minX, numX), (minY, ...))
    ArrD<std::pair<double, int>> generate_bounding_box(const tinyobj::attrib_t& attrib, const MesherConfig& config) {
        ArrD<double> min_array {};
        ArrD<double> max_array {};
        ArrD<int> len_array {};

        min_array.fill(std::numeric_limits<double>::max());
        max_array.fill(std::numeric_limits<double>::lowest());

        for (std::size_t i { 0 }; i < attrib.vertices.size(); i += 3) {
            for (std::size_t j { 0 }; j < 3; ++j) {
                auto idx { i + j };
                min_array[j] = std::min(min_array[j], static_cast<double>(attrib.vertices[idx]));
                max_array[j] = std::max(max_array[j], static_cast<double>(attrib.vertices[idx]));
            }
        }

        for (std::size_t i { 0 }; i < Constants::DIMENSIONS; ++i) {
            len_array[i] = static_cast<int>(std::ceil((max_array[i] - min_array[i])) / (config.grid_length)) + 2 * config.border;

            // offset min_array according to border padding
            min_array[i] -= config.grid_length * config.border;
        }
        return {std::make_pair(min_array[0], len_array[0]),
                std::make_pair(min_array[1], len_array[1]),
                std::make_pair(min_array[2], len_array[2])};
    }

    int get_or_insert_vertex_idx(ArrD<int> idx_coord, ArrD<double> coord, Vertex::Color color, VertexHashMap& vtxs2idxs, std::vector<Vertex>& vtxs) {
        auto key { std::make_tuple(idx_coord[0], idx_coord[1], idx_coord[2], color) };
        auto [it, inserted] = vtxs2idxs.try_emplace(key, vtxs.size());

        if (inserted) {
            vtxs.push_back( Vertex {
                coord[0], coord[1], coord[2],
                color,
                Vertex::Sign::Zero
            });
        }
        return it->second;
    }
}

#ifdef UNIT_TEST
// Expose for testing only
ArrD<std::pair<double, int>>
test_generate_bounding_box(const tinyobj::attrib_t& attrib, const MesherConfig& config) {
    return generate_bounding_box(attrib, config);
}
#endif

bool IsosurfaceMesher::run() {
    auto result = obj_to_meshes();
    return result.has_value();
}

std::expected<void, std::string> IsosurfaceMesher::obj_to_meshes() {
    tinyobj::ObjReaderConfig reader_config {};
    reader_config.triangulate = true;
    reader_config.triangulation_method = "earcut";

    tinyobj::ObjReader reader;
    if (!reader.ParseFromFile(m_config.input_filename, reader_config)) {
        return std::unexpected("Error in Mesher::obj_to_meshes(): " + reader.Error());
    }

    auto& attrib { reader.GetAttrib() };
    auto& shapes { reader.GetShapes() };

    // array{ (minX, numX), (minY, numY), (minZ, numZ)}
    auto volume_mesh_dims = generate_bounding_box(attrib, m_config);

    VertexHashMap vtxs2idxs {};


    // create uniform tetrahedra mesh in positive x, y, z direction.
    // creates 12 tetrahedra per iteration across 3 faces
    for (int i { 0 }; i < volume_mesh_dims[0].second - 1; ++i) {
        for (int j { 0 }; j < volume_mesh_dims[1].second - 1; ++j) {
            for (int k { 0 }; k < volume_mesh_dims[2].second - 1; ++k) {

                std::array<int, Constants::DIMENSIONS> coord_idxs {
                    i, j, k
                };

                std::array<double, Constants::DIMENSIONS> vtx_coord {
                    volume_mesh_dims[0].first + m_config.grid_length * i,
                    volume_mesh_dims[1].first + m_config.grid_length * j,
                    volume_mesh_dims[2].first + m_config.grid_length * k,
                }; 

                for (int dir = 0; dir < Constants::DIMENSIONS; ++dir) {
                    generate_tetrahedra_in_dir(
                        coord_idxs,
                        vtx_coord,
                        vtxs2idxs, 
                        dir
                    );
                }
            }
        }
    }
    return {};
}

std::expected<void, std::string> IsosurfaceMesher::generate_tetrahedra_in_dir(
    ArrD<int> idxs_coord, 
    ArrD<double> black_coord,
    VertexHashMap& vtx2idx,
    int dir    
) {
    // Every tetrahedron is made between 2 "red" vertices and 2 "black" vertices 

    // black vertices lie on lattice (grid) points and red vertices lie in the center of the cube
    // "other" refers to to next consecutive grid point in the dir direction
    // a red and black vertex share the same idx but are offset in the coordindates
    // tetrahedron creation involves making edges between black/red other/non-other vertices
    ArrD<double> red_coord { black_coord };
    for (std::size_t i { 0 }; i < Constants::DIMENSIONS; ++i) {
        red_coord[i] += m_config.grid_length / 2.0;
    }

    // index into m_volume_mesh.vertices array
    int red_center_idx { get_or_insert_vertex_idx(
        idxs_coord,
        red_coord,
        Vertex::Color::Red, 
        vtx2idx,
        m_volume_mesh.vertices
    ) };

    ArrD<int> other_idxs_coord { idxs_coord };
    other_idxs_coord[static_cast<std::size_t>(dir)]++;

    ArrD<double> other_red_coord { red_coord };
    other_red_coord[static_cast<std::size_t>(dir)] += m_config.grid_length;

    int other_red_idx { get_or_insert_vertex_idx(
        other_idxs_coord,
        other_red_coord,
        Vertex::Color::Red, 
        vtx2idx,
        m_volume_mesh.vertices
    ) };

    constexpr std::array<std::array<int, 2>, 8> offsets = {{
        {0, 0}, {0, 1},
        {0, 1}, {1, 1},
        {1, 1}, {1, 0},
        {1, 0}, {0, 0}
    }};

    for (std::size_t i { 0 }; i < offsets.size(); i += 2) {
        std::array<int, 2> offset1 { offsets[i] };
        std::array<int, 2> offset2 { offsets[i+1] };
        std::size_t offset_idx { 0 };

        ArrD<int> first_vtx_idxs_coord  { idxs_coord };
        ArrD<int> second_vtx_idxs_coord { idxs_coord };
        ArrD<double> first_vtx_coord    { black_coord };
        ArrD<double> second_vtx_coord   { black_coord };

        first_vtx_idxs_coord[static_cast<std::size_t>(dir)]++;
        second_vtx_idxs_coord[static_cast<std::size_t>(dir)]++;
        first_vtx_coord[static_cast<std::size_t>(dir)]  += m_config.grid_length;
        second_vtx_coord[static_cast<std::size_t>(dir)] += m_config.grid_length;

        for (std::size_t j = 0; j < Constants::DIMENSIONS; ++j) {
            if (static_cast<int>(j) == dir)
                continue;
            first_vtx_idxs_coord[j] += offset1[offset_idx];
            second_vtx_idxs_coord[j] += offset2[offset_idx];

            first_vtx_coord[j]  += m_config.grid_length * offset1[offset_idx];
            second_vtx_coord[j] += m_config.grid_length * offset2[offset_idx];
            offset_idx++;
        }

        int first_idx = get_or_insert_vertex_idx(
            first_vtx_idxs_coord,
            first_vtx_coord, 
            Vertex::Color::Black,
            vtx2idx,
            m_volume_mesh.vertices
        );

        int second_idx = get_or_insert_vertex_idx(
            second_vtx_idxs_coord,
            second_vtx_coord,
            Vertex::Color::Black,
            vtx2idx,
            m_volume_mesh.vertices
        );
        
        m_volume_mesh.tetrahedra.insert(
            m_volume_mesh.tetrahedra.end(),
            { red_center_idx, other_red_idx, first_idx, second_idx }
        );
    }
    return {};
}

std::expected<void, std::string> IsosurfaceMesher::to_csv(const std::string& filename) {
    return m_volume_mesh.to_csv(filename);
}

std::expected<void, std::string> IsosurfaceMesher::to_obj(const std::string& filename) {
    return m_volume_mesh.to_obj(filename);
}