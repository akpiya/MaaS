#include "isosurfacemesher.h"

#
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
#include <random>
#include <spdlog/spdlog.h>
#include <bvh/v2/default_builder.h>
#include <bvh/v2/executor.h>
#include <bvh/v2/stack.h>
#include <bvh/v2/vec.h>
#include <tuple>
#include <iostream>

#include "vertex.h"
#include "mesher.h"
#include "constants.h"
#include "surfacemesh.h"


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

    int get_or_insert_vertex_idx(ArrD<int> idx_coord, ArrD<double> coord, Vertex::Color color, IsosurfaceMesher::VertexHashMap& vtxs2idxs, std::vector<Vertex>& vtxs) {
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

    int count_greater_than(const Vertex& a, const Vertex& b) {
        int count { 0 };
        for (std::size_t i {0}; i < 3; ++i)
            if (a.coords[i] > b.coords[i])
                ++count;
        return count;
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
    spdlog::info("start obj read");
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
    spdlog::info("finish obj read");
    
    return {};
}

std::expected<void, std::string> IsosurfaceMesher::sign_volume_vertices() {
    std::mt19937 r_gen(0);
    std::uniform_real_distribution<double> r_dist(-1.0, 1.0);

    for (auto& vertex : m_volume_mesh.vertices) {
        if (vertex.sign != Vertex::Sign::Zero) continue;
        int pos_count { 0 };
        int neg_count { 0 };
        for (int i {0}; i < 3; ++i) {
            SurfaceMesh::Vec3 dir { 
                r_dist(r_gen),
                r_dist(r_gen),
                r_dist(r_gen)
            };

            SurfaceMesh::Ray ray {
                SurfaceMesh::Vec3(vertex.coords[0], vertex.coords[1], vertex.coords[2]),
                bvh::v2::normalize(dir),
            };
            int intersection_count { count_ray_intersections(ray) };
            (intersection_count % 2 == 1) ? ++pos_count : ++neg_count;
        }
        vertex.sign = (pos_count > neg_count) ? Vertex::Sign::Positive : Vertex::Sign::Negative;
    }

    return {};
}

int IsosurfaceMesher::count_ray_intersections(SurfaceMesh::Ray& ray) {
    int intersection_count = 0;
    bvh::v2::SmallStack<SurfaceMesh::Bvh::Index, 64> stack;
    
    m_surface_mesh.bvh.intersect<false, true>(
        ray, m_surface_mesh.bvh.get_root().index, stack,
        [&] (size_t first, size_t last) -> bool {
            for (size_t i { first }; i < last; ++i) {
                if (auto hit = m_surface_mesh.precomputed_tris[i].intersect(ray)) {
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

std::expected<void, std::string> IsosurfaceMesher::prune_volume_mesh() {
    spdlog::info("start pruning");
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
    spdlog::info("finish pruning");
    return {};
}

std::expected<void, std::string> IsosurfaceMesher::warp_volume_mesh() {
    auto adj_vtxs = create_adj_vtxs();

    for (const auto& [vtx_idx, adj_set] : adj_vtxs) {
        Vertex vtx_1 { m_volume_mesh.vertices[vtx_idx] };
        ArrD<double> shortest_warp_point {};
        double shortest_distance { std::numeric_limits<double>::max() };

        for (const auto& adj_idx : adj_set) {
            Vertex vtx_2 { m_volume_mesh.vertices[adj_idx] };
            if (vtx_1.sign == vtx_2.sign || vtx_1.sign == Vertex::Sign::Zero || vtx_2.sign == Vertex::Sign::Zero)
                continue;

            // a cut point must exist between the two vertices
            auto intersection_point { find_intersection_between_vtxs(vtx_1, vtx_2).value() };
            double intersection_distance {};
            double point_distance {};
            for (std::size_t i { 0 }; i < 3; ++i) {
                intersection_distance += (vtx_1.coords[i] - intersection_point[i]) * (vtx_1.coords[i] - intersection_point[i]);
                point_distance += (vtx_1.coords[i] - vtx_2.coords[i]) * (vtx_1.coords[i] - vtx_2.coords[i]);
            }

            double alpha{};
            if (vtx_1.color == vtx_2.color)
                alpha = m_config.alpha_short;
            else
                alpha = m_config.alpha_long;

            if ((intersection_distance <= alpha * point_distance) && (intersection_distance < shortest_distance)) {
                shortest_distance = intersection_distance;
                shortest_warp_point = intersection_point;
            }
        }
        if (!(shortest_distance == std::numeric_limits<double>::max())) {
            m_volume_mesh.vertices[vtx_idx] = Vertex {
                shortest_warp_point[0], shortest_warp_point[1], shortest_warp_point[2],
                vtx_1.color, Vertex::Sign::Zero
            };
        }
    }
    return {};
}

std::optional<ArrD<double>> IsosurfaceMesher::find_intersection_between_vtxs(const Vertex& vtx_1, const Vertex& vtx_2) {
    SurfaceMesh::Vec3 origin{vtx_1.coords[0], vtx_1.coords[1], vtx_1.coords[2]};
    SurfaceMesh::Vec3 direction{vtx_2.coords[0] - vtx_1.coords[0], vtx_2.coords[1] - vtx_1.coords[1], vtx_2.coords[2] - vtx_1.coords[2]};
    SurfaceMesh::Vec3 norm_direction{bvh::v2::normalize(direction)};

    SurfaceMesh::Ray ray{origin, norm_direction};

    double closest_distance = std::numeric_limits<double>::max();
    ArrD<double> intersection_point {};
    bool found_intersection = false;
    bvh::v2::SmallStack<SurfaceMesh::Bvh::Index, 64> stack;
    
    m_surface_mesh.bvh.intersect<false, true>(
        ray, m_surface_mesh.bvh.get_root().index, stack,
        [&] (size_t first, size_t last) -> bool {
            for (size_t i = first; i < last; ++i) {
                if (auto hit = m_surface_mesh.precomputed_tris[i].intersect(ray)) {
                    double distance = std::get<0>(*hit); // t parameter from intersection
                    if (distance >= 0.0 && distance < closest_distance) {
                        closest_distance = distance;
                        found_intersection = true;

                        auto tri {m_surface_mesh.precomputed_tris[i].convert_to_tri()};
                        auto u { std::get<1>(*hit) };
                        auto v { std::get<2>(*hit) };
                        auto vec { (1 - u - v) * tri.p0 + u * tri.p1 + v * tri.p2 };
                        intersection_point[0] = vec[0];
                        intersection_point[1] = vec[1];
                        intersection_point[2] = vec[2];
                    }
                }
            }
            return !found_intersection; // Continue searching until we find an intersection
        }
    );

    if (found_intersection) {
        return intersection_point;
    }
    
    return std::nullopt;
}

IsosurfaceMesher::AdjacentVtxs IsosurfaceMesher::create_adj_vtxs() {
    AdjacentVtxs adj_vtxs {};

    for (std::size_t tetra_start { 0 }; tetra_start < m_volume_mesh.tetrahedra.size(); tetra_start += 4) {
        for (std::size_t i { 0 }; i < 4; ++i) {
            for (std::size_t j {i + 1}; j < 4; ++j) {
                auto a_idx { m_volume_mesh.tetrahedra[tetra_start + i] };
                auto b_idx { m_volume_mesh.tetrahedra[tetra_start + j] };

                auto [it_a, inserted_a] = adj_vtxs.try_emplace(a_idx, std::unordered_set<int> {});
                auto [it_b, inserted_b] = adj_vtxs.try_emplace(b_idx, std::unordered_set<int> {});
                it_a->second.insert(b_idx);
                it_b->second.insert(a_idx);
            }
        }
    }
    return adj_vtxs;
}

std::expected<void, std::string> IsosurfaceMesher::apply_stencil() {
    spdlog::info("start apply_stencil()");
    std::vector<int> final_tetrahedra {};

    for (std::size_t tetra_idx { 0 }; tetra_idx < m_volume_mesh.tetrahedra.size(); tetra_idx += 4) {
        std::array<int, 4> tetra_vtxs {
            m_volume_mesh.tetrahedra[tetra_idx],
            m_volume_mesh.tetrahedra[tetra_idx + 1],
            m_volume_mesh.tetrahedra[tetra_idx + 2],
            m_volume_mesh.tetrahedra[tetra_idx + 3]
        };

        auto& vertices { m_volume_mesh.vertices };

        // transform the tetrahedron indices to common ordering--zero, positive, negative
        std::sort(tetra_vtxs.begin(), tetra_vtxs.end(), [&](const int& idx_1, const int& idx_2) {
            return vertices[idx_1].sign < vertices[idx_2].sign;
        });

        // signatures dictate which tetrahedron mesh-filling to use
        // (zeros, positives, negatives)
        std::tuple<int, int, int> signature {};
        for (std::size_t i { 0 }; i < 4; ++i) {
            switch (vertices[tetra_vtxs[i]].sign) {
                case Vertex::Sign::Zero:
                    ++std::get<0>(signature);
                    break;
                case Vertex::Sign::Positive:
                    ++std::get<1>(signature);
                    break;
                case Vertex::Sign::Negative:
                    ++std::get<2>(signature);
                    break;
            }
        }

        // do-nothing signatures
        if (signature == std::make_tuple(0, 4, 0)
         || signature == std::make_tuple(1, 3, 0)
         || signature == std::make_tuple(2, 2, 0)
         || signature == std::make_tuple(3, 1, 0)
        ) {}
        
        // signatures that remain a single tetrahedron
        else if (
            signature == std::make_tuple(2, 1, 1)
         || signature == std::make_tuple(1, 1, 2)
         || signature == std::make_tuple(0, 1, 3)
        ) {
            std::size_t pos_idx {};
            for (std::size_t i { 0 }; i < 4; ++i)
                if (vertices[tetra_vtxs[i]].sign == Vertex::Sign::Positive)
                    pos_idx = i;

            Vertex vtx_a { vertices[tetra_vtxs[pos_idx]] };        
            for (std::size_t i { 0 }; i < 4; ++i) {
                Vertex vtx_b { vertices[tetra_vtxs[i]] };
                if (vtx_b.sign != Vertex::Sign::Negative)
                    continue;
                auto intersection_point = find_intersection_between_vtxs(vtx_a, vtx_b).value();
                tetra_vtxs[i] = vertices.size();
                vertices.emplace_back(
                    intersection_point[0], intersection_point[1], intersection_point[2],
                    vtx_a.color,
                    Vertex::Sign::Zero
                );
            }
        }

        // requires new tetrahedra
        else if (signature == std::make_tuple(1, 2, 1)) {
            spdlog::info("1");
            Vertex& v1 = vertices[tetra_vtxs[1]];
            Vertex& v2 = vertices[tetra_vtxs[2]];
            Vertex& v3 = vertices[tetra_vtxs[3]];

            std::array<double, 3> p1 { find_intersection_between_vtxs(v1, v3).value() };
            std::array<double, 3> p2 { find_intersection_between_vtxs(v2, v3).value() };
            
            Vertex::Color p1_color { (v1.color == v3.color) ? Vertex::Color::Black : Vertex::Color::Red };
            Vertex::Color p2_color { (v2.color == v3.color) ? Vertex::Color::Black : Vertex::Color::Red };

            std::array<Vertex, 4> quad_vtxs {
                Vertex(p1[0], p1[1], p1[2], p1_color, Vertex::Sign::Zero),
                Vertex(v1.coords[0], v1.coords[1], v1.coords[2], v1.color, v1.sign),
                Vertex(v2.coords[0], v2.coords[1], v2.coords[2], v2.color, v2.sign),
                Vertex(p2[0], p2[1], p2[2], p2_color, Vertex::Sign::Zero)
            };
            
            std::tuple<int, int> quad_diagonal = split_quadrilateral_face(quad_vtxs);

            int p1_idx = m_volume_mesh.vertices.size();
            m_volume_mesh.vertices.emplace_back(p1[0], p1[1], p1[2], p1_color, Vertex::Sign::Zero);

            int p2_idx = m_volume_mesh.vertices.size();
            m_volume_mesh.vertices.emplace_back(p2[0], p2[1], p2[2], p2_color, Vertex::Sign::Zero);

            // tetra_vtxs added at the end of this iteration
            tetra_vtxs[3] = (std::get<0>(quad_diagonal) == 1) ? p1_idx : p2_idx;

            // add another tetrahedron as well
            for (int i: {tetra_vtxs[0], tetra_vtxs[std::get<1>(quad_diagonal)], p1_idx, p2_idx}) {
                final_tetrahedra.push_back(i);
            }
       }
        // requires new tetrahedra
        else if (signature == std::make_tuple(0, 2, 2)) {
            spdlog::info("2");
        }
        // requires new tetrahedra
        else if (signature == std::make_tuple(0, 3, 1)) {
            spdlog::info("3");
        }
        // keep vertices with 4 zeros
        else if (signature == std::make_tuple(4, 0, 0)) {
        }
        // // ignore tetrahedron if signature invalid
        // else {
        //     continue;
        // }

        for (std::size_t i { 0 }; i < 4; ++i) {
            final_tetrahedra.push_back(tetra_vtxs[i]);
        }
    }

    m_volume_mesh.tetrahedra = final_tetrahedra;
    spdlog::info("finish apply_stencil()");
    return {};
}


std::tuple<int, int> IsosurfaceMesher::split_quadrilateral_face(const std::array<Vertex, 4>& quad_vtxs) {
    // assume quadrilateral comes in form [zero_vtx, pos_vtx, pos_vtx, zero_vtx] in some counter/counterclockwise order
    //                                    [d, a, b, c]
    assert(
        quad_vtxs[0].sign == Vertex::Sign::Zero
        && quad_vtxs[1].sign == Vertex::Sign::Positive
        && quad_vtxs[2].sign == Vertex::Sign::Positive
        && quad_vtxs[3].sign == Vertex::Sign::Zero
    );

    // if the quadrilateral has a whole black edge
    if (quad_vtxs[1].color == quad_vtxs[2].color) {
        int count_greater_coords = count_greater_than(quad_vtxs[1], quad_vtxs[3]);  
        if (quad_vtxs[1].color == Vertex::Color::Black && count_greater_coords % 2 == 1) {
            return std::make_tuple(1, 3);
        } 
        else if (quad_vtxs[1].color == Vertex::Color::Black && count_greater_coords % 2 == 0) {
            return std::make_tuple(0, 2);
        }
        else if (quad_vtxs[1].color == Vertex::Color::Red && count_greater_coords % 2 == 1) {
            return std::make_tuple(0, 2);
        }
        else {
            return std::make_tuple(1, 3);
        }
    }
    // otherwise quadrilateral has a truncated black edge
    else {
        if (quad_vtxs[0].color == Vertex::Color::Black) {
            return std::make_tuple(0, 2);
        } else {
            return std::make_tuple(1, 3);
        }
    }
}


std::expected<void, std::string> IsosurfaceMesher::to_csv(const std::string& filename) {
    return m_volume_mesh.to_csv(filename);
}

std::expected<void, std::string> IsosurfaceMesher::to_obj(const std::string& filename) {
    return m_volume_mesh.to_obj(filename);
}

std::expected<void, std::string> IsosurfaceMesher::to_vtu(const std::string& filename, const std::string& format){
    return m_volume_mesh.to_vtu(filename, format);
}
