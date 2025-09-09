#include "isosurfacemesher.h"
#include "bvh/v2/default_builder.h"
#include "bvh/v2/executor.h"
#include "bvh/v2/stack.h"
#include "surfacemesh.h"

#define TINYOBJLOADER_IMPLEMENTATION
#include <tiny_obj_loader.h>
#include <expected>
#include <string>
#include <vector>
#include <algorithm>
#include <limits>
#include <cmath>
#include <utility>
#include <cassert>
#include <spdlog/spdlog.h>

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
            len_array[i] = static_cast<int>(std::ceil((max_array[i] - min_array[i]) / (config.grid_length))) + 2 * config.border;

            // offset min_array according to border padding
            min_array[i] -= config.grid_length * config.border;
        }

        spdlog::info("generate_bounding_box(): MinX {:03.2f} MinY {:03.2f} MinZ {:03.2f}", min_array[0], min_array[1], min_array[2]);
        spdlog::info("generate_bounding_box(): MinY {:03.2f} MaxY {:03.2f} MaxZ {:03.2f}", max_array[0], max_array[1], max_array[2]);
        spdlog::info("generate_bounding_box(): LenX {0:d} LenY {1:d} LenZ {2:d}", len_array[0], len_array[1], len_array[2]);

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

std::expected<void, std::string> IsosurfaceMesher::run() {
    auto result = obj_to_meshes();
    if (!result.has_value())
        return result;
    result = sign_volume_vertices();
    return {};
}

std::expected<void, std::string> IsosurfaceMesher::obj_to_meshes() {
    tinyobj::ObjReaderConfig reader_config {};
    reader_config.triangulate = true;
    reader_config.triangulation_method = "earcut";

    tinyobj::ObjReader reader;
    if (!reader.ParseFromFile(m_config.input_filename, reader_config)) {
        return std::unexpected("Error in Mesher::obj_to_meshes(): " + reader.Error());
    }

    auto volume_gen_result = generate_volume_mesh(reader);
    if (!volume_gen_result.has_value()) {
        return std::unexpected("Error in Mesher::obj_to_meshes(): " + volume_gen_result.error());
    }

    auto surface_gen_result = generate_surface_mesh(reader);
    if (!surface_gen_result.has_value()) {
        return std::unexpected("Error in Mesher::obj_to_meshes(): " + surface_gen_result.error());
    }
    
    return {};
}

std::expected<void, std::string> IsosurfaceMesher::sign_volume_vertices() {
    for (auto& vertex : m_volume_mesh.vertices) {
        if (vertex.sign != Vertex::Sign::Zero) continue;
        
        SurfaceMesh::Ray ray {
            SurfaceMesh::Vec3(vertex.coords[0], vertex.coords[1], vertex.coords[2]),
            SurfaceMesh::Vec3(1.0 / 3.0, 2.0 / 3.0, 2.0 / 3.0),
        };
        
        int intersection_count { count_ray_intersections(ray) };
        
        vertex.sign = (intersection_count % 2 == 1) ? 
            Vertex::Sign::Positive : Vertex::Sign::Negative;
    }

    return {};
}

int IsosurfaceMesher::count_ray_intersections(SurfaceMesh::Ray& ray) {
    int intersection_count = 0;
    bvh::v2::SmallStack<SurfaceMesh::Bvh::Index, 64> stack;
    
    m_surface_mesh.bvh.intersect<false, false>(
        ray, m_surface_mesh.bvh.get_root().index, stack,
        [&] (size_t first, size_t last) -> bool {
                for (size_t i = first; i < last; ++i) {
                size_t j = i;
                if (auto hit = m_surface_mesh.precomputed_tris[j].intersect(ray)) {
                    ++intersection_count;
                }
            }
            return true;
        }
    );

    return intersection_count;
}


std::expected<void, std::string> IsosurfaceMesher::generate_volume_mesh(const tinyobj::ObjReader& reader) {
    auto& attrib { reader.GetAttrib() };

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
                    auto res = generate_tetrahedra_in_dir(
                        coord_idxs,
                        vtx_coord,
                        vtxs2idxs, 
                        dir
                    );
                    if (!res.has_value())
                        return res;
                }
            }
        }
    }
    return {};
}


std::expected<void, std::string> IsosurfaceMesher::generate_surface_mesh(const tinyobj::ObjReader& reader) {
    auto& attrib { reader.GetAttrib() };
    auto& shapes  { reader.GetShapes() };

    assert((shapes.size() == 1) && "Expecting only one shape");

    m_surface_mesh.tris.clear();

    for (std::size_t shapes_idx { 0 }; shapes_idx < shapes[0].mesh.indices.size(); shapes_idx += 3) {
        std::array<SurfaceMesh::Vec3, 3> tri_vtxs;

        for (std::size_t shapes_offset { 0 }; shapes_offset < 3; ++shapes_offset) {
            auto vtx_idx { shapes[0].mesh.indices[shapes_idx + shapes_offset].vertex_index };

            for (std::size_t vtx_offset { 0 }; vtx_offset < 3; ++vtx_offset) {
                tri_vtxs[shapes_offset].values[vtx_offset] = attrib.vertices[3*vtx_idx + vtx_offset];
            }
        }
        m_surface_mesh.tris.emplace_back(tri_vtxs[0], tri_vtxs[1], tri_vtxs[2]);
    }

    bvh::v2::ThreadPool thread_pool;
    bvh::v2::ParallelExecutor executor(thread_pool);

    m_surface_mesh.bboxes.resize(m_surface_mesh.tris.size());
    m_surface_mesh.centers.resize(m_surface_mesh.tris.size());
    m_surface_mesh.precomputed_tris.resize(m_surface_mesh.tris.size());

    executor.for_each(0, m_surface_mesh.tris.size(), [&] (size_t begin, size_t end) {
        for (size_t i = begin; i < end; ++i) {
            m_surface_mesh.bboxes[i] = m_surface_mesh.tris[i].get_bbox();
            m_surface_mesh.centers[i] = m_surface_mesh.tris[i].get_center();
        }
    });

    typename bvh::v2::DefaultBuilder<SurfaceMesh::Node>::Config config;
    config.quality = bvh::v2::DefaultBuilder<SurfaceMesh::Node>::Quality::High;
    m_surface_mesh.bvh = bvh::v2::DefaultBuilder<SurfaceMesh::Node>::build(
        thread_pool, 
        m_surface_mesh.bboxes,
        m_surface_mesh.centers, 
        config
    );

    static constexpr bool should_permute { true };
    executor.for_each(0, m_surface_mesh.tris.size(), [&](size_t begin, size_t end) {
        for (size_t i = begin; i < end; ++i) {
            auto j = should_permute ? m_surface_mesh.bvh.prim_ids[i] : i;
            m_surface_mesh.precomputed_tris[i] = SurfaceMesh::PrecomputedTri(m_surface_mesh.tris[j]);
        }
    });
    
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

void IsosurfaceMesher::prune_volume_mesh() {
    std::vector<char> keep_idxs(m_volume_mesh.vertices.size(), 0);
    std::vector<Vertex> new_vertices{};
    std::vector<int> new_tetrahedra{};
    std::vector<int> old_to_new(m_volume_mesh.vertices.size(), 0);

    for (std::size_t start { 0 }; start < m_volume_mesh.tetrahedra.size(); start += 4) {
        bool tetra_needed = false;
        for (std::size_t offset { 0 }; offset < 4; ++offset) {
            int vtx_idx { m_volume_mesh.tetrahedra[start + offset] };
            if (m_volume_mesh.vertices[vtx_idx].sign != Vertex::Sign::Negative) {
                tetra_needed = true;
                break;
            }
        }

        if (tetra_needed) {
            for (std::size_t offset { 0 }; offset < 4; ++offset) {
                int vtx_idx { m_volume_mesh.tetrahedra[start + offset] };
                keep_idxs[vtx_idx] = 1;
            }
        }
    }
    
    // map old to new vertex indices
    for (std::size_t old_idx { 0 }; old_idx < keep_idxs.size(); ++old_idx) {
        if (!keep_idxs[old_idx])
            continue;
        old_to_new[old_idx] = new_vertices.size();
        new_vertices.push_back(m_volume_mesh.vertices[old_idx]);
    }
    
    // remove/update tetrahedra
    for (std::size_t idx { 0 }; idx < m_volume_mesh.tetrahedra.size(); idx += 4) {
        bool keep_tetrahedra { true };
        for (std::size_t offset { 0 }; offset < 4; ++offset) {
            if (!keep_idxs[m_volume_mesh.tetrahedra[idx + offset]]) {
                keep_tetrahedra = false;
                break;
            }
        }

        if (!keep_tetrahedra)
            continue;

        for (std::size_t offset { 0 }; offset < 4; ++offset) {
            auto vtx_idx { m_volume_mesh.tetrahedra[idx + offset]};
            new_tetrahedra.push_back(old_to_new[vtx_idx]);
        }
    }

    m_volume_mesh.vertices = new_vertices;
    m_volume_mesh.tetrahedra = new_tetrahedra;
}

std::expected<void, std::string> IsosurfaceMesher::to_csv(const std::string& filename) {
    return m_volume_mesh.to_csv(filename);
}

std::expected<void, std::string> IsosurfaceMesher::to_obj(const std::string& filename) {
    return m_volume_mesh.to_obj(filename);
}
