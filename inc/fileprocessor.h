/*
 * fileprocessor.h - wavefront obj loading
 *
 * parses 'v' (positions) and 'f' (faces, stored as unique outline edges).
 * 'vt' and 'vn' lines are only counted. no sdl dependency.
 */

#pragma once
#include <iosfwd>
#include <string>
#include "mesh.h"

// parse obj text from a stream into mesh (mesh is cleared first). returns false only if the stream is unusable
bool parseObj(std::istream& in, Mesh& mesh);

// load an obj file from disk into mesh. returns false (and leaves mesh empty) if the file cannot be opened
bool loadFile(const std::string& fileName, Mesh& mesh);
