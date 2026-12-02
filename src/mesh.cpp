// mesh.cpp - mesh bookkeeping (edge de-duplication, bounds)

#include "mesh.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_set>

void Mesh::clear() {
	*this = Mesh();
}

void Mesh::dedupeEdges() {
	edgesBeforeDedupe = (int)edges.size();

	std::unordered_set<uint64_t> seen;
	seen.reserve(edges.size() * 2);
	std::vector<std::pair<int, int>> unique;
	unique.reserve(edges.size());

	for (const std::pair<int, int>& e : edges) {
		if (e.first == e.second) {
			continue;
		}
		// order the pair so (a,b) and (b,a) produce the same key
		uint32_t lo = (uint32_t)std::min(e.first, e.second);
		uint32_t hi = (uint32_t)std::max(e.first, e.second);
		uint64_t key = ((uint64_t)lo << 32) | hi;
		if (seen.insert(key).second) {
			unique.push_back(e);
		}
	}
	edges.swap(unique);
}

void Mesh::computeBounds() {
	boundsMin = Point3D(0.0f, 0.0f, 0.0f);
	boundsMax = Point3D(0.0f, 0.0f, 0.0f);
	boundRadius = 0.0f;
	if (verts.empty()) {
		return;
	}

	boundsMin = boundsMax = verts[0];
	float maxLenSq = 0.0f;
	for (const Point3D& v : verts) {
		boundsMin.x = std::min(boundsMin.x, v.x);
		boundsMin.y = std::min(boundsMin.y, v.y);
		boundsMin.z = std::min(boundsMin.z, v.z);
		boundsMax.x = std::max(boundsMax.x, v.x);
		boundsMax.y = std::max(boundsMax.y, v.y);
		boundsMax.z = std::max(boundsMax.z, v.z);
		maxLenSq = std::max(maxLenSq, v.x * v.x + v.y * v.y + v.z * v.z);
	}
	boundRadius = std::sqrt(maxLenSq);
}

Point3D Mesh::size() const {
	return Point3D(boundsMax.x - boundsMin.x, boundsMax.y - boundsMin.y, boundsMax.z - boundsMin.z);
}
