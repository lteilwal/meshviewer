/*
 * core_tests.cpp - plain-assert checks for the non-gui parts of MeshViewer
 *
 * covers: obj loader edge cases, mesh bounds / edge de-duplication, camera maths (orientation, reset,
 * fit, orbit centre, pitch clamp), near-plane and viewport clipping (including the world-axis
 * direction), preferences round trip, input dispatch with synthetic sdl events (mouse orbit, numpad
 * orbit/reset, wheel zoom, removed shortcuts, automatic orbit), the benchmark report, and cpu vs cuda
 * vertex transform agreement.
 *
 * these prove maths and logic. they do not prove what the window looks like.
 * run from the repository root (the shipped mesh.obj checks read ./mesh.obj and are skipped if absent).
 */

#include <SDL3/SDL.h>
#include <cuda_runtime.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <string>
#include "benchmark.h"
#include "calc.h"
#include "fileprocessor.h"
#include "input.h"
#include "kernelCalc.h"
#include "mesh.h"
#include "renderdata.h"
#include "settings.h"
#include "viewport.h"

static int g_checks = 0;
static int g_failures = 0;

#define CHECK(cond) do { g_checks++; if (!(cond)) { g_failures++; std::printf("  FAIL line %d: %s\n", __LINE__, #cond); } } while (0)
#define CHECK_NEAR(a, b, tol) do { g_checks++; double _a = (a), _b = (b); if (!(std::fabs(_a - _b) <= (tol))) { g_failures++; std::printf("  FAIL line %d: %s ~ %s (%.6f vs %.6f)\n", __LINE__, #a, #b, _a, _b); } } while (0)

static void section(const char* name) { std::printf("[%s]\n", name); }

static Mesh parse(const std::string& text) {
	std::istringstream in(text);
	Mesh m;
	parseObj(in, m);
	return m;
}

// apply only the affine part of a matrix (view matrices have w = 1)
static Point3D apply(const Mat4& m, const Point3D& p) {
	return Point3D(
		m.m[0][0] * p.x + m.m[0][1] * p.y + m.m[0][2] * p.z + m.m[0][3],
		m.m[1][0] * p.x + m.m[1][1] * p.y + m.m[1][2] * p.z + m.m[1][3],
		m.m[2][0] * p.x + m.m[2][1] * p.y + m.m[2][2] * p.z + m.m[2][3]);
}

static float length(const Point3D& p) { return std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z); }

// ---------------------------------------------------------------- loader
static void testLoader() {
	section("obj loader");
	const std::string quadVerts = "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\n";

	// the previously crashing case: face corners without '/'
	Mesh m = parse(quadVerts + "f 1 2 3\n");
	CHECK(m.faceCount == 1 && m.triangleCount == 1 && m.edges.size() == 3 && m.skippedFaces == 0);

	m = parse(quadVerts + "f 1 2 3 4\n");
	CHECK(m.faceCount == 1 && m.triangleCount == 2 && m.edges.size() == 4);

	// all corner forms
	m = parse(quadVerts + "f 1/1/1 2/2/2 3/3/3\nf 1//1 3//1 4//1\nf 1/1 3/2 4/3\n");
	CHECK(m.faceCount == 3 && m.skippedFaces == 0);
	CHECK(m.triangleCount == 3);

	// negative indices count back from the vertices read so far
	m = parse(quadVerts + "f -4 -3 -2 -1\nf -1 -2 -3\n");
	CHECK(m.faceCount == 2 && m.skippedFaces == 0);
	// face 2 (vertices 3,2,1) shares edges (3,2) and (2,1) with face 1; only (1,3) is new
	CHECK(m.edges.size() == 4 + 1);
	bool hasFirst = false;
	for (auto& e : m.edges) if (e.first == 0 && e.second == 1) hasFirst = true;
	CHECK(hasFirst);   // "-4 -3" resolves to vertex indices 0 and 1

	// invalid faces are skipped, not fatal
	m = parse(quadVerts + "f 0 1 2\nf 1 2 99\nf 1 2 abc\nf /1 2 3\nf 1 2\nf -9 1 2\nf 1 2 3\n");
	CHECK(m.faceCount == 1);
	CHECK(m.skippedFaces == 6);

	// crlf files and comments / unknown lines
	m = parse("# comment\r\nmtllib x.mtl\r\no thing\r\nv 0 0 0\r\nv 1 0 0\r\nv 0 1 0\r\nvt 0 0\r\nvt 1 0\r\nvn 0 0 1\r\ns off\r\nf 1/1/1 2/2/1 3/1/1\r\n");
	CHECK(m.verts.size() == 3 && m.faceCount == 1 && m.uvCount == 2 && m.normalCount == 1);

	// shared edges are merged; zero-length edges dropped
	m = parse(quadVerts + "f 1 2 3\nf 1 3 4\n");
	CHECK(m.edgesBeforeDedupe == 6);
	CHECK(m.edges.size() == 5);
	m = parse(quadVerts + "f 1 1 2\n");
	CHECK(m.edges.size() == 1);   // (1,1) removed, (1,2) and (2,1) merged into one

	// bounds
	m = parse("v -1 2 3\nv 4 -5 6\nv 0 0 0\n");
	CHECK_NEAR(m.boundsMin.x, -1, 1e-6); CHECK_NEAR(m.boundsMin.y, -5, 1e-6); CHECK_NEAR(m.boundsMin.z, 0, 1e-6);
	CHECK_NEAR(m.boundsMax.x, 4, 1e-6); CHECK_NEAR(m.boundsMax.y, 2, 1e-6); CHECK_NEAR(m.boundsMax.z, 6, 1e-6);
	CHECK_NEAR(m.size().x, 5, 1e-6); CHECK_NEAR(m.size().y, 7, 1e-6); CHECK_NEAR(m.size().z, 6, 1e-6);
	CHECK_NEAR(m.boundRadius, std::sqrt(16 + 25 + 36), 1e-5);

	// empty input
	m = parse("");
	CHECK(m.verts.empty() && m.edges.empty() && m.boundRadius == 0.0f);

	// missing file
	Mesh missing;
	CHECK(!loadFile("definitely_not_here.obj", missing));
	CHECK(missing.verts.empty());

	// the shipped model (skipped when not present)
	Mesh shipped;
	if (loadFile("mesh.obj", shipped)) {
		std::printf("  (mesh.obj found: checking the shipped model)\n");
		CHECK(shipped.verts.size() == 951);
		CHECK(shipped.faceCount == 916);
		CHECK(shipped.triangleCount == 884 * 2 + 32);
		CHECK(shipped.uvCount == 1027 && shipped.normalCount == 409);
		CHECK(shipped.skippedFaces == 0);
		CHECK(shipped.edgesBeforeDedupe == 884 * 4 + 32 * 3);
		CHECK(shipped.edges.size() < (size_t)shipped.edgesBeforeDedupe && shipped.edges.size() > 0);
		bool inRange = true;
		for (auto& e : shipped.edges) if (e.first < 0 || e.second < 0 || e.first >= 951 || e.second >= 951) inRange = false;
		CHECK(inRange);
		CHECK_NEAR(shipped.boundsMin.x, -10.0, 1e-3); CHECK_NEAR(shipped.boundsMax.y, 5.907, 1e-3);
		std::printf("  shipped mesh: %zu unique edges (from %d), radius %.3f\n", shipped.edges.size(), shipped.edgesBeforeDedupe, shipped.boundRadius);
	}
	else {
		std::printf("  SKIPPED shipped-model checks (no ./mesh.obj)\n");
	}
}


// ---------------------------------------------------------------- camera
static Camera makeCamera(float yaw, float pitch, float distance) {
	Camera c;
	c.yaw = yaw; c.pitch = pitch; c.distance = distance;
	return c;
}

static void testCamera() {
	section("camera");

	// positive pitch puts the camera above the orbit centre
	Camera cam = makeCamera(0.0f, 20.0f, 25.0f);
	Point3D eye = cam.eyePosition();
	CHECK_NEAR(eye.x, 0.0, 1e-4); CHECK_NEAR(eye.y, 25 * std::sin(20 * 3.14159265 / 180), 1e-3); CHECK_NEAR(eye.z, 25 * std::cos(20 * 3.14159265 / 180), 1e-3);
	CHECK(eye.y > 0.0f);

	// the view matrix maps the eye to the origin and the orbit centre (world origin) to (0,0,-distance), for many poses
	for (int yawI = -180; yawI <= 180; yawI += 45) {
		for (int pitchI = -89; pitchI <= 89; pitchI += 30) {
			Camera c = makeCamera((float)yawI, (float)pitchI, 13.0f);
			Mat4 v = c.getViewMatrix();
			Point3D e = apply(v, c.eyePosition());
			Point3D t = apply(v, Point3D(0, 0, 0));
			CHECK(length(e) < 1e-3f);
			CHECK_NEAR(t.x, 0, 1e-3); CHECK_NEAR(t.y, 0, 1e-3); CHECK_NEAR(t.z, -13.0, 1e-3);
		}
	}

	// reset view: (1,1,1) direction, looking at the origin, distance fitted
	Camera c = makeCamera(200, -40, 1);
	Transform model;
	c.resetView(15.3f, 16.0f / 9.0f);
	Point3D dir = c.eyePosition();
	float len = length(dir);
	CHECK_NEAR(dir.x / len, 1.0 / std::sqrt(3.0), 1e-4);
	CHECK_NEAR(dir.y / len, 1.0 / std::sqrt(3.0), 1e-4);
	CHECK_NEAR(dir.z / len, 1.0 / std::sqrt(3.0), 1e-4);
	CHECK_NEAR(c.distance, fitDistance(15.3f, 16.0f / 9.0f), 1e-4);

	// fit: a sphere of radius R about the origin lies fully inside the frustum for several aspect ratios and sizes
	const float radii[] = { 0.001f, 1.0f, 15.3f, 5000.0f };
	const float aspects[] = { 0.5f, 1.0f, 16.0f / 9.0f, 3.0f };
	for (float R : radii) {
		for (float aspect : aspects) {
			Camera fc;
			fc.resetView(R, aspect);
			float nearW = 0.1f;
			Mat4 vp = computeViewProj(fc, aspect, R, &nearW);
			bool inside = true;
			for (int i = 0; i <= 24 && inside; i++) {
				for (int j = 0; j < 48 && inside; j++) {
					float th = 3.14159265f * i / 24.0f, ph = 6.2831853f * j / 48.0f;
					Point3D p(R * std::sin(th) * std::cos(ph), R * std::cos(th), R * std::sin(th) * std::sin(ph));
					Point2D s;
					if (!projectToScreen(vp, p, nearW, 1000, 1000, s)) { inside = false; break; }
					// the mapping to a 1000x1000 target recovers ndc: x = (ndc+1)*500, y = (1-ndc)*500
					float ndcX = s.x / 500.0f - 1.0f, ndcY = 1.0f - s.y / 500.0f;
					if (std::fabs(ndcX) > 1.0001f || std::fabs(ndcY) > 1.0001f) inside = false;
				}
			}
			CHECK(inside);
		}
	}

	// the shipped model stays inside the frame after reset, at every yaw the automatic orbit passes through
	Mesh shipped;
	if (loadFile("mesh.obj", shipped)) {
		Camera fc;
		float aspect = 1000.0f / 600.0f;
		fc.resetView(shipped.boundRadius, aspect);
		bool all = true;
		for (int yawI = 0; yawI < 360; yawI += 30) {
			fc.yaw = (float)yawI;
			float nearW;
			Mat4 mvp = computeMVP(Transform(), fc, aspect, shipped.boundRadius, &nearW);
			for (const Point3D& v : shipped.verts) {
				Point2D s;
				if (!projectToScreen(mvp, v, nearW, 1000, 600, s) || s.x < 0 || s.x > 1000 || s.y < 0 || s.y > 600) all = false;
			}
		}
		CHECK(all);
		std::printf("  shipped mesh fit distance %.2f for radius %.2f\n", fc.distance, shipped.boundRadius);
	}

	// pitch clamp: the camera never passes over a pole (no flip)
	Camera oc;
	oc.orbit(0, 500.0f);  CHECK_NEAR(oc.pitch, kMaxPitchDeg, 1e-6);
	oc.orbit(0, -1000.0f); CHECK_NEAR(oc.pitch, -kMaxPitchDeg, 1e-6);
	// near the top pole screen-up still points away from the viewer side (view row 1 has a positive y component)
	Camera top = makeCamera(30, kMaxPitchDeg, 10);
	CHECK(top.getViewMatrix().m[1][1] > 0.0f);

	// orbiting never moves the orbit centre: after many orbit steps the origin is still straight ahead
	Camera wc = makeCamera(10, 5, 20);
	for (int i = 0; i < 100; i++) wc.orbit(37.0f, (i % 2) ? 23.0f : -31.0f);
	Point3D centre = apply(wc.getViewMatrix(), Point3D(0, 0, 0));
	CHECK_NEAR(centre.x, 0, 1e-3); CHECK_NEAR(centre.y, 0, 1e-3); CHECK_NEAR(centre.z, -20.0, 1e-3);

	// zoom clamps
	Camera zc; zc.distance = 10;
	zc.zoom(0.001f, 2.0f, 50.0f); CHECK_NEAR(zc.distance, 2.0, 1e-6);
	zc.zoom(1000.0f, 2.0f, 50.0f); CHECK_NEAR(zc.distance, 50.0, 1e-6);
}

// ---------------------------------------------------------------- clipping
// angle of a 2d direction in degrees
static double angleOf(const Point2D& from, const Point2D& to) {
	return std::atan2((double)to.y - from.y, (double)to.x - from.x) * 180.0 / 3.14159265358979;
}

static void testClipping() {
	section("near-plane and viewport clipping");

	Camera cam = makeCamera(0, 0, 10.0f);   // camera at (0,0,10) looking toward -z
	float aspect = 16.0f / 9.0f;
	const int W = 1600, H = 900;
	float nearW = 0.1f;
	Mat4 vp = computeViewProj(cam, aspect, 10.0f, &nearW);   // near = 0.1 for radius 10
	CHECK_NEAR(nearW, 0.1, 1e-6);

	Point2D a, b;
	// behind: no output; in front: centred
	Point3D behind(0, 0, 20), front(0, 0, 0);
	CHECK(!projectToScreen(vp, behind, nearW, W, H, a));
	CHECK(projectToScreen(vp, front, nearW, W, H, a));
	CHECK_NEAR(a.x, W / 2.0, 1e-2); CHECK_NEAR(a.y, H / 2.0, 1e-2);

	// both behind -> rejected
	CHECK(!clipSegmentToScreen(vp, Point3D(0, 0, 12), Point3D(1, 1, 30), nearW, W, H, a, b));

	// both in front and on screen -> identical to projecting each endpoint
	Point2D pa, pb;
	CHECK(clipSegmentToScreen(vp, Point3D(-1, 0, 0), Point3D(2, 1, -3), nearW, W, H, a, b));
	projectToScreen(vp, Point3D(-1, 0, 0), nearW, W, H, pa);
	projectToScreen(vp, Point3D(2, 1, -3), nearW, W, H, pb);
	CHECK_NEAR(a.x, pa.x, 1e-3); CHECK_NEAR(a.y, pa.y, 1e-3); CHECK_NEAR(b.x, pb.x, 1e-3); CHECK_NEAR(b.y, pb.y, 1e-3);

	// crossing the near plane: segment (0,0,0) -> (5,0,20). w = 10 - z, so w = 0.1 at z = 9.9 (x = 2.475),
	// which projects far to the right of the screen; the viewport clip then ends the line at the right edge (+4 px margin)
	CHECK(clipSegmentToScreen(vp, Point3D(0, 0, 0), Point3D(5, 0, 20), nearW, W, H, a, b));
	CHECK_NEAR(a.x, W / 2.0, 1e-2);   // the visible endpoint is unchanged
	CHECK_NEAR(b.x, W + 4.0, 1e-2);
	CHECK_NEAR(b.y, H / 2.0, 1e-2);   // still horizontal: direction preserved
	// and the argument order does not matter
	CHECK(clipSegmentToScreen(vp, Point3D(5, 0, 20), Point3D(0, 0, 0), nearW, W, H, a, b));
	CHECK_NEAR(a.x, W + 4.0, 1e-2);
	CHECK_NEAR(b.x, W / 2.0, 1e-2);

	// 2d rectangle clipping (liang-barsky)
	Point2D p0(10, 10), p1(50, 30);
	CHECK(clipSegmentToRect(p0, p1, 0, 0, 100, 100));   // fully inside: unchanged
	CHECK_NEAR(p0.x, 10, 1e-6); CHECK_NEAR(p1.x, 50, 1e-6); CHECK_NEAR(p1.y, 30, 1e-6);
	p0 = Point2D(-100, 50); p1 = Point2D(300, 50);
	CHECK(clipSegmentToRect(p0, p1, 0, 0, 100, 100));   // crossing both sides
	CHECK_NEAR(p0.x, 0, 1e-4); CHECK_NEAR(p1.x, 100, 1e-4); CHECK_NEAR(p0.y, 50, 1e-4);
	p0 = Point2D(-50, -50); p1 = Point2D(-10, 200);
	CHECK(!clipSegmentToRect(p0, p1, 0, 0, 100, 100));   // entirely left of the rectangle
	p0 = Point2D(-1.0e6f, 2.0e5f); p1 = Point2D(50, 50);
	Point2D q0 = p0, q1 = p1;
	CHECK(clipSegmentToRect(q0, q1, 0, 0, 100, 100));
	// huge input: direction unchanged up to float precision (a float near 1e6 has ~0.06 px spacing, ~0.003 deg here)
	CHECK_NEAR(angleOf(q0, q1), angleOf(p0, p1), 1e-2);

	// the world axes keep their true projected direction (this was wrong before: per-coordinate clamping
	// to +-1e5 px bent axes that pass behind the camera, e.g. x drawn at 45 deg instead of 30 deg)
	{
		const float R = 13.72f;
		const int VW = 1280, VH = 680;
		float axisAspect = (float)VW / (float)VH;
		int bent = 0, drawn = 0;
		double worstDeg = 0.0;
		for (int yawI = 0; yawI < 360; yawI += 15) {
			for (int pitchI = -80; pitchI <= 80; pitchI += 20) {
				Camera ac = makeCamera((float)yawI, (float)pitchI, fitDistance(R, axisAspect));
				float n = 0.1f;
				Mat4 avp = computeViewProj(ac, axisAspect, R, &n);
				for (int axis = 0; axis < 3; axis++) {
					for (int sign = -1; sign <= 1; sign += 2) {
						Point3D end(axis == 0 ? sign * 20 * R : 0.0f, axis == 1 ? sign * 20 * R : 0.0f, axis == 2 ? sign * 20 * R : 0.0f);
						Point3D near(end.x * 0.001f, end.y * 0.001f, end.z * 0.001f);   // a point close to the origin on the same axis
						Point2D o, n2, s0, s1;
						if (!projectToScreen(avp, Point3D(0, 0, 0), n, VW, VH, o) || !projectToScreen(avp, near, n, VW, VH, n2)) continue;
						if (std::hypot(n2.x - o.x, n2.y - o.y) < 0.01) continue;   // axis pointing straight at the viewer
						if (!clipSegmentToScreen(avp, Point3D(0, 0, 0), end, n, VW, VH, s0, s1)) continue;
						drawn++;
						double d = std::fabs(angleOf(s0, s1) - angleOf(o, n2));
						if (d > 180.0) d = 360.0 - d;
						worstDeg = std::max(worstDeg, d);
						if (d > 0.05) bent++;
					}
				}
			}
		}
		std::printf("  %d axis halves drawn over %d camera poses, worst direction error %.5f deg\n", drawn, 24 * 9, worstDeg);
		CHECK(drawn > 0);
		CHECK(bent == 0);
	}

	// cpu transform uses the same near-plane classification
	std::vector<Point3D> verts = { Point3D(0, 0, 0), Point3D(0, 0, 20), Point3D(0, 0, 9.95f), Point3D(0, 0, 9.85f) };
	std::vector<Point2D> out;
	transformVerticesCPU(verts, out, vp, W, H, nearW);
	CHECK(out[0].x > -9000.0f);
	CHECK(out[1].x == -9999.0f && out[1].y == -9999.0f);   // behind the camera
	CHECK(out[2].x == -9999.0f);                           // in front of the eye but nearer than the near plane (w = 0.05)
	CHECK(out[3].x > -9000.0f);                            // w = 0.15, beyond the near plane
}

// ---------------------------------------------------------------- settings
static void testSettings() {
	section("preferences and bindings");

	// defaults are the inputs the app always had
	Preferences def;
	CHECK(def.get(Action::OrbitDrag) == (Binding{ BindKind::Mouse, SDL_BUTTON_MIDDLE }));
	CHECK(def.get(Action::ZoomIn) == (Binding{ BindKind::Wheel, 1 }) && def.get(Action::ZoomOut) == (Binding{ BindKind::Wheel, -1 }));
	CHECK(def.get(Action::OrbitLeft) == (Binding{ BindKind::Key, SDL_SCANCODE_KP_4 }));
	CHECK(def.get(Action::OrbitRight) == (Binding{ BindKind::Key, SDL_SCANCODE_KP_6 }));
	CHECK(def.get(Action::OrbitUp) == (Binding{ BindKind::Key, SDL_SCANCODE_KP_8 }));
	CHECK(def.get(Action::OrbitDown) == (Binding{ BindKind::Key, SDL_SCANCODE_KP_2 }));
	CHECK(def.get(Action::ResetView) == (Binding{ BindKind::Key, SDL_SCANCODE_KP_PERIOD }));
	for (int i = 0; i < kActionCount; i++) {
		CHECK(bindingAllowed((Action)i, def.bindings[i]));
		CHECK(conflictsOf(def, (Action)i).empty());   // no default conflicts
	}

	// names
	CHECK(mouseButtonName(SDL_BUTTON_MIDDLE) == "Middle mouse button");
	CHECK(bindingName(def.get(Action::OrbitLeft)) == "Numpad 4");
	CHECK(bindingName(def.get(Action::ResetView)) == "Numpad .");
	CHECK(bindingName(def.get(Action::ZoomIn)) == "Wheel up" && bindingName(def.get(Action::ZoomOut)) == "Wheel down");
	CHECK(bindingName(Binding{ BindKind::Key, SDL_SCANCODE_J }) == "J");
	CHECK(isValidMouseButton(1) && isValidMouseButton(5) && !isValidMouseButton(0) && !isValidMouseButton(6));

	// allowed kinds: orbit drag takes only a mouse button; the rest take a key or a wheel direction; Esc is reserved
	CHECK(bindingAllowed(Action::OrbitDrag, Binding{ BindKind::Mouse, SDL_BUTTON_RIGHT }));
	CHECK(!bindingAllowed(Action::OrbitDrag, Binding{ BindKind::Key, SDL_SCANCODE_J }));
	CHECK(!bindingAllowed(Action::OrbitDrag, Binding{ BindKind::Wheel, 1 }));
	CHECK(!bindingAllowed(Action::OrbitDrag, Binding{ BindKind::Mouse, 9 }));
	CHECK(bindingAllowed(Action::ZoomIn, Binding{ BindKind::Key, SDL_SCANCODE_EQUALS }));
	CHECK(bindingAllowed(Action::ResetView, Binding{ BindKind::Wheel, -1 }));
	CHECK(!bindingAllowed(Action::OrbitLeft, Binding{ BindKind::Mouse, SDL_BUTTON_LEFT }));
	CHECK(!bindingAllowed(Action::OrbitLeft, Binding{ BindKind::Key, SDL_SCANCODE_ESCAPE }));
	CHECK(!bindingAllowed(Action::OrbitLeft, Binding{ BindKind::Wheel, 2 }));
	CHECK(!bindingAllowed(Action::OrbitLeft, Binding{}));

	// conflicts: both actions report each other; the first in the list wins at dispatch
	Preferences c;
	c.get(Action::ResetView) = Binding{ BindKind::Key, SDL_SCANCODE_KP_4 };
	CHECK(conflictsOf(c, Action::OrbitLeft).size() == 1 && conflictsOf(c, Action::OrbitLeft)[0] == Action::ResetView);
	CHECK(conflictsOf(c, Action::ResetView).size() == 1 && conflictsOf(c, Action::ResetView)[0] == Action::OrbitLeft);
	CHECK(conflictsOf(c, Action::OrbitRight).empty());
	Action found = Action::Count;
	CHECK(findAction(c, Binding{ BindKind::Key, SDL_SCANCODE_KP_4 }, found) && found == Action::OrbitLeft);
	CHECK(!findAction(c, Binding{ BindKind::Key, SDL_SCANCODE_J }, found));

	// round trip of every binding
	Preferences p;
	p.get(Action::OrbitDrag) = Binding{ BindKind::Mouse, SDL_BUTTON_RIGHT };
	p.get(Action::ZoomIn) = Binding{ BindKind::Key, SDL_SCANCODE_EQUALS };
	p.get(Action::OrbitLeft) = Binding{ BindKind::Key, SDL_SCANCODE_J };
	p.get(Action::ResetView) = Binding{ BindKind::Wheel, -1 };
	std::ostringstream out;
	writePreferences(out, p);
	CHECK(out.str().find("version = 3") != std::string::npos);
	CHECK(out.str().find("bind.orbit_left = key") != std::string::npos);
	Preferences q;
	std::istringstream in(out.str());
	CHECK(readPreferences(in, q));
	CHECK(q.bindings == p.bindings);

	// invalid values keep the default: unknown kind, wrong kind for the action, out-of-range codes, garbage
	Preferences r;
	std::istringstream bad("garbage line\nbind.orbit_drag = key 13\nbind.orbit_left = mouse 1\nbind.zoom_in = wheel 5\n"
		"bind.reset_view = banana 3\nbind.orbit_up = key\nbind.no_such_action = key 13\norbit_button = 9\n= 3\n");
	readPreferences(bad, r);
	CHECK(r.bindings == defaultBindings());

	// a version 2 file (only the orbit button) keeps its orbit button; everything else stays default
	Preferences v2;
	std::istringstream two("version = 2\norbit_button = 3   # Right mouse button\n");
	CHECK(readPreferences(two, v2));
	CHECK(v2.get(Action::OrbitDrag) == (Binding{ BindKind::Mouse, SDL_BUTTON_RIGHT }));
	CHECK(v2.get(Action::OrbitLeft) == defaultBinding(Action::OrbitLeft));

	// a version 1 file (two-slot bindings, sliders, panel flags) loads without changing anything
	Preferences o;
	std::istringstream old("version = 1\norbit_sensitivity = 0.9\nkey_pan_enabled = 1\nshow_axes = 0\n"
		"bind.orbit_drag.0 = mouse 1 0   # Left Mouse\nbind.pan_up.0 = key 96 2\n");
	CHECK(readPreferences(old, o));
	CHECK(o.bindings == defaultBindings());

	std::istringstream empty("");
	Preferences e;
	CHECK(!readPreferences(empty, e));
}

// ---------------------------------------------------------------- input dispatch
static SDL_Event mouseDown(int button, float x, float y) {
	SDL_Event e; SDL_zero(e);
	e.type = SDL_EVENT_MOUSE_BUTTON_DOWN; e.button.button = (Uint8)button; e.button.x = x; e.button.y = y;
	return e;
}
static SDL_Event mouseUp(int button) {
	SDL_Event e; SDL_zero(e);
	e.type = SDL_EVENT_MOUSE_BUTTON_UP; e.button.button = (Uint8)button;
	return e;
}
static SDL_Event mouseMove(float xrel, float yrel) {
	SDL_Event e; SDL_zero(e);
	e.type = SDL_EVENT_MOUSE_MOTION; e.motion.xrel = xrel; e.motion.yrel = yrel;
	return e;
}
static SDL_Event wheelEvent(float y, float x, float yPos) {
	SDL_Event e; SDL_zero(e);
	e.type = SDL_EVENT_MOUSE_WHEEL; e.wheel.y = y; e.wheel.mouse_x = x; e.wheel.mouse_y = yPos;
	return e;
}
static SDL_Event keyDown(SDL_Scancode sc, SDL_Keymod mod = SDL_KMOD_NONE, bool repeat = false) {
	SDL_Event e; SDL_zero(e);
	e.type = SDL_EVENT_KEY_DOWN; e.key.scancode = sc; e.key.mod = mod; e.key.repeat = repeat;
	return e;
}

static bool sameCamera(const Camera& a, const Camera& b) {
	return a.yaw == b.yaw && a.pitch == b.pitch && a.distance == b.distance;
}

static bool modelIsIdentity(const Transform& t) {
	return t.position.x == 0 && t.position.y == 0 && t.position.z == 0 &&
		t.rotation.x == 0 && t.rotation.y == 0 && t.rotation.z == 0 &&
		t.scale.x == 1 && t.scale.y == 1 && t.scale.z == 1;
}

static void testInput() {
	section("input dispatch");

	Mesh mesh = parse("v 10 0 0\nv -10 0 0\nv 0 10 0\nv 0 0 10\nf 1 2 3\n");   // radius 10
	rData rd;
	rd.w = 800; rd.h = 600;
	Preferences prefs;
	InputState state;
	InputContext ctx{ rd, prefs, mesh, state };
	ctx.viewport.x = 0; ctx.viewport.y = 40; ctx.viewport.w = 800; ctx.viewport.h = 600;
	bool running = true;

	CHECK(!rd.continuousRotation);   // automatic orbit is off by default
	rd.camera.resetView(mesh.boundRadius, 800.0f / 600.0f);
	Camera start = rd.camera;

	// left drag does nothing by default; middle drag orbits
	inputEvent(mouseDown(SDL_BUTTON_LEFT, 400, 300), running, ctx);
	inputEvent(mouseMove(50, 20), running, ctx);
	CHECK(sameCamera(rd.camera, start));
	inputEvent(mouseUp(SDL_BUTTON_LEFT), running, ctx);

	// moving the mouse without any button does nothing
	inputEvent(mouseMove(80, -40), running, ctx);
	CHECK(sameCamera(rd.camera, start));

	inputEvent(mouseDown(SDL_BUTTON_MIDDLE, 400, 300), running, ctx);
	CHECK(state.orbiting);
	inputEvent(mouseMove(10, -5), running, ctx);
	CHECK_NEAR(rd.camera.yaw, start.yaw - 10 * kOrbitDegPerPixel, 1e-4);     // drag right turns the scene right
	CHECK_NEAR(rd.camera.pitch, start.pitch - 5 * kOrbitDegPerPixel, 1e-4);  // drag up lowers the camera
	CHECK(rd.camera.distance == start.distance);
	inputEvent(mouseUp(SDL_BUTTON_MIDDLE), running, ctx);
	CHECK(!state.orbiting);
	Camera after = rd.camera;
	inputEvent(mouseMove(30, 30), running, ctx);
	CHECK(sameCamera(rd.camera, after));   // motion after release does nothing

	// shift / ctrl + middle drag no longer pan or zoom: they orbit like a plain middle drag
	SDL_Keymod mods[] = { SDL_KMOD_LSHIFT, SDL_KMOD_LCTRL };
	for (SDL_Keymod m : mods) {
		SDL_SetModState(m);
		Camera before = rd.camera;
		inputEvent(mouseDown(SDL_BUTTON_MIDDLE, 400, 300), running, ctx);
		inputEvent(mouseMove(0, -20), running, ctx);
		inputEvent(mouseUp(SDL_BUTTON_MIDDLE), running, ctx);
		CHECK(rd.camera.distance == before.distance && rd.camera.yaw == before.yaw);
		CHECK_NEAR(rd.camera.pitch, before.pitch - 20 * kOrbitDegPerPixel, 1e-4);
	}
	SDL_SetModState(SDL_KMOD_NONE);

	// a press outside the viewport, or over a gui window, does not start an orbit
	inputEvent(mouseDown(SDL_BUTTON_MIDDLE, 400, 10), running, ctx);   // on the toolbar
	CHECK(!state.orbiting);
	ctx.uiWantsMouse = true;
	inputEvent(mouseDown(SDL_BUTTON_MIDDLE, 400, 300), running, ctx);
	CHECK(!state.orbiting);
	ctx.uiWantsMouse = false;

	// rebinding: the right button orbits, the middle button no longer does
	prefs.get(Action::OrbitDrag) = Binding{ BindKind::Mouse, SDL_BUTTON_RIGHT };
	Camera r0 = rd.camera;
	inputEvent(mouseDown(SDL_BUTTON_MIDDLE, 400, 300), running, ctx);
	inputEvent(mouseMove(10, 0), running, ctx);
	inputEvent(mouseUp(SDL_BUTTON_MIDDLE), running, ctx);
	CHECK(sameCamera(rd.camera, r0));
	inputEvent(mouseDown(SDL_BUTTON_RIGHT, 400, 300), running, ctx);
	inputEvent(mouseMove(10, 0), running, ctx);
	inputEvent(mouseUp(SDL_BUTTON_RIGHT), running, ctx);
	CHECK_NEAR(rd.camera.yaw, r0.yaw - 10 * kOrbitDegPerPixel, 1e-4);
	prefs.get(Action::OrbitDrag) = defaultBinding(Action::OrbitDrag);

	// wheel zoom: inside the viewport only, and not while the gui owns the pointer
	rd.camera.resetView(mesh.boundRadius, 800.0f / 600.0f);
	float d1 = rd.camera.distance;
	inputEvent(wheelEvent(1.0f, 300, 200), running, ctx);
	CHECK_NEAR(rd.camera.distance, d1 * (1.0f - kZoomStep), 1e-3);
	inputEvent(wheelEvent(-1.0f, 300, 200), running, ctx);
	CHECK_NEAR(rd.camera.distance, d1, 1e-3);
	inputEvent(wheelEvent(1.0f, 300, 10), running, ctx);   // over the toolbar
	CHECK_NEAR(rd.camera.distance, d1, 1e-3);
	ctx.uiWantsMouse = true;
	inputEvent(wheelEvent(1.0f, 300, 200), running, ctx);
	CHECK_NEAR(rd.camera.distance, d1, 1e-3);
	ctx.uiWantsMouse = false;
	for (int i = 0; i < 200; i++) inputEvent(wheelEvent(1.0f, 300, 200), running, ctx);
	CHECK(rd.camera.distance >= minZoomDistance(mesh.boundRadius) - 1e-6f);   // zoom never passes the minimum

	// numpad orbit: 4/6 horizontal, 8/2 vertical, fixed steps, distance unchanged; repeats are allowed
	rd.camera = makeCamera(0, 0, 30);
	inputEvent(keyDown(SDL_SCANCODE_KP_6), running, ctx);
	CHECK_NEAR(rd.camera.yaw, kStepOrbitDeg, 1e-5);
	inputEvent(keyDown(SDL_SCANCODE_KP_4), running, ctx);
	inputEvent(keyDown(SDL_SCANCODE_KP_4, SDL_KMOD_NONE, true), running, ctx);
	CHECK_NEAR(rd.camera.yaw, -kStepOrbitDeg, 1e-5);
	inputEvent(keyDown(SDL_SCANCODE_KP_8), running, ctx);
	CHECK_NEAR(rd.camera.pitch, kStepOrbitDeg, 1e-5);
	CHECK(rd.camera.eyePosition().y > 0.0f);   // 8 raises the camera
	inputEvent(keyDown(SDL_SCANCODE_KP_2), running, ctx);
	inputEvent(keyDown(SDL_SCANCODE_KP_2), running, ctx);
	CHECK_NEAR(rd.camera.pitch, -kStepOrbitDeg, 1e-5);
	CHECK_NEAR(rd.camera.distance, 30.0, 1e-6);
	for (int i = 0; i < 20; i++) inputEvent(keyDown(SDL_SCANCODE_KP_8, SDL_KMOD_NONE, true), running, ctx);
	CHECK_NEAR(rd.camera.pitch, kMaxPitchDeg, 1e-5);   // clamped: no flip over the pole
	for (int i = 0; i < 20; i++) inputEvent(keyDown(SDL_SCANCODE_KP_2, SDL_KMOD_NONE, true), running, ctx);
	CHECK_NEAR(rd.camera.pitch, -kMaxPitchDeg, 1e-5);

	// numpad . resets to the fitted (1,1,1) view
	inputEvent(keyDown(SDL_SCANCODE_KP_PERIOD), running, ctx);
	CHECK_NEAR(rd.camera.yaw, 45, 1e-5); CHECK_NEAR(rd.camera.pitch, kIsoPitchDeg, 1e-4);
	CHECK_NEAR(rd.camera.distance, fitDistance(mesh.boundRadius, 800.0f / 600.0f), 1e-3);

	// rebinding keys and the wheel: the old input stops working, the new one does the same operation
	rd.camera = makeCamera(0, 0, 30);
	prefs.get(Action::OrbitLeft) = Binding{ BindKind::Key, SDL_SCANCODE_J };
	inputEvent(keyDown(SDL_SCANCODE_KP_4), running, ctx);
	CHECK_NEAR(rd.camera.yaw, 0, 1e-6);
	inputEvent(keyDown(SDL_SCANCODE_J), running, ctx);
	CHECK_NEAR(rd.camera.yaw, -kStepOrbitDeg, 1e-5);
	prefs.get(Action::ZoomIn) = Binding{ BindKind::Key, SDL_SCANCODE_EQUALS };   // zoom in moves from the wheel to a key
	float dz = rd.camera.distance;
	inputEvent(wheelEvent(1.0f, 300, 200), running, ctx);   // wheel up is now unbound
	CHECK_NEAR(rd.camera.distance, dz, 1e-5);
	inputEvent(keyDown(SDL_SCANCODE_EQUALS), running, ctx);
	CHECK_NEAR(rd.camera.distance, dz * (1.0f - kZoomStep), 1e-3);
	inputEvent(keyDown(SDL_SCANCODE_EQUALS, SDL_KMOD_NONE, true), running, ctx);   // a held zoom key repeats
	CHECK_NEAR(rd.camera.distance, dz * (1.0f - kZoomStep) * (1.0f - kZoomStep), 1e-3);
	prefs.get(Action::ResetView) = Binding{ BindKind::Wheel, -1 };   // reset moves to wheel down (zoom out loses it: first in the list wins)
	CHECK(!conflictsOf(prefs, Action::ResetView).empty());
	float beforeWheel = rd.camera.distance;
	inputEvent(wheelEvent(-1.0f, 300, 200), running, ctx);
	CHECK_NEAR(rd.camera.distance, beforeWheel / (1.0f - kZoomStep), 1e-3);   // zoom out comes first in the list, so it wins
	prefs.get(Action::ZoomOut) = Binding{ BindKind::Key, SDL_SCANCODE_MINUS };
	inputEvent(wheelEvent(-1.0f, 300, 200), running, ctx);
	CHECK_NEAR(rd.camera.yaw, 45, 1e-5); CHECK_NEAR(rd.camera.pitch, kIsoPitchDeg, 1e-4);   // now wheel down resets
	prefs.bindings = defaultBindings();

	// every removed shortcut does nothing: views, step pan/zoom, home, r/m/p/b, shift+z, wasd, arrows
	rd.camera = makeCamera(12, 7, 33);
	Camera fixedCam = rd.camera;
	struct K { SDL_Scancode sc; SDL_Keymod mod; } removed[] = {
		{ SDL_SCANCODE_HOME, SDL_KMOD_NONE }, { SDL_SCANCODE_KP_1, SDL_KMOD_NONE }, { SDL_SCANCODE_KP_3, SDL_KMOD_NONE },
		{ SDL_SCANCODE_KP_7, SDL_KMOD_NONE }, { SDL_SCANCODE_KP_9, SDL_KMOD_NONE }, { SDL_SCANCODE_KP_1, SDL_KMOD_LCTRL },
		{ SDL_SCANCODE_KP_PLUS, SDL_KMOD_NONE }, { SDL_SCANCODE_KP_MINUS, SDL_KMOD_NONE },
		{ SDL_SCANCODE_R, SDL_KMOD_NONE }, { SDL_SCANCODE_M, SDL_KMOD_NONE }, { SDL_SCANCODE_P, SDL_KMOD_NONE },
		{ SDL_SCANCODE_B, SDL_KMOD_NONE }, { SDL_SCANCODE_Z, SDL_KMOD_LSHIFT },
		{ SDL_SCANCODE_W, SDL_KMOD_NONE }, { SDL_SCANCODE_A, SDL_KMOD_NONE }, { SDL_SCANCODE_S, SDL_KMOD_NONE }, { SDL_SCANCODE_D, SDL_KMOD_NONE },
		{ SDL_SCANCODE_UP, SDL_KMOD_NONE }, { SDL_SCANCODE_DOWN, SDL_KMOD_NONE }, { SDL_SCANCODE_LEFT, SDL_KMOD_NONE }, { SDL_SCANCODE_RIGHT, SDL_KMOD_NONE } };
	for (const K& k : removed) inputEvent(keyDown(k.sc, k.mod), running, ctx);
	CHECK(sameCamera(rd.camera, fixedCam));
	CHECK(!rd.continuousRotation && rd.mode == computeMode::CPU && !rd.runBenchmarkRequested);

	// the keyboard is ignored while the gui owns it (e.g. while settings captures a new input)
	ctx.uiWantsKeyboard = true;
	inputEvent(keyDown(SDL_SCANCODE_KP_6), running, ctx);
	inputEvent(keyDown(SDL_SCANCODE_KP_PERIOD), running, ctx);
	CHECK(sameCamera(rd.camera, fixedCam));
	ctx.uiWantsKeyboard = false;

	// automatic orbit: changes only the yaw, never the model, pitch or distance
	rd.camera = makeCamera(0, 20, 30);
	rd.continuousRotation = true;
	updateAutoOrbit(rd, 0.5f);
	CHECK_NEAR(rd.camera.yaw, kAutoOrbitDegPerSec * 0.5f, 1e-4);
	CHECK_NEAR(rd.camera.pitch, 20, 1e-6); CHECK_NEAR(rd.camera.distance, 30, 1e-6);
	CHECK(modelIsIdentity(rd.modelTransform));

	// pressing the orbit button alone keeps it running; the first drag movement stops it for good
	inputEvent(mouseDown(SDL_BUTTON_MIDDLE, 400, 300), running, ctx);
	CHECK(rd.continuousRotation);
	inputEvent(mouseMove(5, 0), running, ctx);
	CHECK(!rd.continuousRotation);
	inputEvent(mouseUp(SDL_BUTTON_MIDDLE), running, ctx);
	CHECK(!rd.continuousRotation);   // does not resume on release
	float yawStopped = rd.camera.yaw;
	updateAutoOrbit(rd, 1.0f);
	CHECK(rd.camera.yaw == yawStopped);

	// re-enabling works; numpad orbit, wheel zoom and reset also hand control back to the user
	SDL_Scancode stopKeys[] = { SDL_SCANCODE_KP_4, SDL_SCANCODE_KP_8, SDL_SCANCODE_KP_PERIOD };
	for (SDL_Scancode sc : stopKeys) {
		rd.continuousRotation = true;
		updateAutoOrbit(rd, 0.1f);
		inputEvent(keyDown(sc), running, ctx);
		CHECK(!rd.continuousRotation);
	}
	rd.continuousRotation = true;
	inputEvent(wheelEvent(1.0f, 300, 200), running, ctx);
	CHECK(!rd.continuousRotation);
	// moving the mouse without the orbit button does not stop it
	rd.continuousRotation = true;
	inputEvent(mouseMove(40, 40), running, ctx);
	CHECK(rd.continuousRotation);
	rd.continuousRotation = false;

	CHECK(modelIsIdentity(rd.modelTransform));   // nothing above ever moved the model

	// quit
	SDL_Event quit; SDL_zero(quit); quit.type = SDL_EVENT_QUIT;
	inputEvent(quit, running, ctx);
	CHECK(!running);
}

// ---------------------------------------------------------------- benchmark report
static void testBenchmark() {
	section("benchmark report");

	int devices = 0;
	if (cudaGetDeviceCount(&devices) != cudaSuccess || devices == 0) {
		std::printf("  SKIPPED (no CUDA device available)\n");
		return;
	}
	Mesh mesh = parse("v 10 0 0\nv -10 0 0\nv 0 10 0\nv 0 0 10\nf 1 2 3\n");
	rData rd;
	rd.w = 640; rd.h = 480;
	rd.camera.resetView(mesh.boundRadius, 640.0f / 480.0f);
	BenchmarkReport report = runBenchmarkSuite(mesh, rd, 1);   // 1 timed iteration keeps the test short
	CHECK(report.valid);
	CHECK(report.iterations == 1 && report.viewportW == 640 && report.viewportH == 480);
	CHECK(report.rows.size() == 21);   // loaded mesh + 20 synthetic sizes
	if (!report.rows.empty()) {
		CHECK(report.rows[0].label == "loaded mesh" && report.rows[0].vertices == 4);
		CHECK(report.rows.back().vertices == 500000);
		bool consistent = true;
		for (const BenchmarkRow& r : report.rows) {
			if (std::fabs(r.gpuTotalMs - (r.h2dMs + r.kernelMs + r.d2hMs)) > 1e-4f) consistent = false;
			if (r.gpuTotalMs > 0 && std::fabs(r.totalSpeedup - r.cpuMs / r.gpuTotalMs) > 1e-3f) consistent = false;
			if (r.cpuMs < 0 || r.kernelMs < 0) consistent = false;
		}
		CHECK(consistent);
	}
	BenchmarkReport none;
	CHECK(!none.valid && none.rows.empty());
}

// ---------------------------------------------------------------- cpu vs cuda
static void testCuda() {
	section("cpu vs cuda");

	int devices = 0;
	if (cudaGetDeviceCount(&devices) != cudaSuccess || devices == 0) {
		std::printf("  SKIPPED (no CUDA device available)\n");
		return;
	}

	// a point cloud with vertices on both sides of the camera so the sentinel path is exercised too
	std::vector<Point3D> verts;
	for (int i = 0; i < 20000; i++) {
		float f = (float)i;
		verts.push_back(Point3D(std::sin(f) * 10.0f, std::cos(f) * 10.0f, std::sin(f * 0.5f) * 10.0f));
	}
	Camera cam = makeCamera(30, 20, 8.0f);   // inside the point cloud: some vertices are behind the camera
	Transform model;
	model.rotation.y = 40.0f;
	float nearW;
	Mat4 mvp = computeMVP(model, cam, 16.0f / 9.0f, 10.0f, &nearW);

	std::vector<Point2D> cpu, gpu;
	transformVerticesCPU(verts, cpu, mvp, 1280, 720, nearW);
	int ok = kernelLaunchCalc(verts, gpu, mvp, 1280, 720, nearW, nullptr);
	CHECK(ok == 1 && gpu.size() == cpu.size());

	int sentinels = 0, mismatches = 0, kindMismatch = 0;
	float worst = 0.0f;
	for (size_t i = 0; i < cpu.size() && i < gpu.size(); i++) {
		bool cs = cpu[i].x < -9000.0f, gs = gpu[i].x < -9000.0f;
		if (cs) sentinels++;
		if (cs != gs) { kindMismatch++; continue; }
		if (!cs) {
			float err = std::max(std::fabs(cpu[i].x - gpu[i].x), std::fabs(cpu[i].y - gpu[i].y));
			// compare only where the projection is well conditioned (a vertex a hair beyond the near plane amplifies rounding)
			if (std::fabs(cpu[i].x) < 5.0e4f && std::fabs(cpu[i].y) < 5.0e4f) {
				worst = std::max(worst, err);
				if (err > 0.05f) mismatches++;
			}
		}
	}
	std::printf("  %zu vertices, %d behind the near plane, worst cpu/gpu pixel difference %.5f\n", cpu.size(), sentinels, worst);
	CHECK(sentinels > 0 && sentinels < (int)cpu.size());
	CHECK(kindMismatch == 0);
	CHECK(mismatches == 0);

	// the shipped model, default framing
	Mesh shipped;
	if (loadFile("mesh.obj", shipped)) {
		Camera fc;
		fc.resetView(shipped.boundRadius, 16.0f / 9.0f);
		Mat4 m2 = computeMVP(Transform(), fc, 16.0f / 9.0f, shipped.boundRadius, &nearW);
		transformVerticesCPU(shipped.verts, cpu, m2, 1280, 720, nearW);
		kernelLaunchCalc(shipped.verts, gpu, m2, 1280, 720, nearW, nullptr);
		float w2 = 0.0f;
		for (size_t i = 0; i < cpu.size(); i++) w2 = std::max(w2, std::max(std::fabs(cpu[i].x - gpu[i].x), std::fabs(cpu[i].y - gpu[i].y)));
		std::printf("  shipped mesh worst difference %.5f px\n", w2);
		CHECK(w2 < 0.05f);
	}
}

int main() {
	testLoader();
	testCamera();
	testClipping();
	testSettings();
	testInput();
	testBenchmark();
	testCuda();

	std::printf("\n%d checks, %d failed\n", g_checks, g_failures);
	return (g_failures == 0) ? 0 : 1;
}
