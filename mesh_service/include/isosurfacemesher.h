#ifndef ISOSURFACEMESHER_H
#define ISOSURFACEMESHER_H

#include <tiny_obj_loader.h>
#include <unordered_map>
#include <tuple>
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

using VertexHashMap = std::unordered_map<std::tuple<int, int, int, Vertex::Color>, int, VertexKeyHash>;


class IsosurfaceMesher : public Mesher {
public:
    using Mesher::Mesher;
    
    std::expected<void, std::string> run();

    /// @brief  Parses obj file specified in MesherConfig generating a VolumeMesh and SurfaceMesh
    /// @return bool whether parsing succeeded or failed.
    std::expected<void, std::string> obj_to_meshes();

    /// @brief Adds sign to the vertices (whether a vertex is inside or outside the mesh) based on the surface mesh.
    std::expected<void, std::string> sign_volume_vertices();

    void prune_volume_mesh();
    int count_ray_intersections(SurfaceMesh::Ray& ray);
    
    std::expected<void, std::string> generate_volume_mesh(const tinyobj::ObjReader& reader);
    std::expected<void, std::string> generate_surface_mesh(const tinyobj::ObjReader& reader);


    /// @brief 
    /// @param idxs_coord 
    /// @param coord 
    /// @param vtx2idx 
    /// @param dir 
    /// @return Nothing on success and a string on error 
    std::expected<void, std::string> generate_tetrahedra_in_dir(
        ArrD<int> idxs_coord, 
        ArrD<double> coord,
        VertexHashMap& vtx2idx,
        int dir    
    );

    std::expected<void, std::string> to_csv(const std::string& filename);
    std::expected<void, std::string> to_obj(const std::string& filename);

private:
    VolumeMesh   m_volume_mesh {};
    SurfaceMesh  m_surface_mesh {};
};

#endif