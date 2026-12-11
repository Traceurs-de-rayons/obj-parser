#include "triangulate.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace tdr::obj::detail {

namespace {

struct Vec2 {
	float x = 0;
	float y = 0;

	bool operator==(const Vec2& other) const { return x == other.x && y == other.y; }
};

Vec3 operator-(const Vec3& a, const Vec3& b) {
	return { a.x - b.x, a.y - b.y, a.z - b.z };
}

Vec3 operator+(const Vec3& a, const Vec3& b) {
	return { a.x + b.x, a.y + b.y, a.z + b.z };
}

Vec3 cross(const Vec3& a, const Vec3& b) {
	return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

Vec3 normalized(const Vec3& v) {
	float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
	return l > 0 ? Vec3{ v.x / l, v.y / l, v.z / l } : v;
}

Vec2 project(const Vec3& v, const Vec3& faceNormal) {
	float ax = std::abs(faceNormal.x);
	float ay = std::abs(faceNormal.y);
	float az = std::abs(faceNormal.z);

	if (az >= ax && az >= ay)
		return { v.x, v.y };
	if (ay >= ax && ay >= az)
		return { v.x, v.z };
	return { v.y, v.z };
}

float cross2D(Vec2 a, Vec2 b, Vec2 c) {
	return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

Vec3 polygonNormal(const std::vector<Vec3>& positions) {
	const Vec3& origin = positions[0];
	Vec3 n;

	for (size_t i = 1; i + 1 < positions.size(); i++)
		n = n + cross(positions[i] - origin, positions[i + 1] - origin);
	return n;
}

bool isEar(
	const std::vector<Vec2>& points,
	uint32_t iPrev,
	uint32_t iCurr,
	uint32_t iNext,
	const std::vector<uint32_t>& polygon,
	float winding,
	float epsilon
) {
	Vec2 prev = points[iPrev];
	Vec2 curr = points[iCurr];
	Vec2 next = points[iNext];

	if (cross2D(prev, curr, next) * winding <= epsilon)
		return false;

	for (uint32_t corner : polygon)
	{
		if (corner == iPrev || corner == iCurr || corner == iNext)
			continue;

		Vec2 p = points[corner];
		if (p == prev || p == curr || p == next)
			continue;

		if (cross2D(prev, curr, p) * winding >= -epsilon
			&& cross2D(curr, next, p) * winding >= -epsilon
			&& cross2D(next, prev, p) * winding >= -epsilon)
			return false;
	}

	return true;
}

}

bool triangulate(const std::vector<Vec3>& positions, std::vector<uint32_t>& triangles) {
	Vec3 faceNormal = normalized(polygonNormal(positions));

	std::vector<Vec2> points;
	points.reserve(positions.size());
	for (const Vec3& p : positions)
		points.push_back(project(p, faceNormal));

	Vec2 first = points[0];
	Vec2 min = first;
	Vec2 max = first;
	float signedArea = 0;

	for (size_t i = 1; i < points.size(); i++)
	{
		Vec2 p = points[i];

		min = { std::min(min.x, p.x), std::min(min.y, p.y) };
		max = { std::max(max.x, p.x), std::max(max.y, p.y) };
		if (i + 1 < points.size())
			signedArea += cross2D(first, p, points[i + 1]);
	}

	float extent = std::max(max.x - min.x, max.y - min.y);
	float epsilon = 1e-6f * extent * extent;

	if (std::abs(signedArea) <= epsilon)
		return false;

	float winding = signedArea > 0 ? 1.0f : -1.0f;

	std::vector<uint32_t> polygon(points.size());
	for (uint32_t i = 0; i < polygon.size(); i++)
		polygon[i] = i;

	while (polygon.size() > 3)
	{
		bool clipped = false;

		for (auto it = polygon.begin(); it != polygon.end(); ++it)
		{
			auto prev = (it == polygon.begin()) ? std::prev(polygon.end()) : std::prev(it);
			auto next = std::next(it);
			if (next == polygon.end()) next = polygon.begin();

			if (isEar(points, *prev, *it, *next, polygon, winding, epsilon))
			{
				triangles.push_back(*prev);
				triangles.push_back(*it);
				triangles.push_back(*next);

				polygon.erase(it);
				clipped = true;
				break;
			}
		}

		for (auto it = polygon.begin(); !clipped && it != polygon.end(); ++it)
		{
			auto prev = (it == polygon.begin()) ? std::prev(polygon.end()) : std::prev(it);
			auto next = std::next(it);
			if (next == polygon.end()) next = polygon.begin();

			if (std::abs(cross2D(points[*prev], points[*it], points[*next])) <= epsilon)
			{
				polygon.erase(it);
				clipped = true;
				break;
			}
		}

		if (!clipped)
			break;
	}

	first = points[polygon[0]];
	for (size_t i = 1; i + 1 < polygon.size(); i++)
	{
		if (std::abs(cross2D(first, points[polygon[i]], points[polygon[i + 1]])) <= epsilon)
			continue;

		triangles.push_back(polygon[0]);
		triangles.push_back(polygon[i]);
		triangles.push_back(polygon[i + 1]);
	}
	return true;
}

}
