#ifndef VERTEX_H
#define VERTEX_H
#include <array>

#include "constants.h"

struct Vertex {
    /// Color::Black refers to vertices on lattice points while Color::Red is at the center of grids
    enum Color {
        Black,
        Red
    };

    enum Sign {
        Zero,
        Positive,
        Negative
    };

    Vertex(double x, double y, double z, Color color, Sign sign)
        : coords({x, y, z}), color{color}, sign{sign} {}

    std::array<double, Constants::DIMENSIONS> coords {};
    Color color {};
    Sign sign {};

    double distance_squared(const Vertex& v);
    double norm();
};

#endif // VERTEX_H