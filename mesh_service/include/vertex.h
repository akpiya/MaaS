#ifndef VERTEX_H
#define VERTEX_H
#include <array>

#include "constants.h"

struct Vertex {
    enum Color {
        Black,
        Red
    };

    enum Sign {
        Zero,
        Positive,
        Negative
    }


    std::array<double, Constants::DIMENSIONS> coords{};
    Color color{};
    Sign sign{};

    double distance_squared(const Vertex& v);
    double norm();
};

#endif // VERTEX_H