#pragma once

#include <cstdint>
#include <vector>

namespace tdr::obj::detail {

struct Vec3 {
	float x = 0;
	float y = 0;
	float z = 0;
};

/**
 * Splits a polygon into triangles with ear clipping
 * polygon is the input points of the polygon, triangles
 * will get the result
 */
bool triangulate(const std::vector<Vec3>& polygon, std::vector<uint32_t>& triangles);

}
