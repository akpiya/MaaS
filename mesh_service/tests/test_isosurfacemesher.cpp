#include <gtest/gtest.h>
#include <array>
#include <utility>

#include "isosurfacemesher.h"
#include "constants.h"
#include "mesher.h"
#include "vertex.h"

extern ArrD<std::pair<double, int>> test_generate_bounding_box(const tinyobj::attrib_t& attrib, const MesherConfig& config);

TEST(IsosurfaceTest, generate_bounding_box) {
    MesherConfig config;
    config.grid_length = 0.5;
    config.border = 2;
    
    // Create a simple 2x2x2 box from (0,0,0) to (2,2,2)
    tinyobj::attrib_t attrib;
    attrib.vertices = {
        0.0f, 0.0f, 0.0f,  // vertex 0
        2.0f, 0.0f, 0.0f,  // vertex 1  
        2.0f, 2.0f, 0.0f,  // vertex 2
        0.0f, 2.0f, 0.0f,  // vertex 3
        0.0f, 0.0f, 2.0f,  // vertex 4
        2.0f, 0.0f, 2.0f,  // vertex 5
        2.0f, 2.0f, 2.0f,  // vertex 6
        0.0f, 2.0f, 2.0f   // vertex 7
    };

    auto result = test_generate_bounding_box(attrib, config);
    
    // Expected: min should be -1 (0 - 1*1), length should be ceil(2/1) + 2*1 = 4
    EXPECT_DOUBLE_EQ(result[0].first, -1.0);  // min_x
    EXPECT_EQ(result[0].second, 8);           // len_x
    EXPECT_DOUBLE_EQ(result[1].first, -1.0);  // min_y  
    EXPECT_EQ(result[1].second, 8);           // len_y
    EXPECT_DOUBLE_EQ(result[2].first, -1.0);  // min_z
    EXPECT_EQ(result[2].second, 8);           // len_z
}

TEST(IsosurfaceTest, generate_bounding_box_non_origin) {
    // Test with mesh not starting at origin
    MesherConfig config;
    config.grid_length = 1.0;
    config.border = 1;
    
    // Create triangle from (5,5,5) to (8,7,6)
    tinyobj::attrib_t attrib;
    attrib.vertices = {
        5.0f, 5.0f, 5.0f,  // min corner
        8.0f, 7.0f, 6.0f,  // max corner
        6.0f, 6.0f, 5.5f   // middle point
    };

    auto result = test_generate_bounding_box(attrib, config);
    
    // min_x = 5 - 1*1 = 4, len_x = ceil((8-5)/1) + 2*1 = 3 + 2 = 5
    // min_y = 5 - 1*1 = 4, len_y = ceil((7-5)/1) + 2*1 = 2 + 2 = 4  
    // min_z = 5 - 1*1 = 4, len_z = ceil((6-5)/1) + 2*1 = 1 + 2 = 3
    EXPECT_DOUBLE_EQ(result[0].first, 4.0);  // min_x
    EXPECT_EQ(result[0].second, 5);          // len_x
    EXPECT_DOUBLE_EQ(result[1].first, 4.0);  // min_y
    EXPECT_EQ(result[1].second, 4);          // len_y
    EXPECT_DOUBLE_EQ(result[2].first, 4.0);  // min_z
    EXPECT_EQ(result[2].second, 3);          // len_z
}

TEST(IsosurfaceTest, ray_hit) {
    // single ray intersecting a triangle with vertices at 
    // v 0.0 0.0 0.0
    // v 1.0 0.0 0.0
    // v 0.0 1.0 0.0
    // project ray from (0.1, 0.1, 1) in dir (0, 0, -1) - above the triangle pointing down
    // project ray from (0.1, 0.1, -1) in dir (0, 0, 1) - below the triangle pointing up

    MesherConfig config;
    config.input_filename = std::string { Constants::PROJECT_ROOT_DIR } + "/mesh_service/tests/data/triangle.obj";
    config.grid_length = 0.5;
    config.border = 1;
 
    IsosurfaceMesher mesher { config };
    auto result = mesher.obj_to_meshes();

    SurfaceMesh::Ray downwards_ray {
        SurfaceMesh::Vec3(0.1, 0.1, 1),
        SurfaceMesh::Vec3(0.0, 0.0, -1.0),
    };
    SurfaceMesh::Ray upwards_ray {
        SurfaceMesh::Vec3(0.1, 0.1, -1),
        SurfaceMesh::Vec3(0.0, 0.0, 1.0),
    };

    int downwards_intersections { mesher.count_ray_intersections(downwards_ray) };
    int upwards_intersections   { mesher.count_ray_intersections(upwards_ray) };
    EXPECT_EQ(downwards_intersections, 1);
    EXPECT_EQ(upwards_intersections, 1);
}

TEST(IsosurfaceTest, ray_miss) {
    // triangle with vertices
    // v 0.0 0.0 0.0
    // v 1.0 0.0 0.0
    // v 0.0 1.0 0.0
    // project ray from (1.0, 1.0, 1.0) in dir (0, 0, -1) - above the triangle pointing down
    MesherConfig config;
    config.input_filename = std::string { Constants::PROJECT_ROOT_DIR } + "/mesh_service/tests/data/triangle.obj";
    config.grid_length = 0.5;
    config.border = 1;
 
    IsosurfaceMesher mesher { config };
    auto result = mesher.obj_to_meshes();

    SurfaceMesh::Ray downwards_ray {
        SurfaceMesh::Vec3(1.0, 1.0, 1.0),
        SurfaceMesh::Vec3(0.0, 0.0, -1.0),
    };

    int downwards_intersections { mesher.count_ray_intersections(downwards_ray) };
    EXPECT_EQ(downwards_intersections, 0);
}

TEST(IsosurfaceTest, ray_hit_edge) {
    // single ray intersecting a triangle with vertices at 
    // v 0.0 0.0 0.0
    // v 1.0 0.0 0.0
    // v 0.0 1.0 0.0
    // project ray from (0.5, 0.0, 1) in dir (0, 0, -1) - above the triangle pointing down
    // project ray from (0.5, 0.0, -1) in dir (0, 0, 1) - below the triangle pointing up

    
    MesherConfig config;
    config.input_filename = std::string { Constants::PROJECT_ROOT_DIR } + "/mesh_service/tests/data/triangle.obj";
    config.grid_length = 0.5;
    config.border = 1;

    IsosurfaceMesher mesher { config };
    auto result = mesher.obj_to_meshes();

    SurfaceMesh::Ray downwards_ray {
        SurfaceMesh::Vec3(0.5, 0.0, 1.0),
        SurfaceMesh::Vec3(0.0, 0.0, -1.0),
    };

    SurfaceMesh::Ray upwards_ray {
        SurfaceMesh::Vec3(0.5, 0.0, -1.0),
        SurfaceMesh::Vec3(0.0, 0.0, 1.0),
    };

    int downwards_intersections { mesher.count_ray_intersections(downwards_ray) };
    int upwards_intersections { mesher.count_ray_intersections(upwards_ray) };
    EXPECT_EQ(downwards_intersections, 1);
    EXPECT_EQ(upwards_intersections, 1);
}

TEST(IsosurfaceTest, ray_tangential) {
    // single ray intersecting a triangle with vertices at 
    // v 0.0 0.0 0.0
    // v 1.0 0.0 0.0
    // v 0.0 1.0 0.0
    
}
