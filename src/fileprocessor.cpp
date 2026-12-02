// fileprocessor.cpp - wavefront obj parser

#include "fileprocessor.h"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>

// parse one face corner token ("7", "7/2", "7//3", "7/2/3", "-1/-1/-1") to a 0-based vertex index.
// positive indices are 1-based; negative indices count back from the vertices read so far.
// returns false for empty, non-numeric, zero or out-of-range indices.
static bool parseCorner(const std::string& token, size_t vertexCount, int& indexOut) {
	// the vertex index is the text before the first '/', or the whole token if there is none
	size_t slash = token.find('/');
	std::string head = (slash == std::string::npos) ? token : token.substr(0, slash);
	if (head.empty()) {
		return false;
	}

	char* end = nullptr;
	long value = std::strtol(head.c_str(), &end, 10);
	if (end == head.c_str() || *end != '\0' || value == 0) {
		return false;
	}

	long resolved = (value > 0) ? (value - 1) : ((long)vertexCount + value);
	if (resolved < 0 || resolved >= (long)vertexCount) {
		return false;
	}
	indexOut = (int)resolved;
	return true;
}

bool parseObj(std::istream& in, Mesh& mesh) {
	mesh.clear();
	if (!in) {
		return false;
	}

	std::string line;
	while (std::getline(in, line)) {
		std::istringstream str(line);
		std::string type;
		str >> type;

		if (type == "v") {
			float x, y, z;
			if (str >> x >> y >> z) {
				mesh.verts.push_back(Point3D(x, y, z));
			}
		}
		else if (type == "vt") {
			mesh.uvCount++;
		}
		else if (type == "vn") {
			mesh.normalCount++;
		}
		else if (type == "f") {
			std::vector<int> corners;
			bool valid = true;
			std::string token;
			while (str >> token) {
				int index = 0;
				if (!parseCorner(token, mesh.verts.size(), index)) {
					valid = false;
					break;
				}
				corners.push_back(index);
			}

			if (!valid || corners.size() < 3) {
				mesh.skippedFaces++;
				continue;
			}

			mesh.faceCount++;
			mesh.triangleCount += (int)corners.size() - 2;
			// outline edges: corner i connects to corner i+1, last connects back to first
			for (size_t i = 0; i < corners.size(); i++) {
				size_t j = (i + 1) % corners.size();
				mesh.edges.push_back(std::pair<int, int>(corners[i], corners[j]));
			}
		}
	}

	mesh.dedupeEdges();
	mesh.computeBounds();
	return true;
}

bool loadFile(const std::string& fileName, Mesh& mesh) {
	mesh.clear();
	std::ifstream objfile(fileName);
	if (!objfile) {
		std::cerr << "could not open mesh file: " << fileName << "\n";
		return false;
	}

	parseObj(objfile, mesh);
	mesh.sourceName = fileName;
	if (mesh.skippedFaces > 0) {
		std::cerr << "warning: skipped " << mesh.skippedFaces << " invalid face(s) in " << fileName << "\n";
	}
	return true;
}
