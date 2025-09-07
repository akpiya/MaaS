#include <vector>
#include <iostream>
#include <fstream>

#include "constants.h"
#include "isosurfacemesher.h"
#include "mesher.h"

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
    isomesh.to_obj("output.obj");
    return 0;
}
