#include "vertex.h"

#include "constants.h"

double Vertex::distance_squared(const Vertex& v) {
    double total{ 0.0 };
    for (int i=0; i<Constants::DIMENSIONS; ++i) {
        total += (coords[i] - v.coords[i]) * (coords[i] - v.coords[i]);
    }
    return total;
}

double Vertex::norm() {
    double total{ 0.0 };
    for (int i=0; i<Constants::DIMENSIONS; ++i) {
        total += coords[i] * coords[i];
    }
    return total;
}
