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
    config.input_filename = "/Users/akash/Documents/Projects/MaaS/mesh_service/tests/data/homer.obj";
    config.output_filename = "output.vtu";
    config.vtu_format = Constants::VTU_FORMAT;
    config.border = 0;
    config.grid_length = -1;

    IsosurfaceMesher isomesh { config };    
    isomesh.run();
    return 0;
}
