#ifndef MESHER_H 
#define MESHER_H

#include <string>
#include <expected>
#include "volumemesh.h"

struct MesherConfig {
    std::string input_filename {};
    std::string output_filename {}; 
    std::string vtu_format {};
    // size of mesh border around the surface mesh each side
    int border { 2 };
    double grid_length { 0.01 };
    double alpha_long  { 0.21509 };
    double alpha_short { 0.35900 };
};

class Mesher {
public:
    Mesher() = delete;
    Mesher(const MesherConfig& config) : m_config{ config } {};
    
    virtual std::expected<void, std::string> run() = 0;

protected:
    bool         initialized { false };
    MesherConfig m_config;
};

#endif // MESHERCONFIG_H