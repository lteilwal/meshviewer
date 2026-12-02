/*
 * render.cpp - rendering stages, compute dispatching, and draw timing
 *
 * what this file does:
 * 1. calculates model view projection matrix
 * 2. dispatches vertex transformation to cpu or cuda based on rData::mode
 * 3. records timing breakdown for vertex transformation stage
 * 4. draws transformed points and lines using sdl3 renderer, clipping edges at the near plane
 *    and at the viewport
 */

#include "render.h"
#include "calc.h"
#include "kernelCalc.h"
#include <algorithm>

// transform all mesh vertices to screen coordinates using cpu or cuda
void transformMeshVertices(const Mesh& mesh, std::vector<Point2D>& screenPoints, rData& rd, SceneXform& xform) {
	// compute combined model view projection matrix (also gives the near plane for classification and clipping)
	float aspect = (float)rd.w / (float)std::max(rd.h, 1);
	xform.mvp = computeMVP(rd.modelTransform, rd.camera, aspect, mesh.boundRadius, &xform.nearW);

	if (rd.mode == computeMode::CPU) {
		// execute cpu vertex transformation and record time
		rd.transformTimeMs = transformVerticesCPU(mesh.verts, screenPoints, xform.mvp, rd.w, rd.h, xform.nearW);
		rd.gpuH2DMs = 0.0f;
		rd.gpuKernelMs = 0.0f;
		rd.gpuD2HMs = 0.0f;
		rd.gpuTotalMs = 0.0f;
	}
	else {
		// execute cuda gpu vertex transformation and record breakdown timings
		GpuTimings timings;
		screenPoints.assign(mesh.verts.size(), Point2D(-9999.0f, -9999.0f));
		kernelLaunchCalc(mesh.verts, screenPoints, xform.mvp, rd.w, rd.h, xform.nearW, &timings);
		rd.gpuH2DMs = timings.h2dMs;
		rd.gpuKernelMs = timings.kernelMs;
		rd.gpuD2HMs = timings.d2hMs;
		rd.gpuTotalMs = timings.totalMs;
		rd.transformTimeMs = timings.totalMs;
	}
}

// render transformed points to sdl renderer
void renderMeshPoints(SDL_Renderer* mren, const std::vector<Point2D>& screenPoints) {
	for (const Point2D& pt : screenPoints) {
		if (pt.x > -9000.0f) {
			SDL_RenderPoint(mren, pt.x, pt.y);
		}
	}
}

// render wireframe edges connecting transformed points
void renderMeshEdges(SDL_Renderer* mren, const Mesh& mesh, const std::vector<Point2D>& screenPoints, const SceneXform& xform, int w, int h) {
	const int count = (int)screenPoints.size();

	for (const std::pair<int, int>& edge : mesh.edges) {
		int i = edge.first;
		int j = edge.second;
		if (i < 0 || j < 0 || i >= count || j >= count) {
			continue;
		}

		Point2D a = screenPoints[i];
		Point2D b = screenPoints[j];
		bool aValid = a.x > -9000.0f;
		bool bValid = b.x > -9000.0f;

		if (!aValid && !bValid) {
			// both endpoints behind the near plane: nothing visible
			continue;
		}
		if (!aValid || !bValid) {
			// one endpoint behind the near plane: clip at the plane (also clips to the viewport)
			if (!clipSegmentToScreen(xform.mvp, mesh.verts[i], mesh.verts[j], xform.nearW, w, h, a, b)) {
				continue;
			}
		}
		else if (!clipSegmentToViewport(a, b, w, h)) {
			// entirely outside the viewport
			continue;
		}
		SDL_RenderLine(mren, a.x, a.y, b.x, b.y);
	}
}
