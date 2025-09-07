#ifndef SURFACEMESH_H
#define SURFACEMESH_H

#include <vector>
#include <bvh/v2/bvh.h>
#include <bvh/v2/node.h>
#include <bvh/v2/tri.h>
#include <bvh/v2/vec.h>
#include <bvh/v2/ray.h>
#include <bvh/v2/default_builder.h>
#include <bvh/v2/thread_pool.h>
#include <bvh/v2/executor.h>


#include "vertex.h"
#include "constants.h"


struct SurfaceMesh {
    using Vec3 = bvh::v2::Vec<double, Constants::DIMENSIONS>;
    using Node = bvh::v2::Node<double, Constants::DIMENSIONS>;
    using Bvh  = bvh::v2::Bvh<Node>;
    using BBox = bvh::v2::BBox<double, Constants::DIMENSIONS>;
    using Tri  = bvh::v2::Tri<double, Constants::DIMENSIONS>;
    using Ray  = bvh::v2::Ray<double, Constants::DIMENSIONS>;
    using PrecomputedTri = bvh::v2::PrecomputedTri<double>;


    std::vector<Tri> tris {};
    std::vector<BBox> bboxes {};
    std::vector<Vec3> centers {};
    std::vector<PrecomputedTri> precomputed_tris {};
    Bvh bvh {};
};

#endif // SURFACEMESH_H