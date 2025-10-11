#include <vector>
#include <iostream>
#include <fstream>

#include "constants.h"
#include "isosurfacemesher.h"
#include "mesher.h"

// main() is purely for testing purposes

int main()
{
    MesherConfig config {};
    config.input_filename = "/Users/akash/Documents/Projects/MaaS/mesh_service/tests/data/cow.obj";
    config.output_filename = "output.vtu";
    config.vtu_format = Constants::VTU_FORMAT;
    config.border = 0;
    config.grid_length = 0.1;

    IsosurfaceMesher isomesh { config };    
    auto result = isomesh.obj_to_meshes();
    if (!result) {
        std::cout << result.error() << std::endl;
        return 1;
    }

    result = isomesh.sign_volume_vertices();
    result = isomesh.prune_volume_mesh();
    result = isomesh.warp_volume_mesh();
    result = isomesh.apply_stencil();
    // result = isomesh.prune_volume_mesh();

    result = isomesh.to_vtu();
    return 0;
}
