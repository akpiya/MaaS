#ifndef ISOSURFACEMESHER_H
#define ISOSURFACEMESHER_H

#include <tiny_obj_loader.h>
#include <unordered_map>
#include <tuple>
#include <unordered_set>
#include <optional>

#include "mesher.h"
#include "vertex.h"
#include "constants.h"
#include "surfacemesh.h"
#include "volumemesh.h"


template<typename T>
using ArrD = std::array<T, Constants::DIMENSIONS>;

// Custom hash function for tuple<int, int, int, Vertex::Color>
struct VertexKeyHash {
    std::size_t operator()(const std::tuple<int, int, int, Vertex::Color>& key) const {
        auto h1 = std::hash<int>{}(std::get<0>(key));
        auto h2 = std::hash<int>{}(std::get<1>(key));
        auto h3 = std::hash<int>{}(std::get<2>(key));
        auto h4 = std::hash<int>{}(static_cast<int>(std::get<3>(key)));
        
        // Combine hashes
        return h1 ^ (h2 << 1) ^ (h3 << 2) ^ (h4 << 3);
    }
};



class IsosurfaceMesher : public Mesher {
public:
    using Mesher::Mesher;
    using VertexHashMap = std::unordered_map<std::tuple<int, int, int, Vertex::Color>, int, VertexKeyHash>;
    using AdjacentVtxs  = std::unordered_map<int, std::unordered_set<int>>;
    
    /// @brief Entrypoint to begin the meshing process
    std::expected<void, std::string> run();

    /// @brief  Parses obj file specified in MesherConfig generating a VolumeMesh and SurfaceMesh
    std::expected<void, std::string> obj_to_meshes();

    /// @brief Adds sign to the vertices (whether a vertex is inside or outside the mesh) based on the surface mesh
    std::expected<void, std::string> sign_volume_vertices();

    /// @brief Remove all vertices and tetrahedra outside of the region of interest
    std::expected<void, std::string> prune_volume_mesh();

    /// @brief Warp violeted vertices to the zero surface.
    std::expected<void, std::string> warp_volume_mesh();

    /// @brief Create mapping between a vertex and all its neighbors
    AdjacentVtxs create_adj_vtxs();

    /// @brief Assuming the two vertices straddle the surface mesh, find the coordinates at which a line between them intersects the mesh
    /// @return 3D coordinates of intersection, or empty optional if no intersection found
    std::optional<ArrD<double>> find_intersection_between_vtxs(const Vertex& vtx_1, const Vertex& vtx_2);

    /// @brief Converts the uniform mesh appropriately sized tetrahedra
    std::expected<void, std::string> apply_stencil();

    /// @brief Given 4 vertices representing a quadrilateral face, find the diagonal that splits it according to Labelle and Shewchuk 2007
    /// @param quad_vtxs Array of 4 vertices in counter-clockwise order defining the quadrilateral face
    /// @return Indexes into input array indicating a slice between those two vertices
    std::tuple<int, int> split_quadrilateral_face(const std::array<Vertex, 4>& quad_vtxs);

    /// @brief Counts the number of times a ray intersections with the surface mesh
    int count_ray_intersections(SurfaceMesh::Ray& ray);
    
    /// @brief Called by obj_to_meshes to convert the input obj to a uniform volume mesh
    std::expected<void, std::string> generate_volume_mesh(const tinyobj::ObjReader& reader);

    /// @brief Called by obj_to_meshes converting the input obj to a surface mesh
    std::expected<void, std::string> generate_surface_mesh(const tinyobj::ObjReader& reader);

    /// @brief 
    std::expected<void, std::string> generate_tetrahedra_in_dir(
        ArrD<int> idxs_coord, 
        ArrD<double> coord,
        VertexHashMap& vtx2idx,
        int dir    
    );

    /// @brief Output volume mesh to a .csv
    std::expected<void, std::string> to_csv(const std::string& filename);

    /// @brief Output volume mesh to a .obj
    std::expected<void, std::string> to_obj(const std::string& filename);

    /// @brief Output volume mesh to a .vtu
    std::expected<void, std::string> to_vtu(const std::string& filename, const std::string& format);

private:
    VolumeMesh   m_volume_mesh {};
    SurfaceMesh  m_surface_mesh {};
};

#endif