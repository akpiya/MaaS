#include <gtest/gtest.h>
#include <array>
#include <utility>
#include <limits>
#include <cmath>
#include <tiny_obj_loader.h>

#include "constants.h"
#include "mesher.h"
#include "vertex.h"
#include "isosurfacemesher.h"

// Declare the test function
extern ArrD<std::pair<double, int>> test_generate_bounding_box(const tinyobj::attrib_t& attrib, const MesherConfig& config);

TEST(IsosurfaceTest, generate_bounding_box) {
    // Setup config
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

TEST(IsosurfaceTest, generate_tetrahedra_in_dir) {
    // Setup mesher and config
    MesherConfig config;
    config.grid_length = 1.0;
    config.border = 1.0;

    IsosurfaceMesher mesher { config };
    
    // Test data
    ArrD<int> idxs_coord = {0, 0, 0};
    ArrD<double> coord = {0.0, 0.0, 0.0};
    VertexHashMap vtx2idx;
    int dir = 0;  // X direction
    
    // Call generate_tetrahedron
    auto result = mesher.generate_tetrahedra_in_dir(idxs_coord, coord, vtx2idx, dir);
    
    // Should succeed
    EXPECT_TRUE(result.has_value());
    
    // Should create vertices and tetrahedra
    // generate_tetrahedron creates 4 tetrahedra (from the loop with 8 offsets, 2 per iteration)
    // Each tetrahedron has 4 vertices, but vertices are shared, so exact count varies
    EXPECT_GT(mesher.m_volume_mesh.vertices().size(), 0);
    EXPECT_GT(mesher.m_volume_mesh.tetrahedra().size(), 0);
    EXPECT_EQ(mesher.m_volume_mesh.tetrahedra().size() % 4, 0);  // Should be multiple of 4
    
    // Verify vertex colors - should have both Red and Black vertices
    bool has_red = false, has_black = false;
    for (const auto& vertex : mesher.m_volume_mesh.vertices()) {
        if (vertex.color == Vertex::Color::Red) has_red = true;
        if (vertex.color == Vertex::Color::Black) has_black = true;
    }
    EXPECT_TRUE(has_red);
    EXPECT_TRUE(has_black);
}
