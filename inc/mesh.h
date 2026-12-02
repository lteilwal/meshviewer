/*
 * mesh.h - loaded mesh data (positions, unique edges, counts, bounds)
 *
 * the mesh is an edge list: faces are not stored. uv and normal data are only
 * counted, not stored. nothing here depends on sdl, imgui or the renderer.
 */

#pragma once
#include <point.h>
#include <string>
#include <utility>
#include <vector>

class Mesh {
public:
	std::vector<Point3D> verts;                 // positions in obj order (object space)
	std::vector<std::pair<int, int>> edges;     // unique undirected edges, 0-based vertex indices

	// counts gathered while parsing
	int faceCount = 0;           // faces accepted (polygons with >= 3 valid corners)
	int triangleCount = 0;       // sum of (corners - 2) over accepted faces
	int uvCount = 0;             // number of 'vt' lines (data not stored)
	int normalCount = 0;         // number of 'vn' lines (data not stored)
	int skippedFaces = 0;        // faces rejected (bad index, fewer than 3 corners, unparsable)
	int edgesBeforeDedupe = 0;   // polygon-outline edges before shared edges were merged

	// bounding box (object space) and radius of the smallest sphere about the origin that holds every vertex
	Point3D boundsMin;
	Point3D boundsMax;
	float boundRadius = 0.0f;

	std::string sourceName;      // file name shown in the gui (empty if nothing loaded)

	// remove all data
	void clear();

	// merge duplicate undirected edges and drop zero-length edges (keeps first-seen order)
	void dedupeEdges();

	// compute boundsMin, boundsMax and boundRadius from verts
	void computeBounds();

	// bounding box dimensions (max - min)
	Point3D size() const;
};
