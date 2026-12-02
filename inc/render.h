/*
 * render.h - rendering calculations and stage drawing functions
 *
 * what this file does:
 * 1. coordinates vertex transformations via cpu or cuda based on compute mode
 * 2. renders transformed points and wireframe edges using sdl3 renderer, clipping edges against
 *    the near plane and the viewport
 *
 * all functions draw in viewport-local pixels; the caller sets the sdl render viewport.
 */

#pragma once
#include <SDL3/SDL.h>
#include "point.h"
#include "mesh.h"
#include "renderdata.h"
#include <vector>

// matrices produced for one frame and needed again when edges are clipped
struct SceneXform {
	Mat4 mvp;
	float nearW = 0.1f;   // clip-space w of the near plane
};

// transform all mesh vertices to 2d screen points using active compute mode.
// fills xform with the mvp and near-plane value that were used.
void transformMeshVertices(const Mesh& mesh, std::vector<Point2D>& screenPoints, rData& rd, SceneXform& xform);

// render transformed points (vertices behind the near plane are skipped)
void renderMeshPoints(SDL_Renderer* mren, const std::vector<Point2D>& screenPoints);

// render wireframe edges. edges with one endpoint behind the near plane are clipped at the plane;
// every edge is then clipped to the viewport before it reaches sdl. w/h = viewport size in pixels.
void renderMeshEdges(SDL_Renderer* mren, const Mesh& mesh, const std::vector<Point2D>& screenPoints, const SceneXform& xform, int w, int h);
